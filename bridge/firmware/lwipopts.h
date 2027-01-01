#pragma once
#define NO_SYS 1
#define LWIP_SOCKET 0
#define LWIP_NETCONN 0
#define LWIP_TCP 0
#define LWIP_UDP 1
#define LWIP_IPV4 1
#define LWIP_IPV6 0
#define LWIP_ARP 1
#define LWIP_ETHERNET 1
#define LWIP_ICMP 1
#define LWIP_DHCP 1
#define LWIP_DNS 0
#define LWIP_NETIF_HOSTNAME 1
#define LWIP_NETIF_STATUS_CALLBACK 1
#define LWIP_NETIF_LINK_CALLBACK 1
#define MEM_ALIGNMENT 4
#define MEM_SIZE 16384
// DHCP retains one PCB, SCX2 one, plus independent chair and mDNS sockets.
#if defined(SC_CHAIR_RELAY) && SC_CHAIR_RELAY
#define SC_UDP_BASE_COUNT 3
#else
#define SC_UDP_BASE_COUNT 2
#endif
#if defined(SC_APP_DISCOVERY) && SC_APP_DISCOVERY
#define MEMP_NUM_UDP_PCB (SC_UDP_BASE_COUNT + 1)
#define LWIP_IGMP 1
#define LWIP_MDNS_RESPONDER 1
#define LWIP_NUM_NETIF_CLIENT_DATA 1
#define LWIP_NETIF_EXT_STATUS_CALLBACK 1
#define MDNS_MAX_SERVICES 1
#define MDNS_MAX_STORED_PKTS 4
// IGMP, probing, five delayed reply timers and up to four queued questions.
#define MEMP_NUM_SYS_TIMEOUT 24
#else
#define MEMP_NUM_UDP_PCB SC_UDP_BASE_COUNT
#define MEMP_NUM_SYS_TIMEOUT 12
#endif
#define PBUF_POOL_SIZE 16
#define LWIP_STATS 0
#define LWIP_CHKSUM_ALGORITHM 3
#define LWIP_SINGLE_NETIF 1
#define LWIP_DHCP_DOES_ACD_CHECK 0
