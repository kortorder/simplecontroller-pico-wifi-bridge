#pragma once
// SCRD v1 identifies one paired Wi-Fi adapter on a trusted local network.
// This is not authentication. It never carries motion or claims an SCX2 session.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
namespace scx2::discovery {
using Mac = std::array<std::uint8_t, 6>;
using Nonce = std::array<std::uint8_t, 16>;
using Wire = std::array<std::uint8_t, 32>;
constexpr bool unicast(std::uint32_t ip) {
    const auto high = ip >> 24;
    return high != 0 && high != 127 && high < 224;
}
// Host byte order. Require a contiguous subnet with distinct unicast hosts.
constexpr bool valid_host(std::uint32_t ip, std::uint32_t mask) {
    const std::uint32_t host = ~mask;
    return mask != 0 && host >= 3 && (host & (host + 1u)) == 0 &&
        unicast(ip) && (ip & host) && (ip & host) != host;
}
constexpr bool is_peer(std::uint32_t address, std::uint32_t local, std::uint32_t mask) {
    return valid_host(address,mask) && valid_host(local,mask) &&
        address != local && ((address ^ local) & mask) == 0;
}
inline std::optional<Wire> request(const Mac& target, const Nonce& nonce) {
    if (target == Mac{} || (target.front() & 1) || nonce == Nonce{}) return {};
    Wire bytes{'S','C','R','D',1,1};
    std::copy(nonce.begin(), nonce.end(), bytes.begin()+8);
    std::copy(target.begin(), target.end(), bytes.begin()+24);
    return bytes;
}
inline std::optional<Wire> respond(const std::uint8_t* bytes, std::size_t count, const Mac& station_mac) {
    if (!bytes || count != Wire{}.size()) return {};
    Nonce nonce{};
    std::copy_n(bytes+8, nonce.size(), nonce.begin());
    auto packet = request(station_mac, nonce);
    if (!packet || !std::equal(packet->begin(), packet->end(), bytes)) return {};
    (*packet)[5] = 2;
    return packet;
}
} // namespace scx2::discovery
