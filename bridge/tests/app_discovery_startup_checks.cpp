// Real startup/watchdog and relay logic, with mocked USB/radio and a finite
// PCB pool. The companion C test exercises the actual lwIP responder.
#define SC_CHAIR_RELAY 1
#define SC_CHAIR_DISCOVERY 1
#define SC_CHAIR_RELAY_STANDALONE 1
#define SC_APP_DISCOVERY 1
#define ip4_addr_isany_val(addr) ((addr)==0)
#define TestStation netif
#include "radio_usb_startup_checks.cpp"
#undef TestStation

namespace {
unsigned starts=0,stops=0;
udp_pcb* service_socket=nullptr;
}
extern "C" bool sc_app_discovery_start(struct netif* sta,std::uint16_t port) {
    using namespace fake;
    ++starts;
    check(sta==&cyw43_state.netif[0] && port==42736,"station or port mismatch");
    check(radio_setup_in_progress && !receiver->active(),"blocking group join during a live session");
    check(watchdog_ms==(ever_offered_session ? 250U : 2000U),"registration watchdog violation");
    inject(hello());check(!response,"app offered during mDNS radio setup");
    if(!ever_offered_session)advance(320000);
    if(starts==1)return false; // e.g. transient IGMP enrollment failure
    if(!service_socket)service_socket=udp_new_ip_type(0);
    return service_socket!=nullptr;
}
extern "C" void sc_app_discovery_stop(struct netif*) {
    ++stops;
    fake::check(radio_on && !listener,"must remove service before stopping radio");
}
int main() {
    using namespace fake;
    radio_on=true;expensive_boot_finished=true;
    dhcp_socket=udp_new_ip_type(0);
    chair_relay.emplace(random_token);
    cyw43_arch_enable_sta_mode();configure_chair_radio();
    receiver.emplace(random_token(nullptr),random_token);
    receiver->set_usb_available(true,now());service_reports();queued=true;tud_task_ext(0,false);
    service_app_discovery();check(!starts,"no SCX2 listener yet");
    listener=udp_new_ip_type(0);
    auto& station=cyw43_state.netif[0];
    station.up=false;service_app_discovery();check(!starts,"link down");
    station.up=true;station.address=0;service_app_discovery();check(!starts,"DHCP pending");
    station.address=0xc000020a;
    service_chair_relay();service_app_discovery();
    check(starts==1 && !advertising && watchdog_ms==250 && !radio_setup_in_progress,"first failure");
    for(int i=0;i<100;++i)service_app_discovery();
    check(starts==1,"unbounded retries");
    inject(hello());check(response && response->hid_ready,"app unreachable after mDNS error");
    offer=response;offer_phase=true;
    inject(sequence(1,0));service_reports();queued=true;tud_task_ext(0,false);
    check(receiver->armed(),"mDNS error blocked neutral");
    service_chair_relay();check(chair_socket && probes.size()==1,"chair finder interrupted by mDNS error");
    next_advertise=0;
    service_app_discovery();check(starts==1,"mDNS attempted during active session");
    auto stop=sequence(2,0);stop.kind=scx2::Kind::stop;inject(stop);service_reports();
    service_app_discovery();check(starts==1,"retried during USB release barrier");
    queued=true;tud_task_ext(0,false);
    watchdog_update();
    service_app_discovery();check(starts==2 && advertising && !udp_new_ip_type(0),"retry or four-PCB budget");
    service_app_discovery();check(starts==2,"duplicate service registered");
    stop_radio();check(stops==1 && !advertising && !radio_on && !listener && !chair_socket,"teardown failed");
    radio_on=true; listener=udp_new_ip_type(0);configure_chair_radio();
    service_chair_relay();service_app_discovery();
    check(advertising && starts==3 && listener && chair_socket && !udp_new_ip_type(0),"radio resume lost UDP slot");
    stop_radio();check(stops==2,"second teardown");
    std::cout<<"PASS "<<checks<<" mDNS startup, watchdog and chair integration checks\n";
}
