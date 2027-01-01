#pragma once
#include "relay_discovery.hpp"
namespace scx2::discovery {
// One outstanding probe. A reply cannot initiate or prolong a controller session.
// Collect answers for the entire window; two different matching IPs are ambiguous.
class Finder {
public:
    static constexpr std::uint64_t interval = 2'000'000, window = 500'000;
    explicit Finder(const Mac& target): target_(target) {}
    struct Probe { Wire bytes; std::uint32_t destination; };
    void cancel() {
        pending_ = false;
        candidate_ = 0;
        conflict_ = false;
        try_hint_ = false;
    }
    bool due(std::uint64_t now) const { return !pending_ && now >= next_; }
    std::optional<Probe> start(std::uint32_t local, std::uint32_t mask, std::uint32_t hint,
                               const Nonce& nonce, std::uint64_t now, bool recent=false) {
        // A clean app restart may immediately revalidate the one recently
        // acknowledged peer. No extra broadcasts or user inputs on this path.
        if (recent) {
            if (pending_ || !is_peer(hint,local,mask) || now < next_direct_) return {};
            next_direct_=now+100'000;
        } else {
            if (!due(now)) return {};
            next_=now+interval;
        }
        const auto wire = request(target_,nonce);
        if (!wire || nonce == previous_ || !valid_host(local,mask)) return {};
        previous_=nonce;
        local_=local;
        mask_=mask;
        unicast_ = (recent || try_hint_) && is_peer(hint,local,mask) ? hint : 0;
        try_hint_ = !unicast_;
        expected_=*wire;
        expected_[5]=2;
        candidate_=0;
        conflict_=false;
        started_=now;
        pending_=true;
        return Probe{*wire, unicast_ ? unicast_ : (local | ~mask)};
    }
    void receive(const std::uint8_t *bytes, std::size_t count, std::uint32_t sender,
                 std::uint16_t port, std::uint64_t now) {
        if (!pending_ || now<started_ || now-started_>=window || port!=42737 ||
            !is_peer(sender,local_,mask_) || (unicast_ && sender!=unicast_) ||
            !bytes || count!=expected_.size() || !std::equal(expected_.begin(),expected_.end(),bytes)) return;
        if (candidate_ && sender != candidate_) conflict_=true;
        candidate_=sender;
    }
    std::uint32_t finish(std::uint64_t now) {
        // A directed probe accepts only one exact source. A broadcast must
        // wait for the full window to rule out conflicting responders.
        if (!pending_ || (now>=started_ && now-started_<window && !(unicast_ && candidate_))) return 0;
        pending_=false;
        if (now < started_ || now-started_ >= interval || conflict_) { try_hint_=false; return 0; }
        if (candidate_) try_hint_=false;
        return candidate_;
    }
private:
    Mac target_;
    Wire expected_{};
    Nonce previous_{};
    std::uint64_t next_=0, started_=0, next_direct_=0;
    std::uint32_t local_=0, mask_=0, unicast_=0, candidate_=0;
    bool pending_=false, conflict_=false, try_hint_=false;
};
} // namespace scx2::discovery
