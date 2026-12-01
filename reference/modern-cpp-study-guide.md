# Modern C++ — Comprehensive Study Guide

> **Source:** Mike Shah's *The C++ Programming Language* YouTube playlist (247 videos)  
> **Reference:** [cppreference.com](https://en.cppreference.com)  
> **Coverage:** C++11 / C++14 / C++17 / C++20 / C++23

> **Origin:** imported verbatim from `Modern_Cpp_Study_Guide.md` in the claude.ai "CPP" project; the text is unchanged. It's a 60-section single-file
> course over the same playlist as the [Playlist-Edition guide](modern-cpp-guide.md). It's shorter and adds topics that guide doesn't give
> their own sections, such as CRTP (§37), modules (§51) and coroutines (§52).
>
> ⚠️ **Errata (trainer's corrections).**
> - §49 `std::expected`: `catch (...) return std::unexpected(...);` doesn't compile, because a handler needs a compound statement. Write
>   `catch (...) { return std::unexpected(ParseError::NotANumber); }`. A tested `std::expected` example lives in
>   [`exercises/09-errors/lab.cpp`](../exercises/09-errors/lab.cpp).
> - §5: `constinit int g = compute();` compiles only if `compute()` is `constexpr` (or `consteval`) and can be evaluated at compile time.

This guide is organized so you can read it linearly as a self-contained course or jump to a specific topic. Each section explains the concept, shows idiomatic code, and points out the traps that catch real engineers — especially those of us who live close to the metal (systems, networking, drivers).

---

## Table of Contents

**Part I — Foundations**
1. [Toolchain & Compilation Model](#1-toolchain--compilation-model)
2. [Variables, Memory & Addresses](#2-variables-memory--addresses)
3. [Scope, Storage Duration & Linkage](#3-scope-storage-duration--linkage)
4. [Fundamental Types & `auto`](#4-fundamental-types--auto)
5. [`const`, `constexpr`, `consteval`, `constinit`](#5-const-constexpr-consteval-constinit)
6. [Operators & Expressions](#6-operators--expressions)
7. [Control Flow](#7-control-flow)
8. [Functions, Overloading, Default Args](#8-functions-overloading-default-args)
9. [Pass-by-Value vs Pass-by-Reference](#9-pass-by-value-vs-pass-by-reference)
10. [Preprocessor & `std::source_location`](#10-preprocessor--stdsource_location)

**Part II — Memory & Resource Management**
11. [Pointers & Pointer Arithmetic](#11-pointers--pointer-arithmetic)
12. [Arrays & Array-to-Pointer Decay](#12-arrays--array-to-pointer-decay)
13. [Stack vs Heap, `new` and `delete`](#13-stack-vs-heap-new-and-delete)
14. [RAII — The Most Important Idea in C++](#14-raii--the-most-important-idea-in-c)
15. [Smart Pointers: `unique_ptr`, `shared_ptr`, `weak_ptr`](#15-smart-pointers)
16. [lvalues, rvalues & Reference Categories](#16-lvalues-rvalues--reference-categories)
17. [Move Semantics & `std::move`](#17-move-semantics--stdmove)
18. [Perfect Forwarding & `std::forward`](#18-perfect-forwarding--stdforward)
19. [Copy Elision & RVO/NRVO](#19-copy-elision--rvonrvo)

**Part III — Classes & Object-Oriented Programming**
20. [`class` vs `struct` & Encapsulation](#20-class-vs-struct--encapsulation)
21. [Constructors, Destructors, Member Initializer Lists](#21-constructors-destructors-member-initializer-lists)
22. [The Rule of 0/3/5](#22-the-rule-of-035)
23. [Operator Overloading](#23-operator-overloading)
24. [Inheritance](#24-inheritance)
25. [Virtual Functions, vtables & Dynamic Dispatch](#25-virtual-functions-vtables--dynamic-dispatch)
26. [Abstract Classes & Interfaces](#26-abstract-classes--interfaces)
27. [Multiple Inheritance & the Diamond Problem](#27-multiple-inheritance--the-diamond-problem)
28. [PIMPL Idiom](#28-pimpl-idiom)
29. [Casts: `static_cast`, `dynamic_cast`, `const_cast`, `reinterpret_cast`](#29-casts)
30. [Unions & `std::variant`](#30-unions--stdvariant)

**Part IV — Templates & Generic Programming**
31. [Function Templates](#31-function-templates)
32. [Class Templates](#32-class-templates)
33. [Template Specialization](#33-template-specialization)
34. [Variadic Templates & Parameter Packs](#34-variadic-templates--parameter-packs)
35. [SFINAE, `if constexpr`, and Type Traits](#35-sfinae-if-constexpr-and-type-traits)
36. [C++20 Concepts](#36-c20-concepts)
37. [CRTP — Curiously Recurring Template Pattern](#37-crtp--curiously-recurring-template-pattern)

**Part V — Standard Template Library (STL)**
38. [Containers Overview & Big-O](#38-containers-overview--big-o)
39. [Sequence Containers](#39-sequence-containers)
40. [Associative & Unordered Containers](#40-associative--unordered-containers)
41. [Container Adapters](#41-container-adapters)
42. [Iterators & Iterator Categories](#42-iterators--iterator-categories)
43. [Algorithms — "No Raw Loops"](#43-algorithms--no-raw-loops)
44. [Lambdas & Closures](#44-lambdas--closures)
45. [Function Objects, `std::function`, `std::bind`](#45-function-objects-stdfunction-stdbind)

**Part VI — Modern C++ Features**
46. [Structured Bindings & `if`/`switch` with Init](#46-structured-bindings--ifswitch-with-init)
47. [`std::optional`](#47-stdoptional)
48. [`std::string_view` & `std::span`](#48-stdstring_view--stdspan)
49. [`std::expected` (C++23)](#49-stdexpected-c23)
50. [Ranges (C++20)](#50-ranges-c20)
51. [Modules (C++20)](#51-modules-c20)
52. [Coroutines (C++20)](#52-coroutines-c20)
53. [Three-way Comparison `<=>`](#53-three-way-comparison-)

**Part VII — Practical Topics**
54. [Exception Handling](#54-exception-handling)
55. [File I/O Streams](#55-file-io-streams)
56. [Concurrency: Threads, Mutexes, Atomics](#56-concurrency-threads-mutexes-atomics)
57. [Command-Line Arguments](#57-command-line-arguments)
58. [Header vs Implementation Files](#58-header-vs-implementation-files)
59. [Performance, Cache, and the Systems Mindset](#59-performance-cache-and-the-systems-mindset)
60. [Idioms, Pitfalls & Best Practices Cheat Sheet](#60-idioms-pitfalls--best-practices-cheat-sheet)

---

# Part I — Foundations

## 1. Toolchain & Compilation Model

C++ is a **compiled language**. Source code becomes machine code through a four-stage pipeline:

```
your_code.cpp ──▶ [Preprocessor] ──▶ [Compiler] ──▶ [Assembler] ──▶ [Linker] ──▶ executable
                  (#include, #define)  (.cpp → .s)   (.s → .o)      (.o + libs)
```

1. **Preprocessor** — handles `#include`, `#define`, `#ifdef`. Output is a single, expanded translation unit.
2. **Compiler** — translates the translation unit to assembly, doing all type checking, template instantiation, and optimization.
3. **Assembler** — produces an object file (`.o` / `.obj`) of relocatable machine code.
4. **Linker** — resolves symbols across object files and libraries, producing the final binary.

**Key terms you'll see in every Modern C++ video:**
- **Translation unit** — one `.cpp` after preprocessing.
- **ODR (One Definition Rule)** — every entity must have exactly one definition across the whole program (declarations may repeat; definitions may not, except for `inline` and templates).
- **Symbols** — function/variable names the linker resolves. Mismatches give you the famous *undefined reference* errors.

**Minimal hello world:**
```cpp
#include <iostream>

int main() {
    std::cout << "Hello, C++!\n";
    return 0;
}
```

Compile:
```bash
g++ -std=c++23 -Wall -Wextra -O2 hello.cpp -o hello
```

Useful compiler flags worth memorizing:
- `-std=c++23` — pick the language version (also `c++20`, `c++17`, …).
- `-Wall -Wextra -Wpedantic` — turn on warnings; C++ punishes ignored warnings.
- `-O0 -g` for debug builds; `-O2` or `-O3` for release.
- `-fsanitize=address,undefined` — runtime detection of UB and memory errors. Indispensable.

---

## 2. Variables, Memory & Addresses

Every variable lives at a memory address. The unary `&` operator (the *address-of* operator) returns that address.

```cpp
#include <iostream>

int main() {
    int x = 10;
    char c = 'A';
    double d = 3.14;

    std::cout << "x = " << x << " at " << &x << '\n';
    std::cout << "c = " << c << " at " << static_cast<const void*>(&c) << '\n';
    std::cout << "d = " << d << " at " << &d << '\n';
}
```

> **Why `static_cast<const void*>(&c)`?** `operator<<` for `char*` prints a C-string, not the address. Casting to `void*` forces address printing.

Memory hierarchy your code interacts with:

| Region | What lives there | Lifetime |
|--------|------------------|----------|
| **Registers / CPU caches** | Hottest values | Microseconds; controlled by hardware |
| **Stack** | Locals, parameters | Deterministic, scope-bound |
| **Heap (free store)** | `new`/`malloc` allocations | Until you free it |
| **`.data` / `.bss`** | Globals & statics | Whole program |
| **`.rodata`** | String literals, `const` | Whole program (read-only) |
| **`.text`** | Code | Whole program (read-only, executable) |

For systems programmers: this is the same model as your ELF layout. The C++ standard talks about *storage durations* (`automatic`, `static`, `thread`, `dynamic`), which map onto these regions.

---

## 3. Scope, Storage Duration & Linkage

**Scope** is where a name is visible. **Storage duration** is how long the object lives. **Linkage** is whether the name refers to the same entity across translation units.

```cpp
int g = 1;             // global: namespace scope, static duration, external linkage
static int s = 2;      // static duration, INTERNAL linkage (not visible in other TUs)

void f() {
    int local = 3;        // automatic duration; lifetime = scope
    static int counter;   // static duration, but local scope; init once
    thread_local int t;   // one instance per thread (C++11)

    {
        int local = 4;    // shadows outer local — legal but stylistically suspect
        // ...
    }
}
```

**Avoid mutable globals.** They're the easiest way to introduce bugs in concurrent or modular systems. Prefer `constexpr` constants or function-local statics for caches.

---

## 4. Fundamental Types & `auto`

C++ is **statically typed**: every expression has a type known at compile time. The fundamental types include:

| Category | Types |
|----------|-------|
| Integer | `bool`, `char`, `signed char`, `unsigned char`, `short`, `int`, `long`, `long long` (and unsigned variants) |
| Floating point | `float`, `double`, `long double` |
| Sized integers (`<cstdint>`) | `int8_t`, `int16_t`, `int32_t`, `int64_t`, plus unsigned variants |
| Other | `void`, `nullptr_t` |

**Use `<cstdint>` types in systems and protocol code.** When you serialize a packet, `uint32_t` means exactly four bytes; `int` does not.

```cpp
#include <cstdint>
#include <iostream>

int main() {
    std::uint32_t seq_num = 0xDEADBEEF;
    std::int8_t  ttl     = 64;
    std::cout << sizeof(seq_num) << " bytes\n";   // 4
    std::cout << sizeof(ttl)     << " bytes\n";   // 1
}
```

### `auto` — let the compiler deduce the type

```cpp
auto i = 42;                   // int
auto d = 3.14;                 // double
auto v = std::vector<int>{1,2,3};
const auto& ref = v;           // const std::vector<int>&

for (const auto& x : v) { /* ... */ }
```

`auto` strips top-level `const` and references. Use `const auto&` for read-only references and `auto&` for mutable ones.

---

## 5. `const`, `constexpr`, `consteval`, `constinit`

These keywords look similar but mean different things.

```cpp
const int  n = 10;             // runtime const; cannot be modified after init
constexpr int m = 10;          // can be used in compile-time contexts
constexpr int square(int x) { return x * x; }
static_assert(square(5) == 25);  // evaluated at compile time

consteval int must_be_compile_time(int x) { return x * 2; }   // C++20: ALWAYS compile-time
constinit int g = compute();   // C++20: must be initialized at compile time, but mutable later
```

**`const` correctness** is core to clean C++:

```cpp
class Buffer {
    std::vector<std::byte> data_;
public:
    std::size_t size() const { return data_.size(); }   // const member function
    void clear()             { data_.clear();     }    // non-const

    void show(const std::string& title) const;          // doesn't modify *this
};
```

A `const` member function promises not to modify the object's logical state. The compiler enforces this — the implicit `this` becomes `const Buffer*`.

**Key reason this matters:** to call a method through `const T&`, that method must be `const`. Forgetting `const` propagates as friction up the call chain.

---

## 6. Operators & Expressions

C++ has a rich operator set. The categories you'll use constantly:

- **Arithmetic:** `+ - * / %`
- **Comparison:** `== != < <= > >=`, plus `<=>` (C++20 spaceship)
- **Logical:** `&& || !`
- **Bitwise:** `& | ^ ~ << >>` (essential for protocol & driver work)
- **Assignment:** `= += -= *= /= %= &= |= ^= <<= >>=`
- **Increment/Decrement:** `++ --` (pre and post)
- **Member access:** `. ->` and pointer-to-member `.* ->*`
- **Address/Deref:** `& *`
- **Other:** `,` (comma), `?:` (ternary), `sizeof`, `alignof`, `typeid`, `new`, `delete`

### Bitwise example (typical for networking)

```cpp
#include <cstdint>
#include <iostream>

int main() {
    std::uint16_t flags = 0;
    constexpr std::uint16_t SYN = 1 << 1;
    constexpr std::uint16_t ACK = 1 << 4;

    flags |= SYN;          // set
    flags |= ACK;          // set
    if (flags & SYN) { std::cout << "SYN set\n"; }
    flags &= ~SYN;         // clear
    flags ^= ACK;          // toggle
}
```

### Operator precedence — pitfalls

```cpp
int a = 0x10;
int b = 0x01;
if (a & b == 0)       { /* WRONG: parses as a & (b==0) */ }
if ((a & b) == 0)     { /* RIGHT */ }
```

When in doubt, parenthesize. The compiler isn't keeping score.

---

## 7. Control Flow

### `if` / `else` / `if constexpr`

```cpp
if (x > 0) { /* ... */ }
else if (x == 0) { /* ... */ }
else { /* ... */ }

// C++17: init-statement in if (great for narrowing scope)
if (auto it = map.find(key); it != map.end()) {
    use(it->second);
}

// C++17: compile-time if
template <typename T>
auto stringify(const T& x) {
    if constexpr (std::is_arithmetic_v<T>)
        return std::to_string(x);
    else
        return std::string{x};
}
```

### `switch`

```cpp
enum class Op { Add, Sub, Mul, Div };
int apply(Op op, int a, int b) {
    switch (op) {
        case Op::Add: return a + b;
        case Op::Sub: return a - b;
        case Op::Mul: return a * b;
        case Op::Div: return a / b;
    }
    // Compilers usually warn if a case is missing for `enum class`.
    std::unreachable();   // C++23
}
```

C++17 lets `switch` carry an init statement just like `if`:

```cpp
switch (auto status = poll(); status) {
    case Status::Ok:    /* ... */ break;
    case Status::Error: /* ... */ break;
}
```

### Loops — pick the cleanest one

```cpp
// Traditional for — when you need an index
for (std::size_t i = 0; i < v.size(); ++i) { /* ... */ }

// Range-based for (C++11) — iterate values
for (const auto& x : v) { /* read */ }
for (auto& x : v) { x *= 2; }       // mutate

// while — when condition isn't a count
while (auto pkt = receive()) { handle(*pkt); }

// do-while — body always runs at least once
int n;
do {
    std::cout << "Enter positive: ";
    std::cin >> n;
} while (n <= 0);
```

The "no raw loops" school of thought (championed by Sean Parent and reinforced through Mike Shah's series) says: prefer an STL algorithm. We'll cover those in Part V.

---

## 8. Functions, Overloading, Default Args

**Function anatomy:**

```cpp
return_type name(parameter-list) [qualifiers] { body }
```

Examples:

```cpp
int add(int a, int b) { return a + b; }
void log(const std::string& msg);            // declaration only

[[nodiscard]] bool try_send(const Packet& p);  // C++17 attribute

double divide(double a, double b = 1.0);     // default argument
```

### Overloading

Two functions can share a name if their *signatures* differ (parameter types, count, or `const`/ref qualifiers).

```cpp
void print(int);
void print(double);
void print(const std::string&);
```

The **return type does not participate** in overload resolution.

### Trailing return type

```cpp
template <typename A, typename B>
auto multiply(A a, B b) -> decltype(a * b) { return a * b; }
```

Useful when the return type depends on the parameters.

### `[[nodiscard]]`, `[[noreturn]]`, `[[deprecated]]`

```cpp
[[nodiscard]] int parse(const std::string& s);  // warn if caller ignores return
[[noreturn]]  void fatal(const char* msg);      // never returns
[[deprecated("use new_api instead")]] void old_api();
```

---

## 9. Pass-by-Value vs Pass-by-Reference

This is one of the most decisive choices in any C++ function signature.

| Form | When to use |
|------|-------------|
| `void f(T)` | Cheap-to-copy (`int`, `std::span`, small structs) or you need a copy anyway |
| `void f(const T&)` | Read-only access to a possibly-large object |
| `void f(T&)` | You'll modify the caller's object |
| `void f(T*)` | Optional: nullable, or expressing "no object" |
| `void f(T&&)` | You'll consume / move-from the argument |

```cpp
#include <iostream>
#include <string>

void by_value(int x)      { x = 99; }            // changes a copy
void by_ref(int& x)       { x = 99; }            // changes the caller's
void by_const_ref(const std::string& s) {
    std::cout << s.size() << '\n';                // efficient read-only
}

int main() {
    int a = 1; by_value(a);  std::cout << a << '\n';   // 1
    int b = 1; by_ref(b);    std::cout << b << '\n';   // 99
    by_const_ref("a long string we won't copy");
}
```

**Rule of thumb (Herb Sutter's "in" / "in-out" / "out" guidance):**
- *In* parameter, cheap to copy: by value.
- *In* parameter, expensive to copy: `const T&`.
- *In-out* parameter: `T&`.
- *Out* parameter: prefer return-by-value; modern compilers optimize via RVO.

---

## 10. Preprocessor & `std::source_location`

The preprocessor runs *before* compilation. Directives start with `#`.

```cpp
#include <iostream>          // textual inclusion
#define PI 3.14159           // macro replacement (avoid for constants — use constexpr)
#ifdef DEBUG                 // conditional compilation
    #define LOG(x) std::cerr << x << '\n'
#else
    #define LOG(x) ((void)0)
#endif
```

### Built-in macros

```cpp
std::cout << __FILE__ << ':' << __LINE__ << " in " << __func__ << '\n';
```

### `std::source_location` (C++20) — type-safe replacement

```cpp
#include <source_location>
#include <iostream>

void log(std::string_view msg,
         std::source_location loc = std::source_location::current())
{
    std::cout << loc.file_name() << ':' << loc.line()
              << " (" << loc.function_name() << "): " << msg << '\n';
}

int main() {
    log("starting up");        // file/line/function captured automatically
}
```

**Why prefer this over `__LINE__`?** It works for default arguments to functions, integrates with templates cleanly, and you don't need a macro to make it useful.

---


# Part II — Memory & Resource Management

## 11. Pointers & Pointer Arithmetic

A **pointer** stores an address. The dereference operator `*` reads/writes through it.

```cpp
int x = 42;
int* p = &x;        // p holds the address of x
std::cout << *p;    // 42  (reads through the pointer)
*p = 100;           // writes 100 to x
```

The *type* of the pointer matters: `int*` and `char*` differ in pointer arithmetic granularity.

```cpp
int  a[5] = {10, 20, 30, 40, 50};
int* p = a;
std::cout << *(p + 2);   // 30 — advances 2 *ints*, not 2 bytes
```

### `nullptr` (C++11)

Always prefer `nullptr` over `NULL` or `0`. It's a typed null pointer constant of type `std::nullptr_t`, which avoids ambiguous overloads.

```cpp
void f(int);
void f(char*);
f(NULL);     // ambiguous on some compilers
f(nullptr);  // unambiguously calls f(char*)
```

### Pointer-to-`const` vs `const` pointer

```cpp
const int* p1 = &x;       // pointer to const int — *p1 = 1; ❌, p1 = &y; ✅
int* const p2 = &x;       // const pointer to int — *p2 = 1; ✅, p2 = &y; ❌
const int* const p3 = &x; // both
```

Read right-to-left: `const int* const p3` → "p3 is a const pointer to const int."

### `void*` and reinterpret cast

`void*` is the generic pointer type — it can point to anything but you can't dereference it without casting.

```cpp
int x = 5;
void* vp = &x;
int*  ip = static_cast<int*>(vp);
std::cout << *ip;
```

In systems code, you'll cross C APIs that accept `void*` (e.g., POSIX `read()`, socket I/O, `pthread` callback args). You'll also use `reinterpret_cast` to view raw bytes — sparingly and *only* when alignment and lifetime allow.

---

## 12. Arrays & Array-to-Pointer Decay

C-style arrays *decay* to pointers when passed to functions, losing size information:

```cpp
void bad(int arr[]) {                   // arr is really int*
    // sizeof(arr) is sizeof(int*), not the array size!
}

int main() {
    int data[5] = {1,2,3,4,5};
    bad(data);                           // size is gone
}
```

**Three modern alternatives**, in order of preference:

```cpp
// 1) std::array — fixed-size, known at compile time, no decay
#include <array>
void take(std::array<int, 5> a);
// Or as a template to support any size:
template <std::size_t N>
void take(std::array<int, N> const& a) { /* a.size() works */ }

// 2) std::vector — dynamic size, owns its memory
void take(const std::vector<int>& v) { /* v.size() works */ }

// 3) std::span (C++20) — non-owning view, works with any contiguous range
#include <span>
void take(std::span<const int> s) { /* s.size() works */ }
```

`std::span` is the right answer when you want to write a function that processes any contiguous sequence (`int[]`, `std::array`, `std::vector`, raw pointer + size) without owning it.

```cpp
#include <span>
#include <array>
#include <vector>
#include <iostream>

void print(std::span<const int> s) {
    for (auto x : s) std::cout << x << ' ';
    std::cout << '\n';
}

int main() {
    int                ca[] = {1, 2, 3};
    std::array<int,3>  sa   = {4, 5, 6};
    std::vector<int>   vv   = {7, 8, 9};
    print(ca); print(sa); print(vv);          // all work
    print({vv.data() + 1, 2});                // also a slice
}
```

---

## 13. Stack vs Heap, `new` and `delete`

### Stack
- Automatic, deterministic lifetime tied to scope.
- Fast (just adjust SP).
- Limited size (typically 1–8 MiB per thread).
- Can't outlive the function that created it.

### Heap (free store)
- Manually managed via `new`/`delete` (or `malloc`/`free`).
- Lives until you free it.
- Slower allocation; potential fragmentation.
- Required when you need lifetime to span beyond a scope, or when size is known only at runtime and is too large for the stack.

```cpp
// Single object
int* p = new int(42);
delete p;
p = nullptr;

// Array
int* arr = new int[1000]{};   // value-initialize to 0
delete[] arr;                  // MUST use delete[] for arrays
```

### Pitfalls — every one of these has bitten engineers:

| Pitfall | What it means | How to avoid |
|---------|---------------|--------------|
| **Memory leak** | Forgot to `delete` | Use smart pointers / RAII |
| **Double free** | `delete` twice | Set to `nullptr` after `delete` |
| **Dangling pointer** | Pointer after `delete` | Same as above |
| **Mismatch new/delete** | `new[]` then `delete` | Match `new[]`/`delete[]` strictly |
| **Null deref** | `*p` when `p == nullptr` | Check, or use references where possible |
| **Use after free** | Access freed memory | RAII; ASan in CI |

Modern C++ guidance: **almost never write raw `new`/`delete`.** Use `std::make_unique` / `std::make_shared` (Section 15) and standard containers (Part V).

---

## 14. RAII — The Most Important Idea in C++

**Resource Acquisition Is Initialization** is C++'s answer to leaks. You bind the acquisition of a resource to the construction of an object, and the release to its destruction. Stack unwinding (including during exceptions) guarantees cleanup.

```cpp
#include <fstream>
#include <iostream>
#include <stdexcept>

void process(const std::string& path) {
    std::ifstream f(path);                      // acquired in constructor
    if (!f) throw std::runtime_error("open failed");

    std::string line;
    while (std::getline(f, line)) {
        // use line
    }
    // f is closed automatically when destructor runs — even if we throw above
}
```

The standard library is *full* of RAII types: `std::unique_ptr`, `std::shared_ptr`, `std::lock_guard`, `std::unique_lock`, `std::ofstream`, `std::vector`, `std::string`, …

**Custom RAII wrapper for a C handle:**

```cpp
#include <unistd.h>     // POSIX close()
#include <utility>

class FileDescriptor {
    int fd_ = -1;
public:
    explicit FileDescriptor(int fd) noexcept : fd_(fd) {}
    ~FileDescriptor() noexcept                   { if (fd_ >= 0) ::close(fd_); }

    FileDescriptor(const FileDescriptor&)            = delete;
    FileDescriptor& operator=(const FileDescriptor&) = delete;

    FileDescriptor(FileDescriptor&& o) noexcept : fd_(o.fd_) { o.fd_ = -1; }
    FileDescriptor& operator=(FileDescriptor&& o) noexcept {
        if (this != &o) {
            if (fd_ >= 0) ::close(fd_);
            fd_ = o.fd_;
            o.fd_ = -1;
        }
        return *this;
    }

    int get() const noexcept { return fd_; }
};
```

This is the same pattern you'll use to wrap socket handles, mmap regions, mutexes you can't use `std::mutex` for, FFI handles to C libraries — anything with paired acquire/release.

---

## 15. Smart Pointers

Smart pointers automate memory management while preserving raw-pointer-like syntax. They live in `<memory>`.

### `std::unique_ptr` — exclusive ownership

```cpp
#include <memory>
#include <iostream>

struct Connection {
    Connection()  { std::cout << "Connection opened\n"; }
    ~Connection() { std::cout << "Connection closed\n"; }
    void send(const std::string& msg) { std::cout << "send: " << msg << '\n'; }
};

void use(std::unique_ptr<Connection> conn) {
    conn->send("hello");
}                                            // conn destroyed here

int main() {
    auto c = std::make_unique<Connection>();   // preferred over new
    use(std::move(c));                          // transfer ownership
    // c is now nullptr
}
```

- **Cannot be copied**, only moved. Compiler enforces single-owner semantics.
- Zero overhead vs raw pointer (typically just `sizeof(T*)`).
- Custom deleters supported: `std::unique_ptr<FILE, decltype(&fclose)> f{fopen("x","r"), &fclose};`

### `std::shared_ptr` — shared ownership via reference counting

```cpp
#include <memory>

auto p1 = std::make_shared<int>(42);   // ref count = 1
{
    auto p2 = p1;                       // ref count = 2
    *p2 = 100;
    std::cout << *p1 << '\n';           // 100
}                                        // p2 destroyed; ref count = 1
// when last shared_ptr dies, the int is deleted
```

- Thread-safe ref-count operations (the count, not the pointee).
- Each `shared_ptr` is two pointers: one to data, one to control block.
- Prefer `std::make_shared` — single allocation for object + control block.

### `std::weak_ptr` — break cycles

`shared_ptr` cycles leak. `weak_ptr` observes without owning:

```cpp
struct Node {
    std::shared_ptr<Node> next;
    std::weak_ptr<Node>   prev;       // doesn't keep prev alive
};
```

Convert via `lock()` to access:

```cpp
if (auto p = w.lock()) {
    // p is a valid shared_ptr; safe to use
}
```

### When to use which

| Need | Use |
|------|-----|
| Single owner, automatic cleanup | `std::unique_ptr` |
| Multiple owners, last one cleans up | `std::shared_ptr` |
| Observer that doesn't own | `std::weak_ptr` or raw pointer / reference |
| C-API handle | Custom RAII wrapper |

---

## 16. lvalues, rvalues & Reference Categories

Every C++ expression has both a **type** and a **value category**. Modern C++ recognizes:

- **lvalue** — has identity (a name or address); persists.
- **prvalue** — pure rvalue, like a literal `42` or `a + b`.
- **xvalue** — "expiring value"; identity but resources can be stolen.
- **glvalue** = lvalue + xvalue.
- **rvalue** = prvalue + xvalue.

```cpp
int x = 10;          // x is an lvalue
int y = x + 1;       // x+1 is a prvalue, evaluated to assign to y
int&& r = std::move(x);   // std::move(x) is an xvalue (rvalue)
```

### References

```cpp
int n = 5;
int&  lref = n;          // lvalue reference; binds only to lvalues
int&& rref = 10;         // rvalue reference; binds only to rvalues
const int& cref = 10;    // const lvalue ref CAN bind to rvalue
```

Why this matters: function overloading by reference type lets us distinguish "I'll just look at it" (`const T&`) from "I'll consume it" (`T&&`).

```cpp
void process(const std::string& s);   // copies if needed
void process(std::string&& s);        // can steal s

std::string a = "hi";
process(a);                            // calls const&
process(std::move(a));                 // calls &&; a is now valid-but-unspecified
process("temporary");                  // calls && (literal is rvalue)
```

---

## 17. Move Semantics & `std::move`

Before C++11, copying was the only way to transfer data. For a `std::vector<int>` with a million elements, that's a million `int` copies. Move semantics let us *steal* the underlying buffer instead.

```cpp
#include <string>
#include <utility>

class Buffer {
    char*       data_ = nullptr;
    std::size_t size_ = 0;
public:
    Buffer(std::size_t n) : data_(new char[n]), size_(n) {}
    ~Buffer() { delete[] data_; }

    // copy — expensive
    Buffer(const Buffer& o) : data_(new char[o.size_]), size_(o.size_) {
        std::copy(o.data_, o.data_ + o.size_, data_);
    }

    // move — cheap (just steal pointers)
    Buffer(Buffer&& o) noexcept : data_(o.data_), size_(o.size_) {
        o.data_ = nullptr;
        o.size_ = 0;
    }

    Buffer& operator=(Buffer&& o) noexcept {
        if (this != &o) {
            delete[] data_;
            data_ = o.data_;  size_ = o.size_;
            o.data_ = nullptr; o.size_ = 0;
        }
        return *this;
    }
};
```

### What `std::move` actually does

It's a `static_cast` to rvalue reference. *It moves nothing.* It just tells overload resolution: "treat this as an rvalue."

```cpp
template <typename T>
typename std::remove_reference<T>::type&& move(T&& t) noexcept {
    return static_cast<typename std::remove_reference<T>::type&&>(t);
}
```

### Practical guidance

- **`noexcept` your moves.** Containers like `std::vector` use `noexcept` to choose move over copy during reallocation. Without it, you pay copies.
- **A moved-from object is in a "valid but unspecified state."** Don't rely on its content. You can reassign or destroy it safely.
- **Don't `return std::move(local);`** — it usually inhibits RVO. Just `return local;`.

---

## 18. Perfect Forwarding & `std::forward`

A template function may want to pass its argument onward *preserving* whether it was lvalue or rvalue. `std::forward` does that.

```cpp
#include <utility>
#include <iostream>

void process(int& x)       { std::cout << "lvalue\n"; }
void process(int&& x)      { std::cout << "rvalue\n"; }

template <typename T>
void wrapper(T&& arg) {                 // T&& is a "forwarding reference"
    process(std::forward<T>(arg));      // preserves value category
}

int main() {
    int x = 1;
    wrapper(x);     // lvalue
    wrapper(42);    // rvalue
}
```

**Forwarding reference rules** (a.k.a. universal reference):
- `T&&` where `T` is a *deduced* template parameter → forwarding reference.
- `int&&` (concrete type) → plain rvalue reference.
- Reference collapsing: `& &` → `&`, `& &&` → `&`, `&& &` → `&`, `&& &&` → `&&`.

Used everywhere in `std::make_unique`, emplace functions, and modern factory code.

---

## 19. Copy Elision & RVO/NRVO

The compiler is allowed (and since C++17, *required* in some cases) to elide copies and moves of return values.

```cpp
struct Big { /* expensive to copy */ };

Big make() {
    Big b;       // NRVO — Named Return Value Optimization candidate
    return b;
}

int main() {
    Big x = make();   // since C++17: GUARANTEED no copy/move (mandatory elision)
}
```

C++17's *mandatory copy elision* applies to prvalues — e.g., returning `Big{}` directly. NRVO (returning a named local) is still optional but performed by mainstream compilers.

**Don't fight the optimizer:**

```cpp
Big bad()  { Big b; return std::move(b); }  // disables NRVO
Big good() { Big b; return b;            }  // enables NRVO
```

---


# Part III — Classes & Object-Oriented Programming

## 20. `class` vs `struct` & Encapsulation

The *only* language difference is the default access specifier:

| | `class` | `struct` |
|---|---------|----------|
| Default access for members | `private` | `public` |
| Default inheritance | `private` | `public` |

```cpp
struct Point { int x, y; };               // public by default — POD-style
class  Account {                          // private by default
    double balance_;
public:
    void deposit(double amt) { balance_ += amt; }
    double balance() const   { return balance_; }
};
```

**Convention:** use `struct` for passive aggregates with no invariants; `class` for everything that hides state behind an interface.

### Encapsulation — three access specifiers

- **`public`** — visible everywhere
- **`protected`** — visible to derived classes
- **`private`** — visible only to the class itself

Encapsulation isn't bureaucracy. It's the line between "data this class owns" and "the contract the rest of the world sees." Cross it carelessly and refactoring becomes impossible.

---

## 21. Constructors, Destructors, Member Initializer Lists

```cpp
#include <iostream>
#include <string>

class Sensor {
    std::string name_;
    int         id_;
    double      threshold_;
public:
    // Default constructor
    Sensor() : name_("unknown"), id_(0), threshold_(0.0) {
        std::cout << "default-constructed\n";
    }

    // Parameterized — uses member initializer list (preferred)
    Sensor(std::string name, int id, double t)
        : name_(std::move(name)), id_(id), threshold_(t)
    {}

    // Delegating constructor (C++11)
    explicit Sensor(int id) : Sensor("auto", id, 0.5) {}

    // Destructor
    ~Sensor() { std::cout << "destroying " << name_ << '\n'; }
};
```

### Why member initializer lists matter

Inside the constructor body, members are *already constructed*; assigning to them runs an extra step:

```cpp
class A {
    std::string s_;
public:
    A(const std::string& x) { s_ = x; }      // default-construct s_, then assign
    A(const std::string& x) : s_(x) {}        // direct-construct: faster
};
```

For `const` and reference members, **you must use the initializer list** — they have no default constructor and can't be reassigned.

### `explicit` constructors

Prevent unintended conversions:

```cpp
class Distance {
public:
    explicit Distance(double meters);
};

void travel(Distance d);

travel(100.0);          // ❌ won't compile with explicit
travel(Distance{100});  // ✅
```

Always make single-arg constructors `explicit` unless implicit conversion is genuinely desired.

### Defaulted and deleted special members (C++11)

```cpp
class NonCopyable {
public:
    NonCopyable()                              = default;
    NonCopyable(const NonCopyable&)            = delete;
    NonCopyable& operator=(const NonCopyable&) = delete;
};
```

`= default` asks the compiler for the default implementation; `= delete` removes a function entirely. Useful for forbidding copies of an RAII-owned resource.

---

## 22. The Rule of 0/3/5

If a class manages a resource (raw pointer, file handle, mutex, etc.), the special member functions you need to think about are:

1. Destructor
2. Copy constructor
3. Copy assignment
4. Move constructor *(C++11+)*
5. Move assignment *(C++11+)*

**Rule of 5:** if you write any of these, you probably need to write all of them.

**Rule of 0 (preferred):** design your class so it owns nothing directly — let `std::unique_ptr`, `std::vector`, etc. handle resources, and the compiler-generated specials do the right thing for free.

```cpp
// Rule of 5 example
class Buf {
    char*       data_;
    std::size_t n_;
public:
    Buf(std::size_t n)               : data_(new char[n]),  n_(n) {}
    ~Buf()                                                      { delete[] data_; }
    Buf(const Buf& o)                : data_(new char[o.n_]), n_(o.n_)
        { std::copy(o.data_, o.data_+n_, data_); }
    Buf& operator=(const Buf& o)     {
        if (this != &o) { Buf tmp(o); swap(tmp); }
        return *this;
    }
    Buf(Buf&& o) noexcept            : data_(o.data_), n_(o.n_) { o.data_ = nullptr; o.n_ = 0; }
    Buf& operator=(Buf&& o) noexcept {
        if (this != &o) { delete[] data_; data_ = o.data_; n_ = o.n_; o.data_ = nullptr; o.n_ = 0; }
        return *this;
    }
    void swap(Buf& o) noexcept       { std::swap(data_, o.data_); std::swap(n_, o.n_); }
};

// Rule of 0 — prefer this!
class BufBetter {
    std::unique_ptr<char[]> data_;
    std::size_t             n_;
public:
    BufBetter(std::size_t n) : data_(std::make_unique<char[]>(n)), n_(n) {}
    // Move-only by default; copy disabled because unique_ptr is move-only.
};
```

The **copy-and-swap idiom** (used in `operator=` above) is exception-safe and reuses your copy constructor.

---

## 23. Operator Overloading

Operators are functions with funny names. Overloading lets your types behave naturally with `+`, `==`, `<<`, `[]`, etc.

```cpp
#include <iostream>
#include <ostream>

class Vec2 {
public:
    double x{}, y{};

    Vec2 operator+(const Vec2& rhs) const { return {x + rhs.x, y + rhs.y}; }
    Vec2& operator+=(const Vec2& rhs)     { x += rhs.x; y += rhs.y; return *this; }

    bool operator==(const Vec2& rhs) const { return x == rhs.x && y == rhs.y; }
    // C++20 spaceship gets you <, <=, >, >=, !=, == automatically:
    auto operator<=>(const Vec2&) const = default;
};

// Stream output as non-member, often friend
std::ostream& operator<<(std::ostream& os, const Vec2& v) {
    return os << '(' << v.x << ", " << v.y << ')';
}
```

### Conventions worth following

- **Symmetric binary ops** like `+`, `==` — define as non-member (or hidden friend) so both operands convert uniformly.
- **Compound assignment first** — define `+=`, then implement `+` in terms of it.
- **Return types** — `operator+` returns by value; `operator+=` returns `*this` by reference; `operator<<` returns `os` by reference.
- **Increment** — `++v` returns `T&`; `v++` returns `T` (uses dummy `int` parameter).
- **Don't overload `&&`, `||`, `,`, or `&`** — short-circuiting and address semantics break.

```cpp
class Counter {
    int n_ = 0;
public:
    Counter& operator++()       { ++n_; return *this; }    // pre
    Counter  operator++(int)    { Counter t = *this; ++n_; return t; }   // post
};
```

### Spaceship operator `<=>` (C++20)

Three-way comparison gives you all six relational operators in one go:

```cpp
struct Version {
    int major, minor, patch;
    auto operator<=>(const Version&) const = default;
};

Version v1{1,2,3}, v2{1,3,0};
if (v1 < v2) { /* works */ }
```

---

## 24. Inheritance

Inheritance models *is-a* relationships. Use it sparingly — composition (has-a) is usually cleaner.

```cpp
class Animal {
protected:
    std::string name_;
public:
    Animal(std::string n) : name_(std::move(n)) {}
    void eat() { std::cout << name_ << " eats\n"; }
};

class Dog : public Animal {
public:
    Dog(std::string n) : Animal(std::move(n)) {}
    void bark() { std::cout << name_ << " barks\n"; }
};
```

**Construction order:** base → derived. **Destruction order:** derived → base.

### Public / Protected / Private inheritance

| Inheritance kind | Public members of base become | Protected members become | Private members become |
|------------------|-------------------------------|---------------------------|------------------------|
| `public`         | public in derived             | protected                 | inaccessible           |
| `protected`      | protected                     | protected                 | inaccessible           |
| `private`        | private                       | private                   | inaccessible           |

`public` inheritance models is-a. `private` inheritance models is-implemented-in-terms-of (often better expressed as composition).

### `using`-declarations to inherit constructors

```cpp
class Derived : public Base {
public:
    using Base::Base;        // inherit all base constructors
};
```

---

## 25. Virtual Functions, vtables & Dynamic Dispatch

Without `virtual`, member calls are statically dispatched. With `virtual`, the call dispatches to the *most-derived* override at runtime — that's polymorphism.

```cpp
struct Shape {
    virtual ~Shape() = default;             // ALWAYS virtual destructor in polymorphic base
    virtual double area() const = 0;        // pure virtual — abstract class
};

struct Circle : Shape {
    double r;
    explicit Circle(double rr) : r(rr) {}
    double area() const override { return 3.14159265 * r * r; }
};

struct Square : Shape {
    double s;
    explicit Square(double ss) : s(ss) {}
    double area() const override { return s * s; }
};

double total_area(const std::vector<std::unique_ptr<Shape>>& shapes) {
    double sum = 0;
    for (const auto& s : shapes) sum += s->area();   // virtual call
    return sum;
}
```

### How it works under the hood

The compiler generates a **vtable** per class with virtual functions — an array of function pointers. Each polymorphic object carries a hidden **vptr** pointing to its class's vtable. A virtual call is one indirection through the vptr.

Approximate cost:
- One pointer of memory per object (the vptr).
- One extra load + indirect call per virtual invocation (potential cache miss).
- Inhibits inlining unless the compiler can devirtualize.

For tight inner loops in network forwarding planes or DSP code, the cost is real — that's why high-performance libraries often replace virtuality with templates or `std::variant`.

### `override` and `final`

```cpp
struct Base {
    virtual void f() const;
    virtual void g() const;
};

struct Derived : Base {
    void f() const override;          // compiler error if Base::f doesn't exist
    void g() const final;             // no further overriding allowed
};
```

Always use `override` — it catches typos that silently shadow rather than override.

### Virtual destructors

If you'll ever `delete` a derived object through a base pointer, the base destructor *must* be virtual:

```cpp
struct Bad   { ~Bad() {}            };   // non-virtual!
struct Good  { virtual ~Good() {}   };
struct DBad  : Bad  { /* leaks if deleted via Bad*  */ };
struct DGood : Good { /* cleans up correctly       */ };
```

---

## 26. Abstract Classes & Interfaces

A pure virtual function (`= 0`) makes the class **abstract** — it cannot be instantiated, only inherited from. Abstract classes serve as interfaces.

```cpp
struct ILogger {
    virtual ~ILogger() = default;
    virtual void info (std::string_view) = 0;
    virtual void error(std::string_view) = 0;
};

struct ConsoleLogger : ILogger {
    void info (std::string_view s) override { std::cout << "[INFO]  " << s << '\n'; }
    void error(std::string_view s) override { std::cerr << "[ERROR] " << s << '\n'; }
};

void run(ILogger& log) {              // depend on abstraction, not concrete
    log.info("starting up");
}
```

This is *dependency inversion* — the cornerstone of testable design. Inject the logger; mock it in tests.

---

## 27. Multiple Inheritance & the Diamond Problem

C++ allows inheriting from more than one base class. This brings the **diamond problem**:

```
   A
  / \
 B   C
  \ /
   D
```

If both `B` and `C` inherit from `A`, then by default `D` contains *two* copies of `A`. Solution: **virtual inheritance**.

```cpp
struct A { int n = 0; };
struct B : virtual A {};
struct C : virtual A {};
struct D : B, C {};                  // only one A subobject

D d;
d.n = 5;                             // unambiguous
```

Real-world advice:
- Avoid implementation multiple inheritance.
- *Interface* multiple inheritance (multiple pure-virtual abstract bases) is fine and common.
- Reach for composition or templates first.

---

## 28. PIMPL Idiom

The PIMPL ("Pointer to IMPLementation") idiom hides implementation details by storing them in a forward-declared private struct.

```cpp
// widget.hpp
#include <memory>
class Widget {
public:
    Widget();
    ~Widget();
    Widget(Widget&&) noexcept;
    Widget& operator=(Widget&&) noexcept;

    void draw();
private:
    struct Impl;                          // forward declaration
    std::unique_ptr<Impl> p_;
};

// widget.cpp
#include "widget.hpp"
#include <iostream>

struct Widget::Impl {
    int x = 0, y = 0;
    std::string title = "untitled";
    void render() const { std::cout << title << " at (" << x << ',' << y << ")\n"; }
};

Widget::Widget() : p_(std::make_unique<Impl>()) {}
Widget::~Widget()                                = default;
Widget::Widget(Widget&&) noexcept                = default;
Widget& Widget::operator=(Widget&&) noexcept     = default;

void Widget::draw() { p_->render(); }
```

**Why bother?**
- Changing `Impl` doesn't recompile users of `widget.hpp` — only `widget.cpp`.
- `Impl` types remain hidden behind the public API (good for ABI stability in shared libraries).

**Trade-off:** every member access is one pointer indirection.

> **Note:** because `Impl` is incomplete in the header, you must define the destructor (and other special members) in the `.cpp`, not `= default` in the header — otherwise the compiler can't generate the call to `~Impl()`.

---

## 29. Casts

C++ provides four named casts. Use them; never use C-style `(T)x`.

### `static_cast<T>` — compile-time conversions

For numeric conversions, upcasts in inheritance, conversions where you know the type at compile time.

```cpp
double d = 3.14;
int    i = static_cast<int>(d);            // 3 (truncates)

struct Base {};
struct Derived : Base {};
Derived d2;
Base*    bp = static_cast<Base*>(&d2);     // upcast — always safe
Derived* dp = static_cast<Derived*>(bp);   // downcast — UB if bp isn't really a Derived
```

### `dynamic_cast<T>` — runtime-checked downcast

Requires a polymorphic base (at least one virtual function). Returns `nullptr` for pointers (or throws `std::bad_cast` for references) on failure.

```cpp
struct Animal { virtual ~Animal() = default; };
struct Dog : Animal { void bark(); };

void f(Animal* a) {
    if (auto* d = dynamic_cast<Dog*>(a)) {
        d->bark();                           // safe
    }
}
```

Slow-ish (uses RTTI). Don't sprinkle it through hot paths.

### `const_cast<T>` — add or remove `const`

```cpp
void legacy_c_api(char* s);

void wrapper(const std::string& s) {
    legacy_c_api(const_cast<char*>(s.c_str()));   // OK only if API doesn't write
}
```

Modifying actually-const data is undefined behavior.

### `reinterpret_cast<T>` — last resort

Bit-level reinterpretation. Useful for serialization and FFI; risky for everything else.

```cpp
std::uint32_t host  = 0x01020304;
auto*         bytes = reinterpret_cast<std::uint8_t*>(&host);
// bytes[0] is the LSB on little-endian, MSB on big-endian.
```

For type-punning, prefer C++20 `std::bit_cast`:

```cpp
#include <bit>
float f = 1.5f;
auto  i = std::bit_cast<std::uint32_t>(f);   // well-defined, constexpr
```

---

## 30. Unions & `std::variant`

Traditional `union`s let you store one of several types in the same memory — but they have no tag, so you must remember which one is active. Reading the wrong member is UB.

```cpp
union U {
    int    i;
    double d;
};
U u; u.i = 42;
double bad = u.d;     // UB
```

### `std::variant` (C++17) — a type-safe union

```cpp
#include <variant>
#include <iostream>
#include <string>

int main() {
    std::variant<int, double, std::string> v = 42;

    std::cout << std::get<int>(v) << '\n';                // 42
    v = "hello";
    std::cout << std::get<std::string>(v) << '\n';        // hello

    if (std::holds_alternative<std::string>(v))
        std::cout << "currently a string\n";

    // Safer access — returns nullptr if not active
    if (auto* p = std::get_if<int>(&v)) {
        std::cout << *p << '\n';
    }
}
```

### `std::visit` and the overload pattern

```cpp
#include <variant>

template <class... Ts> struct overloaded : Ts... { using Ts::operator()...; };
template <class... Ts> overloaded(Ts...) -> overloaded<Ts...>;

std::variant<int, double, std::string> v = 3.14;
std::visit(overloaded{
    [](int i)                  { std::cout << "int "    << i << '\n'; },
    [](double d)               { std::cout << "double " << d << '\n'; },
    [](const std::string& s)   { std::cout << "string " << s << '\n'; },
}, v);
```

Variants give you discriminated unions with value semantics — perfect for parser ASTs, protocol message types, state machines.

---


# Part IV — Templates & Generic Programming

## 31. Function Templates

A template is a *recipe* for generating functions or classes. The compiler generates a concrete version (an *instantiation*) for each distinct set of template arguments.

```cpp
template <typename T>
T max_of(T a, T b) { return (a > b) ? a : b; }

int    a = max_of(1, 2);            // T = int
double b = max_of(1.5, 2.5);        // T = double
auto   c = max_of<long>(1, 2);      // explicit T = long
```

### Multiple type parameters

```cpp
template <typename T, typename U>
auto add(T t, U u) -> decltype(t + u) { return t + u; }

auto s = add(1, 2.5);                // T=int, U=double, result = 3.5 (double)
```

C++14+ lets you omit the trailing return type when `auto` deduction works:

```cpp
template <typename T, typename U>
auto add(T t, U u) { return t + u; }
```

### Non-type template parameters

You can also parameterize on values (constants known at compile time):

```cpp
template <typename T, std::size_t N>
struct fixed_array {
    T data[N];
    constexpr std::size_t size() const { return N; }
};

fixed_array<int, 5> arr{};   // 5 ints
```

`std::array` works exactly this way.

---

## 32. Class Templates

```cpp
template <typename T>
class Stack {
    std::vector<T> v_;
public:
    void push(const T& x) { v_.push_back(x); }
    void push(T&& x)      { v_.push_back(std::move(x)); }
    void pop()            { v_.pop_back(); }
    T&   top()            { return v_.back(); }
    bool empty() const    { return v_.empty(); }
};

Stack<int> s;
s.push(1); s.push(2);
```

### Class template argument deduction (CTAD, C++17)

```cpp
std::vector v{1, 2, 3};               // deduces std::vector<int>
std::pair   p{1, 2.5};                // std::pair<int, double>
```

You can write your own deduction guides:

```cpp
template <typename T>
struct Wrapper {
    T value;
};
template <typename T> Wrapper(T) -> Wrapper<T>;

Wrapper w{42};                        // Wrapper<int>
```

### Where to put template definitions

Templates are not compiled until instantiated, so the **definition must be visible at the point of instantiation**. The practical consequence: define templates in headers (or in a `.tpp`/`.ipp` file you `#include` from the header), not in a separate `.cpp`.

---

## 33. Template Specialization

Sometimes the generic implementation isn't right for a specific type.

```cpp
template <typename T>
struct Printer {
    static void print(const T& x) { std::cout << x << '\n'; }
};

// Full specialization for bool
template <>
struct Printer<bool> {
    static void print(bool b) { std::cout << (b ? "true" : "false") << '\n'; }
};
```

### Partial specialization (class templates only)

```cpp
template <typename T> struct is_pointer            { static constexpr bool value = false; };
template <typename T> struct is_pointer<T*>        { static constexpr bool value = true;  };
template <typename T> struct is_pointer<const T*>  { static constexpr bool value = true;  };

static_assert(is_pointer<int*>::value);
static_assert(!is_pointer<int>::value);
```

This is exactly the pattern used by `<type_traits>`.

---

## 34. Variadic Templates & Parameter Packs

Templates can take any number of type or value arguments:

```cpp
#include <iostream>

void print() { std::cout << '\n'; }              // base case

template <typename T, typename... Rest>
void print(const T& first, const Rest&... rest) {
    std::cout << first << ' ';
    print(rest...);                               // pack expansion via recursion
}

print(1, 2.5, "hello", 'c');                      // 1 2.5 hello c
```

### Fold expressions (C++17)

Cleaner than recursion:

```cpp
template <typename... Ts>
auto sum(Ts... xs) { return (xs + ...); }         // unary right fold

template <typename... Ts>
void print(Ts&&... xs) {
    ((std::cout << std::forward<Ts>(xs) << ' '), ...);
    std::cout << '\n';
}

sum(1, 2, 3, 4);                                  // 10
print("hello", 42, 3.14);                         // hello 42 3.14
```

Used in `std::tuple`, `std::make_unique<T>(args...)`, emplace functions, signal/slot mechanisms — anywhere you need "any number of arguments."

---

## 35. SFINAE, `if constexpr`, and Type Traits

**SFINAE** = *Substitution Failure Is Not An Error*. If a template substitution produces an invalid type, the candidate is silently dropped from overload resolution rather than causing a compile error.

```cpp
#include <type_traits>

template <typename T,
          std::enable_if_t<std::is_integral_v<T>, int> = 0>
T half(T x) { return x / 2; }

template <typename T,
          std::enable_if_t<std::is_floating_point_v<T>, int> = 0>
T half(T x) { return x * 0.5; }
```

In C++17+, `if constexpr` makes most SFINAE unnecessary inside function bodies:

```cpp
template <typename T>
T half(T x) {
    if constexpr (std::is_integral_v<T>) return x / 2;
    else                                  return x * 0.5;
}
```

The branch not taken doesn't even need to compile for the given `T` — perfect for handling heterogeneous types in templates.

### Useful traits in `<type_traits>`

| Trait | Purpose |
|-------|---------|
| `std::is_integral_v<T>` | T is an integer type |
| `std::is_floating_point_v<T>` | T is float/double |
| `std::is_same_v<T, U>` | exact type match |
| `std::is_base_of_v<B, D>` | B is a base of D |
| `std::is_pointer_v<T>` | T is a pointer |
| `std::remove_reference_t<T>` | strip `&` and `&&` |
| `std::remove_cv_t<T>` | strip `const`/`volatile` |
| `std::decay_t<T>` | what `auto` deduction would give |
| `std::enable_if_t<B, T>` | only valid if B is true |

---

## 36. C++20 Concepts

Concepts replace verbose SFINAE with named, self-documenting constraints.

```cpp
#include <concepts>
#include <iostream>

template <typename T>
concept Numeric = std::integral<T> || std::floating_point<T>;

template <Numeric T>
T square(T x) { return x * x; }

square(3);       // OK
square(3.14);    // OK
// square("hi"); // ❌ compile error: constraint not satisfied
```

### Defining a concept with `requires`

```cpp
template <typename T>
concept Hashable = requires(T x) {
    { std::hash<T>{}(x) } -> std::convertible_to<std::size_t>;
};

template <Hashable T>
void store(const T& x);
```

The `requires` clause checks an expression's validity *and* (optionally) the type of its result.

### Constraining functions and classes

```cpp
template <typename T>
    requires std::is_arithmetic_v<T>
T cube(T x) { return x * x * x; }

template <std::input_iterator It>
void process(It begin, It end);
```

Concept errors are vastly more readable than SFINAE failures. They also let overload resolution pick the *most-constrained* match.

### Standard library concepts (`<concepts>` and `<iterator>`)

`std::same_as`, `std::derived_from`, `std::convertible_to`, `std::integral`, `std::signed_integral`, `std::floating_point`, `std::equality_comparable`, `std::totally_ordered`, `std::movable`, `std::copyable`, `std::regular`, `std::predicate`, …

Iterator concepts: `std::input_iterator`, `std::forward_iterator`, `std::random_access_iterator`, `std::contiguous_iterator`.

---

## 37. CRTP — Curiously Recurring Template Pattern

CRTP lets a base class call into a derived class's methods *without* runtime polymorphism — pure compile-time dispatch.

```cpp
template <typename Derived>
struct Counter {
    static inline int count = 0;
    Counter() { ++count; static_cast<Derived*>(this)->on_create(); }
};

struct Widget : Counter<Widget> {
    void on_create() { /* hook */ }
};

struct Gadget : Counter<Gadget> {
    void on_create() { /* hook */ }
};
```

**Why use it?**
- No vptr, no virtual call cost.
- Inlinable.
- Used in `std::enable_shared_from_this`, ranges, Eigen, many embedded libraries.

C++23 introduced *deducing this* (`this Self&&`), which often replaces CRTP with cleaner syntax:

```cpp
struct Widget {
    template <typename Self>
    void greet(this Self&& self) { std::cout << self.name() << '\n'; }
};
```

---

# Part V — Standard Template Library (STL)

The STL is a "batteries included" library of generic, efficient, well-tested **containers**, **iterators**, and **algorithms**. Most production C++ uses STL types pervasively.

## 38. Containers Overview & Big-O

| Container | Underlying structure | Random access | Insert middle | Insert end | Search by value |
|-----------|----------------------|---------------|---------------|------------|------------------|
| `std::array<T,N>` | fixed array | O(1) | — | — | O(N) |
| `std::vector<T>` | dynamic array | O(1) | O(N) | amortized O(1) | O(N) |
| `std::deque<T>` | array-of-arrays | O(1) | O(N) | O(1) | O(N) |
| `std::list<T>` | doubly-linked | O(N) | O(1) (with iter) | O(1) | O(N) |
| `std::forward_list<T>` | singly-linked | O(N) | O(1) (with iter) | O(1) | O(N) |
| `std::set<K>` / `std::map<K,V>` | red-black tree | O(log N) | O(log N) | O(log N) | O(log N) |
| `std::unordered_set<K>` / `std::unordered_map<K,V>` | hash table | — | avg O(1), worst O(N) | avg O(1) | avg O(1) |
| `std::stack<T>` | adapter over deque | LIFO only |
| `std::queue<T>` | adapter over deque | FIFO only |
| `std::priority_queue<T>` | adapter over vector | binary heap |

**Default to `std::vector`.** Cache locality dominates almost every realistic comparison. Reach for `list` or `forward_list` only if you have a real reason (intrusive linking in OS code, frequent middle insertion with stable iterators).

---

## 39. Sequence Containers

### `std::vector`

```cpp
#include <vector>
#include <iostream>
#include <numeric>

int main() {
    std::vector<int> v = {1, 2, 3};
    v.push_back(4);
    v.emplace_back(5);                        // construct in place
    v.insert(v.begin() + 2, 99);               // insert at index 2
    v.erase(v.begin());                        // remove first
    v.reserve(100);                            // pre-allocate; avoids reallocations

    for (auto x : v) std::cout << x << ' ';
    std::cout << '\n';

    int sum = std::accumulate(v.begin(), v.end(), 0);
    std::cout << "sum = " << sum << '\n';

    std::cout << "size = "     << v.size()     << '\n';
    std::cout << "capacity = " << v.capacity() << '\n';
}
```

### `std::array<T, N>` (C++11)

A drop-in replacement for `T[N]` — knows its size, has STL interface, no decay.

```cpp
#include <array>
std::array<int, 4> a = {1, 2, 3, 4};
for (auto x : a) std::cout << x << ' ';
```

### `std::deque<T>` — fast push at both ends

```cpp
std::deque<int> d;
d.push_back(1);
d.push_front(0);
```

### `std::list<T>` and `std::forward_list<T>`

Linked lists. `splice()` to move elements between lists in O(1):

```cpp
std::list<int> a = {1, 2, 3}, b = {4, 5, 6};
a.splice(a.end(), b);                          // a now: 1 2 3 4 5 6, b empty
```

### `std::string`

A specialized `std::vector<char>`-like type with rich text operations.

```cpp
#include <string>
std::string s = "hello";
s += ", world!";
auto pos = s.find("world");                    // npos if not found
auto sub = s.substr(7, 5);                      // "world"
```

---

## 40. Associative & Unordered Containers

### `std::map<K, V>` — sorted, balanced BST

```cpp
#include <map>
std::map<std::string, int> ages = {{"alice", 30}, {"bob", 25}};
ages["carol"] = 22;

if (auto it = ages.find("alice"); it != ages.end()) {
    std::cout << it->second << '\n';
}

// C++17: structured bindings on map iteration
for (const auto& [name, age] : ages) {
    std::cout << name << ": " << age << '\n';
}
```

### `std::unordered_map<K, V>` — hash table

Average O(1), but order isn't deterministic. Choose this when ordering is irrelevant and you want speed. Be aware of pathological hash collisions.

```cpp
#include <unordered_map>
std::unordered_map<std::string, int> counts;
counts["foo"]++;
counts["bar"] += 3;
```

For custom keys, provide a hash:

```cpp
struct Point { int x, y; };
struct PointHash {
    std::size_t operator()(const Point& p) const noexcept {
        return std::hash<int>{}(p.x) ^ (std::hash<int>{}(p.y) << 1);
    }
};
struct PointEq { bool operator()(const Point& a, const Point& b) const { return a.x==b.x && a.y==b.y; } };

std::unordered_map<Point, int, PointHash, PointEq> grid;
```

### `set` / `multiset` / `unordered_set` / `multimap` / `unordered_multimap`

`set` is `map` with no value (just keys). `multi*` allow duplicate keys.

---

## 41. Container Adapters

Adapters wrap an underlying container and expose a restricted interface.

```cpp
#include <stack>
#include <queue>

std::stack<int> s;            // LIFO; backed by std::deque by default
s.push(1); s.push(2); s.top(); s.pop();

std::queue<int> q;            // FIFO
q.push(1); q.push(2); q.front(); q.pop();

std::priority_queue<int> pq;   // max-heap by default
pq.push(3); pq.push(1); pq.push(2);
pq.top();   // 3

// Min-heap:
std::priority_queue<int, std::vector<int>, std::greater<int>> minpq;
```

---

## 42. Iterators & Iterator Categories

An iterator generalizes a pointer. STL algorithms are written against iterator categories, not specific containers.

| Category | Capabilities | Example container |
|----------|--------------|-------------------|
| Input | Read once, forward | `std::istream_iterator` |
| Output | Write once, forward | `std::back_insert_iterator` |
| Forward | Multiple passes, forward only | `std::forward_list` |
| Bidirectional | Forward + backward | `std::list`, `std::map` |
| Random access | Jumps in O(1) | `std::vector`, `std::deque`, raw arrays |
| Contiguous (C++17) | Random access + contiguous storage | `std::vector`, `std::array`, `std::string` |

```cpp
std::vector<int> v = {3, 1, 4, 1, 5, 9, 2, 6};

for (auto it = v.begin(); it != v.end(); ++it) std::cout << *it << ' ';
for (auto it = v.rbegin(); it != v.rend(); ++it) std::cout << *it << ' ';     // reverse

// Half-open range: [begin, end)
auto distance = std::distance(v.begin(), v.end());                              // 8
auto next     = std::next(v.begin(), 3);                                         // 4th elem
auto prev     = std::prev(v.end());
```

### Iterator invalidation

A trap that catches everyone:
- `vector::push_back` may reallocate → invalidates *all* iterators/pointers/references.
- `vector::erase` invalidates iterators at and after the erase point.
- `map::insert/erase` invalidates only the erased iterator (much friendlier).
- `unordered_map::insert` may rehash → invalidates iterators (but not pointers/references to elements).

Read the iterator-invalidation table on cppreference for any container before mutating during iteration.

---

## 43. Algorithms — "No Raw Loops"

`<algorithm>` is the engine of expressive C++. Most algorithms take a range `[first, last)` and (optionally) a predicate.

```cpp
#include <algorithm>
#include <vector>
#include <numeric>

std::vector<int> v = {3, 1, 4, 1, 5, 9, 2, 6, 5};

std::sort(v.begin(), v.end());                                  // 1 1 2 3 4 5 5 6 9
auto it = std::find(v.begin(), v.end(), 5);                      // points to first 5
auto cnt = std::count_if(v.begin(), v.end(),
                          [](int x){ return x % 2 == 0; });      // 3 evens
auto sum = std::accumulate(v.begin(), v.end(), 0);                // 36
bool any = std::any_of(v.begin(), v.end(),
                        [](int x){ return x > 7; });              // true

std::transform(v.begin(), v.end(), v.begin(),
                [](int x){ return x * x; });                       // square in place

v.erase(std::remove(v.begin(), v.end(), 5), v.end());             // erase-remove idiom
// C++20: std::erase(v, 5) does the same in one call
```

### Categorizing what's available

- **Non-modifying:** `find`, `find_if`, `count`, `count_if`, `any_of`, `all_of`, `none_of`, `mismatch`, `equal`, `is_sorted`, `binary_search`, `lower_bound`, `upper_bound`.
- **Modifying:** `copy`, `copy_if`, `move`, `transform`, `replace`, `replace_if`, `fill`, `generate`, `remove`, `remove_if`, `unique`, `reverse`, `rotate`, `shuffle`.
- **Sorting:** `sort`, `stable_sort`, `partial_sort`, `nth_element`, `partition`.
- **Numeric:** `accumulate`, `inner_product`, `partial_sum`, `adjacent_difference`, `iota`, `reduce` (C++17, parallelizable).
- **Heap:** `make_heap`, `push_heap`, `pop_heap`, `sort_heap`.
- **Set ops on sorted ranges:** `set_union`, `set_intersection`, `set_difference`.

### C++17 parallel algorithms

Pass an execution policy as the first argument:

```cpp
#include <execution>
std::sort(std::execution::par, v.begin(), v.end());                // parallel sort
auto s = std::reduce(std::execution::par_unseq, v.begin(), v.end()); // SIMD + threads
```

Caveats: requires linking against TBB (Linux/macOS) and disciplined element-access patterns.

---

## 44. Lambdas & Closures

A lambda is an unnamed function object — a *closure*. The compiler synthesizes a struct with `operator()`.

```cpp
auto add = [](int a, int b) { return a + b; };
std::cout << add(2, 3) << '\n';
```

### Capture clause

```cpp
int x = 10, y = 20;

auto by_value     = [x, y]()     { return x + y; };
auto by_ref       = [&x, &y]()   { x++; y++; };
auto all_by_value = [=]()        { return x + y; };
auto all_by_ref   = [&]()        { x++; y++; };
auto mixed        = [x, &y]()    { y += x; };
```

`[=]` and `[&]` capture *only* what's used in the body. Name explicit captures whenever possible — easier to reason about lifetime.

### `mutable` lambdas

By-value captures are `const` inside the body. `mutable` lifts that:

```cpp
auto counter = [n = 0]() mutable { return ++n; };
counter();   // 1
counter();   // 2
```

### Init-capture (C++14)

```cpp
auto p = std::make_unique<int>(42);
auto f = [q = std::move(p)]() { return *q; };   // move into lambda
```

### Generic lambdas (C++14) and template lambdas (C++20)

```cpp
auto print_any = [](const auto& x)         { std::cout << x << '\n'; };
auto pair_diff = []<typename T>(T a, T b)  { return a - b; };
```

### Returning a lambda

Lambdas have unique unutterable types. To store one with type-erasure use `std::function`; to return one, use `auto`:

```cpp
auto make_adder(int n) {
    return [n](int x) { return x + n; };
}

auto add5 = make_adder(5);
add5(3);   // 8
```

---

## 45. Function Objects, `std::function`, `std::bind`

Anything callable with `()` is a "callable" — function pointers, function objects (functors), lambdas, member function pointers.

### `std::function` — type-erased callable wrapper

```cpp
#include <functional>

std::function<int(int, int)> op;

op = [](int a, int b) { return a + b; };           // lambda
std::cout << op(2, 3) << '\n';                      // 5

int multiply(int a, int b) { return a * b; }
op = multiply;                                       // function pointer
std::cout << op(2, 3) << '\n';                      // 6
```

`std::function` allocates dynamically for non-trivial captures and incurs an indirect call. In hot paths, consider passing a template parameter or a `std::function_ref`-style alternative instead.

### `std::bind` (mostly superseded by lambdas)

```cpp
auto add = [](int a, int b) { return a + b; };
auto add5 = std::bind(add, 5, std::placeholders::_1);
add5(3);   // 8

// Lambda equivalent (preferred):
auto add5_lambda = [](int x) { return 5 + x; };
```

Modern advice: prefer lambdas. They're clearer, faster (no placeholder bookkeeping), and play better with overloading.

---


# Part VI — Modern C++ Features

## 46. Structured Bindings & `if`/`switch` with Init

### Structured bindings (C++17)

Unpack tuples, pairs, arrays, and aggregate structs into named variables.

```cpp
#include <map>
#include <tuple>

std::map<std::string, int> ages = {{"alice",30},{"bob",25}};
for (const auto& [name, age] : ages) {
    std::cout << name << " is " << age << '\n';
}

std::tuple<int, double, std::string> t{1, 2.5, "hi"};
auto [i, d, s] = t;

struct Point { int x, y; };
Point p{3, 4};
auto& [px, py] = p;        // references; can modify p
px = 10;
```

### `if` / `switch` with init (C++17)

```cpp
if (auto it = m.find(key); it != m.end()) {
    use(it->second);
}                                                   // it goes out of scope here

switch (auto c = next_char(); c) {
    case 'q': /* quit */ break;
    case 'h': /* help */ break;
}
```

Pairs especially well with mutex locking:

```cpp
if (std::lock_guard lock(mtx); state.ready()) {     // lock held throughout if
    state.process();
}                                                   // lock released here
```

---

## 47. `std::optional`

`std::optional<T>` represents a value that may or may not be present — without nullable pointers, sentinel values, or out-parameters.

```cpp
#include <optional>
#include <string>

std::optional<int> parse_int(const std::string& s) {
    try   { return std::stoi(s); }
    catch (...) { return std::nullopt; }
}

if (auto x = parse_int("42"); x) {
    std::cout << *x << '\n';                        // 42
} else {
    std::cout << "parse failed\n";
}

int v = parse_int("oops").value_or(-1);             // -1
```

**Idiomatic uses:**
- Return type for fallible computations that don't carry an error reason.
- Lazy initialization for class members.
- "Nullable" function parameters.

For functions where you also want a *reason* for failure, see `std::expected` next.

---

## 48. `std::string_view` & `std::span`

Both are *non-owning views* — pointer + length that don't allocate or copy. They're zero-cost reference parameters for read-only access.

### `std::string_view` (C++17)

```cpp
#include <string_view>
#include <string>

void log(std::string_view sv) {                     // accepts string, char*, char[]
    std::cout << "[" << sv.size() << "] " << sv << '\n';
}

log("literal");
std::string s = "owned";  log(s);
char buf[] = "buffer";    log(buf);
```

**Caveat:** a `string_view` is a *view* — its referent must outlive the view. Returning a `string_view` to a temporary or local string is a use-after-free.

```cpp
std::string_view bad() {
    std::string s = "oops";
    return s;                                        // ❌ dangling
}
```

### `std::span<T>` (C++20)

The same idea for any contiguous range of `T` — vectors, arrays, raw buffers.

```cpp
#include <span>

void hex_dump(std::span<const std::byte> bytes) {
    for (auto b : bytes) std::cout << std::hex << std::to_integer<int>(b) << ' ';
}
```

For protocol/serialization code, `std::span<const std::byte>` (read) and `std::span<std::byte>` (write) are the right currency for "a region of bytes I don't own."

---

## 49. `std::expected` (C++23)

A `std::expected<T, E>` holds *either* a value of type `T` (success) *or* an error of type `E` — like Rust's `Result`.

```cpp
#include <expected>
#include <string>

enum class ParseError { Empty, NotANumber };

std::expected<int, ParseError> parse(const std::string& s) {
    if (s.empty())                                  return std::unexpected(ParseError::Empty);
    try { return std::stoi(s); }
    catch (...)                                     return std::unexpected(ParseError::NotANumber);
}

auto r = parse("42");
if (r) std::cout << *r;
else   std::cout << "error\n";
```

This finally gives C++ a first-class, exception-free error-handling story for value-semantic code.

---

## 50. Ranges (C++20)

The Ranges library treats containers, views, and adaptors as composable pipelines.

```cpp
#include <ranges>
#include <vector>
#include <iostream>

int main() {
    std::vector<int> v = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};

    auto result = v
                | std::views::filter([](int x){ return x % 2 == 0; })
                | std::views::transform([](int x){ return x * x; })
                | std::views::take(3);

    for (int x : result) std::cout << x << ' ';     // 4 16 36
}
```

Views are lazy — no intermediate vector is created. Each element is computed on demand as you iterate.

**Common views:** `views::filter`, `views::transform`, `views::take`, `views::drop`, `views::reverse`, `views::iota`, `views::join`, `views::split`, `views::zip` (C++23), `views::enumerate` (C++23).

Ranges-based algorithms also accept ranges directly:

```cpp
std::ranges::sort(v);                               // no need for v.begin(), v.end()
auto it = std::ranges::find(v, 42);
```

---

## 51. Modules (C++20)

Modules are a long-overdue replacement for the textual `#include` model. They compile once, expose only what's exported, and dramatically reduce compile times for large projects.

**Exporter (math.cppm or math.ixx):**
```cpp
export module math;

export int add(int a, int b) { return a + b; }
int internal_helper() { return 42; }                // not exported
```

**Importer:**
```cpp
import math;
import std;                                          // C++23 std module

int main() {
    std::cout << add(2, 3) << '\n';
}
```

Toolchain support is still maturing; check your compiler's documentation. GCC 14+, Clang 17+, MSVC 19.30+ are reasonable starting points in 2025.

---

## 52. Coroutines (C++20)

Coroutines are functions that can suspend and later resume — the basis for cooperative concurrency, generators, and `async/await`-style code.

A function is a coroutine if its body contains `co_await`, `co_yield`, or `co_return`.

```cpp
#include <coroutine>
#include <iostream>

// Minimal generator scaffolding (the standard library's <generator> in C++23 is preferred)
template <typename T>
struct Generator {
    struct promise_type {
        T current;
        Generator get_return_object() { return Generator{this}; }
        std::suspend_always initial_suspend()              { return {}; }
        std::suspend_always final_suspend() noexcept       { return {}; }
        std::suspend_always yield_value(T v) { current = v; return {}; }
        void return_void() {}
        void unhandled_exception() { std::terminate(); }
    };
    using handle = std::coroutine_handle<promise_type>;
    handle h;
    Generator(promise_type* p) : h(handle::from_promise(*p)) {}
    ~Generator() { if (h) h.destroy(); }
    bool next() { h.resume(); return !h.done(); }
    T value() const { return h.promise().current; }
};

Generator<int> counter(int start, int end) {
    for (int i = start; i < end; ++i) co_yield i;
}

int main() {
    auto g = counter(1, 4);
    while (g.next()) std::cout << g.value() << ' ';   // 1 2 3
}
```

Coroutines have a steep "machinery" curve. In C++23 use `std::generator` for ergonomic generators; for I/O, lean on libraries like `cppcoro` or framework-specific schedulers.

---

## 53. Three-way Comparison `<=>`

The spaceship operator returns a comparison category and lets the compiler synthesize all six relational operators in one stroke.

```cpp
#include <compare>

struct Point {
    int x, y;
    auto operator<=>(const Point&) const = default;
};

Point p{1,2}, q{1,3};
bool less   = (p < q);                              // synthesized
bool eq     = (p == q);                             // also synthesized
auto result = (p <=> q);                            // strong_ordering
```

Three category types:
- `std::strong_ordering` — equal values are substitutable in all contexts.
- `std::weak_ordering` — equal but not substitutable (e.g., case-insensitive strings).
- `std::partial_ordering` — some pairs are unordered (e.g., `NaN < x` is false for all x).

Choose the strongest category your type honestly satisfies.

---

# Part VII — Practical Topics

## 54. Exception Handling

```cpp
#include <stdexcept>
#include <iostream>

int divide(int a, int b) {
    if (b == 0) throw std::invalid_argument("division by zero");
    return a / b;
}

int main() {
    try {
        std::cout << divide(10, 0);
    } catch (const std::invalid_argument& e) {
        std::cerr << "bad arg: " << e.what() << '\n';
    } catch (const std::exception& e) {
        std::cerr << "exception: " << e.what() << '\n';
    } catch (...) {
        std::cerr << "unknown\n";
    }
}
```

### Standard exceptions hierarchy (in `<stdexcept>` and elsewhere)

- `std::exception` — base
  - `std::runtime_error` — happens at runtime (e.g., `std::system_error`, `std::range_error`)
  - `std::logic_error` — programmer errors (`std::invalid_argument`, `std::out_of_range`, `std::domain_error`)
  - `std::bad_alloc`, `std::bad_cast`, `std::bad_typeid`, `std::bad_variant_access`, …

### Exception safety guarantees

When designing your own functions, target one of these:
- **No-throw** — never throws (mark `noexcept`). Required for destructors and move ops if you want STL containers to use them efficiently.
- **Strong guarantee** — if it throws, state is unchanged (commit-or-rollback).
- **Basic guarantee** — invariants preserved, no leaks, but state may have changed.
- **No guarantee** — to be avoided.

### Where exceptions are not allowed

Many systems-programming environments (kernels, hard real-time, certain embedded platforms) compile with `-fno-exceptions`. There, error codes, `std::expected`, and `std::optional` carry the freight.

---

## 55. File I/O Streams

`<fstream>` provides RAII file handles.

```cpp
#include <fstream>
#include <string>
#include <iostream>

void write_file(const std::string& path) {
    std::ofstream out(path);                        // opens; throws nothing by default
    if (!out) throw std::runtime_error("open failed");
    out << "hello\n" << 42 << '\n';
}                                                   // closed by destructor

void read_file(const std::string& path) {
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        std::cout << line << '\n';
    }
}
```

### Binary I/O

```cpp
#include <fstream>

struct Header { std::uint32_t magic; std::uint16_t version; };

void save(const Header& h, const std::string& path) {
    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char*>(&h), sizeof(h));
}

Header load(const std::string& path) {
    Header h;
    std::ifstream f(path, std::ios::binary);
    f.read(reinterpret_cast<char*>(&h), sizeof(h));
    return h;
}
```

For protocol work be careful about padding, alignment, and endianness — `reinterpret_cast` of a struct works only if you control the layout (`#pragma pack`, `__attribute__((packed))`, or explicit per-field serialization).

### `<filesystem>` (C++17)

```cpp
#include <filesystem>
namespace fs = std::filesystem;

for (auto& entry : fs::recursive_directory_iterator("/tmp")) {
    if (entry.is_regular_file())
        std::cout << entry.path() << ' ' << entry.file_size() << '\n';
}
```

---

## 56. Concurrency: Threads, Mutexes, Atomics

### `std::thread` and `std::jthread`

```cpp
#include <thread>
#include <iostream>

void worker(int id) { std::cout << "worker " << id << '\n'; }

int main() {
    std::thread t1(worker, 1);
    std::jthread t2(worker, 2);                     // C++20: auto-joins on destruction
    t1.join();                                       // must join or detach
}
```

Always `join()` or `detach()` a `std::thread` before destruction (or use `std::jthread`, which joins automatically and supports cooperative cancellation via `std::stop_token`).

### Mutexes — RAII locking

```cpp
#include <mutex>
#include <thread>
#include <vector>

std::mutex mtx;
int counter = 0;

void inc(int n) {
    for (int i = 0; i < n; ++i) {
        std::lock_guard lk(mtx);                    // CTAD; locks on construction
        ++counter;                                  // critical section
    }                                                // unlocks on destruction
}
```

Use cases:
- `std::lock_guard` — simplest, scope-bound.
- `std::unique_lock` — flexible (can unlock/relock, transfer ownership).
- `std::shared_mutex` (C++17) — reader/writer lock.
- `std::scoped_lock` (C++17) — locks multiple mutexes deadlock-free.

### Condition variables

```cpp
#include <condition_variable>
#include <queue>

std::mutex              mtx;
std::condition_variable cv;
std::queue<int>         q;
bool                    done = false;

void producer() {
    for (int i = 0; i < 10; ++i) {
        { std::lock_guard lk(mtx); q.push(i); }
        cv.notify_one();
    }
    { std::lock_guard lk(mtx); done = true; }
    cv.notify_all();
}

void consumer() {
    while (true) {
        std::unique_lock lk(mtx);
        cv.wait(lk, []{ return !q.empty() || done; });
        while (!q.empty()) { auto v = q.front(); q.pop(); /* use v */ }
        if (done) break;
    }
}
```

### `std::atomic`

For lock-free operations on simple types:

```cpp
#include <atomic>
#include <thread>

std::atomic<int> counter{0};

void inc(int n) { for (int i = 0; i < n; ++i) ++counter; }   // race-free
```

Memory orderings (`memory_order_relaxed`, `acquire`, `release`, `acq_rel`, `seq_cst`) are advanced — for most code, the default `seq_cst` is fine. Lock-free programming is its own discipline; if you're not sure, take a lock.

### `std::async` and `std::future`

```cpp
#include <future>

auto f = std::async(std::launch::async, []{
    return heavy_compute();
});

// ... do other work ...

auto result = f.get();                              // blocks until ready
```

C++20 added `std::jthread`, `std::stop_token`, and barriers/latches; C++23 added `std::generator`. The concurrency story keeps improving.

---

## 57. Command-Line Arguments

```cpp
#include <iostream>
#include <span>
#include <string_view>

int main(int argc, char* argv[]) {
    std::span<char*> args(argv, argc);              // safer view

    std::cout << "program: " << args[0] << '\n';
    for (std::size_t i = 1; i < args.size(); ++i) {
        std::string_view a = args[i];
        std::cout << "arg " << i << ": " << a << '\n';
    }
}
```

For non-trivial CLI parsing, reach for a library: `CLI11`, `cxxopts`, or `argparse`.

---

## 58. Header vs Implementation Files

```
mymath.hpp
mymath.cpp
main.cpp
```

```cpp
// mymath.hpp
#pragma once                                        // or #ifndef/#define guard

namespace mm {
    int  add(int a, int b);                          // declaration
    inline int square(int x) { return x*x; }         // inline allows definition in header
}
```

```cpp
// mymath.cpp
#include "mymath.hpp"

namespace mm {
    int add(int a, int b) { return a + b; }          // definition
}
```

```cpp
// main.cpp
#include "mymath.hpp"
#include <iostream>

int main() { std::cout << mm::add(2, 3) << '\n'; }
```

**Rules:**
- Templates and `inline` functions go in headers (definitions need to be visible at instantiation).
- Non-`inline` non-template definitions go in `.cpp` (or you'll violate ODR).
- Use `#include "..."` for project headers, `#include <...>` for system / library headers.
- **Never** include a `.cpp` — that's how you get linker errors and pain.

`#pragma once` is non-standard but supported by every mainstream compiler; classic include guards still work fine:

```cpp
#ifndef MM_MATH_HPP
#define MM_MATH_HPP
// ...
#endif
```

---

## 59. Performance, Cache, and the Systems Mindset

C++ exists because speed and predictability matter. A few principles that pay dividends in systems and networking code:

**1. Cache locality wins.** A `std::vector<Foo>` traversed sequentially is dramatically faster than `std::list<Foo>` — even with O(N) insert in the middle.

**2. Avoid unnecessary heap allocations.** Each `new`/`delete` is roughly hundreds of cycles plus contention with other allocators. Reuse buffers; reserve up front.

```cpp
std::vector<int> v;
v.reserve(N);                                       // one allocation, not log2(N)
for (int i = 0; i < N; ++i) v.push_back(i);
```

**3. Prefer move over copy** for non-trivial types. `noexcept` your moves so containers will use them.

**4. Prefer pass-by-value for small types**, `const&` for big ones, `T&&` only where you'll consume.

**5. Profile, don't guess.** `perf`, `vtune`, `callgrind`, `cachegrind` exist for a reason. Compiler explorer ([godbolt.org](https://godbolt.org)) is your friend for inspecting codegen.

**6. Devirtualize hot paths.** If runtime polymorphism isn't strictly needed, switch to templates, CRTP, or `std::variant` + `std::visit`.

**7. Beware false sharing** in concurrent code. Pad atomic counters to a cache line if multiple threads write to neighboring fields.

```cpp
struct alignas(std::hardware_destructive_interference_size) Counter {
    std::atomic<int> n{0};
};
```

**8. Don't fear `noexcept`.** Marking honest non-throwing functions enables move-into-vector and other optimizations.

**9. Understand strict-aliasing.** Reading an object through an unrelated pointer type is UB. Use `std::memcpy` for type-punning, or `std::bit_cast` (C++20).

**10. Sanitizers are nearly free in CI.** ASan, UBSan, TSan catch real bugs. Run them.

---

## 60. Idioms, Pitfalls & Best Practices Cheat Sheet

### Idioms to internalize

| Idiom | What it is | When to use |
|-------|------------|-------------|
| RAII | Tie resource to object lifetime | Always |
| Rule of 0 | Don't write special members | Compose existing RAII types |
| Rule of 5 | If you write one, write all | When you must own a raw resource |
| Copy-and-swap | Exception-safe `operator=` | When implementing the rule of 5 |
| PIMPL | Hide implementation behind opaque pointer | Library ABI stability |
| CRTP | Compile-time polymorphism | Performance-critical hierarchies |
| Type erasure | Erase concrete type behind a virtual interface | `std::function`, `std::any` |
| SFINAE / `if constexpr` / Concepts | Constrain templates | Generic libraries |

### Pitfalls to recognize

- **Slicing** — copying a derived object into a base-class value loses the derived part.
- **Iterator invalidation** — modifying a container during iteration.
- **Returning references to locals** — dangling.
- **Forgotten virtual destructor** — leaks via base pointer.
- **Implicit narrowing conversions** — `int → short`, etc. Use brace-init `{}` to disable.
- **Macro pitfalls** — `#define MAX(a,b) ((a)<(b)?(b):(a))` — evaluates args twice; prefer `constexpr` or templates.
- **Comparing signed/unsigned** — `for (int i = 0; i < v.size(); ++i)` warns; use `std::size_t` or `i != v.size()`.
- **Returning `std::move(local)`** — disables NRVO.
- **Uninitialized variables** — `int x;` is indeterminate. Use `int x{};` or `int x = 0;`.
- **Throw in destructor** — destructors should be `noexcept`. Throwing during stack unwinding calls `std::terminate`.

### Style guidelines (echoing the C++ Core Guidelines)

- Initialize variables; prefer `T x{...}` initialization.
- Use `auto` where the type is obvious or unhelpful to spell.
- Prefer `enum class` to plain `enum`.
- Prefer `nullptr` to `NULL`/`0`.
- Prefer `using` aliases to `typedef`.
- Use `override` and `final` consistently.
- Declare member functions `const` when they don't modify state.
- Mark single-arg constructors `explicit`.
- Make destructors of polymorphic bases `virtual`.
- Mark moves and `swap` `noexcept`.
- Prefer free non-friend non-member functions where possible.
- Keep functions short and focused; `main()` should orchestrate, not compute.

### Tools that pay for themselves

- **Compiler warnings** — `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wnon-virtual-dtor`.
- **Sanitizers** — `-fsanitize=address,undefined,thread,leak`.
- **Static analysis** — clang-tidy, cppcheck, PVS-Studio.
- **Formatters** — clang-format with a project style.
- **Build systems** — CMake (de facto standard); Bazel/Meson if you have reasons.
- **Package managers** — Conan, vcpkg.
- **Documentation** — Doxygen comments + a generated site.

---

# Closing Notes

C++ rewards understanding it deeply rather than learning by surface imitation. The themes that recur in Mike Shah's series — RAII, value semantics, ownership, zero-cost abstractions, the interplay between language and memory — are exactly the themes that distinguish robust C++ from fragile C++.

A reasonable progression after this guide:
1. Re-watch the Mike Shah videos with this guide open; try every code example yourself.
2. Read **Scott Meyers — Effective Modern C++** (covers C++11/14 deeply).
3. Skim the **C++ Core Guidelines** ([github.com/isocpp/CppCoreGuidelines](https://github.com/isocpp/CppCoreGuidelines)).
4. Bookmark **cppreference.com** — the only definitive language and library reference.
5. Build something nontrivial: an event loop, a packet parser, a tiny database — the kind of project that forces you to confront real ownership, lifetime, and concurrency questions.

When stuck on subtle behavior, check the standard. When stuck on wording, check cppreference. When stuck on practice, write the code and run it under ASan and UBSan.

Good luck — and write fewer raw `new`s.
