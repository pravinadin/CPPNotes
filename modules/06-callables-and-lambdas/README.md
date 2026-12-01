# Module 06 · Callables & Lambdas

> **Trainer's framing:** kernel code passes behaviour around as function pointers plus a `void *data` cookie
> (`timer_setup`, `INIT_WORK`, `request_irq`). C++ merges the two: a **lambda** *is* the function plus its captured
> data, type-safe and usually inlined. The catch is lifetime: a capture by reference is a dangling pointer waiting to happen.

## Learning objectives

- [ ] Declare and pass function pointers; alias them with `using`
- [ ] Write functors (stateful function objects) and say why algorithms inline them and not function pointers
- [ ] Write lambdas with every capture form: `[]`, `[=]`, `[&]`, `[x]`, `[&x]`, init-capture `[p = std::move(p)]`, `[this]`, `[*this]`
- [ ] Choose between a template parameter (zero overhead), `std::function` (type-erased, may allocate) and `std::function_ref` (C++26)/`std::move_only_function` (C++23)
- [ ] Avoid dangling captures in asynchronous callbacks (timers, threads, completion handlers)

## Reading order

| # | Note | Focus |
|---|------|-------|
| 1 | [Function pointers & `std::function`](01-function-pointers.md) | |
| 2 | [Functors](02-functors.md) | function objects with state |
| 3 | [Lambdas 1: closures](03-lambdas-closures.md) | what the compiler generates |
| 4 | [Lambdas 2: captures](04-lambdas-captures.md) | |
| 5 | [Lambdas 3: capturing `this`](05-lambdas-capturing-this.md) | `[this]` vs `[*this]` |

### Deep dive in the reference guide

[§19 Function Pointers, `typedef`, `std::function`](../../reference/modern-cpp-guide.md#19-function-pointers-typedef-stdfunction) · [§20 Functors — Function Objects with State](../../reference/modern-cpp-guide.md#20-functors--function-objects-with-state) · [§90 Lambdas Part 1 — Closures](../../reference/modern-cpp-guide.md#90-lambdas-part-1--closures) · [§91 Lambdas Part 2 — The Capture](../../reference/modern-cpp-guide.md#91-lambdas-part-2--the-capture) · [§92 Lambdas Part 3 — Capturing `this`](../../reference/modern-cpp-guide.md#92-lambdas-part-3--capturing-this)

## More material

- **Modern C++ Study Guide (single-file course):** [§44 Lambdas & Closures](../../reference/modern-cpp-study-guide.md#44-lambdas--closures) · [§45 Function Objects, `std::function`, `std::bind`](../../reference/modern-cpp-study-guide.md#45-function-objects-stdfunction-stdbind)

## Kernel / systems lens

- `timer_setup(&t, cb, 0)` + `from_timer(priv, t, timer)` ≈ a lambda capturing `priv`. The C version recovers the context with `container_of`; the lambda simply has it.
- A captureless lambda **converts to a plain function pointer**, so you can pass it to C APIs (`qsort`, `pthread_create` via a trampoline, `signal`).
- `std::function` may heap-allocate for large captures, and every call is an indirect call. For hot paths take the callable as a template parameter (or a concept-constrained `auto`).
- Asynchronous callback + `[this]` is the user-space version of **a timer firing after `kfree(priv)`**. The kernel answer is `del_timer_sync()` before free; the C++ answer is to capture a `weak_ptr` and `lock()` it, or to cancel in the destructor.

## Lab: a timer wheel

[`exercises/06-callables/lab.cpp`](../../exercises/06-callables/lab.cpp)

1. Build `TimerWheel::schedule(tick, std::function<void()>)` and `advance_to(tick)`. Callbacks may reschedule themselves.
2. Schedule a plain function, a functor, a lambda capturing by reference, and an init-capture that moves a string.
3. Make `Session::arm_keepalive` safe when the session dies while a timer is pending (`weak_from_this`).
4. Show that a captureless lambda converts to `void(*)()` and that `sizeof` of an empty closure is 1.

Stretch: replace `std::function` with `std::move_only_function` (C++23) and schedule a callback that owns a `std::unique_ptr`.

## Self-check

<details><summary>1. What's wrong with <code>return [&amp;]{ return x; };</code> where <code>x</code> is a local?</summary>

The closure outlives `x`: calling it reads a dangling reference. Capture by value.
</details>

<details><summary>2. Inside a member function, does <code>[=]</code> copy the object?</summary>

No. It captures `this` (the pointer) implicitly, which C++20 deprecates. Members are reached through `this`, so they dangle if the object dies. Use `[*this]` for a copy, or be explicit with `[this]`.
</details>

**Next:** [Module 07 · Templates & Generic Programming](../07-templates-and-generic-programming/README.md)
