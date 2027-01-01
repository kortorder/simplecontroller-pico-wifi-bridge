// Drive the production phone adapter through DHCP moves without a radio or USB hardware.
#define SC_CHAIR_RELAY 1
#define SC_CHAIR_DISCOVERY 1
#define SC_CHAIR_RELAY_STANDALONE 1
#include "radio_usb_startup_checks.cpp"
using namespace fake;
namespace d = scx2::discovery;
constexpr d::Mac target SC_CHAIR_MAC;
constexpr unsigned chair1=0xc0000215, chair2=0xc0000229, phone1=0xc000020a;
void deliver(const std::uint8_t *bytes,unsigned n,unsigned host,unsigned port=42737) {
    auto *p=pbuf_alloc(0,n,0);pbuf_take(p,bytes,n);
    p->alias_address.address=lwip_htonl(host);
    poison_address_on_free=true;
    receive_chair_udp(nullptr,chair_socket,p,&p->alias_address,port);
    poison_address_on_free=false;
    for(auto* part:poisoned_pbufs) delete part;
    poisoned_pbufs.clear();
}
void discovery_reply(unsigned host) {
    auto q=probes.back();
    auto r=d::respond(q.data(),q.size(),target);
    check(bool(r),"invalid phone SCRD broadcast");
    deliver(r->data(),r->size(),host);
}
void packet_reply(const scx2::Packet& packet,unsigned host) {
    auto wire=scx2::encode(packet).value();
    deliver(wire.bytes.data(),wire.size,host);
}
void finder_tests() {
    using namespace d;
    Nonce n{};n[0]=1;
    check(!request({},n)&&!request({1,0,1,2,3,4},n)&&!request(target,{}),"invalid identity");
    Finder search(target);
    const auto q=search.start(phone1,0xffffff00,0,n,0).value();
    check(q.destination==0xc00002ff,"wrong broadcast");
    auto reply=respond(q.bytes.data(),32,target).value();
    for(unsigned i=0;i<32;++i) {
        auto damaged=reply; damaged[i]^=1;
        search.receive(damaged.data(),32,chair1,42737,100);
        search.receive(reply.data(),i,chair1,42737,120);
    }
    search.receive(reply.data(),33,chair1,42737,101);
    for(auto bad:{0u,0xc0000200u,0xc00002ffu,0xe1000001u,0xc0000301u,0xffffffffu,phone1})
        search.receive(reply.data(),32,bad,42737,150);
    search.receive(reply.data(),32,chair1,42736,180);
    search.receive(reply.data(),32,chair1,42737,500000);
    check(!search.finish(500000),"late, malformed or mismatched reply used");
    check(!search.due(1999999),"unbounded retry");
    n[0]=2;
    auto next=search.start(phone1,0xffffff00,0,n,2000000).value();
    search.receive(reply.data(),32,chair1,42737,2010000);
    check(!search.finish(2500000),"previous nonce reused");
    n[0]=3;
    next=search.start(phone1,0xffffff00,0,n,4000000).value();
    auto good=respond(next.bytes.data(),32,target).value();
    search.receive(good.data(),32,chair1,42737,4000050);
    search.receive(good.data(),32,chair2,42737,4000070);
    check(!search.finish(4500000),"conflicting replies");
    n[0]=4;
    auto one=search.start(phone1,0xffffff00,0,n,6000000).value();
    good=respond(one.bytes.data(),32,target).value();
    search.receive(good.data(),32,chair2,42737,6000010);
    search.receive(good.data(),32,chair2,42737,6000020);
    check(!search.finish(6499999)&&search.finish(6500000)==chair2&&!search.finish(6500001),"single response acceptance");
    n[0]=5;
    search.start(phone1,0xffffff00,chair1,n,8000000);
    check(!search.finish(8500000),"missing response");
    n[0]=6;
    one=search.start(phone1,0xffffff00,chair1,n,10000000).value();
    check(one.destination==chair1,"unicast hint missing");
    good=respond(one.bytes.data(),32,target).value();
    search.receive(good.data(),32,chair2,42737,10000010);
    check(!search.finish(10500000),"unicast answer from unexpected location");
}
unsigned seq=0;
void inputs(int x, int y=0) {
    advance(50000);
    ++seq;auto packet=sequence(seq,seq==1 ? 0 : 1);
    if(seq>1) {
        packet.state.axes={8000,-4500,std::int16_t(x),std::int16_t(y)};
        packet.state.triggers={65535,65535};
    }
    inject(packet);service_reports();queued=true;tud_task_ext(0,false);
    check(response && response->kind==scx2::Kind::ack && receiver->armed(),"phone ACK lost");
    if(seq>1)check(hid[0]==0x13 && receiver->completed_output()==packet.state,"X1/X2, button or LS lost");
    service_chair_relay();
}
void remote_answer(scx2::Receiver& remote,unsigned host,int expected_x,int expected_y=0) {
    auto job=chair_packets.back();
    check(job.kind==scx2::Kind::state && destinations.back()==host,"wrong state destination");
    check(!job.state.buttons && job.state.triggers.neutral() && job.state.hat==8 &&
          job.state.axes==std::array<std::int16_t,4>{0,0,std::int16_t(expected_x),std::int16_t(expected_y)},"motion mismatch or non-camera input");
    remote.receive(job,now());auto work=remote.take_report(now()).value();
    auto ack=remote.complete_report(work.ticket,true,now()).value();
    packet_reply(ack,host);service_chair_relay();
}
void arm(scx2::Receiver& remote,unsigned host) {
    check(destinations.back()==host && chair_packets.back().kind==scx2::Kind::hello,"unvalidated endpoint");
    auto ack=remote.receive(chair_packets.back(),now()).value();
    packet_reply(ack,host^1);service_chair_relay();
    check(chair_packets.back().kind==scx2::Kind::hello,"wrong source accepted");
    packet_reply(ack,host);service_chair_relay();
    check(!chair_relay->ready(),"armed without hardware ACK");
    remote_answer(remote,host,0);
    check(chair_relay->ready(),"failed to arm");
}
void fresh(scx2::Receiver& remote) {
    remote.set_usb_available(true,now());
    auto init=remote.take_report(now()).value();
    remote.complete_report(init.ticket,true,now());
}
int main() {
    finder_tests();
    watchdog_ms=0;mounted=true;expensive_boot_finished=true;radio_on=true;
    dhcp_socket=udp_new_ip_type(0);listener=udp_new_ip_type(0);chair_relay.emplace(random_token);
    cyw43_arch_enable_sta_mode();configure_chair_radio();
    receiver.emplace(random_token(nullptr),random_token);
    receiver->set_usb_available(true,now());service_reports();queued=true;tud_task_ext(0,false);
    auto h=hello();h.format=scx2::Format::usb_buttons;h.capabilities=2;inject(h);offer=response;
    service_chair_relay(); check(probes.empty(),"idle discovery");
    inputs(0);
    check(chair_socket && !udp_new_ip_type(0) && probes.size()==1 && probe_destinations[0]==0xc00002ff,"UDP budget or broadcast");
    discovery_reply(chair1); discovery_reply(chair1);
    for(int i=0;i<9;++i)inputs(12000);
    check(chair_packets.empty(),"SCX2 sent before validation");
    inputs(12000);
    scx2::Receiver first(random_token(nullptr),random_token,nullptr,nullptr,scx2::UsbOutput::xac,250000);
    fresh(first);arm(first,chair1);
    inputs(12000);remote_answer(first,chair1,0);
    inputs(0);remote_answer(first,chair1,0);
    inputs(21000,-4000);remote_answer(first,chair1,21000,-4000);
    for(int i=0;i<46;++i){inputs(-5000);remote_answer(first,chair1,-5000);}
    check(probes.size()==1,"healthy peer reprobed");
    // Chair lease moves while the camera is held. No ACK or direct fallback.
    auto old_session=chair_packets.back().session;
    auto old_probe=probes.back();
    for(int i=0;i<12 && probes.size()==1;++i) inputs(26000);
    check(probes.size()==2 && !route.bound && !chair_relay->ready(),"dropped chair did not restart discovery");
    auto old_response=d::respond(old_probe.data(),32,target).value();
    deliver(old_response.data(),32,chair1);
    discovery_reply(chair2);
    for(int i=0;i<10;++i)inputs(26000);
    check(chair_packets.back().session!=old_session,"session reused after DHCP move");
    scx2::Receiver second(random_token(nullptr),random_token,nullptr,nullptr,scx2::UsbOutput::xac,250000);
    fresh(second);arm(second,chair2);
    inputs(26000);remote_answer(second,chair2,0);
    inputs(0);remote_answer(second,chair2,0);
    inputs(-9000,12000);remote_answer(second,chair2,-9000,12000);
    inputs(0);remote_answer(second,chair2,0);
    auto count=chair_packets.size();
    cyw43_state.netif[0].address=0xc000020b;
    for(int i=0;i<42 && probes.size()==2;++i)inputs(10000);
    check(chair_packets.size()==count && probes.size()==3,"local IP changed while retaining peer");
    discovery_reply(chair2);
    for(int i=0;i<10;++i)inputs(0);
    second.poll(now());
    if(auto barrier=second.take_report(now()))second.complete_report(barrier->ticket,true,now());
    arm(second,chair2);
    inputs(0);remote_answer(second,chair2,0);
    inputs(0,30000);remote_answer(second,chair2,0,30000);
    // A fast Walk -> Drive change still stops old motion and rechecks the
    // recently healthy peer with a fresh unicast nonce, no broadcast wait.
    const auto page_start=now();
    const auto count_before=probes.size();
    auto stop=sequence(seq+1,0);stop.kind=scx2::Kind::stop;
    inject(stop);service_reports();queued=true;tud_task_ext(0,false);service_chair_relay();
    check(!receiver->active() && !route.bound && chair_packets.back().kind==scx2::Kind::stop,"page STOP");
    second.receive(chair_packets.back(),now());
    const auto cleanup=second.take_report(now()).value();
    second.complete_report(cleanup.ticket,true,now());
    check(second.completed_output().neutral(),"stop did not release chair");
    h.session[0]=18;inject(h);offer=response;
    seq=0;inputs(0);
    check(probes.size()==count_before+1 && probe_destinations.back()==chair2,"quick revalidation missing");
    discovery_reply(chair1);service_chair_relay();check(!route.bound,"untrusted page check");
    discovery_reply(chair2);service_chair_relay();arm(second,chair2);
    inputs(0);remote_answer(second,chair2,0);
    inputs(17000);remote_answer(second,chair2,17000);
    check(now()-page_start<200000,"page switch incurred broadcast wait");
    tud_suspend_cb(false);
    check(!route.bound && chair_packets.back().kind==scx2::Kind::stop,"suspend did not retire");
    std::cout<<"PASS "<<checks<<" automatic relay checks, simulated chair and phone DHCP changes, held motion blocked until re-centered"<<std::endl;
}
