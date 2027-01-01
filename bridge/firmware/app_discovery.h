#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
struct netif;
/* NO_SYS poll context only. The caller owns the SCX2 listener and radio. */
bool sc_app_discovery_start(struct netif *sta, uint16_t port);
void sc_app_discovery_stop(struct netif *sta);
#ifdef __cplusplus
}
#endif
