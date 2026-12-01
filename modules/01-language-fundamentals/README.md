# Module 01 · Language Fundamentals

> **Trainer's framing:** you already know C. This module is about where C++ **differs** from C at the same level:
> references, `using`, the three storage durations, and why arrays decaying to pointers is a bug factory.

## Learning objectives

- [ ] Choose between a pointer, a reference and a value for parameters, and explain why a reference can't be reseated
- [ ] Explain **array-to-pointer decay**, and why `sizeof(arr)/sizeof(arr[0])` lies inside a function
- [ ] Name the storage durations (automatic, static, thread, dynamic) and the meanings of `static` (internal linkage, persistent local, class member)
- [ ] Write type aliases with `using` (including function-pointer and template aliases)
- [ ] Use fixed-width integers and know the integer promotion and signed-overflow rules

## Reading order

| # | Note | Focus |
|---|------|-------|
| 1 | [Loops](01-loops.md) | range-for, `std::fill`, loop pitfalls |
| 2 | [References](02-references.md) | lvalue references, `const&` lifetime extension |
| 3 | [Array decay to pointer](03-array-decay-to-pointer.md) | why `std::array` / `std::span` exist |
| 4 | [The `static` keyword](04-static-keyword.md) | storage duration vs linkage |
| 5 | [The `using` keyword](05-using-keyword.md) | aliases, `using namespace` hygiene |

### Deep dive in the reference guide

