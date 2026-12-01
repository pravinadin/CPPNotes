# Module 02 · Classes & the Object Model

> **Trainer's framing:** a class is a C `struct` plus **invariants enforced by the compiler**: constructors
> establish them, `private` protects them, `const` documents who may change them, and destructors release
> what the object owns. This module is about building small **value types** that are impossible to misuse.

## Learning objectives

- [ ] Write constructors that establish invariants: member initializer lists, in-class defaults, delegating constructors
- [ ] Know the initialization forms: default, value, `{}` (list), `()`, aggregate, designated (C++20), and pick `{}` by default
- [ ] Use `explicit` to stop accidental conversions
- [ ] Write const-correct member functions, and know when `mutable` is legitimate (caches, mutexes)
- [ ] Use `static` members, nested types, `friend`, and operator overloading (including `operator<=>`) idiomatically

## Reading order

| # | Note | Focus |
|---|------|-------|
| 1 | [Class introduction](01-class-introduction.md) | class vs struct, access |
| 2 | [Default constructor & destructor](02-default-constructor-destructor.md) | object lifetime |
| 3 | [`struct` vs `class`](03-structs.md) | aggregates, POD |
| 4 | [Member initializer lists](04-member-initializer-lists.md) | **initialization order = declaration order** |
| 5 | [In-class initializers](05-in-class-initializers.md) | default member values |
| 6 | [Delegating constructors](06-delegating-constructors.md) | one constructor that does the real work |
| 7 | [Value initialization](07-value-initialization.md) | `T{}` zeroes; `T t;` may not |
| 8 | [`{}` vs `()` initialization](08-brace-initialization.md) | narrowing, the `initializer_list` trap |
| 9 | [`explicit` constructors](09-explicit-constructors.md) | no surprise conversions |
| 10 | [The `this` pointer](10-this-pointer.md) | |
| 11 | [`const` correctness](11-const-correctness.md) | const member functions |
| 12 | [`mutable`](12-mutable.md) | logical vs bitwise const |
| 13 | [Static members](13-static-members.md) | `inline static` (C++17) |
| 14 | [Nested classes](14-nested-classes.md) | |
| 15 | [`friend` functions](15-friend-functions.md) | hidden friends |
| 16 | [Operator overloading](16-operator-overloading.md) | canonical forms, `<=>` |

### Deep dive in the reference guide

