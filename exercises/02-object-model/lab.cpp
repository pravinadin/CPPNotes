// Lab 02: design a small value type: an IPv4 address and prefix.
// Practises: explicit constructors, constexpr, const correctness, static factories,
// defaulted comparisons (<=>), operator<< as a hidden friend, invariants.
#include <cassert>
#include <compare>
#include <cstdint>
#include <iostream>
#include <optional>
#include <sstream>
#include <string_view>

class Ipv4 {
public:
    constexpr Ipv4() = default;                                   // 0.0.0.0
    constexpr explicit Ipv4(std::uint32_t host_order) : v_{host_order} {}   // no implicit int -> Ipv4
    constexpr Ipv4(std::uint8_t a, std::uint8_t b, std::uint8_t c, std::uint8_t d)
        : v_{std::uint32_t(a) << 24 | std::uint32_t(b) << 16 | std::uint32_t(c) << 8 | d} {}

    // A named factory that can fail returns optional instead of throwing from a constructor.
    static constexpr std::optional<Ipv4> parse(std::string_view s) {
        std::uint32_t out = 0;
        for (int octet = 0; octet < 4; ++octet) {
            if (s.empty()) return std::nullopt;
            std::uint32_t val = 0; int digits = 0;
            while (!s.empty() && s.front() >= '0' && s.front() <= '9') {
                val = val * 10 + std::uint32_t(s.front() - '0');
                s.remove_prefix(1);
                if (++digits > 3 || val > 255) return std::nullopt;
            }
            if (digits == 0) return std::nullopt;
            out = out << 8 | val;
            if (octet < 3) {
                if (s.empty() || s.front() != '.') return std::nullopt;
                s.remove_prefix(1);
            }
        }
        if (!s.empty()) return std::nullopt;
        return Ipv4{out};
    }

    constexpr std::uint32_t to_uint() const noexcept { return v_; }       // const: doesn't modify
    constexpr bool is_private() const noexcept {                          // RFC 1918
        return (v_ >> 24) == 10 || (v_ >> 20) == 0xAC1 || (v_ >> 16) == 0xC0A8;
    }

    friend constexpr auto operator<=>(const Ipv4&, const Ipv4&) = default;  // also gives ==

    friend std::ostream& operator<<(std::ostream& os, const Ipv4& ip) {     // hidden friend
        return os << (ip.v_ >> 24) << '.' << (ip.v_ >> 16 & 0xFF) << '.'
                  << (ip.v_ >> 8 & 0xFF) << '.' << (ip.v_ & 0xFF);
    }

private:
    std::uint32_t v_ = 0;     // in-class initializer: no member is left uninitialised
};

class Prefix {
public:
    // Invariant: the host bits are zero and len <= 32. Enforced in ONE place.
    constexpr Prefix(Ipv4 addr, std::uint8_t len)
        : len_{len > 32 ? std::uint8_t{32} : len}, net_{Ipv4{addr.to_uint() & mask(len_)}} {}

    constexpr bool contains(Ipv4 a) const noexcept { return (a.to_uint() & mask(len_)) == net_.to_uint(); }
    constexpr Ipv4 network() const noexcept { return net_; }
    constexpr std::uint8_t length() const noexcept { return len_; }
    friend constexpr bool operator==(const Prefix&, const Prefix&) = default;

private:
    static constexpr std::uint32_t mask(std::uint8_t len) noexcept {
        return len == 0 ? 0u : ~std::uint32_t{0} << (32 - len);   // avoid UB: shifting by 32
    }
    std::uint8_t len_;    // declared BEFORE net_ because net_'s initializer uses len_
    Ipv4 net_;
};

// Everything checked at compile time: the type is constexpr-friendly.
static_assert(Ipv4::parse("192.168.1.1") == Ipv4{192, 168, 1, 1});
static_assert(!Ipv4::parse("256.1.1.1") && !Ipv4::parse("1.2.3") && !Ipv4::parse("1.2.3.4.5"));
static_assert(Ipv4{10, 0, 0, 1} < Ipv4{10, 0, 0, 2});
static_assert(Prefix{Ipv4{10, 1, 2, 3}, 8}.network() == Ipv4{10, 0, 0, 0});
static_assert(Prefix{Ipv4{}, 0}.contains(Ipv4{8, 8, 8, 8}));
static_assert(Ipv4{172, 16, 5, 4}.is_private() && !Ipv4{172, 32, 0, 1}.is_private());

int main() {
    // Ipv4 bad = 0x0A000001;   // uncomment: error (explicit constructor). Good.
    std::ostringstream os;
    os << *Ipv4::parse("10.20.30.40");
    assert(os.str() == "10.20.30.40");
    std::cout << "lab02: " << os.str() << " ok; all checks passed\n";
}
