// The pinned mDNS DNS-SD responder and lwIP UDP/IP output, using only RAM.
// Exercise resource pressure, actual wire names/TXT/port, DHCP moves and
// removal with delayed multicast timers and truncated questions pending.
#include "app_discovery.h"
#include "lwip/init.h"
#include "lwip/netif.h"
#include "lwip/ip4.h"
#include "lwip/inet_chksum.h"
#include "lwip/apps/mdns_domain.h"
#include "lwip/timeouts.h"
#include "lwip/udp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks, announcements, packets;
static u32_t time_ms;
static ip4_addr_t expected;
#define check(expr) do { ++checks; if (!(expr)) {fprintf(stderr,"failure line %d: %s\n",__LINE__,#expr); exit(1);} } while (0)
u32_t sys_now(void) { return time_ms; }
u32_t sys_jiffies(void) { return time_ms; }
static void tick(int ms) {
    for(int i=0; i<ms; ++i) { ++time_ms; sys_check_timeouts(); }
}
static unsigned read16(const u8_t *data) {return data[0]*256u+data[1];}
static int matches(const struct mdns_domain *name,const char *wire) {
    return name->length==strlen(wire)+1 && memcmp(name->name,wire,name->length)==0;
}
#define SERVICE "\x05_scx2\x04_udp\x05local"
#define INSTANCE "\x11" "SCX2-0200ABC1EF01" SERVICE
#define HOST "\x11" "scx2-0200abc1ef01\x05local"
static err_t capture(struct netif *station, struct pbuf *frame, const ip4_addr_t *dst) {
    (void)station;
    u8_t buf[1024];
    check(frame->tot_len<=sizeof(buf));
    check(pbuf_copy_partial(frame,buf,frame->tot_len,0)==frame->tot_len);
    if (buf[9]!=17 || read16(buf+22)!=5353) return ERR_OK; // IGMP, etc.
    ++packets;
    check(ip4_addr_ismulticast(dst));
    check(read16(buf+20)==5353 && buf[8]==255);
    check(!memcmp(buf+12,&expected.addr,4));
    const u8_t* dns=buf+28;
    if (!(dns[2]&0x80)) return ERR_OK; // probe
    unsigned size=frame->tot_len-28;
    struct pbuf *p=pbuf_alloc(PBUF_RAW,size,PBUF_RAM);
    check(p && pbuf_take(p,dns,size)==ERR_OK);
    unsigned count=read16(dns+6)+read16(dns+8)+read16(dns+10), pos=12;
    check(read16(dns+4)==0);
    unsigned a=0,ptr=0,srv=0,txt=0;
    for(unsigned i=0;i<count;++i) {
        struct mdns_domain name={0}, target={0};
        pos=mdns_readname(p,pos,&name); check(pos+10<=size);
        unsigned type=read16(dns+pos),class=read16(dns+pos+2),length=read16(dns+pos+8);
        pos+=10; check(pos+length<=size);
        if(type==1) {
            check(matches(&name,HOST) && class==0x8001 && length==4);
            check(!memcmp(&expected.addr,dns+pos,4)); ++a;
        } else if(type==12 && matches(&name,SERVICE)) {
            check(mdns_readname(p,pos,&target)==pos+length && matches(&target,INSTANCE)); ++ptr;
        } else if(type==33) {
            check(matches(&name,INSTANCE) && class==0x8001 && read16(dns+pos+4)==42736);
            check(mdns_readname(p,pos+6,&target)==pos+length && matches(&target,HOST)); ++srv;
        } else if(type==16) {
            check(matches(&name,INSTANCE) && class==0x8001 && length==4 && !memcmp(dns+pos,"\x03v=1",4)); ++txt;
        }
        pos+=length;
    }
    check(a==1 && ptr==1 && srv==1 && txt==1 && pos==size);
    ++announcements;
    pbuf_free(p);
    return ERR_OK;
}
static err_t configure(struct netif *sta) {
    const u8_t mac[6]={2,0,0xab,0xc1,0xef,1};
    memcpy(sta->hwaddr,mac,6); sta->hwaddr_len=6;
    sta->flags=NETIF_FLAG_IGMP|NETIF_FLAG_BROADCAST; sta->mtu=1500;
    sta->name[0]='w'; sta->name[1]='0'; sta->output=capture;
    return ERR_OK;
}
static void query(struct netif *sta,int truncated) {
    /* Query from a second simulated LAN peer for the service PTR. */
    u8_t data[128]={0};
    const unsigned len=28+12+sizeof(SERVICE)+4;
    data[0]=0x45;data[3]=len;data[8]=255;data[9]=17;
    memcpy(data+12,&expected.addr,4);data[15]=11;
    data[16]=224;data[19]=251;
    u16_t sum=inet_chksum(data,20);memcpy(data+10,&sum,2);
    data[20]=data[22]=20;data[21]=data[23]=233;data[25]=len-20;
    data[30]=truncated ? 2 : 0;data[33]=1;
    memcpy(data+40,SERVICE,sizeof(SERVICE));data[len-3]=12;data[len-1]=1;
    struct pbuf *p=pbuf_alloc(PBUF_RAW,len,PBUF_RAM);
    check(p && pbuf_take(p,data,len)==ERR_OK);
    check(ip4_input(p,sta)==ERR_OK);
}
int main(void) {
    lwip_init();
    ip4_addr_t mask,gw;
    IP4_ADDR(&mask,255,255,255,0); IP4_ADDR(&gw,192,0,2,1);
    struct udp_pcb *slot[4];
    for (int i=0;i<4;++i) { slot[i]=udp_new(); check(slot[i]); }
    check(!udp_new());
    for(int run=0;run<5;++run) {
        struct netif sta={0};
        IP4_ADDR(&expected,192,0,2,25+run);
        check(netif_add(&sta,&expected,&mask,&gw,NULL,configure,ip4_input)==&sta);
        netif_set_default(&sta); netif_set_up(&sta);
        check(!sc_app_discovery_start(&sta,42736));
        netif_set_link_up(&sta);
        check(!sc_app_discovery_start(&sta,42737));
        sta.hwaddr[0]=1; check(!sc_app_discovery_start(&sta,42736)); sta.hwaddr[0]=2;
        if(!run) {
            check(!sc_app_discovery_start(&sta,42736)); // exhausted pool
            check(udp_bind(slot[3],IP_ADDR_ANY,5353)==ERR_OK);
            udp_remove(slot[2]);
            check(!sc_app_discovery_start(&sta,42736)); // occupied port
            udp_remove(slot[3]);
            slot[2]=udp_new(); check(slot[2]);
        }
        check(sc_app_discovery_start(&sta,42736));
        check(sc_app_discovery_start(&sta,42736));
        check(!udp_new()); // DHCP, listener, relay and mDNS exactly
        unsigned before=announcements; tick(3400); check(announcements>=before+2);
        before=announcements;
        IP4_ADDR(&expected,192,0,2,55+run);
        netif_set_addr(&sta,&expected,&mask,&gw); tick(3400);
        check(announcements>=before+2);
        before=announcements;
        query(&sta,0);tick(250); check(announcements>before);
        query(&sta,1);
        sc_app_discovery_stop(&sta); sc_app_discovery_stop(&sta);
        check(!mdns_resp_netif_active(&sta));
        netif_remove(&sta);
        before=packets; tick(31000); check(packets==before);
    }
    for(int i=0;i<3;++i)udp_remove(slot[i]);
    printf("PASS %u checks, %u mDNS packets, %u DNS-SD responses across five DHCP changes and five teardown cycles\n",checks,packets,announcements);
}
