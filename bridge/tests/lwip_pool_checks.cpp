#include "../firmware/lwipopts.h"
#if defined(SC_CHAIR_RELAY) && SC_CHAIR_RELAY
constexpr int sockets = 3; // DHCP, SCX2, chair
#else
constexpr int sockets = 2; // DHCP, SCX2
#endif
#if defined(SC_APP_DISCOVERY) && SC_APP_DISCOVERY
static_assert(MEMP_NUM_UDP_PCB == sockets+1, "mDNS must not consume a relay or SCX2 PCB");
static_assert(LWIP_NETIF_EXT_STATUS_CALLBACK && LWIP_NUM_NETIF_CLIENT_DATA && LWIP_IGMP && LWIP_MDNS_RESPONDER,
              "Discovery must reannounce on DHCP changes");
static_assert(MEMP_NUM_SYS_TIMEOUT >= 12 + 7 + MDNS_MAX_STORED_PKTS, "mDNS timeout capacity");
#else
static_assert(MEMP_NUM_UDP_PCB == sockets, "Default UDP resource budget must remain unchanged");
#endif
static_assert(LWIP_DHCP == 1 && LWIP_UDP == 1, "Expected real DHCP/UDP configuration");
int main() {}
