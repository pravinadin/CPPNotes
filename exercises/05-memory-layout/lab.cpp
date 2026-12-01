// Lab 05: parse an IPv4 header from raw bytes WITHOUT undefined behaviour.
// Topics: padding/alignment, offsetof, endianness, std::bit_cast vs reinterpret_cast,
// strict aliasing, std::variant for decoded results.
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string>
#include <type_traits>
#include <variant>

// Wire layout (RFC 791). Every field is naturally aligned, so this struct has no padding,
// which we PROVE with static_asserts rather than reaching for #pragma pack.
struct Ipv4HdrWire {
    std::uint8_t  ver_ihl;
    std::uint8_t  tos;
    std::uint16_t tot_len;    // big-endian on the wire
    std::uint16_t id;
    std::uint16_t frag_off;
    std::uint8_t  ttl;
    std::uint8_t  protocol;
    std::uint16_t check;
    std::uint32_t saddr;
    std::uint32_t daddr;
};
static_assert(sizeof(Ipv4HdrWire) == 20);
static_assert(offsetof(Ipv4HdrWire, saddr) == 12 && offsetof(Ipv4HdrWire, daddr) == 16);
static_assert(std::is_trivially_copyable_v<Ipv4HdrWire>);

constexpr std::uint16_t be16(std::uint16_t v) {
    return std::endian::native == std::endian::big ? v : std::uint16_t(v >> 8 | v << 8);
}
constexpr std::uint32_t be32(std::uint32_t v) {
    if constexpr (std::endian::native == std::endian::big) return v;
    return (v >> 24) | ((v >> 8) & 0xFF00) | ((v << 8) & 0xFF0000) | (v << 24);
}

// Padding demo (fixes the arithmetic in note 01-class-data-layout.md).
struct Bad  { char a; double b; int c; char d; };     // 1+7pad | 8 | 4 | 1+3pad  = 24
struct Good { double b; int c; char a; char d; };     // 8 | 4 | 1 | 1+2pad       = 16
static_assert(sizeof(Bad) == 24 && sizeof(Good) == 16);

struct Ok      { std::uint8_t proto; std::uint32_t src, dst; std::uint8_t ttl; };
struct Dropped { std::string reason; };
using ParseResult = std::variant<Ok, Dropped>;

// One's-complement checksum (RFC 1071) over 16-bit words.
std::uint16_t inet_csum(std::span<const std::byte> data) {
    std::uint32_t sum = 0;
    for (std::size_t i = 0; i + 1 < data.size(); i += 2)
        sum += std::uint32_t(std::to_integer<std::uint8_t>(data[i])) << 8 |
               std::to_integer<std::uint8_t>(data[i + 1]);
    if (data.size() & 1) sum += std::uint32_t(std::to_integer<std::uint8_t>(data.back())) << 8;
    while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    return std::uint16_t(~sum);
}

ParseResult parse(std::span<const std::byte> pkt) {
    if (pkt.size() < sizeof(Ipv4HdrWire)) return Dropped{"truncated"};
    // WRONG (UB: strict aliasing, and possible misalignment if the buffer is at an odd offset):
    //   auto* h = reinterpret_cast<const Ipv4HdrWire*>(pkt.data());
    // RIGHT: copy the bytes into a properly typed, aligned object. Compilers turn this
    // memcpy into plain loads, so it costs nothing.
    Ipv4HdrWire h;
    std::memcpy(&h, pkt.data(), sizeof h);
    if ((h.ver_ihl >> 4) != 4) return Dropped{"not IPv4"};
    const std::size_t ihl = std::size_t(h.ver_ihl & 0x0F) * 4;
    if (ihl < 20 || ihl > pkt.size()) return Dropped{"bad IHL"};
    if (inet_csum(pkt.first(ihl)) != 0) return Dropped{"bad checksum"};
    if (h.ttl == 0) return Dropped{"TTL expired"};
    return Ok{h.protocol, be32(h.saddr), be32(h.daddr), h.ttl};
}

int main() {
    // 192.168.0.1 -> 8.8.8.8, UDP, TTL 64, checksum filled in below.
    std::array<std::uint8_t, 21> raw = {0x00,   // leading byte so the header starts at an odd address
        0x45, 0x00, 0x00, 0x1c, 0x12, 0x34, 0x40, 0x00, 0x40, 0x11, 0x00, 0x00,
        192, 168, 0, 1, 8, 8, 8, 8};
    auto bytes = std::as_writable_bytes(std::span{raw}).subspan(1);   // misaligned on purpose
    auto c = inet_csum(bytes);
    raw[11] = std::uint8_t(c >> 8);
    raw[12] = std::uint8_t(c & 0xFF);

    auto r = parse(bytes);
    auto* ok = std::get_if<Ok>(&r);
    assert(ok && ok->proto == 17 && ok->src == 0xC0A80001u && ok->dst == 0x08080808u);

    raw[9] = 0;   // TTL = 0; the checksum now fails first
    std::visit([](const auto& v) {
        if constexpr (std::is_same_v<std::decay_t<decltype(v)>, Dropped>)
            std::printf("dropped: %s\n", v.reason.c_str());
    }, parse(bytes));
    assert(std::holds_alternative<Dropped>(parse(bytes)));

    // std::bit_cast: legal type punning between same-sized trivially copyable types.
    static_assert(std::bit_cast<std::uint32_t>(1.0f) == 0x3F800000u);
    std::puts("lab05: all checks passed");
}
