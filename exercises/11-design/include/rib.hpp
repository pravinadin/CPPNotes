// Public header of a tiny routing-table library: a stable API and ABI through pImpl.
// Notice what is NOT here: no <unordered_map>, no private members, no implementation types.
// You can change the internals without recompiling the clients (or breaking a shared library's ABI).
#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace rib {

struct Options {                          // "struct Options": named, defaultable, extensible
    std::size_t max_routes = 1'000'000;
    bool allow_default_route = true;
};

class Table {
public:
    explicit Table(Options opts = {});
    ~Table();                             // defined in the .cpp, where Impl is complete
    Table(Table&&) noexcept;
    Table& operator=(Table&&) noexcept;
    Table(const Table&) = delete;
    Table& operator=(const Table&) = delete;

    [[nodiscard]] bool add(std::uint32_t net, std::uint8_t len, std::string nexthop);
    [[nodiscard]] std::optional<std::string> lookup(std::uint32_t addr) const;
    [[nodiscard]] std::size_t size() const noexcept;

private:
    struct Impl;                          // forward declaration only
    std::unique_ptr<Impl> impl_;
};

}  // namespace rib