[§5 Primitive Data Types](../../reference/modern-cpp-guide.md#5-primitive-data-types) · [§6 `const` — First Use](../../reference/modern-cpp-guide.md#6-const--first-use) · [§7 Block Scope](../../reference/modern-cpp-guide.md#7-block-scope) · [§8 Raw Arrays and `std::array`](../../reference/modern-cpp-guide.md#8-raw-arrays-and-stdarray) · [§11 Writing Functions; Recursion](../../reference/modern-cpp-guide.md#11-writing-functions-recursion) · [§12 The Address-of Operator `&`](../../reference/modern-cpp-guide.md#12-the-address-of-operator-) · [§13 Pass by Value](../../reference/modern-cpp-guide.md#13-pass-by-value) · [§14 References](../../reference/modern-cpp-guide.md#14-references) · [§15 Pass by Reference](../../reference/modern-cpp-guide.md#15-pass-by-reference) · [§16 `const` Parameters and `std::is_const`](../../reference/modern-cpp-guide.md#16-const-parameters-and-stdis_const) · [§17 Default Arguments](../../reference/modern-cpp-guide.md#17-default-arguments) · [§18 `inline` Functions and `inline` Variables](../../reference/modern-cpp-guide.md#18-inline-functions-and-inline-variables) · [§21 Pointers and Dereferencing](../../reference/modern-cpp-guide.md#21-pointers-and-dereferencing) · [§22 Dynamic Memory: `new` / `delete` / `delete[]`](../../reference/modern-cpp-guide.md#22-dynamic-memory-new--delete--delete) · [§23 Pointer Arithmetic and Array Offsets](../../reference/modern-cpp-guide.md#23-pointer-arithmetic-and-array-offsets) · [§24 `sizeof` Pitfalls](../../reference/modern-cpp-guide.md#24-sizeof-pitfalls) · [§25 Array Decay; Prefer `std::vector`](../../reference/modern-cpp-guide.md#25-array-decay-prefer-stdvector) · [§77 `auto`](../../reference/modern-cpp-guide.md#77-auto) · [§80 Integer & Floating Suffixes; the `'` Digit Separator](../../reference/modern-cpp-guide.md#80-integer--floating-suffixes-the--digit-separator) · [§86 Fixed-Width Integer Types](../../reference/modern-cpp-guide.md#86-fixed-width-integer-types) · [§87 C-Style Bit Manipulation](../../reference/modern-cpp-guide.md#87-c-style-bit-manipulation) · [§88 `std::bitset`](../../reference/modern-cpp-guide.md#88-stdbitset) · [§89 `<bit>` Algorithms (C++20)](../../reference/modern-cpp-guide.md#89--algorithms-c20)

## More material

- **Modern C++ Study Guide (single-file course):** [§2 Variables, Memory & Addresses](../../reference/modern-cpp-study-guide.md#2-variables-memory--addresses) · [§3 Scope, Storage Duration & Linkage](../../reference/modern-cpp-study-guide.md#3-scope-storage-duration--linkage) · [§4 Fundamental Types & `auto`](../../reference/modern-cpp-study-guide.md#4-fundamental-types--auto) · [§6 Operators & Expressions](../../reference/modern-cpp-study-guide.md#6-operators--expressions) · [§7 Control Flow](../../reference/modern-cpp-study-guide.md#7-control-flow) · [§8 Functions, Overloading, Default Args](../../reference/modern-cpp-study-guide.md#8-functions-overloading-default-args) · [§9 Pass-by-Value vs Pass-by-Reference](../../reference/modern-cpp-study-guide.md#9-pass-by-value-vs-pass-by-reference) · [§11 Pointers & Pointer Arithmetic](../../reference/modern-cpp-study-guide.md#11-pointers--pointer-arithmetic) · [§12 Arrays & Array-to-Pointer Decay](../../reference/modern-cpp-study-guide.md#12-arrays--array-to-pointer-decay) · [§13 Stack vs Heap, `new` and `delete`](../../reference/modern-cpp-study-guide.md#13-stack-vs-heap-new-and-delete)
- **C++ Summary (quick recap):** [1. C++ Fundamentals](../../reference/cpp-summary.md#1-c-fundamentals)
- **Related repo:** *Inside the Linux Kernel*, appendix A: [Kernel C idioms](https://github.com/pravinadin/SystemProgramming/blob/main/book/A-kernel-c-idioms.md) (SystemProgramming, private repo).

## Kernel / systems lens

- `static` at file scope is still **internal linkage**, as in C. In C++ an **unnamed namespace** (`namespace { ... }`) is the idiomatic spelling and also works for types.
- A function-local `static` with a dynamic initializer is initialised **once, thread-safely** ("magic statics": a guard variable plus `__cxa_guard_acquire`). There's no equivalent in kernel C, and it isn't free on the first call.
- Signed overflow is UB in C++ as in C. The kernel builds with `-fno-strict-overflow` (`-fwrapv`-like) and you **won't** have that in user space. Use unsigned types for wrapping arithmetic (sequence numbers, ring indices).
- References compile to pointers. What they add is a **contract**: never null, never reseated. Use `T*` only when "absent" is a valid state.

## Lab

[`exercises/01-fundamentals/lab.cpp`](../../exercises/01-fundamentals/lab.cpp)

1. Write `array_len(arr)` so that passing a pointer is a **compile error**, not a wrong answer.
2. Show that an array parameter `uint8_t buf[64]` has `sizeof == sizeof(void*)`.
3. Write a function-local sequence-number generator with `static`, then explain why it's thread-safe to *initialise* but not to *increment*.
4. Show that `r = b;` on a reference assigns through it rather than rebinding it.

Run: `cmake --build build --target lab01_fundamentals && ./build/lab01_fundamentals`

## Self-check

<details><summary>1. <code>const int&amp; r = 40 + 2;</code> Is <code>r</code> dangling?</summary>

No. Binding a temporary to a `const&` (or `&&`) **local** extends the temporary's lifetime to that of the reference. It does **not** work through a function return or a member initializer.
</details>

<details><summary>2. Why does <code>void f(int a[10])</code> accept an array of 3 ints?</summary>

The parameter is adjusted to `int*`; the 10 is ignored. Use `std::span<int, 10>`, `std::array<int,10>&`, or `int (&a)[10]` to keep the size.
</details>

**Next:** [Module 02 · Classes & the Object Model](../02-object-model/README.md)
