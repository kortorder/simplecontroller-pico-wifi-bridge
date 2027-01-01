#!/bin/bash
# Offline mDNS integration with the pinned lwIP stack. No SDK changes, sockets or radio.
set -euo pipefail
cd "$(dirname "$0")"
lwip="${1:?Pass the path to the external Pico SDK 2.3.1}/lib/lwip/src"
folder="$(mktemp -d "${TMPDIR:-/tmp}/mdns-test.XXXXXX")"
trap 'rm -rf "$folder"' EXIT
mkdir -p "$folder/arch"
cat > "$folder/arch/cc.h" <<'HEADER'
#include <stdlib.h>
#define LWIP_DONT_PROVIDE_BYTEORDER_FUNCTIONS 1
#define LWIP_RAND() ((unsigned)rand())
typedef unsigned sys_prot_t;
HEADER
cat > "$folder/lwipopts.h" <<'HEADER'
#include "firmware/lwipopts.h"
#undef MEM_ALIGNMENT
#define MEM_ALIGNMENT 8
#define SYS_LIGHTWEIGHT_PROT 0
HEADER
for relay in 0 1; do
  clang++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only -DSC_APP_DISCOVERY=1 -DSC_CHAIR_RELAY=$relay tests/lwip_pool_checks.cpp
done
clang -std=c11 -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer \
    -DSC_APP_DISCOVERY=1 -DSC_CHAIR_RELAY=1 -I"$folder" -I. -Ifirmware -I"$lwip/include" -I"$lwip" \
    "$lwip"/core/{init,def,dns,inet_chksum,ip,mem,memp,netif,pbuf,raw,stats,sys,timeouts,udp}.c \
    "$lwip"/core/ipv4/{acd,autoip,dhcp,etharp,icmp,igmp,ip4,ip4_addr,ip4_frag}.c \
    "$lwip"/netif/ethernet.c "$lwip"/apps/mdns/{mdns_domain,mdns_out}.c \
    firmware/app_discovery.c tests/app_discovery_checks.c -o "$folder/checks"
"$folder/checks"

mkdir -p "$folder/shim/pico" "$folder/shim/lwip" "$folder/shim/hardware"
touch "$folder"/shim/{pico/stdlib.h,pico/cyw43_arch.h,pico/rand.h,hardware/watchdog.h,tusb.h,lwip/udp.h,lwip/pbuf.h,lwip/netif.h,bridge_config.h}
clang++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -fsanitize=address,undefined \
    -Iinclude -I"$folder/shim" tests/app_discovery_startup_checks.cpp src/scx2.cpp -o "$folder/startup"
"$folder/startup"