[§40 Class Introduction](../../reference/modern-cpp-guide.md#40-class-introduction) · [§41 Default Constructor & Default Destructor](../../reference/modern-cpp-guide.md#41-default-constructor--default-destructor) · [§45 Operator Overloading](../../reference/modern-cpp-guide.md#45-operator-overloading) · [§46 Member Initializer Lists](../../reference/modern-cpp-guide.md#46-member-initializer-lists) · [§47 `struct`s in C++](../../reference/modern-cpp-guide.md#47-structs-in-c) · [§49 `friend` Functions (and Why to Avoid)](../../reference/modern-cpp-guide.md#49-friend-functions-and-why-to-avoid) · [§50 `explicit` Constructors and List Initialization](../../reference/modern-cpp-guide.md#50-explicit-constructors-and-list-initialization) · [§59 `const` Correctness for Member Functions](../../reference/modern-cpp-guide.md#59-const-correctness-for-member-functions) · [§60 `{}` vs `()` and `std::initializer_list`](../../reference/modern-cpp-guide.md#60--vs--and-stdinitializer_list) · [§63 Value Initialization / Zero-Initialization of Members](../../reference/modern-cpp-guide.md#63-value-initialization--zero-initialization-of-members) · [§64 In-Class Initializer](../../reference/modern-cpp-guide.md#64-in-class-initializer) · [§65 Delegating Constructors](../../reference/modern-cpp-guide.md#65-delegating-constructors) · [§68 The `this` Keyword](../../reference/modern-cpp-guide.md#68-the-this-keyword) · [§69 Static Member Variables and Functions](../../reference/modern-cpp-guide.md#69-static-member-variables-and-functions) · [§70 Nested Classes](../../reference/modern-cpp-guide.md#70-nested-classes) · [§71 `mutable` Keyword + the M&M Rule](../../reference/modern-cpp-guide.md#71-mutable-keyword--the-mm-rule) · [§72 Conversion Operators](../../reference/modern-cpp-guide.md#72-conversion-operators)

## More material

- **Playlist example code:** [`Vector.cpp`](../../exercises/playlist-examples/Vector.cpp) (see the [examples index](../../exercises/playlist-examples/README.md) for trainer's notes)
- **Modern C++ Study Guide (single-file course):** [§20 `class` vs `struct` & Encapsulation](../../reference/modern-cpp-study-guide.md#20-class-vs-struct--encapsulation) · [§21 Constructors, Destructors, Member Initializer Lists](../../reference/modern-cpp-study-guide.md#21-constructors-destructors-member-initializer-lists) · [§23 Operator Overloading](../../reference/modern-cpp-study-guide.md#23-operator-overloading) · [§53 Three-way Comparison `<=>`](../../reference/modern-cpp-study-guide.md#53-three-way-comparison-)
- **C++ Summary (quick recap):** [3. C++ Classes and Object-Oriented Programming (OOP)](../../reference/cpp-summary.md#3-c-classes-and-object-oriented-programming-oop)

## Kernel / systems lens

- A C++ `struct` with only data members and no virtual functions is **standard-layout**, with the same memory layout as the C struct. You can pass it to C APIs, `memcpy` it, and `mmap` it.
- Member functions are ordinary functions with a hidden first parameter `this`: `dev->open()` is roughly `NetDevice_open(dev)`. Non-virtual member functions add **no** per-object space.
- Initialization order follows **declaration order**, not the order in the initializer list. It's the same trap as in a C designated initializer that reads another field. `-Wreorder` warns about it.
- `const` member functions are **contracts the compiler checks**, much stronger than a kernel comment saying "caller must not modify".

## Lab: an `Ipv4` / `Prefix` value type

[`exercises/02-object-model/lab.cpp`](../../exercises/02-object-model/lab.cpp)

Build `Ipv4` (an address) and `Prefix` (address/len) so that:
1. `Ipv4 ip = 0x0A000001;` **doesn't compile**, while `Ipv4{10,0,0,1}` and `Ipv4::parse("10.0.0.1")` do.
2. `parse` returns `std::optional<Ipv4>` and rejects `256.1.1.1`, `1.2.3`, and `1.2.3.4.5`.
3. Comparisons come from one defaulted `operator<=>`.
4. A `Prefix` **can't hold host bits** (the constructor normalises `10.1.2.3/8` to `10.0.0.0/8`).
5. **Everything is `constexpr`** and checked with `static_assert`.

Stretch: add `Ipv6` and a `std::formatter<Ipv4>` specialization so that `std::format("{}", ip)` works.

## Self-check

<details><summary>1. <code>std::vector&lt;int&gt; v(3, 5);</code> vs <code>std::vector&lt;int&gt; v{3, 5};</code></summary>

Three fives vs the two elements {3, 5}. Braces prefer an `initializer_list` constructor when one exists.
</details>

<details><summary>2. Members are declared <code>int a; int b;</code> and the constructor is <code>: b{1}, a{b}</code>. What's <code>a</code>?</summary>

Indeterminate: `a` is initialised first (declaration order) from the not-yet-initialised `b`. Compile with `-Wall` to get the `-Wreorder` warning.
</details>

<details><summary>3. When is <code>mutable</code> appropriate?</summary>

For state that isn't part of the object's *logical* value: a cache, a lazily computed hash, a `std::mutex` that guards the object inside `const` member functions.
</details>

**Next:** [Module 03 · Value Semantics, Move & Ownership](../03-value-semantics-and-ownership/README.md)
