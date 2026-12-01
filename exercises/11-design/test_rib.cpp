#include "rib.hpp"
#include <cassert>
#include <cstdio>
#include <utility>

int main() {
    rib::Table t{{.max_routes = 2, .allow_default_route = false}};   // C++20 designated initializers
    assert(!t.add(0, 0, "gw"));                      // the options are enforced
    assert(t.add(0x0A000000, 8, "core"));
    assert(t.add(0x0A010000, 16, "dc1"));
    assert(!t.add(0x0B000000, 8, "full"));           // max_routes reached
    assert(*t.lookup(0x0A010203) == "dc1");

    rib::Table moved = std::move(t);                 // movable through the pImpl
    assert(moved.size() == 2 && !moved.lookup(0x08080808));
    std::puts("lab11: all checks passed");
}
