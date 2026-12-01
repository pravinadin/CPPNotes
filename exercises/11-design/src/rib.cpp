#include "rib.hpp"

#include <array>
#include <unordered_map>

namespace rib {

struct Table::Impl {
    Options opts;
    std::array<std::unordered_map<std::uint32_t, std::string>, 33> by_len;
    std::size_t count = 0;

    static std::uint32_t mask(std::uint32_t a, unsigned len) {
        return len == 0 ? 0 : a & (~std::uint32_t{0} << (32 - len));
    }
};

Table::Table(Options opts) : impl_{std::make_unique<Impl>()} { impl_->opts = opts; }
Table::~Table() = default;                         // Impl is complete here, so unique_ptr can delete it
Table::Table(Table&&) noexcept = default;
Table& Table::operator=(Table&&) noexcept = default;

bool Table::add(std::uint32_t net, std::uint8_t len, std::string nh) {
    if (len > 32 || impl_->count >= impl_->opts.max_routes) return false;
    if (len == 0 && !impl_->opts.allow_default_route) return false;
    auto [it, inserted] = impl_->by_len[len].insert_or_assign(Impl::mask(net, len), std::move(nh));
    (void)it;
    if (inserted) ++impl_->count;
    return true;
}

std::optional<std::string> Table::lookup(std::uint32_t addr) const {
    for (int len = 32; len >= 0; --len) {
        const auto& t = impl_->by_len[len];
        if (auto it = t.find(Impl::mask(addr, unsigned(len))); it != t.end()) return it->second;
    }
    return std::nullopt;
}

std::size_t Table::size() const noexcept { return impl_->count; }

}  // namespace rib
