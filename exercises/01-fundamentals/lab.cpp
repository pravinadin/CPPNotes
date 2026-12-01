// Lab 01: references, array decay, static storage, `using`.
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>

// Task 1: a compile-time array length that REJECTS pointers. The C macro
// `sizeof(a)/sizeof(a[0])` silently gives the wrong answer for a decayed pointer.
template <class T, std::size_t N>
constexpr std::size_t array_len(const T (&)[N]) noexcept { return N; }   // binds only to real arrays

// Task 2: what does a function parameter declared as an array really receive?
// Both GCC and Clang warn here (-Wsizeof-array-argument), which is exactly the point. Silenced only for the demo.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsizeof-array-argument"
std::size_t param_size(const std::uint8_t buf[64]) { return sizeof(buf); }  // it's a pointer!
#pragma GCC diagnostic pop

// Task 3: an out-parameter by reference vs by pointer.
void bump_ref(int& x) { ++x; }
void bump_ptr(int* x) { if (x) ++*x; }   // nullable: must check

// Task 4: a function-local static is initialised once, thread-safely ("magic statics").
std::uint32_t next_seq() {
    static std::uint32_t seq = 1000;     // lives in .data/.bss, not on the stack
    return seq++;
}

// Task 5: `using` aliases readably replace typedefs, including for function pointers.
using rx_handler_t = int (*)(const std::uint8_t* pkt, std::size_t len);
int count_bytes(const std::uint8_t*, std::size_t len) { return static_cast<int>(len); }

int main() {
    std::uint8_t frame[64] = {};
    static_assert(array_len(frame) == 64);
    // array_len(&frame[0]);              // uncomment: compile error, which is the point
    std::printf("sizeof(frame) in main = %zu, inside callee = %zu\n", sizeof frame, param_size(frame));
    assert(param_size(frame) == sizeof(void*));

    int v = 1;
    bump_ref(v); bump_ptr(&v); bump_ptr(nullptr);
    assert(v == 3);

    assert(next_seq() == 1000 && next_seq() == 1001);

    rx_handler_t h = count_bytes;
    assert(h(frame, sizeof frame) == 64);

    int a = 1;
    int& r = a;          // a reference can't be reseated:
    int b = 2;
    r = b;               // this ASSIGNS 2 to a; it doesn't make r refer to b
    assert(a == 2 && &r == &a);
    std::puts("lab01: all checks passed");
}
