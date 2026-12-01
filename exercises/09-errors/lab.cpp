// Lab 09 (C++23): error handling strategies side by side, and compile-time evaluation.
// exceptions | std::error_code | std::optional | std::expected (C++23)
#include <cassert>
#include <cerrno>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <expected>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <fcntl.h>
#include <unistd.h>

// --- Domain error codes plugged into std::error_code -------------------------
enum class CfgErr { empty = 1, not_a_number, out_of_range };
struct CfgCategory : std::error_category {
    const char* name() const noexcept override { return "cfg"; }
    std::string message(int e) const override {
        switch (static_cast<CfgErr>(e)) {
            case CfgErr::empty:        return "empty value";
            case CfgErr::not_a_number: return "not a number";
            case CfgErr::out_of_range: return "value out of range";
        }
        return "unknown";
    }
};
const std::error_category& cfg_category() { static CfgCategory c; return c; }
std::error_code make_error_code(CfgErr e) { return {static_cast<int>(e), cfg_category()}; }
template <> struct std::is_error_code_enum<CfgErr> : std::true_type {};

// --- std::expected: the value OR the reason, no exceptions, no out-parameters -----
constexpr std::expected<std::uint16_t, CfgErr> parse_port(std::string_view s) {
    if (s.empty()) return std::unexpected{CfgErr::empty};
    std::uint32_t v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return std::unexpected{CfgErr::not_a_number};
        v = v * 10 + std::uint32_t(c - '0');
        if (v > 65535) return std::unexpected{CfgErr::out_of_range};
    }
    if (v == 0) return std::unexpected{CfgErr::out_of_range};
    return static_cast<std::uint16_t>(v);
}
// constexpr: the same parser runs (and is tested) at compile time.
static_assert(parse_port("179").value() == 179);           // BGP
static_assert(parse_port("70000").error() == CfgErr::out_of_range);
static_assert(!parse_port("").has_value());

// Monadic chaining (C++23): and_then / transform / or_else.
std::expected<std::string, CfgErr> listen_addr(std::string_view port) {
    return parse_port(port)
        .transform([](std::uint16_t p) { return "0.0.0.0:" + std::to_string(p); });
}

// --- System calls: errno -> std::error_code (std::system_category) ----------------
std::error_code open_readonly(const char* path, int& fd_out) noexcept {
    int fd = ::open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return {errno, std::system_category()};
    fd_out = fd;
    return {};
}

// --- Exceptions: for errors the immediate caller can't handle; RAII cleans up ----
struct Session {
    explicit Session(int port) {
        if (port < 1024) throw std::invalid_argument{"privileged port " + std::to_string(port)};
    }
};

int main() {
    assert(*listen_addr("8080") == "0.0.0.0:8080");
    auto bad = listen_addr("80x");
    assert(!bad && bad.error() == CfgErr::not_a_number);

    std::error_code ec = CfgErr::out_of_range;               // implicit thanks to is_error_code_enum
    std::printf("error_code: %s: %s\n", ec.category().name(), ec.message().c_str());

    int fd = -1;
    if (auto e = open_readonly("/nonexistent/file", fd)) {
        assert(e == std::errc::no_such_file_or_directory);  // portable comparison via error_condition
        std::printf("open failed: %s\n", e.message().c_str());
    }

    try {
        Session s{179};
        assert(false && "unreachable");
    } catch (const std::invalid_argument& e) {
        std::printf("exception: %s\n", e.what());
    }

    std::optional<int> mtu;                                  // "absent" carries no reason
    assert(mtu.value_or(1500) == 1500);
    std::puts("lab09: all checks passed");
}
