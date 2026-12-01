// Lab 07: generic programming. A fixed-capacity ring buffer constrained with concepts,
// a generic checksum over any contiguous byte range, variadic logging with a fold expression.
#include <array>
#include <bit>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <sstream>
#include <string>
#include <vector>

template <std::size_t N>
concept PowerOfTwo = N > 0 && std::has_single_bit(N);

template <std::movable T, std::size_t N>
    requires PowerOfTwo<N>                       // a clear error instead of a modulo bug at run time
class Ring {
public:
    bool push(T v) {
        if (size() == N) return false;
        buf_[head_++ & (N - 1)] = std::move(v);
        return true;
    }
    std::optional<T> pop() {
        if (empty()) return std::nullopt;
        return std::move(buf_[tail_++ & (N - 1)]);
    }
    std::size_t size() const { return head_ - tail_; }   // unsigned wraparound is well-defined
    bool empty() const { return size() == 0; }
    static constexpr std::size_t capacity() { return N; }
private:
    std::array<T, N> buf_{};
    std::size_t head_ = 0, tail_ = 0;
};

// Any contiguous range of 1-byte trivially copyable elements: vector<uint8_t>, array<char>, span<byte>, string...
template <class R>
concept ByteRange = std::ranges::contiguous_range<R> &&
                    sizeof(std::ranges::range_value_t<R>) == 1 &&
                    std::is_trivially_copyable_v<std::ranges::range_value_t<R>>;

std::uint32_t adler32(const ByteRange auto& r) {             // abbreviated function template
    std::uint32_t a = 1, b = 0;
    for (auto c : r) {
        a = (a + static_cast<std::uint8_t>(c)) % 65521;
        b = (b + a) % 65521;
    }
    return b << 16 | a;
}

template <class... Args>
std::string log_line(Args&&... args) {
    std::ostringstream os;
    ((os << args << ' '), ...);                              // fold expression over the comma operator
    auto s = os.str();
    if (!s.empty()) s.pop_back();
    return s;
}

// Template specialization: compile-time dispatch on a type.
template <class T> constexpr const char* wire_name = "opaque";
template <> constexpr const char* wire_name<std::uint16_t> = "be16";
template <> constexpr const char* wire_name<std::uint32_t> = "be32";

int main() {
    Ring<int, 8> r;
    for (int i = 0; i < 10; ++i) r.push(i);                  // the last 2 are rejected: full
    assert(r.size() == 8 && *r.pop() == 0);
    // Ring<int, 6> bad;                                     // uncomment: the constraint isn't satisfied

    Ring<std::string, 4> rs;                                 // works with move-only-ish/heavy types
    rs.push("hello");
    assert(*rs.pop() == "hello");

    std::string s = "Wikipedia";
    std::vector<std::uint8_t> v(s.begin(), s.end());
    assert(adler32(s) == 0x11E60398u && adler32(v) == 0x11E60398u);   // the reference value
    // adler32(std::vector<int>{1,2});                       // uncomment: not a ByteRange

    assert(log_line("rx", 64, "bytes on", "eth0") == "rx 64 bytes on eth0");
    static_assert(std::string_view{wire_name<std::uint32_t>} == "be32");
    static_assert(std::string_view{wire_name<double>} == "opaque");
    return 0;
}
