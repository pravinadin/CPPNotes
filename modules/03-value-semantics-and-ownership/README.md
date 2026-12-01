# Module 03 · Value Semantics, Move & Ownership

> **Trainer's framing:** this is **the** C++ module. In kernel C, ownership lives in comments and code review
> ("caller must kfree", "takes a reference"). In C++, ownership is **in the type**: `unique_ptr` *is* the owner,
> a `const T&` *borrows*, and moving *transfers*. Get this module right and leaks and double frees become compile errors.

## Learning objectives

- [ ] Explain when the compiler calls the copy constructor and copy assignment, and write a correct deep copy
- [ ] State the **Rule of 0 / 3 / 5**, and default to Rule of 0
- [ ] Classify expressions as lvalue, prvalue or xvalue; explain what `std::move` actually does (a cast)
- [ ] Write `noexcept` move operations and explain why `std::vector` cares
- [ ] Apply **RAII** to any resource: memory, fds, locks, mappings
- [ ] Choose between `unique_ptr`, `shared_ptr`, `weak_ptr` and a raw observer pointer, and express ownership in function signatures

## Reading order

| # | Note | Focus |
|---|------|-------|
| 1 | [Copy constructor & copy assignment](01-copy-constructor-and-assignment.md) | shallow vs deep |
| 2 | [Rule of three](02-rule-of-three.md) | copy-and-swap ✚ *trainer's expansion* |
| 3 | [Avoiding copies](03-avoiding-copies.md) | `= delete`, `const&` ✚ *trainer's expansion* |
| 4 | [lvalues & rvalues](04-lvalues-and-rvalues.md) | |
| 5 | [Value categories in depth](05-value-categories-in-depth.md) | `&&`, overloading on value category |
| 6 | [`std::move`](06-std-move.md) | it's a cast; moved-from state |
| 7 | [Rule of five](07-rule-of-five.md) | move constructor and move assignment |
| 8 | [RAII](08-raii.md) | the core C++ idiom |
| 9 | [`std::unique_ptr`](09-unique-ptr.md) | custom deleters ✚ *trainer's expansion* |
| 10 | [`std::shared_ptr`](10-shared-ptr.md) | control block, thread safety |
| 11 | [`std::weak_ptr`](11-weak-ptr.md) | breaking cycles, observers |

### Deep dive in the reference guide

[§42 Copy Constructor and Copy Assignment (Deep vs Shallow)](../../reference/modern-cpp-guide.md#42-copy-constructor-and-copy-assignment-deep-vs-shallow) · [§43 Rule of 3 (and the Law of the Big Two)](../../reference/modern-cpp-guide.md#43-rule-of-3-and-the-law-of-the-big-two) · [§44 Avoiding Copies: `=delete`, Pass by Reference](../../reference/modern-cpp-guide.md#44-avoiding-copies-delete-pass-by-reference) · [§48 Rule of 5](../../reference/modern-cpp-guide.md#48-rule-of-5) · [§27 lvalues, rvalues, and References](../../reference/modern-cpp-guide.md#27-lvalues-rvalues-and-references) · [§28 `std::move`](../../reference/modern-cpp-guide.md#28-stdmove) · [§34 Perfect Forwarding / Universal References](../../reference/modern-cpp-guide.md#34-perfect-forwarding--universal-references) · [§29 `std::unique_ptr` (and Custom Deleters)](../../reference/modern-cpp-guide.md#29-stdunique_ptr-and-custom-deleters) · [§30 `std::shared_ptr`](../../reference/modern-cpp-guide.md#30-stdshared_ptr) · [§31 `std::weak_ptr`](../../reference/modern-cpp-guide.md#31-stdweak_ptr) · [§32 RAII](../../reference/modern-cpp-guide.md#32-raii)

## Kernel / systems lens

| Kernel C | C++ |
|---|---|
| `kmalloc` / `kfree` pairs reviewed by hand | `std::make_unique` and a destructor; no `free` call to forget |
| `goto err_free_x;` unwind ladders | RAII: destructors run in reverse order on *every* exit path, exceptions included |
| `struct kref` + `kref_put(&k, release)` | `std::shared_ptr` (atomic refcount; the deleter is the "release" function) |
| `get_device()` / `put_device()` | copying a `shared_ptr` / letting it go out of scope |
| A non-owning pointer documented as "borrowed" | `T&`, `T*`, `std::span`, `std::string_view` |
| `__free(kfree)` / `DEFINE_FREE` (`linux/cleanup.h`, 6.5+) | `std::unique_ptr` with a custom deleter |
| `guard(mutex)(&lock)` (`cleanup.h`) | `std::scoped_lock lk{m};` |

## Lab: `UniqueFd`, `PacketBuffer`, a neighbor table

[`exercises/03-ownership/lab.cpp`](../../exercises/03-ownership/lab.cpp)

1. **`UniqueFd`**: a move-only owner of a POSIX fd. No double close, no leak, `release()`/`reset()` like `unique_ptr`. Prove the fd is closed exactly once.
2. **`PacketBuffer`**: implement all five special members by hand. Using an allocation counter, **prove** that moves don't allocate and that `std::vector<PacketBuffer>` moves on reallocation (which needs `noexcept`).
3. **Neighbor ↔ interface**: model the back-pointer with `weak_ptr` and show that everything is freed.

Stretch: rewrite `PacketBuffer` with `std::unique_ptr<std::byte[]>` and delete every special member you wrote (Rule of 0). Which ones does the compiler now generate, and which are deleted?

## Self-check

<details><summary>1. After <code>auto b = std::move(a);</code> where <code>a</code> is a <code>std::string</code>, what can you do with <code>a</code>?</summary>

It's in a "valid but unspecified" state. You may destroy it, assign to it, or call functions without preconditions (`clear()`, `size()`). Don't assume it's empty.
</details>

<details><summary>2. Why should a move constructor be <code>noexcept</code>?</summary>

`std::vector` reallocation uses `std::move_if_noexcept`. If the move might throw, it copies to keep the strong exception guarantee. A throwing (or merely unmarked) move turns every regrowth into copies.
</details>

<details><summary>3. A factory returns a raw <code>new</code>-ed pointer. What should its signature be?</summary>

`std::unique_ptr<T> make_x(...)`. It can always be converted to a `shared_ptr` later; the reverse is impossible.
</details>

**Next:** [Module 04 · Inheritance & Runtime Polymorphism](../04-inheritance-and-polymorphism/README.md)
