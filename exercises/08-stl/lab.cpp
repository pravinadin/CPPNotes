// Lab 08: a longest-prefix-match (LPM) routing table with standard containers, plus
// the algorithm and iterator-invalidation idioms every STL user must know.
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <map>
#include <numeric>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

// Design: one hash table per prefix length (/32 down to /0). Lookup probes from longest
// to shortest: at most 33 O(1) probes. (Real routers use tries such as Linux's LC-trie fib_trie,
// or DIR-24-8 in DPDK; this design is a good first step.)
class LpmTable {
public:
    void insert(std::uint32_t net, std::uint8_t len, std::string nh) {
        by_len_[len][mask(net, len)] = std::move(nh);
    }
    bool erase(std::uint32_t net, std::uint8_t len) { return by_len_[len].erase(mask(net, len)) > 0; }
    std::optional<std::string> lookup(std::uint32_t addr) const {
        for (int len = 32; len >= 0; --len) {
            const auto& t = by_len_[len];
            if (t.empty()) continue;
            if (auto it = t.find(mask(addr, std::uint8_t(len))); it != t.end()) return it->second;
        }
        return std::nullopt;
    }
private:
    static std::uint32_t mask(std::uint32_t a, std::uint8_t len) {
        return len == 0 ? 0 : a & (~std::uint32_t{0} << (32 - len));
    }
    std::array<std::unordered_map<std::uint32_t, std::string>, 33> by_len_;
};

constexpr std::uint32_t ip(int a, int b, int c, int d) {
    return std::uint32_t(a) << 24 | std::uint32_t(b) << 16 | std::uint32_t(c) << 8 | std::uint32_t(d);
}

int main() {
    LpmTable t;
    t.insert(0, 0, "default-gw");
    t.insert(ip(10, 0, 0, 0), 8, "core");
    t.insert(ip(10, 1, 0, 0), 16, "dc1");
    t.insert(ip(10, 1, 2, 0), 24, "rack12");
    assert(*t.lookup(ip(10, 1, 2, 3)) == "rack12");
    assert(*t.lookup(ip(10, 1, 9, 9)) == "dc1");
    assert(*t.lookup(ip(10, 200, 0, 1)) == "core");
    assert(*t.lookup(ip(8, 8, 8, 8)) == "default-gw");
    t.erase(ip(10, 1, 2, 0), 24);
    assert(*t.lookup(ip(10, 1, 2, 3)) == "dc1");

    // std::map is ordered: free sorted iteration and range queries (show all /24s in 10.1/16).
    std::map<std::uint32_t, int> flows = {{ip(10, 1, 0, 5), 3}, {ip(10, 1, 7, 1), 9}, {ip(10, 2, 0, 1), 4}};
    auto lo = flows.lower_bound(ip(10, 1, 0, 0)), hi = flows.lower_bound(ip(10, 2, 0, 0));
    assert(std::distance(lo, hi) == 2);

    // Erase-remove, C++20 style: std::erase_if (no iterator-invalidation bugs).
    std::vector<int> ttls = {64, 0, 128, 0, 255};
    std::erase_if(ttls, [](int ttl) { return ttl == 0; });
    assert((ttls == std::vector<int>{64, 128, 255}));

    // Iterator invalidation: erasing from a map while iterating; use the returned iterator.
    for (auto it = flows.begin(); it != flows.end();)
        it = (it->second < 5) ? flows.erase(it) : std::next(it);
    assert(flows.size() == 1);

    // Algorithms instead of hand-written loops.
    std::vector<std::uint32_t> pkt_sizes = {64, 1500, 576, 9000, 64};
    auto total = std::accumulate(pkt_sizes.begin(), pkt_sizes.end(), std::uint64_t{0});
    auto jumbo = std::count_if(pkt_sizes.begin(), pkt_sizes.end(), [](auto s) { return s > 1500; });
    std::ranges::sort(pkt_sizes);
    auto [first, last] = std::ranges::equal_range(pkt_sizes, 64u);
    assert(total == 11204 && jumbo == 1 && std::distance(first, last) == 2);

    // reserve() avoids repeated reallocations, which would invalidate pointers into the vector.
    std::vector<int> v;
    v.reserve(100);
    v.push_back(1);
    int* p = &v[0];
    for (int i = 0; i < 99; ++i) v.push_back(i);
    assert(p == &v[0]);           // still valid ONLY because of the reserve()
    std::puts("lab08: all checks passed");
}
