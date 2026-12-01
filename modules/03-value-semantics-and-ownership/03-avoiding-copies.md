# Avoiding copies

> 📍 [Module 03 · Value Semantics, Move & Ownership](README.md) · ← [Rule of three](02-rule-of-three.md) · [lvalues & rvalues](04-lvalues-and-rvalues.md) →

https://www.youtube.com/watch?v=MGzV5_1lEM8&list=PLvv0ScY6vfd8j-tlhYVPYgiIyXduu6m-L&index=41

- **Copy Constructors & Assignment**: Demonstrates copy constructors and assignment operators using an `Array` class.
- **When Copies Happen**: Shows when copy constructors are automatically called, like when creating objects from other objects or passing objects by value to functions.
- **Performance Issues**: Highlights the performance cost of copying large objects, especially in loops.
- **Pass by Reference**: Recommends using `const &` (pass by constant reference) to avoid copies when functions don't need to change objects, improving speed.
- **Disabling Copying**: Explains how to delete or disable copy constructors to prevent accidental or inefficient copying in specific situations.
- **Best Practices**: Stresses the importance of understanding when copies occur and using pass-by-reference for optimization in C++.

## Worked example: see copies happen, then remove them

```cpp
#include <cstdio>
#include <vector>

struct Packet {
    std::vector<unsigned char> payload;
    explicit Packet(std::size_t n) : payload(n) {}
    Packet(const Packet& o) : payload(o.payload) { std::puts("COPY"); }
    Packet& operator=(const Packet&) = default;
};

std::size_t len_by_value(Packet p)      { return p.payload.size(); } // prints COPY
std::size_t len_by_cref(const Packet& p){ return p.payload.size(); } // no copy

int main() {
    Packet p{1500};
    len_by_value(p);
    len_by_cref(p);
}
```

### Making copying impossible

Some types must never be copied: a socket, a lock, a DMA mapping, a device handle. Say so
in the type:

```cpp
class UniqueFd {
public:
    explicit UniqueFd(int fd) noexcept : fd_{fd} {}
    UniqueFd(const UniqueFd&)            = delete;   // compile error if anyone copies
    UniqueFd& operator=(const UniqueFd&) = delete;
    UniqueFd(UniqueFd&& o) noexcept : fd_{o.fd_} { o.fd_ = -1; } // but ownership can move
    ~UniqueFd();                                     // closes fd_ if >= 0
private:
    int fd_;
};
```

### Parameter-passing cheat sheet

| Parameter is… | Pass as |
|---------------|---------|
| cheap to copy (≤ 2 machine words: `int`, `std::string_view`, `std::span`) | by value |
| read-only and expensive to copy | `const T&` |
| modified in place (an "out" parameter) | `T&` |
| consumed / stored by the callee | `T` by value, then `std::move` into place |
| optional / nullable | `T*` (or `const T*`) |

> **Trainer's note:** `-Weffc++` is noisy, but `clang-tidy`'s
> `performance-unnecessary-value-param` check finds accidental by-value copies across a whole
> codebase. Add it to your build early.

---

> 📍 [Module 03 · Value Semantics, Move & Ownership](README.md) · ← [Rule of three](02-rule-of-three.md) · [lvalues & rvalues](04-lvalues-and-rvalues.md) →
