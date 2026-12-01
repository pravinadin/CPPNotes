# Module 11 · Design, Idioms & API Engineering

> **Trainer's framing:** the kernel has a stable **user-space ABI** and a deliberately *unstable* internal API.
> Library C++ has the same tension: a header is a contract, and every private member in it is a recompile (or an
> ABI break) for every client. This module covers the idioms that keep interfaces small and stable, and the
> design patterns as they look in **modern** C++ (often a lambda, a `variant` or a template rather than a class hierarchy).

## Learning objectives

- [ ] Use **pImpl** to hide implementation and keep the ABI stable; know its costs (an allocation, an indirection)
- [ ] Design APIs with `struct Options`, `[[nodiscard]]`, strong types and ownership in the signature
- [ ] Apply the GoF patterns idiomatically: Strategy (lambda/concept), Observer (RAII registration), Visitor (`std::variant`), Factory (`unique_ptr`), Command (undo stacks)
- [ ] Prefer composition and data-oriented design (ECS) when inheritance hierarchies grow

## Reading order

| # | Note | Focus |
|---|------|-------|
| 1 | [The pImpl idiom](01-pimpl.md) | compile firewall, ABI stability |
| 2 | [API design: pImpl & `struct Options`](02-api-design.md) | |

### Design patterns guide

[§1 What is a Design Pattern?](../../reference/design-patterns-guide.md#1-what-is-a-design-pattern) · [§2 The Three Families](../../reference/design-patterns-guide.md#2-the-three-families) · [§4 The Toolkit](../../reference/design-patterns-guide.md#4-the-toolkit) · [§6 Trade-off Vocabulary](../../reference/design-patterns-guide.md#6-trade-off-vocabulary) · [§7 Singleton](../../reference/design-patterns-guide.md#7-singleton) · [§9 Factory Method](../../reference/design-patterns-guide.md#9-factory-method) · [§11 Extensible Factory](../../reference/design-patterns-guide.md#11-extensible-factory) · [§13 Strategy](../../reference/design-patterns-guide.md#13-strategy) · [§15 Command](../../reference/design-patterns-guide.md#15-command) · [§16 Command — Undo/Redo](../../reference/design-patterns-guide.md#16-command--undoredo) · [§19 Observer — Naive First Implementation](../../reference/design-patterns-guide.md#19-observer--naive-first-implementation) · [§21 Observer — RAII Registration](../../reference/design-patterns-guide.md#21-observer--raii-registration) · [§24 Visitor — Introduction](../../reference/design-patterns-guide.md#24-visitor--introduction) · [§27 Visitor — `std::variant` + `std::visit`](../../reference/design-patterns-guide.md#27-visitor--stdvariant--stdvisit) · [§28 Flyweight](../../reference/design-patterns-guide.md#28-flyweight) · [§31 Component Pattern — Composition Over Inheritance](../../reference/design-patterns-guide.md#31-component-pattern--composition-over-inheritance) · [§33 Component — Data-Oriented Design and ECS](../../reference/design-patterns-guide.md#33-component--data-oriented-design-and-ecs) · [§34 Cross-Pattern Cheat Sheet](../../reference/design-patterns-guide.md#34-cross-pattern-cheat-sheet) · [§35 Modern C++ Features That Replace Patterns](../../reference/design-patterns-guide.md#35-modern-c-features-that-replace-patterns) · [§36 Code Review Red Flags](../../reference/design-patterns-guide.md#36-code-review-red-flags) · [§38 A 60-Day Study Plan](../../reference/design-patterns-guide.md#38-a-60-day-study-plan)

Also in the main guide: [§67 PIMPL — Pointer to Implementation; API Design](../../reference/modern-cpp-guide.md#67-pimpl--pointer-to-implementation-api-design)

## More material

- **Modern C++ Study Guide (single-file course):** [§28 PIMPL Idiom](../../reference/modern-cpp-study-guide.md#28-pimpl-idiom) · [§59 Performance, Cache, and the Systems Mindset](../../reference/modern-cpp-study-guide.md#59-performance-cache-and-the-systems-mindset) · [§60 Idioms, Pitfalls & Best Practices Cheat Sheet](../../reference/modern-cpp-study-guide.md#60-idioms-pitfalls--best-practices-cheat-sheet)
- **Senior Interview & Design Companion (go deeper):** [Part VII: Senior Interview Question Bank](../../reference/senior-cpp-interview-design-companion.md#part-vii--senior-interview-question-bank)

## Kernel / systems lens

- **pImpl ≈ opaque handles.** `struct sock;` forward-declared in a header, with internals only in `.c` files, is the C version. The kernel's user-space ABI rule ("don't break user space") is the strict form of what pImpl gives a shared library.
- **Strategy = ops tables** (`tcp_congestion_ops` is a textbook Strategy: cubic, bbr, reno, selected at run time).
- **Observer = notifier chains** (`register_netdevice_notifier`). The C++ RAII registration in the patterns guide is the version where you can't forget to unregister.
- **Flyweight / interning:** shared immutable data, as with the kernel's `struct cred` sharing.
- **Component / ECS:** structure-of-arrays, the same reason the networking stack batches packets for the i-cache and d-cache.

## Lab: a pImpl'd routing-table library

[`exercises/11-design/`](../../exercises/11-design/)

- [`include/rib.hpp`](../../exercises/11-design/include/rib.hpp) is the **public header**: no `<unordered_map>`, no private data, just `struct Impl;`.
- [`src/rib.cpp`](../../exercises/11-design/src/rib.cpp) is the implementation (built as a static library).
- [`test_rib.cpp`](../../exercises/11-design/test_rib.cpp) is a client that uses designated initializers for `rib::Options`.

Tasks:
1. Explain why `~Table()` and the move operations must be **defined in the .cpp** (try `= default` in the header and read the error about the incomplete type).
2. Change `Impl` to use a `std::map` instead. Which files recompile? (Use `cmake --build build -v`.)
3. Add a field to `Options` without breaking existing callers (keep the defaults).

Stretch: build `rib` as a shared library and use `abidiff` (libabigail) to show that changing `Impl` doesn't change the ABI, while adding a virtual function to `Table` would.

## Self-check

<details><summary>1. Why does <code>std::unique_ptr&lt;Impl&gt;</code> with an incomplete <code>Impl</code> need an out-of-line destructor?</summary>

`unique_ptr`'s deleter calls `delete` on an `Impl*`, which needs the complete type. An implicitly defined destructor in the header would instantiate it where `Impl` is incomplete.
</details>

<details><summary>2. Name a pattern that modern C++ often replaces with a language or library feature.</summary>

Visitor → `std::variant` + `std::visit`; Strategy → a lambda or a concept-constrained template parameter; Command → `std::function` / `std::move_only_function`; Singleton → a function-local static (and usually: don't).
</details>

**🎓 End of the core curriculum.** Next: see the capstone ideas in [ROADMAP.md](../../ROADMAP.md#capstone-projects).
