#include "app_discovery.h"

/*
 * Compile the pinned SDK's responder in this translation unit so suspend can
 * drain its private truncated-question queue. lwIP's remove_netif() only
 * cancels probing; its other timers can otherwise dereference freed host data
 * when the Pico SDK reuses lwIP after cyw43_arch_deinit()/init().
 */
#include "apps/mdns/mdns.c"

#if !NO_SYS || !LWIP_SINGLE_NETIF || LWIP_IPV6 || !LWIP_MDNS_RESPONDER || !LWIP_IGMP || !MDNS_RESP_USENETIF_EXTCALLBACK
#error "The SCX2 announcer requires the pinned single-interface IPv4 polling configuration"
#endif

static void app_txt(struct mdns_service *service, void *unused) {
    (void)unused;
    (void)mdns_resp_add_service_txtitem(service, "v=1", 3);
}

void sc_app_discovery_stop(struct netif *sta) {
    if (!sta || !mdns_pcb || !mdns_resp_netif_active(sta)) return;
    sys_untimeout(mdns_multicast_timeout_reset_ipv4, sta);
    sys_untimeout(mdns_multicast_probe_timeout_reset_ipv4, sta);
    sys_untimeout(mdns_multicast_timeout_25ttl_reset_ipv4, sta);
    sys_untimeout(mdns_send_multicast_msg_delayed_ipv4, sta);
    sys_untimeout(mdns_send_unicast_msg_delayed_ipv4, sta);
    while (pending_tc_questions) {
        struct mdns_packet *packet = pending_tc_questions;
        pending_tc_questions = packet->next_tc_question;
        sys_untimeout(mdns_handle_tc_question, packet);
        while (packet) {
            struct mdns_packet *next = packet->next_answer;
            pbuf_free(packet->pbuf);
            LWIP_MEMPOOL_FREE(MDNS_PKTS, packet);
            packet = next;
        }
    }
    (void)mdns_resp_remove_netif(sta);
    /* The SDK calls lwip_init() once per boot. Keep its one mDNS PCB,
     * client ID and link/address callbacks for a fresh interface on resume. */
}

bool sc_app_discovery_start(struct netif *sta, uint16_t port) {
    if (!sta || port != 42736 || !netif_is_up(sta) || !netif_is_link_up(sta) ||
        ip4_addr_isany_val(*netif_ip4_addr(sta)) || sta->hwaddr_len != 6 ||
        (sta->hwaddr[0] & 1) || !memcmp(sta->hwaddr, "\0\0\0\0\0\0", 6)) return false;

    if (!mdns_pcb) {
        /* mdns_resp_init has no error return. Preflight in this same NO_SYS
         * call with no poll/yield between releasing the slot and taking it. */
        struct udp_pcb *test = udp_new_ip_type(IPADDR_TYPE_ANY);
        if (!test) return false;
        err_t status = udp_bind(test, IP_ANY_TYPE, LWIP_IANA_PORT_MDNS);
        udp_remove(test);
        if (status != ERR_OK) return false;
        mdns_resp_init();
    }
    if (mdns_resp_netif_active(sta)) return true;

    /* netif->hwaddr was filled by cyw43_wifi_get_mac on the station interface.
     * Only names are advertised. SCX2 still negotiates its own session. */
    char host[18] = "scx2-";
    char instance[18] = "SCX2-";
    for (unsigned i=0; i<12; ++i) {
        const unsigned nibble = (sta->hwaddr[i/2] >> (i%2 ? 0 : 4)) & 15;
        host[5+i] = "0123456789abcdef"[nibble];
        instance[5+i] = "0123456789ABCDEF"[nibble];
    }
    if (mdns_resp_add_netif(sta,host) != ERR_OK) return false;
    if (mdns_resp_add_service(sta,instance,"_scx2",DNSSD_PROTO_UDP,port,app_txt,NULL) < 0) {
        sc_app_discovery_stop(sta);
        return false;
    }
    /* The lwIP extended status callback restarts probing and announces
     * current A/SRV/TXT records on link-up and DHCP changes. */
    return true;
}
