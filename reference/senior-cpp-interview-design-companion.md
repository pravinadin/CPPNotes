# C++ Senior Interview & Software Design Companion

> **Origin:** imported verbatim from `Senior_Cpp_Interview_Design_Companion.md` in the claude.ai "CPP" project. The only edit is one fixed table-of-contents anchor (§6).

> **Audience.** Experienced C++ developers preparing for senior/staff interviews and engineers working on production systems where the language's edges actually bite. This document assumes you already know syntax and standard idioms — it goes after the *why*, the ABI, and the failure modes.
>
> **Scope.** Topics follow the table of contents of the companion *Modern C++ Study Guide (Playlist Edition)*, but each chapter trades breadth for depth. Where that guide says "use `std::shared_ptr` for shared ownership," this one explains the control-block layout, atomic instruction count on common platforms, why `make_shared` halves allocations, and the ABI consequences of changing a class's deleter type.
>
> **Construction.** Built across multiple turns. Each chapter contains: (1) a tight concept refresher, (2) **Under the Hood** — what the compiler emits and why, (3) **Interview Questions** — common senior-level prompts with detailed answers, (4) **Production Patterns** — how the topic shows up in real systems work (with bias toward networking, routing, and high-throughput data planes, since that's the reader's domain), (5) **Pitfalls** — the surprises.
>
> **Code targets** `g++ -std=c++23 -Wall -Wextra -Wpedantic`. References to "the standard" mean ISO/IEC 14882:2024 (C++23) unless otherwise noted. Where ABI matters, the discussion follows the **Itanium C++ ABI** (used by GCC, Clang, and Intel on Linux/macOS); MSVC differs in concrete layouts but the conceptual content is identical.

---

## Table of Contents

**Part I — Object Model, Value Categories, and Move**
1. [Value Categories: lvalue, prvalue, xvalue](#1-value-categories)
2. [Object Lifetime and Storage Duration](#2-object-lifetime-and-storage-duration)
3. [Copy Elision: RVO, NRVO, Mandatory Elision](#3-copy-elision)
4. [Move Semantics in Depth](#4-move-semantics-in-depth)
5. [Forwarding References and Perfect Forwarding](#5-forwarding-references)
6. [The Strict Aliasing Rule](#6-the-strict-aliasing-rule)

**Part II — The Special Member Functions and Exception Safety**
7. The Six Special Members and Compiler Synthesis
8. Rule of 0 / 3 / 5 in Practice
9. Exception Safety: basic, strong, nothrow
10. RAII Edge Cases — Failed Construction, Throwing Destructors

**Part III — Smart Pointer Internals**
11. `unique_ptr` Internals — `sizeof`, EBO, Custom Deleters
12. `shared_ptr` Internals — Control Block, Atomic Ops, `allocate_shared`
13. `weak_ptr` and `enable_shared_from_this`

**Part IV — Polymorphism Internals**
14. The vtable: Itanium ABI Layout
15. Multiple Inheritance and Object Layout
16. Virtual Inheritance: vbtable, Cost, Layout
17. Devirtualization and CRTP
18. Type Erasure: Implementing `std::function`-like

**Part V — Templates and Metaprogramming**
19. Two-Phase Name Lookup
20. SFINAE and the Detection Idiom
21. Concepts in Production
22. Variadic Templates, Packs, Fold Expressions
23. Tag Dispatch and Policy Classes

**Part VI — Concurrency at Depth**
24. The C++ Memory Model
25. Memory Orderings — When to Use Each
26. CAS, ABA, and Lock-Free Stacks
27. SPSC and MPMC Queue Design
28. False Sharing and Cache-Line Padding
29. Reader-Writer Patterns: `shared_mutex`, RCU, Hazard Pointers
30. `std::thread` and `std::jthread` Internals
31. Mutex Types, the Futex, and Priority Inversion
32. Lock Guards and Deadlock Prevention
33. Condition Variables in Depth
34. Futures, Promises, and `std::async` — Internals
35. C++20 Synchronization Primitives — `latch`, `barrier`, Semaphores
36. Coroutines — `co_await`, Promise Types, Awaitables
37. Race Detection — TSan, Helgrind, and Production Patterns

**Part VII — Senior Interview Question Bank**
38. 50+ Q&A Across Memory, Polymorphism, Templates, Concurrency

**Deferred to follow-up revisions:** Build/link/ABI internals (ODR, inline, COMDAT, name mangling, symbol visibility, dynamic init order); STL container internals (`vector` growth, `string` SBO strategies, hash-map collision handling); allocator design; senders/receivers (P2300); `constexpr`/`consteval`/`constinit` deep dive; lambdas as closure types; `std::variant`/`optional`/`expected` internals; PIMPL and ABI stability; ranges and `std::format`/`std::print`; advanced design patterns.

---

# Part I — Object Model, Value Categories, and Move

## 1. Value Categories
*(Deep treatment of *Modern Cpp Study Guide* §27)*

Every C++ expression has a **type** and a **value category**. The category determines which references can bind to the expression, when copies vs. moves are selected, and whether copy elision can apply. Senior interviews almost always probe this; it's the foundation under move semantics, perfect forwarding, and copy elision.

### The taxonomy

C++17 settled on three primary categories with two unions:

```
            expression
              /     \
          glvalue   rvalue
           / \       / \
       lvalue xvalue  prvalue
```

- **glvalue** — *generalized lvalue*. Has identity (refers to a definite object/function). Subdivides into:
  - **lvalue** — has identity, not implicitly movable. Named variables, function references, the result of `*p` for a pointer.
  - **xvalue** — *expiring value*. Has identity, may be moved from. Result of `std::move(x)`, a function returning `T&&`, member access on an xvalue.
- **rvalue** — may be moved from. Subdivides into:
  - **prvalue** — *pure rvalue*. No identity. Literal `42`, the result of `f()` where `f` returns `T` by value, the value of `T()` or `T{args...}`.
  - **xvalue** (also rvalue).

Two derived properties:
- **Has identity (i)?** glvalues yes, prvalues no.
- **Can move (m)?** rvalues (xvalue ∪ prvalue) yes, lvalues no.

| Category | Identity | Movable | Examples |
|----------|----------|---------|----------|
| lvalue   | yes      | no      | `x`, `obj.member`, `*p`, `arr[i]`, function names |
| xvalue   | yes      | yes     | `std::move(x)`, `f()` where `f` returns `T&&`, `obj.member` when `obj` is an xvalue |
| prvalue  | no       | yes     | `42`, `nullptr`, `T()`, `f()` where `f` returns `T` by value |

### Reference binding

This is what value categories really determine:

| | Binds to lvalue | Binds to xvalue | Binds to prvalue |
|---|---|---|---|
| `T&`        | ✅ | ❌ | ❌ |
| `const T&`  | ✅ | ✅ | ✅ (lifetime extended) |
| `T&&`       | ❌ | ✅ | ✅ (materialized first) |
| `const T&&` | ❌ | ✅ | ✅ (rare; used in some library cases) |

```cpp
int x = 0;
int&  lr  = x;              // OK — lvalue ref binds to lvalue
int&& rr  = 42;              // OK — rvalue ref binds to prvalue
int&& rr2 = std::move(x);    // OK — std::move(x) is an xvalue
// int& bad = 42;            // ERROR — non-const lvalue ref can't bind to prvalue
const int& cr = 42;          // OK — const lvalue ref binds to prvalue (lifetime extended)
```

### Under the Hood

Before C++17, prvalues were **temporaries** that materialized eagerly into objects with addresses. This forced the compiler to generate copy/move constructors when prvalues "flowed through" code, even though the standard's "as-if" rule allowed elision. C++17 inverted the model: a prvalue is a *pure value* that **does not** materialize until it must — at which point it produces a temporary object (an xvalue). The standard names this the **temporary materialization conversion**.

Concretely, `T x = make_T();` does not:
1. Construct a temporary `T` from `make_T()`'s return.
2. Copy/move that temporary into `x`.

It directly initializes `x` from the prvalue. There is no temporary, no copy, no move — even when both copy and move are deleted:

```cpp
struct M {
    M() = default;
    M(const M&) = delete;
    M(M&&)      = delete;
};

M make() { return M{}; }     // prvalue
M x = make();                 // OK in C++17+ — mandatory elision
```

This is a consequence of the value-category model, not a peephole optimization.

### Interview Questions

**Q: Walk me through the value category of every subexpression in `f(std::move(g().h))`.** *(Common at staff interviews.)*

Assume `g()` returns `T` by value and `h` is a non-static data member of `T`.
- `g()` — **prvalue** (function returning by value).
- `g().h` — member access on a prvalue forces **temporary materialization**: `g()`'s prvalue becomes an xvalue (a temporary `T`), and `.h` on an xvalue is itself an **xvalue**.
- `std::move(g().h)` — `std::move` is `static_cast<T&&>`; its result is an **xvalue**.
- The argument to `f` is therefore an xvalue. If `f` has both `f(const T&)` and `f(T&&)` overloads, the rvalue-ref one wins.

**Q: Why does `auto&& x = expr;` always work?**

Because `auto&&` (and `T&&` in template parameter position) is a **forwarding reference**, not an rvalue reference. Its category is determined by `expr`:
- If `expr` is an lvalue, `auto&&` collapses to `T&` (lvalue reference).
- If `expr` is an rvalue (xvalue or prvalue), `auto&&` is `T&&`.

This makes `auto&&` the safe default in range-`for` over things that may yield references or values:

```cpp
for (auto&& elem : range) { ... }   // works whether range yields T, T&, T&&
```

**Q: When does `const T&` bind to a temporary, and what's the lifetime?**

A `const T&` (or `T&&`) bound to a prvalue **at variable initialization** extends the temporary's lifetime to the reference's. Critically, this extension is **subject to limits**:

```cpp
const std::string& s = std::string("hi");          // s alive until enclosing scope ends
const std::string& t = std::string("hi") + "x";   // t alive until enclosing scope ends — concatenation result is the prvalue

// SUBTLE: extension does NOT transitively cover subobjects of vanished temporaries
const std::string& bad = std::vector<std::string>{"a","b"}[0];   // DANGLES
```

The vector temporary dies at the end of the full expression; the reference subexpression result (`[0]`) is what gets life-extended, but it points into the dead vector. **C++26 fixes this for range-`for`** (P2718R0), but in C++23 you must be careful.

**Q: Is the result of `++i` an lvalue or rvalue? What about `i++`?**

`++i` is an **lvalue** — it returns a reference to the modified object. You can take its address: `&++i` is legal.

`i++` is a **prvalue** — it returns the old value as a temporary. You cannot take its address: `&i++` is ill-formed.

This is why `int* p = &++i;` works but `int* p = &i++;` doesn't, and is one reason `++i` is the canonical iterator advance.

**Q: Materialize the formal definition: when does a prvalue "become" an xvalue?**

When **temporary materialization conversion** is applied, which happens in these contexts (paraphrased from [class.temporary]):
- Binding a reference to a prvalue.
- Member access (`.`, `.*`) on a prvalue.
- Subscripting a prvalue array.
- A prvalue used as a discarded-value expression.
- Several other narrow cases (covered in [conv.rval] and [class.temporary]).

The materialization creates a temporary object whose lifetime is normally the enclosing full expression — unless reference-binding extends it.

### Production Patterns

Knowing categories is essential for:

1. **Forwarding wrappers** — see Chapter 5. Without category preservation, every wrapper either copies or breaks rvalue handling.
2. **Designing overload sets** — `vector::push_back(const T&)` vs `push_back(T&&)`. The former handles named locals you want to keep; the latter handles temporaries and `std::move(x)`. `emplace_back` template-forwards to skip both copies.
3. **Hot-path parameter design** — for a packet processor, the difference between `void process(Packet)` (forces copy or move per call) and `void process(const Packet&)` (no copy, no ownership transfer) is the cost of one allocation per packet. Get it wrong and a 10 Gb/s line drops to 1 Gb/s.
4. **Avoiding accidental moves from named locals** — if you `return std::move(x);` you've not just disabled NRVO; in some recursive cases you've also moved from a name you'd have liked to use again.

### Pitfalls

- **`std::move(x)` doesn't move; it casts.** The actual move only happens if `x`'s rvalue-ref overload is then selected by overload resolution.
- **A named rvalue-ref parameter is an lvalue inside the function.**
  ```cpp
  void f(std::string&& s) {
      g(s);             // copies! s is an lvalue named s, regardless of how it was bound
      g(std::move(s));  // moves
  }
  ```
- **Don't `return std::move(local)`** from a function returning by value. It defeats NRVO. The compiler will already implicitly move on return (P0527, since C++11) for non-volatile locals.
- **`const T&&` is rare but legal.** Library uses it for some const-correctness shenanigans; you almost never need it.
- **Prvalues no longer materialize early (since C++17)** — but old compilers and old guides will tell you otherwise. If you read about "the lifetime of the temporary returned from `f()`" without context, double-check whether the discussion is pre- or post-C++17.

---

## 2. Object Lifetime and Storage Duration

A C++ object has both a **storage duration** (how long the *memory* exists) and a **lifetime** (when *use* is well-defined). They're related but distinct, and senior questions probe both.

### Storage durations

| Duration | Triggered by | Destroyed |
|----------|--------------|-----------|
| **automatic** | local non-`static` variable | scope exit, in reverse declaration order |
| **static** | namespace scope, `static` local, `static` member | program end (or never on `_exit`/`abort`) |
| **thread** | `thread_local` | thread end, in reverse construction order |
| **dynamic** | `new`, `new[]`, allocator | matching `delete` / dealloc |

Every variable has exactly one storage duration. Lifetime is a property of the *object* — separate from where its memory lives.

### Lifetime

An object's lifetime begins after its constructor completes and ends when its destructor begins. Use of the object outside this window is **undefined behavior**. Two crucial corollaries:

1. **During the constructor body, the dynamic type of `*this` is the currently-constructing class**, not the most-derived type. Calling a virtual function from a base constructor dispatches to the *base*'s implementation. Same in destructors. This is one of the most-asked C++ questions and trips up engineers who think of construction as "C++ classes the most-derived way down."

2. **A subobject's lifetime is inside its enclosing object's lifetime.** If `A` contains a `B` member, `B`'s ctor runs *during* `A`'s ctor (after the open-brace, before the body). `B`'s dtor runs during `A`'s dtor (after the body, before unwinding bases).

```cpp
struct B {
    B() { std::puts("B ctor"); f(); }   // virtual call here dispatches to B::f
    virtual void f() { std::puts("B::f"); }
    virtual ~B() = default;
};

struct D : B {
    void f() override { std::puts("D::f"); }
    int x = 42;
};

int main() { D d; }
// Output: "B ctor"  "B::f"   — not D::f!
```

The Itanium ABI implements this by **mutating the vptr** during construction: on entry to `B`'s ctor, `*this`'s vptr is set to point at `B`'s vtable; on entry to `D`'s ctor, it's updated to `D`'s vtable. Destruction reverses this.

### Initialization variants

C++ has nominally **eight** named forms of initialization. The five that matter daily:

| Form | Syntax | Behavior |
|------|--------|----------|
| **default** | `T x;` | Trivial scalars left **indeterminate** (UB to read); class types call default ctor |
| **value** | `T x{};` or `T()` | Scalars zero-initialized; class types: default-ctor or zero-init depending on type |
| **direct** | `T x(args...);` or `T x{args...};` | Picks matching constructor |
| **copy** | `T x = expr;` | Picks copy/move ctor or conversion (no `explicit` ctors considered) |
| **list** | `T x{args...};` | Brace; prefers `initializer_list` ctor; **forbids narrowing** |

**Key pitfall:** `T x;` and `T x{};` differ for scalar types and aggregates. Get into the habit of always writing `T x{};`.

```cpp
int   a;        // indeterminate — UB to read
int   b{};      // zero
int   c = 0;    // zero (copy-init)

struct P { int x; int y; };
P p1;           // x and y indeterminate
P p2{};         // x = 0, y = 0
P p3{1};        // x = 1, y = 0
P p4{1, 2};     // x = 1, y = 2
```

### Magic statics

Function-local `static` initialization is **thread-safe since C++11** (sometimes called "magic statics"). The compiler emits a guard variable plus an acquire/release dance:

```cpp
int& counter() {
    static int n = init();
    return ++n;
}
```

Lowers to (Itanium ABI, simplified):
```asm
counter:
    mov     al, [guard]            ; acquire load
    test    al, al
    jne     .initialized
    call    __cxa_guard_acquire    ; cmpxchg the guard; only one thread proceeds
    test    eax, eax
    je      .initialized
    call    init
    mov     [n], eax
    call    __cxa_guard_release    ; release store of the guard
.initialized:
    lea     rax, [n]
    add     dword [rax], 1
    ret
```

The fast path after first init is one byte load and a branch — typically <5 cycles. This is why function-local statics are the canonical C++11+ singleton pattern.

### Under the Hood

- **Stack objects:** `sub rsp, N` to allocate; destructors compiled to inline code at scope exit. The compiler tracks an "exception-handling region" so destructors run during stack unwinding too.
- **Heap objects:** `new T(args)` lowers to `operator new` call → ctor → returns. `delete p` lowers to `if (p) { ~T(); operator delete(p); }`.
- **Static objects:** Two passes. **Static initialization** (zero-init or constant-init) runs first, before any user code. **Dynamic initialization** of remaining globals runs in unspecified inter-TU order during program startup, before `main`. Each TU registers its initializers via `__libc_csu_init` or equivalent.
- **Thread-local:** Allocated in a TLS slot. Access via `mov %fs:offset, %rax` on x86-64 Linux for "initial-exec" model (main executable). For dynamically-loaded DSOs it's slower — `__tls_get_addr` call. AI/ML frameworks that frequently spawn worker threads see this as a real cost; pre-allocate buffers at thread spawn rather than per-iteration.

### Interview Questions

**Q: What's the static initialization order fiasco and how do you avoid it?**

Across translation units, the order of **dynamic initialization** for namespace-scope globals is unspecified. If TU A's global depends on TU B's global, you might run A's init before B's, reading an uninitialized object.

Three mitigations:

1. **Function-local statics (Meyers singleton):**
   ```cpp
   Logger& logger() {
       static Logger instance;
       return instance;
   }
   ```
   Initialization happens on first use; thread-safe; deterministic.

2. **`constinit` (C++20)** to force static (compile-time) initialization:
   ```cpp
   constinit Config kConfig{/* compile-time-evaluable args */};
   ```
   No dynamic init, no order issue. But the type and args must be `constexpr`-friendly.

3. **Avoid global state with non-trivial constructors entirely.** Best mitigation: don't have these problems in the first place.

**Q: Why is calling a virtual function from a constructor "broken"?**

It's not broken — it does what the language says, which is to dispatch to *this class's* override, not the most-derived. The "brokenness" is the mismatch with developer intuition. Reasoning: at the time `B`'s ctor runs, `D`'s subobject hasn't been constructed yet. Dispatching to `D::f` could read uninitialized `D` members. The language's choice prevents that.

The Itanium ABI achieves this by mutating the vptr during construction. You can verify this in the assembly: each ctor begins with a store of the relevant vtable pointer to `*this`'s vptr slot.

**Q: When does `~T()` run for a `static` local?**

When the program exits cleanly via `return` from `main` or `std::exit`. It does **not** run if the program ends via `_exit`, `abort`, or termination from an uncaught exception (the latter calls `terminate` which doesn't unwind by default).

If you have static locals holding resources whose cleanup matters (file handles, locks held), and there's any chance the program will be force-killed, you can't rely on the destructor.

**Q: Show me an example where `T x;` differs from `T x{};`.**

```cpp
struct P { int a; double b; };

P p1;       // a, b indeterminate — reading is UB
P p2{};     // a = 0, b = 0.0

int  i;     // indeterminate
int  j{};   // 0
```

For class types with a user-provided default constructor, both forms call that constructor and produce the same result. The difference matters for trivially-default-constructible types (scalars, aggregates with no user ctors).

**Q: What's `thread_local`'s cost compared to a regular global?**

Depends on the access model:
- **Initial-exec / local-exec** (used for the main executable): one `mov` with FS/GS-relative addressing. ~1 cycle. Free essentially.
- **General-dynamic** (used for dynamically-loaded shared libraries): function call to `__tls_get_addr`. Tens of cycles, plus a small amount of contention if many threads first-touch the TLS at once.

For a hot loop in a plug-in or dlopen'd library, `thread_local` access can dominate. The fix is usually to read the TLS once, cache it in a local, and operate on the local.

### Production Patterns

For systems software:

1. **Defensive zero-init by default.** `T x{};` is essentially free for scalars; it eliminates a class of UB bugs.
2. **Function-local statics for cached singletons.** Logger, configuration cache, monotonic counters. Free thread safety from the compiler.
3. **`constinit` for anything that must exist before user threads start.** Pre-allocated lock-free ring buffers shared across threads, where the buffer must be initialized before any thread can touch it.
4. **Avoid `thread_local` in hot paths in shared libraries.** Read once, cache in a local register.
5. **Be wary of `static T t = expensive();` in inner loops.** The first-call cost is not amortized if the loop spins up and tears down many threads (the guard is per-statement, not per-thread, so this is mostly a one-time cost — but the *cost itself* can be large).

---

## 3. Copy Elision

Copy elision lets the compiler omit copy/move constructions when a temporary would otherwise be created. Some elision is **mandatory** since C++17; some is **optional but ubiquitous**.

### Mandatory elision (C++17+)

In two situations the language **requires** elision:

1. **Initialization of an object from a prvalue of the same type:**
   ```cpp
   T x = T(args...);    // exactly one T constructed; no copy/move at all
   T y(T(args...));     // same
   T z{T(args...)};     // same
   ```

2. **Returning a prvalue from a function:**
   ```cpp
   T make() { return T(args...); }
   T x = make();        // exactly one T; no temporary, no move
   ```

Combined with the new prvalue model (Chapter 1), this means:

```cpp
struct M {
    M() = default;
    M(const M&) = delete;
    M(M&&)      = delete;
};

M make() { return M{}; }
M x = make();           // OK in C++17+ — no copy or move ever needed
```

Pre-C++17 this was ill-formed because the standard considered the move ctor needed even if elided.

### Optional elision: NRVO

**Named Return Value Optimization** — eliding the move/copy when returning a *named local* — is allowed but not mandated. Compilers do it when:
- The returned object's type matches the function's return type (no conversion needed).
- All `return` statements in the function return the same named local variable.
- The named local is **not a function parameter**.
- The local is automatic-storage (not `static`).

```cpp
T make() {
    T x;
    // ... possibly modify x, with no early returns of different objects ...
    return x;     // NRVO candidate
}
```

NRVO is **defeated** by:
- Returning different locals on different paths.
- Returning a parameter (the standard explicitly excludes this).
- Wrapping in `std::move`: `return std::move(x);` — `std::move(x)` is an xvalue, not a prvalue, and not eligible for the elision rules.
- Returning by reference (no elision needed there anyway).
- Returning a different type (a conversion is required).
- Mutating the variable's type via `static_cast` etc.

GCC and Clang do NRVO in nearly all eligible cases at `-O1`+. MSVC has historically been weaker; check your specific case.

### Implicit move on return (since C++11)

Even when NRVO isn't applied (e.g., function has multiple returns of different locals), the standard mandates **implicit move** when returning a non-volatile automatic local of class type:

```cpp
T make(bool flag) {
    T a, b;
    return flag ? a : b;     // not NRVO-able; but a and b are still moved (not copied)
}
```

C++20 even strengthened this for the `throw` case: `throw x;` where `x` is a local treats `x` as an rvalue.

### Under the Hood

With NRVO (or mandatory elision), the caller passes a hidden first parameter — the address of where the result should go ("return slot"). The callee constructs the object directly into that memory. Schematically:

```
caller:                       make:
  alloc T x on stack            entry: %rdi = &caller's x
  call make(&x)                 construct T into [%rdi]
  use x                         return
```

You can see this clearly in compiler output: an NRVO'd return is often a single `ret`, no `mov` of the result anywhere.

The Itanium ABI codifies this in §3.1.4: "Non-trivial classes" (classes whose copy/move/dtor isn't trivial) are returned via a hidden pointer parameter. This is why a function returning `std::vector<int>` is, at the ABI level, equivalent to `void make(std::vector<int>* return_slot)`.

### Interview Questions

**Q: Walk through the difference between RVO, NRVO, and "implicit move on return."**

- **RVO** (Return Value Optimization) — eliding an unnamed return: `return T(args);`. **Mandatory** since C++17.
- **NRVO** (Named RVO) — eliding when returning a named local. **Optional**; compilers do it when they can. Not mandated.
- **Implicit move on return** — when no elision applies, the standard treats the return-expression as an rvalue if it's a non-volatile automatic local, so the move ctor is selected over the copy ctor.

These three together mean: in modern C++, returning a class type by value is essentially free in nearly all cases. The "always return by value" advice that would have been horrifying in C++03 is correct in C++17+.

**Q: Why is `return std::move(x);` an antipattern in a function returning `T` by value?**

Two reasons:

1. **Disables NRVO.** `std::move(x)` is an xvalue, not a prvalue or a named-local return. The elision rules don't apply to xvalues.

2. **Redundant when NRVO doesn't apply.** Even if the compiler can't do NRVO (multiple returns, etc.), the implicit-move-on-return rule (since C++11) already makes `return x;` move. Adding `std::move` doesn't do more.

The result is that `return std::move(x);` is at best redundant and at worst a pessimization.

**Exception:** If the return type is a *base class* of `x`'s type, the implicit move doesn't apply because the types differ. In that narrow case, explicit `std::move` is correct:

```cpp
struct Base { Base(Base&&); };
struct Derived : Base {};

Base make_base() {
    Derived d;
    return std::move(d);   // OK — implicit move doesn't fire because Derived != Base
}
```

**Q: What does this print?**
```cpp
struct T {
    T()        { std::puts("ctor"); }
    T(const T&){ std::puts("copy"); }
    T(T&&)     { std::puts("move"); }
};

T make_unnamed() { return T{}; }
T make_named()   { T x; return x; }

int main() {
    T a = make_unnamed();    // [1]
    T b = make_named();      // [2]
}
```

- `[1]` C++17+: prints "ctor" only. Mandatory elision; one `T` ever constructed.
- `[2]` C++17+ with NRVO: prints "ctor" only. Without NRVO (compiler choice): "ctor" then "move" (the implicit-move-on-return rule applies since `x` is a non-volatile automatic local).

If you replace `return x;` with `return std::move(x);` in `make_named`, the output is "ctor" then "move" — the move is forced regardless of whether NRVO would have applied.

**Q: How do you tell whether NRVO is happening?**

- Add `=delete` on the move ctor. If the function still compiles, NRVO is happening (no move is being generated at the call site).
- Check assembly with godbolt. NRVO produces a hidden return-slot pointer pattern; without NRVO you'll see a separate construction and a move call.
- Add prints to the move/copy ctors and run.

**Q: Can copy elision ever change observable behavior?**

Yes, even though we usually say "copy elision is allowed because copy/move ctors are 'just' implementation detail." If your copy/move ctors have side effects (logging, registries, ref-count bumps), elision changes the observable count. The standard explicitly permits this for both mandatory and optional elision.

This is why the language can elide moves of "non-trivial" classes — it's an explicit license from the standard.

### Production Patterns

1. **Return by value as the default.** A factory `std::vector<Packet> parse_burst(...)` is the right shape. Callers `auto v = parse_burst(buf);` and pay zero copies in nearly all cases.

2. **`std::optional<T>` and `std::expected<T, E>` returns** are also subject to elision, since they're class types returned by value.

3. **Out-parameters are an antipattern in C++17+.** The old `void parse(std::vector<Packet>& out)` shape exists primarily because pre-C++11 returning containers was expensive. It isn't anymore.

4. **Beware ternaries on return** — `return cond ? a : b;` doesn't NRVO. If you must, write it out:
   ```cpp
   if (cond) return a;
   return b;
   ```
   This is still not NRVO (returning different locals), but it's at least clear. The ternary form *might* additionally cause a copy because the conditional operator's result type may not be either operand's type exactly.

5. **For move-only types, returning by value is the only way.** `std::unique_ptr<Connection> connect(Endpoint);` works correctly via mandatory elision and NRVO.

### Pitfalls

- **Don't `return std::move(local);`** — covered above.
- **Don't return by `const T`.** `const T` return type prevents move semantics for callers (`const T&&` doesn't bind to a non-const move ctor). Just return `T`.
- **Slicing on return.** Returning a `Base` from a function with a `Derived` local will slice. The implicit move *will* happen, but it'll be `Base`'s move ctor copying only the `Base` parts. If you wanted polymorphic return, use `std::unique_ptr<Base>` (or a `std::variant`).
- **Tied returns** (same name, different paths via `goto` etc.) usually defeat NRVO.
- **Copy-elision changes side effects** — if your copy/move ctor has a side effect, elision changes how often it runs. In modern code, side-effecting copy ctors are smelly; refactor to avoid relying on them.

---

## 4. Move Semantics in Depth

Move semantics let an object **transfer** ownership of its resources to another object instead of copying. The mechanics are simple — a move constructor steals pointers and nulls the source — but the *contracts*, the interaction with the standard library, and the effect on overload resolution are where senior interviews dwell.

### The valid-but-unspecified contract

After `T b = std::move(a);`:
- `a`'s destructor must run cleanly.
- `a` may be assigned to: `a = something;` is well-defined.
- Operations with **no preconditions** are well-defined: `a.size()`, `a.clear()`, `a = T{}`, `a.swap(other)`, equality.
- Operations with **preconditions** are not: `a.front()` on an empty-after-move vector is UB.

In practice, library implementations move-from by leaving the source equivalent to default-constructed (empty vector, null `unique_ptr`, empty `string` — except in some libstdc++ versions where small-string-optimized strings retained the SBO contents).

The contract is asymmetric on purpose. Requiring "moved-from objects equal default-constructed" would force, e.g., a moved-from `unique_ptr` to set its deleter to default-constructed, but the deleter might be stateful and non-default-constructible.

### Implementing move members — three patterns

**Pattern 1: Pointer-owning class.** Steal the pointer; null the source.

```cpp
class Buf {
    int*        data_ = nullptr;
    std::size_t n_    = 0;
public:
    Buf(Buf&& o) noexcept
        : data_(std::exchange(o.data_, nullptr)),
          n_   (std::exchange(o.n_,    0))
    {}

    Buf& operator=(Buf&& o) noexcept {
        if (this == &o) return *this;          // self-move guard
        delete[] data_;
        data_ = std::exchange(o.data_, nullptr);
        n_    = std::exchange(o.n_,    0);
        return *this;
    }

    ~Buf() { delete[] data_; }
};
```

`std::exchange(target, new_value)` returns `target`'s old value and assigns `new_value` — perfect for this pattern. It's a one-liner that's hard to get wrong.

**Pattern 2: Multi-member class.** Move each member.

```cpp
class Record {
    std::string       name_;
    std::vector<int>  data_;
    int               id_;
public:
    Record(Record&& o) noexcept
        : name_(std::move(o.name_)),
          data_(std::move(o.data_)),
          id_  (std::exchange(o.id_, 0))
    {}
};
```

**Pattern 3: Rule of Zero — defaulted move.** Let the compiler synthesize.

```cpp
class Simple {
    std::string       s_;
    std::vector<int>  v_;
public:
    Simple(Simple&&)            = default;
    Simple& operator=(Simple&&) = default;
};
```

The compiler-generated move is **member-wise**, applying `std::move` to each non-static data member and base. It's `noexcept` if all member-wise moves are. **Prefer this whenever possible** — it's correct by construction and stays correct when you add or remove members.

### Why `noexcept` on moves is critical

`std::vector<T>::push_back` may need to **reallocate** its internal buffer. When it does, it must move existing elements to the new buffer. If a move could throw mid-way, the vector would be left with some elements in the new buffer and some in the old, with no obvious way to recover — violating the strong exception guarantee.

The standard's solution is `std::move_if_noexcept`, used internally by `std::vector` and `std::deque`:

- If `T`'s move ctor is `noexcept`: **move**.
- Else if `T` has a copy ctor: **copy** (preserves strong guarantee).
- Else: move (compile-time-determined).

The performance cliff is severe. A `std::vector<HugeRecord>` where `HugeRecord` has a non-noexcept move:

| `noexcept`? | Reallocation cost (1M elements) |
|--|--|
| Yes | ~1M pointer copies (move) |
| No  | ~1M deep copies |

That's potentially 100×–1000× slowdown. **Always mark moves `noexcept`.** If your move can't be `noexcept`, redesign the class.

### Default move generation rules

The compiler synthesizes a defaulted move ctor only if all of the following hold:
1. No user-declared **copy ctor**.
2. No user-declared **copy assignment**.
3. No user-declared **move ctor** (obviously).
4. No user-declared **move assignment**.
5. No user-declared **destructor**.
6. All non-static data members and bases are themselves movable.

Declaring **any** of #1–5 suppresses the move. This is the basis for the **Rule of 5**: declare all five, or declare none. To get the move back when you've declared a destructor:

```cpp
class T {
    ~T() = default;            // or { ... } — any user-declared dtor suppresses moves
    T(T&&) = default;          // explicitly bring back the move ctor
    T& operator=(T&&) = default;
};
```

If a member is non-movable (e.g. `std::mutex`), the synthesized move is **deleted**, not generated. Calling it gives a compile error.

### Under the Hood

A pointer-stealing move compiles to a handful of `mov` instructions. With `-O2`, GCC inlines and produces, for `std::vector<int>` move ctor, roughly:

```asm
; assume rdi = dest, rsi = src
mov  rax, [rsi+0]        ; src.begin
mov  rcx, [rsi+8]        ; src.end
mov  rdx, [rsi+16]       ; src.capacity
mov  [rdi+0], rax        ; dest.begin = src.begin
mov  [rdi+8], rcx        ; dest.end = src.end
mov  [rdi+16], rdx       ; dest.capacity = src.capacity
xor  eax, eax            ; clear src
mov  [rsi+0],  rax
mov  [rsi+8],  rax
mov  [rsi+16], rax
ret
```

Compare to copy: an allocator call, a memcpy of N×sizeof(int), and three pointer stores. For N=1,000,000, that's an allocation, ~4 MiB of memory traffic, and a fence around the allocator's lock if the allocator is contended. Move: ~10 cycles. Copy: ~1 millisecond.

### Interview Questions

**Q: Implement a move constructor that's correct under self-move-assignment.**

```cpp
Buf& operator=(Buf&& o) noexcept {
    if (this == &o) return *this;
    delete[] data_;
    data_ = std::exchange(o.data_, nullptr);
    n_    = std::exchange(o.n_, 0);
    return *this;
}
```

The self-guard matters: without it, `delete[] data_` frees the memory both `this` and `o` share, then we steal a dangling pointer. Self-move via `x = std::move(x)` is rare in real code but legal, and a robust class handles it.

Some library implementations skip the guard, arguing self-move is undefined for many types. The standard says moved-from is "valid but unspecified" — for self-move the source IS the destination, and "valid" should mean "destructible," so we should be safe even after self-move. Adding the guard costs one branch and is the safe choice for general-purpose code.

**Q: What's "implicitly deleted move" and when does it bite?**

A class without a synthesized move (because, e.g., a member is move-deleted, or the user declared a copy ctor) has its move **implicitly deleted**. `std::move(x)` on such a type *silently falls back to copy* — overload resolution selects the copy ctor since the move ctor isn't viable.

```cpp
struct M {
    M() = default;
    M(const M&) {}              // user-declared copy → suppresses move
};

M a, b = std::move(a);          // calls COPY, not move — no error, just slow
```

**This is the silent-pessimization trap.** A class that "supports" `std::move` semantically but quietly copies in practice. Mitigations:
- `static_assert(std::is_nothrow_move_constructible_v<T>);` after defining performance-critical types.
- Explicitly `=default` move members when you've declared other special members.
- Watch for non-movable members (`std::mutex`, `const T`, references).

**Q: What should `std::move` actually be implemented as?**

```cpp
namespace std {
    template <typename T>
    constexpr remove_reference_t<T>&& move(T&& x) noexcept {
        return static_cast<remove_reference_t<T>&&>(x);
    }
}
```

Three subtleties:
1. **`remove_reference_t<T>&&`** — strip references first, then add `&&`. Otherwise, if `T` is `int&`, `T&&` collapses to `int&` and we'd return an lvalue ref — defeating the whole point.
2. **`T&&` parameter** — forwarding reference. Accepts both lvalues and rvalues.
3. **`noexcept`** — `std::move` itself never throws. (It's a cast.)

So `std::move` does no work at runtime. It's a compile-time tag that changes the value category of the expression so overload resolution selects rvalue-ref overloads.

**Q: When does overload resolution choose move over copy?**

- The argument is an **rvalue** (xvalue or prvalue).
- A non-`const` rvalue-reference parameter accepting that rvalue is available.
- That overload is at least as good as any other viable overload.

Copy ctor takes `const T&`, which can bind to an rvalue too — so move and copy are both viable. The standard rule says: prefer the one whose parameter is more specialized (rvalue-ref is more specialized when the argument is an rvalue). Move wins.

**Q: Suppose `T` has noexcept move and noexcept copy. Does `std::vector<T>::push_back` use move on reallocation?**

Yes. `move_if_noexcept` chooses move when noexcept move exists, regardless of whether copy is also noexcept. Copy is the fallback when move could throw.

**Q: Can `std::move` ever produce a *different* result depending on `T`?**

Not at runtime — it's always a cast. But because of overload resolution, what *happens next* differs:
- If `T` has a noexcept move ctor: move.
- If `T` has only a copy ctor (move is implicitly deleted): copy.
- If `T` has a *deleted* move ctor and no copy ctor: compile error.

### Production Patterns

For systems and networking code:

1. **Per-packet hot path:** never accept a `T` whose move isn't noexcept. The `vector` reallocation cliff hits hardest there. Pre-reserve buffers. Use `std::array` or fixed pool when sizes are bounded.

2. **Cross-thread message passing:** make moves cheap. `std::unique_ptr<Payload>` (one pointer move) beats `std::vector<std::byte>` (three pointer moves) for variable-size payload because there's only one indirection cost on the consumer side, and ownership is unambiguous.

3. **Rule of 5 vs Rule of 0:** strongly prefer Rule of 0. Use `std::vector`, `std::unique_ptr`, etc., as members and let the compiler synthesize. Reach for Rule of 5 only when wrapping a raw resource (POSIX fd, GPU handle, OpenSSL CTX). Even then, prefer to wrap the resource in a tiny RAII type and use that as a member, leaving your "real" class at Rule of 0.

4. **Don't make `std::mutex` a member if you want a movable class.** Either:
   - Use `std::unique_ptr<std::mutex>` so the class is movable (mutex stays put, the pointer moves).
   - Decide your class isn't movable and document it.

### Pitfalls

- **Implicit-deleted move silently copies.** Use `static_assert(std::is_nothrow_move_constructible_v<T>);` to catch this.
- **`std::mutex`, `std::condition_variable`, `std::atomic<T>`** are not movable. A class containing them by value is not movable. Wrap in `unique_ptr` or document.
- **Non-noexcept move triggers `move_if_noexcept` fallback to copy** in `std::vector` and `std::deque` reallocation. This is silent and can be a 1000× slowdown.
- **Self-move:** `x = std::move(x)` should be safe (defensive guard or no-op after move).
- **Moving from a `const` object falls back to copy.** Because `const T&&` can't bind to a non-const move ctor's `T&&` parameter, the compiler picks the copy ctor's `const T&`. So `std::move(const_x)` silently copies.
  ```cpp
  void f(const std::string s) {
      std::string t = std::move(s);   // s is const — t is COPY-constructed
  }
  ```

---

## 5. Forwarding References

A **forwarding reference** is `T&&` where `T` is a deduced template parameter (or `auto&&`). Despite the syntax, it's not specifically an rvalue reference — it preserves the value category of whatever is passed to it. Without forwarding references, every generic wrapper would either copy or break rvalue handling.

### The two `T&&` rules

```cpp
template <typename T>
void f(T&& x);                  // forwarding reference

void g(int&& y);                // plain rvalue reference
```

The difference: in `f`, `T` is deduced from the argument; in `g`, the type is fixed. The deduction rule for forwarding references is:
- If you pass an **lvalue** of type `U`, `T` is deduced as `U&`.
- If you pass an **rvalue** of type `U`, `T` is deduced as `U`.

Then **reference collapsing** kicks in:

| Combination | Result |
|-------------|--------|
| `T& &`   | `T&`  |
| `T& &&`  | `T&`  |
| `T&& &`  | `T&`  |
| `T&& &&` | `T&&` |

So in `f`:
- Pass `int x;`, `f(x);` → `T = int&`, parameter is `int& && = int&`.
- Pass `f(42);` → `T = int`, parameter is `int&&`.

That's the whole magic.

### `std::forward<T>`

`std::forward<T>(x)` is a conditional cast: cast `x` to `T&&`, which collapses to `T&` if `T` is an lvalue ref and `T&&` otherwise. The implementation:

```cpp
namespace std {
    template <typename T>
    constexpr T&& forward(remove_reference_t<T>& x) noexcept {
        return static_cast<T&&>(x);
    }

    template <typename T>
    constexpr T&& forward(remove_reference_t<T>&& x) noexcept {
        static_assert(!is_lvalue_reference_v<T>, "bad forward");
        return static_cast<T&&>(x);
    }
}
```

Two overloads (one for lvalue arg, one for rvalue arg), both casting to `T&&`. The static_assert catches a common bug where someone forwards an rvalue as an lvalue ref — usually nonsensical.

### The canonical wrapper

```cpp
template <typename F, typename... Args>
decltype(auto) invoke_logging(F&& f, Args&&... args) {
    log("entering");
    return std::forward<F>(f)(std::forward<Args>(args)...);
}
```

What this does:
- `F&&` and `Args&&...` are forwarding references — accept any combination of lvalues and rvalues.
- `std::forward<F>(f)` re-casts `f` to its original value category.
- `std::forward<Args>(args)...` does the same per-argument.
- `decltype(auto)` preserves the return's value category (so we can return references too).

### `std::move` vs `std::forward`

| | `std::move(x)` | `std::forward<T>(x)` |
|--|--|--|
| What it does | Unconditional cast to `T&&` | Conditional cast based on `T` |
| When to use | "I'm done with `x`, take its guts" | Inside a function with a forwarding reference parameter, to pass it on |
| In a template `f(T&& x)` | Forces rvalue regardless of caller | Preserves caller's value category |

Rule of thumb: **`std::move` for `T&&` rvalue refs you own; `std::forward<T>` for forwarding references in templates.** Mix them up and you'll either move from things you didn't mean to or copy when you meant to move.

### Under the Hood

Reference collapsing isn't a runtime feature — it's how the compiler instantiates the template. Each call site triggers a fresh deduction, then collapsing produces a non-template signature for that instantiation.

For the `invoke_logging` example, calling it as:

```cpp
std::string s = "hi";
invoke_logging(my_func, s, std::move(s));
```

instantiates as:

```cpp
decltype(auto) invoke_logging(MyFunc& f, std::string& a1, std::string&& a2) {
    log("entering");
    return std::forward<MyFunc&>(f)(std::forward<std::string&>(a1),
                                     std::forward<std::string&&>(a2));
}
```

`std::forward<MyFunc&>(f)` is `static_cast<MyFunc&>(f)` — a no-op. `std::forward<std::string&>(a1)` is a no-op too. `std::forward<std::string&&>(a2)` is `static_cast<std::string&&>(a2)` — turns the named lvalue back into an rvalue. Net cost: zero runtime overhead.

### Interview Questions

**Q: Why does `auto&& x = expr;` always work? Why not `auto& x = expr;`?**

`auto&&` is a forwarding reference (when used at variable declaration). Reference collapsing means it deduces to `T&` for lvalues and `T&&` for rvalues — both forms work.

`auto& x = expr;` requires `expr` to be an lvalue (or for `auto&` to deduce `const T&` and `expr` to be a const-ref-able prvalue). For an rvalue, it fails:

```cpp
auto&  a = make_T();    // ERROR — non-const lvalue ref to prvalue
auto&& b = make_T();    // OK — collapses to T&&
```

`auto&&` is the right default for "I want to refer to whatever came back, without copying."

**Q: Can a non-template function have a forwarding reference?**

No. Forwarding references require **template type deduction** of the type that becomes `T&&`. A non-template function with `T&&` (where `T` is a concrete type) is just a plain rvalue reference.

```cpp
void f(int&& x);                                  // plain rvalue ref
template <typename T> void g(T&& x);              // forwarding ref
template <typename T> void h(std::vector<T>&& x); // NOT forwarding — T is in a deeper position
```

`h` is also a plain rvalue ref — the `T&&` form requires `T&&` to be the *outermost* type, with `T` directly deduced.

**Q: What does `std::forward<T>` do when `T` is `const std::string&`?**

`std::forward<const std::string&>(x)` casts to `const std::string& &&` which collapses to `const std::string&`. So it returns `x` as a const lvalue ref — preserving const-ness and lvalue-ness.

**Q: Implement perfect forwarding for a constructor.**

```cpp
template <typename T>
class Holder {
    T value_;
public:
    template <typename U,
              typename = std::enable_if_t<std::is_constructible_v<T, U&&>>>
    Holder(U&& u) : value_(std::forward<U>(u)) {}
};
```

The `enable_if` is needed because, without it, this constructor is **too greedy**: it would match `Holder(const Holder&)` calls, hijacking the copy ctor. The `enable_if` excludes when `U` is `Holder` itself.

A cleaner C++20 version:

```cpp
template <typename T>
class Holder {
    T value_;
public:
    template <typename U>
    requires std::constructible_from<T, U&&> &&
             (!std::same_as<std::remove_cvref_t<U>, Holder>)
    Holder(U&& u) : value_(std::forward<U>(u)) {}
};
```

**Q: What's the bug?**
```cpp
template <typename... Args>
auto make_widget(Args&&... args) {
    return Widget(args...);                  // ❌
}
```

The `args...` are forwarding references inside the function — they're lvalues here regardless of how they were bound. Passing them as `args...` *copies* them into `Widget`'s constructor parameters (or selects the lvalue overload). The fix is `std::forward<Args>(args)...`:

```cpp
auto make_widget(Args&&... args) {
    return Widget(std::forward<Args>(args)...);
}
```

This is the most-asked perfect-forwarding interview question. The mantra: **inside a template with `Args&&...`, always `std::forward<Args>(args)...` when passing them on.**

### Production Patterns

1. **Factories:** `make_unique`, `make_shared`, your own factories.
   ```cpp
   template <typename T, typename... Args>
   std::unique_ptr<T> make_unique(Args&&... args) {
       return std::unique_ptr<T>(new T(std::forward<Args>(args)...));
   }
   ```

2. **`emplace_back` and friends:** the reason `std::vector::emplace_back` exists is so callers can construct an element in place from arbitrary arguments without needing intermediate `T` instances.
   ```cpp
   template <typename T, std::size_t N>
   class FixedVec {
       template <typename... Args>
       T& emplace_back(Args&&... args) {
           return *new (storage_ + size_++) T(std::forward<Args>(args)...);
       }
   };
   ```

3. **Wrappers and decorators:** logging, timing, retry. Any wrapper that calls a function on the user's behalf needs forwarding references and `std::forward` to avoid silently copying every argument.

4. **`std::invoke` (C++17) and `std::apply`:** these standard utilities use forwarding references internally; understanding the mechanism makes their behavior predictable.

5. **`auto&&` in range-for** for generic code:
   ```cpp
   template <typename Range>
   void process(Range&& r) {
       for (auto&& elem : r) { ... }     // works whether r yields T, T&, T&&
   }
   ```

### Pitfalls

- **`Args&&` outside a template** is an rvalue ref, not a forwarding ref. Easy slip when refactoring.
- **Forwarding reference constructors hijack copy/move.** Without an `enable_if` or `requires` clause, `Holder(U&&)` is a better match for `Holder(other_holder)` than the implicit copy ctor (because deducing a perfect match beats `const`-adding implicit conversion).
- **Don't forward the same argument twice.** After `std::forward<T>(x)`, `x` is "used up" if it was an rvalue — though it's actually still a named lvalue inside the function. Forwarding it twice will either silently copy or move-twice from a now-empty source.
- **`std::forward<T>(x)` requires explicit `T`.** Don't write `std::forward(x)` — it deduces `T` from `x`'s type, which is always an lvalue inside the function, and the cast becomes a no-op.
- **`decltype(auto)` for return type** preserves reference-ness. If you write `auto`, references decay to values and reference returns get copied:
  ```cpp
  template <typename Container>
  auto         first1(Container&& c) { return         c[0]; }   // returns value
  template <typename Container>
  decltype(auto) first2(Container&& c) { return c[0]; }   // returns reference if c[0] is a reference
  ```

---

## 6. The Strict Aliasing Rule

The **strict aliasing rule** says you can access an object only through an expression whose type is compatible with the object's actual type. Violations are undefined behavior. The rule exists so the compiler can assume two pointers of unrelated types don't overlap and can keep loaded values in registers across stores. Senior interviews ask about this when discussing serialization, type punning, and high-performance code.

### The rule, formally

[basic.lval]/11 says, paraphrased: an object's stored value may only be accessed through:
- A glvalue of the same type as the object (ignoring cv-qualifiers).
- A glvalue of a type that's a "similar" type (cv-qualifiers and pointer arithmetic don't matter).
- A glvalue of the **signed/unsigned variant** of the object's type.
- A glvalue of an **aggregate or union type** that contains the object's type as a member.
- A glvalue of a **base class subobject** of the object's type.
- A glvalue of `char`, `unsigned char`, or `std::byte`.

The last is the **byte-access exception**: you can always read any object as a sequence of bytes via `char*`, `unsigned char*`, or `std::byte*`. (The signed `signed char*` is platform-conventional but not exempted by the standard literally.)

### What's UB

```cpp
int    n = 0x12345678;
float* fp = reinterpret_cast<float*>(&n);
float  x  = *fp;               // UB — reading int through float*

// But:
char*  cp = reinterpret_cast<char*>(&n);
char   c  = cp[0];             // OK — byte-access exception
```

The reason this UB matters: the compiler may *cache* `n`'s value in a register across the read of `*fp`, on the assumption that `fp` (being a `float*`) cannot alias `n` (an `int`). It can also reorder loads across the alias, producing surprising results.

### Legal type punning

Four standard ways to look at one object's bits as another type:

1. **`std::memcpy`** — explicitly defined to copy bytes; the compiler recognizes the pattern and produces optimal code. Always legal.
   ```cpp
   float f = 3.14f;
   std::uint32_t bits;
   std::memcpy(&bits, &f, sizeof(bits));
   ```

2. **`std::bit_cast<To>(from)` (C++20)** — `memcpy` in value form. `constexpr`-friendly. Requires `sizeof(To) == sizeof(From)` and both trivially-copyable.
   ```cpp
   auto bits = std::bit_cast<std::uint32_t>(f);
   ```

3. **Going through `char*`/`std::byte*`** — read the bytes individually. Legal but tedious. Useful for serialization where endianness conversion is happening anyway.

4. **Common-initial-sequence in standard-layout unions** — the compiler must allow access to a union member's common prefix when that prefix matches the active member's prefix. Niche; rarely used in modern C++.

### What's NOT legal

- Reading an `int` through a `float*` (different types, not byte-access).
- Reading a `float` through an `int*`.
- Reading the inactive member of a union (UB in C++; legal in C). The C++ way: `std::variant`.
- Reinterpreting an array of `char` as a struct (without placement-new on a properly-allocated buffer).
  ```cpp
  alignas(Pkt) char buf[sizeof(Pkt)];
  Pkt* p = reinterpret_cast<Pkt*>(buf);    // p doesn't yet point to a Pkt object
  *p = ...;                                 // UB — no Pkt object exists at buf
  ```

The fix for the last case is placement-new + `std::launder`:

```cpp
alignas(Pkt) char buf[sizeof(Pkt)];
Pkt* p = new (buf) Pkt{};                   // creates a Pkt object at buf
*p = ...;                                    // OK
p->~Pkt();                                   // explicit dtor before reusing
```

`std::launder` is needed to "re-find" the object pointer when you have a pointer to memory that previously held one object and now holds another:

```cpp
alignas(Pkt) char buf[sizeof(Pkt)];
new (buf) Pkt{};
Pkt* p = std::launder(reinterpret_cast<Pkt*>(buf));   // OK to use *p
```

In practice, the compiler recognizes the pattern and `std::launder` is rarely needed in user code, but it's the formal answer for "I have a buffer, I placement-new'd into it, how do I get a pointer that's safe?"

### Under the Hood

GCC and Clang have a flag `-fstrict-aliasing` (default in `-O2`+) that enables aliasing-based optimizations. With it enabled, the compiler may keep `n` in a register across a `*fp` write where `fp` is `float*`. With `-fno-strict-aliasing`, it must conservatively assume aliases.

Real-world impact: code that violates strict aliasing usually "works" at `-O0` and breaks at `-O2`. The bug is observable as a value not updating, an out-of-order observation, or a corrupted result. These bugs are notoriously hard to track down because they vanish under a debugger.

The Linux kernel (which violates strict aliasing in many places for legitimate hardware-access reasons) is built with `-fno-strict-aliasing`. User-space C++ should not need to.

### Interview Questions

**Q: What's the difference between `reinterpret_cast<float*>(&n)` and `std::memcpy`?**

`reinterpret_cast` produces a pointer of the new type but doesn't change the underlying object's type. Reading through it is UB unless it's a byte-pointer or one of the other exceptions.

`std::memcpy(&dest, &src, sizeof(dest))` makes the bit pattern of `src` materialize as a fresh object of `dest`'s type at `&dest`. The standard explicitly defines this; the result is the value `dest` would have if its bytes equaled `src`'s.

**Q: What does `std::bit_cast` do that `memcpy` doesn't?**

`std::bit_cast` is `memcpy` in expression form: it returns a value rather than mutating an output parameter. This means it can be:
1. **`constexpr`** (since the source and destination are values, not memory). `std::memcpy` cannot be constexpr because it operates on storage.
2. **Used in initializers and templates** where you need a value.
3. **Slightly clearer** at the call site.

Both compile to the same code at `-O2`.

**Q: Why is reading the inactive member of a union UB in C++ but not C?**

Historical and practical reasons. C99 explicitly allowed it (with footnote 82 documenting the type-punning idiom). C++ specifies object lifetime through ctors/dtors, and a union's "active member" is the one whose lifetime is currently in progress. Reading the inactive member would be reading an object that doesn't exist.

In modern C++, the canonical alternatives are `std::variant` (type-tagged union with safe access) and `std::bit_cast` (for genuine bit-pattern reinterpretation).

**Q: When does `std::launder` matter?**

When you reuse storage via placement-new. Two scenarios:
1. Constructing a different type in storage that previously held another type.
2. Constructing the same type but where const or reference subobjects are involved (because their identity is "remembered" by the compiler at the previous address).

```cpp
struct S { const int x; };
alignas(S) char buf[sizeof(S)];
new (buf) S{1};
new (buf) S{2};                              // destroy old, construct new (UB - need to dtor)
S* p = reinterpret_cast<S*>(buf);
std::cout << p->x;                            // UB — old S is gone
S* q = std::launder(p);
std::cout << q->x;                            // OK — launder "re-finds" the new S
```

In hot paths, the compiler usually recognizes the placement-new pattern and you don't need `std::launder` — but the standard requires it for correctness.

**Q: What's the layout of `std::variant<int, double>`?**

Roughly: `union { int; double; }` plus a small index (`std::size_t` or smaller). With careful padding, total size is `max(sizeof(int), sizeof(double)) + sizeof(index)`, rounded up to alignment.

`std::variant` uses *type-tagged* access — `std::get<int>(v)` checks the index and throws `bad_variant_access` if it doesn't match. `std::visit(visitor, v)` dispatches on the index, typically via a generated jump table or switch.

The variant's bit pattern when holding `int` is *not* the same as `int`'s — there's the discriminator. So you can't `bit_cast<variant>(some_int)`.

### Production Patterns

1. **Network packet parsing.** Parse incoming bytes into typed structs:
   ```cpp
   struct EthernetHeader { /* 14 bytes */ };
   void parse(std::span<const std::byte> bytes) {
       EthernetHeader hdr;
       std::memcpy(&hdr, bytes.data(), sizeof(hdr));
       // ... use hdr.dst_mac, hdr.src_mac, hdr.ethertype ...
   }
   ```
   Don't `reinterpret_cast` — that's UB. `memcpy` is the right tool. The compiler optimizes it to a register load.

2. **Endianness swap on integers:**
   ```cpp
   std::uint32_t host = std::byteswap(net_order);   // C++23
   ```
   Pre-C++23: `__builtin_bswap32`, `htonl`, etc.

3. **Serialization to/from buffers:**
   ```cpp
   void write(std::byte* buf, const Packet& p) {
       std::memcpy(buf, &p, sizeof(p));
       // (or write field by field with explicit endianness)
   }
   Packet read(const std::byte* buf) {
       Packet p;
       std::memcpy(&p, buf, sizeof(p));
       return p;
   }
   ```
   For real protocols, write field-by-field — struct layout isn't portable across compilers/platforms.

4. **Type punning for IEEE 754 inspection:**
   ```cpp
   bool is_negative(double d) {
       return std::bit_cast<std::uint64_t>(d) >> 63;
   }
   ```

### Pitfalls

- **`reinterpret_cast<T*>(other_ptr)` is almost never the right thing.** The result is rarely usable for reading through. Use `memcpy` or `bit_cast`.
- **`union` for type punning is C, not C++.** Use `std::variant` or `bit_cast`.
- **`-O0` masks aliasing bugs.** Run sanitizers and `-O2` in CI. UBSan with `-fsanitize=undefined` doesn't directly catch aliasing UB, but the code patterns it exposes (uninitialized reads, etc.) often correlate.
- **`memcpy` with mismatched sizes** between source and destination is UB. `bit_cast` is safer because the size match is enforced at compile time.
- **Don't use `signed char*` for byte access** if you mean unsigned bytes — use `unsigned char*` or `std::byte*`. Sign extension on read can corrupt your data.

---


# Part II — The Special Member Functions and Exception Safety

## 7. The Six Special Members and Compiler Synthesis

C++ recognizes **six special member functions**. The compiler can synthesize each under specific conditions, and declaring any one affects the synthesis of the others. Understanding the precise rules is essential because subtle changes — adding a destructor, declaring a copy ctor — silently delete moves, turning fast code into slow code without a peep from the compiler.

### The six members

| # | Member | Default-able | Implicit declaration |
|---|--------|--------------|----------------------|
| 1 | Default constructor `T()` | yes | yes — if no other ctors declared |
| 2 | Destructor `~T()` | yes | always (unless prevented) |
| 3 | Copy constructor `T(const T&)` | yes | yes (deprecated when user-declared dtor or copy assign) |
| 4 | Copy assignment `T& operator=(const T&)` | yes | yes (deprecated when user-declared dtor or copy ctor) |
| 5 | Move constructor `T(T&&)` | yes | yes — only when none of #2,3,4,6 declared |
| 6 | Move assignment `T& operator=(T&&)` | yes | yes — only when none of #2,3,4,5 declared |

### The synthesis rules in detail

**Default constructor:**
- Declared implicitly if no constructor is user-declared.
- Definition is **defaulted** if it can be: all members have a default ctor (or in-class init), no const/reference members without init, no virtual base classes the most-derived class can't init, no deleted dtor.
- Defaulted default ctor is **deleted** if any of those fail.

**Destructor:**
- Always declared implicitly (defaulted) unless user-declared.
- It's **virtual** if any base class destructor is virtual (the inheritance rule).
- It's `noexcept` by default unless any member or base destructor is `noexcept(false)`.

**Copy ctor:**
- Declared implicitly unless user-declared.
- Defaulted definition: member-wise copy.
- **Deleted** if any member is non-copyable (e.g., `unique_ptr`, mutex).

**Copy assignment:**
- Same rules as copy ctor, but for assignment.

**Move ctor / move assignment:**
- Declared implicitly **only when**:
  - No user-declared copy ctor.
  - No user-declared copy assignment.
  - No user-declared move ctor (resp. move assignment — for the other one).
  - No user-declared destructor.
- Defaulted definition: member-wise move (`std::move` applied to each member).
- **Deleted** if any member is not movable.

The "no user-declared destructor → no implicit move" rule is the source of the **silent move-deletion** bug: you add a custom destructor for logging, and your class quietly stops being movable.

### What "user-declared" means

Any declaration counts: `~T() = default;` and `~T() = delete;` and `~T() { ... }` all count as user-declared. To request the default behavior **without** triggering the suppression rule, the standard recommends... well, there's no clean way except to also default the move members:

```cpp
class T {
public:
    ~T() = default;                             // user-declared dtor (suppresses move)
    T(T&&)            noexcept = default;        // bring it back
    T& operator=(T&&) noexcept = default;        // bring it back
    T(const T&)            = default;
    T& operator=(const T&) = default;
};
```

### Synthesis quirks

**Defaulted-but-deleted.** A `=default`'d move ctor is deleted if any member is non-movable. The class is considered to have a move ctor *declaration*, but it's deleted. `std::is_move_constructible_v<T>` returns false. `std::move(x)` on such a class falls back to copy (if available).

**Defaulted vs trivial.** A defaulted member is "defaulted" if explicitly written `=default`; it's "trivial" if it's defaulted *and* meets additional conditions: no virtual functions, no virtual bases, all members have trivial corresponding members, etc.

A class with all trivial special members can be `memcpy`'d safely (`std::is_trivially_copyable_v<T>` is true), which matters for serialization, ABI, and `bit_cast`.

### Under the Hood

Defaulted special members generate the obvious code:

```cpp
struct A {
    std::string s;
    int i;
};
// Synthesized copy ctor: A(const A& o) : s(o.s), i(o.i) {}
// Synthesized move ctor: A(A&& o) noexcept(...) : s(std::move(o.s)), i(std::move(o.i)) {}
```

The synthesized move ctor's `noexcept` specification is computed: it's `noexcept(true)` iff every member move is `noexcept`. For `std::string` and `int`, both are noexcept, so `A`'s move ctor is `noexcept`.

You can query this:

```cpp
static_assert(std::is_nothrow_move_constructible_v<A>);
```

### Interview Questions

**Q: Show me a "Rule of 5" implementation that's correct, exception-safe, and noexcept-correct.**

```cpp
class Buf {
    std::byte*   data_ = nullptr;
    std::size_t  n_    = 0;
public:
    Buf() noexcept = default;

    explicit Buf(std::size_t n)
        : data_(static_cast<std::byte*>(::operator new(n))), n_(n) {}

    ~Buf() { ::operator delete(data_); }

    Buf(const Buf& o)
        : data_(static_cast<std::byte*>(::operator new(o.n_))), n_(o.n_)
    {
        std::memcpy(data_, o.data_, n_);
    }

    Buf(Buf&& o) noexcept
        : data_(std::exchange(o.data_, nullptr)),
          n_   (std::exchange(o.n_, 0))
    {}

    Buf& operator=(const Buf& o) {
        if (this != &o) {
            Buf tmp(o);                          // copy-and-swap
            swap(tmp);
        }
        return *this;
    }

    Buf& operator=(Buf&& o) noexcept {
        if (this != &o) {
            ::operator delete(data_);
            data_ = std::exchange(o.data_, nullptr);
            n_    = std::exchange(o.n_, 0);
        }
        return *this;
    }

    void swap(Buf& o) noexcept {
        std::swap(data_, o.data_);
        std::swap(n_,    o.n_);
    }
};

inline void swap(Buf& a, Buf& b) noexcept { a.swap(b); }
```

Properties:
- Move ctor and move assignment are `noexcept` (no allocation).
- Copy assignment uses copy-and-swap for **strong exception safety**: if the copy throws, the original is untouched.
- Self-assignment is handled (both for copy and move).
- `swap` is `noexcept` and ADL-findable.

**Q: When does declaring `~T() = default;` matter vs. not declaring a destructor at all?**

Two scenarios:

1. **It suppresses the implicit move.** Declaring `~T()` (even `=default`) makes the move ctor and move assignment not-implicitly-declared. If you want them, you must also declare them.
2. **It changes virtuality.** If you want a base class's dtor to be virtual (so polymorphic deletion works), you must declare it: `virtual ~T() = default;`. Without that, the destructor isn't virtual.

If neither applies, declaring `~T() = default;` is functionally equivalent to not declaring it. But the consistent style of declaring all five (Rule of 5) makes intent explicit.

**Q: Make `T` non-copyable but movable.**

```cpp
class T {
public:
    T(const T&)            = delete;
    T& operator=(const T&) = delete;

    T(T&&)            noexcept = default;
    T& operator=(T&&) noexcept = default;
};
```

The pattern for `unique_ptr`, file handles, etc. Note: you have to be explicit. Just deleting copy doesn't auto-restore move (in fact, declaring the copy ctor at all suppresses the implicit move).

**Q: When is a class "trivially copyable"?**

`std::is_trivially_copyable_v<T>` is true when:
- All copy ctors and move ctors are trivial or deleted.
- All copy assignments and move assignments are trivial or deleted.
- The destructor is trivial.
- At least one of the four (copy/move ctor/assign) is non-deleted.

A trivially-copyable type can be `memcpy`'d, `bit_cast`'d, sent over the wire (with care for endianness), and stored in `std::atomic` (if also of appropriate size).

### Production Patterns

1. **Default to Rule of 0.** Use `std::vector`, `std::unique_ptr`, etc., as members. The compiler synthesizes correct special members for free. This is the modern C++ default.

2. **When Rule of 5 is needed,** wrap the resource in a tiny RAII type (10-20 lines) and use *that* as a member. Your "real" class stays at Rule of 0.

3. **Always `noexcept`-mark moves and swap.** The performance cliff in `std::vector` (Chapter 4) makes this non-optional.

4. **Mark move ops `noexcept` even if currently they don't throw.** This locks in the contract.

5. **For interfaces / abstract base classes, declare `virtual ~Base() = default;`**. Then explicitly default the others to make the class movable if needed.

### Pitfalls

- **Adding a destructor silently deletes moves.** Always check whether the class is still movable after adding a dtor: `static_assert(std::is_nothrow_move_constructible_v<T>);`.
- **Declaring `T(const T&)` deletes the implicit move.** If you want both, declare both explicitly.
- **`= delete` vs `= default`** are user-declarations, with the same suppressive effect on other special members. There's no "I declared this to inhibit, please still synthesize the others" — you have to be explicit.
- **An `std::mutex` or `std::atomic` member silently makes your class non-movable.** Wrap in `std::unique_ptr` if movability matters.
- **Trivially-copyable doesn't mean trivially-default-constructible.** A class with `int x{};` is trivially copyable but not trivially default-constructible (because of the in-class init). `std::is_trivially_default_constructible_v<T>` is the test.

---

## 8. Rule of 0 / 3 / 5 in Practice

### Rule of 0 (the goal)

If your class doesn't directly own a resource, declare **none** of the special members. The compiler synthesizes them, correctly, by combining the synthesized members of your data members.

```cpp
class HttpResponse {
    int                                  status_code_;
    std::map<std::string, std::string>   headers_;
    std::vector<std::byte>               body_;
};
```

This class is correctly copyable, movable, default-constructible, and destructible. You don't need to write a single line of "boilerplate" — the standard library types compose into a correct class.

The overwhelming majority of application classes should be Rule of 0.

### Rule of 3 (legacy)

Pre-C++11: if your class owns a resource (raw pointer, file descriptor), you need a **destructor**, **copy constructor**, and **copy assignment**. Defining one usually means you need all three.

```cpp
class LegacyBuf {
    int* data_;
    std::size_t n_;
public:
    LegacyBuf(std::size_t n) : data_(new int[n]), n_(n) {}
    ~LegacyBuf() { delete[] data_; }
    LegacyBuf(const LegacyBuf& o)
        : data_(new int[o.n_]), n_(o.n_)
    { std::copy(o.data_, o.data_ + n_, data_); }
    LegacyBuf& operator=(const LegacyBuf& o) {
        if (this != &o) {
            int* tmp = new int[o.n_];
            std::copy(o.data_, o.data_ + o.n_, tmp);
            delete[] data_;
            data_ = tmp;
            n_ = o.n_;
        }
        return *this;
    }
};
```

The Rule of 3 is enough to be **correct** (no leak, no double-free, deep copy). It's not enough to be **fast**: copies are deep, and in C++03 there's no other option.

### Rule of 5 (modern)

C++11 added move semantics. If your class is hand-managing a resource and benefits from cheap transfer (it almost always does), define **five**: dtor, copy ctor, copy assign, move ctor, move assign.

The Buf example from Chapter 7 covers this.

### The Rule of 4½ (also called "by-value assignment")

Once you have a copy ctor and a `swap`, you can implement **both** copy assignment and move assignment with a single by-value operator:

```cpp
class Buf {
    // ... ctors, dtor, copy ctor, move ctor as before ...
public:
    Buf& operator=(Buf o) noexcept {        // by-value parameter
        swap(o);
        return *this;
    }
    void swap(Buf& o) noexcept;
};
```

How this works: when called with an lvalue, the parameter copy-constructs from it; when called with an rvalue, the parameter move-constructs. Either way, by the time we're inside `operator=`, we own a fresh `o` we can swap with. After return, the temporary `o` (holding our old state) is destroyed.

Pros: **single function** instead of two; exception-safe by construction (the copy happens before any destructive action); self-assignment is "safe" (you copy yourself, then swap with yourself, no harm done — though you do one extra allocation in that pathological case).

Cons: forces copy + swap even when caller had a move-from candidate that could have been used directly. For very-large objects this is a noticeable extra cost. For small/medium objects it's free.

In modern code, **prefer separate copy and move assignment** for performance-critical types and the by-value form for lower-stakes types where the simplicity wins.

### Combining Rule of 0 with custom dtor

A common pattern: you need a custom destructor (e.g., to log on destruction) but otherwise have value-typed members. If you naively just declare the dtor, you lose the implicit move.

Two solutions:

```cpp
// Solution 1: explicitly default everything
class T {
    std::string         a_;
    std::vector<int>    b_;
public:
    ~T() { log("destroyed"); }
    T()                                = default;
    T(const T&)                        = default;
    T(T&&) noexcept                    = default;
    T& operator=(const T&)             = default;
    T& operator=(T&&) noexcept         = default;
};

// Solution 2: extract the side effect into a helper RAII member
struct Logger { ~Logger() { log("destroyed"); } };

class T {
    std::string         a_;
    std::vector<int>    b_;
    Logger              log_;             // empty type; logs in its dtor
};                                         // T at Rule of 0 again
```

Solution 2 is generally cleaner — it composes with other side effects, the helper is reusable, and you stay at Rule of 0.

### Interview Questions

**Q: I have a class with one `std::string` member. Do I need to write any special members?**

No. Rule of 0. The compiler synthesizes:
- Default ctor: default-constructs the string (empty).
- Copy ctor: copies the string.
- Move ctor: moves the string. `noexcept` (because `std::string` move is noexcept).
- Copy assign: copies the string.
- Move assign: moves the string. `noexcept`.
- Destructor: destroys the string.

`static_assert` everything you care about:

```cpp
static_assert(std::is_default_constructible_v<MyClass>);
static_assert(std::is_copy_constructible_v<MyClass>);
static_assert(std::is_nothrow_move_constructible_v<MyClass>);
```

**Q: I added `std::mutex m_;` as a private member. What changed about the class's special members?**

The class is no longer copyable, no longer movable. `std::mutex` deletes both copy and move. The compiler-synthesized special members are deleted as a result.

If you wanted the class to remain movable, options:
1. `std::unique_ptr<std::mutex>` — the pointer moves, the mutex stays put.
2. `std::shared_ptr<std::mutex>` — multiple movable owners.
3. Decide the class isn't movable, document it.

**Q: Critique this code:**

```cpp
class Connection {
    int fd_;
public:
    Connection(int fd) : fd_(fd) {}
    ~Connection() { ::close(fd_); }
};
```

Major problems:
- **Copyable by default.** Two `Connection`s holding the same `fd_`, both calling `close` in their destructors → double-close.
- **No move support** (the user-declared dtor suppressed the implicit move).
- **`fd_` not initialized** when constructed from default → uninitialized read.
- **`close(-1)` etc. errors not handled.** May warn or change errno.

Fix:

```cpp
class Connection {
    int fd_ = -1;
public:
    explicit Connection(int fd) noexcept : fd_(fd) {}

    ~Connection() { if (fd_ >= 0) ::close(fd_); }

    Connection(const Connection&)            = delete;
    Connection& operator=(const Connection&) = delete;

    Connection(Connection&& o) noexcept
        : fd_(std::exchange(o.fd_, -1)) {}

    Connection& operator=(Connection&& o) noexcept {
        if (this != &o) {
            if (fd_ >= 0) ::close(fd_);
            fd_ = std::exchange(o.fd_, -1);
        }
        return *this;
    }

    int  get() const noexcept { return fd_; }
    int  release() noexcept { return std::exchange(fd_, -1); }
    void reset(int fd = -1) noexcept {
        if (fd_ >= 0) ::close(fd_);
        fd_ = fd;
    }
};
```

`-1` as the "no fd" sentinel mirrors POSIX conventions.

**Q: When would you use Rule of 4½?**

Small-to-medium classes where:
- You're hand-managing a resource (so Rule of 0 doesn't apply).
- The simplicity of one assignment operator is more valuable than the slight cost of always copying-then-swapping for `=` of an lvalue (vs. directly assigning).
- You want exception safety by construction.

For high-performance types (large buffers, hot-path objects), separate copy and move assignment to avoid the extra copy.

### Production Patterns

1. **Default to Rule of 0.** Audit your codebase: any class with a user-declared dtor, copy ctor, etc., should be challenged. Often the answer is "wrap the resource in a smart pointer or RAII class and become Rule of 0."

2. **One-resource RAII wrappers.** For each external resource (POSIX fd, OpenSSL HMAC_CTX, GLuint, CUDA stream, file handle), write a small RAII wrapper. Then everything that uses that resource is Rule of 0.

3. **`unique_ptr` with a stateless deleter** is often the easiest RAII wrapper:
   ```cpp
   struct CtxDeleter { void operator()(SSL_CTX* p) const { SSL_CTX_free(p); } };
   using SslCtx = std::unique_ptr<SSL_CTX, CtxDeleter>;
   ```

4. **Document non-movable classes.** A class that isn't movable (because of a `std::mutex` member, etc.) should say so in a comment. Otherwise, future maintainers will try to move it and get cryptic errors.

5. **`static_assert` your contracts.** After the class definition:
   ```cpp
   static_assert(std::is_nothrow_move_constructible_v<T>);
   static_assert(std::is_nothrow_swappable_v<T>);
   ```

### Pitfalls

- **The "innocent destructor" trap.** Adding a dtor (e.g. for logging) silently deletes moves. The class still compiles, looks the same, but is now slow. `static_assert` is your friend.
- **Implicit special member generation is order-sensitive.** Adding a member after the class is in use can silently delete moves (if the new member is non-movable). Reorder is fine — but be careful when extending.
- **`= default` with `noexcept(false)` members poisons `noexcept` synthesis.** `Buf(Buf&&) = default;` is `noexcept` only if all member moves are noexcept. If one member's move can throw, the synthesized move is `noexcept(false)`, which then triggers `move_if_noexcept`'s copy fallback in containers. Double-check critical types.

---

## 9. Exception Safety: basic, strong, nothrow

Exception safety is a contract about what state your code leaves the world in when an exception propagates out. Senior interviewers want you to articulate the levels and identify which level a given function provides.

### The four levels (from weakest to strongest)

1. **No-throw guarantee.** The function never throws. Marked `noexcept`. Necessary for destructors, swap functions, move ops in performance-critical contexts, deallocation functions.

2. **Strong guarantee** (a.k.a. "commit-or-rollback"). If an exception propagates, the program state is **as if the function had not been called**. Either the operation completes successfully, or all observable state is unchanged.

3. **Basic guarantee.** If an exception propagates, the program is in a **valid but unspecified state**: no leaks, no broken invariants, all destructors will run cleanly. But values may have changed.

4. **No guarantee** (a.k.a. "weak" or "broken"). Exception leaves the program in an inconsistent state — broken invariants, leaked resources, half-modified data. This is a bug.

The standard library guarantees at minimum the basic guarantee for nearly all operations. Many provide strong; some provide nothrow.

### The hierarchy in practice

```cpp
// nothrow — never throws
void log(std::string_view msg) noexcept;

// strong — caller's state unchanged on throw
void update(Config& cfg, const Patch& p);
// implementation: build the new config in a local; if everything succeeds, swap;
// any throw before swap leaves cfg untouched.

// basic — program valid, state may have changed
void parse_into(std::vector<Token>& dst, std::string_view src);
// implementation: append tokens as they're parsed. If parser throws halfway,
// dst has the tokens parsed so far. Valid, but partial.
```

### Achieving the strong guarantee — copy-and-swap

The canonical pattern. Build a complete new state in a local; if everything succeeds, swap with current state.

```cpp
class Config {
    std::map<std::string, std::string> values_;
public:
    void merge(const Config& other) {           // strong guarantee
        Config tmp(*this);                       // can throw — but no observable state changed
        for (const auto& [k, v] : other.values_) {
            tmp.values_[k] = v;                  // can throw — tmp is local, can be discarded
        }
        swap(tmp);                                // noexcept — commit point
    }
    void swap(Config& o) noexcept { values_.swap(o.values_); }
};
```

The pattern:
1. Make a local copy.
2. Mutate the local copy.
3. Swap (no-throw operation) at the end.

If anything before step 3 throws, the local is destroyed and the original `*this` is unchanged. The strong guarantee holds.

The cost is one full copy. For small or medium objects, free; for huge data structures, sometimes worth a custom approach.

### Achieving the basic guarantee

Just don't break invariants. If you're appending to a vector and the alloc throws, the vector's `push_back` doesn't add the element — vector remains valid, with one fewer-than-attempted element.

For multi-step operations, keep invariants intact at every potential throw point:

```cpp
class IndexedVector {
    std::vector<int>          data_;
    std::map<int, std::size_t> index_;            // value → position
public:
    void add(int value) {                         // basic guarantee
        data_.push_back(value);                    // may throw
        try {
            index_[value] = data_.size() - 1;     // may throw
        } catch (...) {
            data_.pop_back();                       // restore consistency
            throw;
        }
    }
};
```

If the `index_` insert throws, we roll back the `data_.push_back` so invariants hold (`data_.size() == index_.size()` etc.).

### `noexcept` operator and specification

The `noexcept` keyword has two roles:

**As a function specification:**
```cpp
void f() noexcept;                  // promises not to throw
void g() noexcept(condition);       // throws iff condition is false
```

If a `noexcept` function throws (even via an inner call), `std::terminate` is called. There's no unwinding past a `noexcept` boundary.

**As a query operator:**
```cpp
static_assert(noexcept(f()));               // is f's call noexcept?
constexpr bool b = noexcept(T{}.swap(*x));  // noexcept of an expression
```

This is used to compute conditional `noexcept`:

```cpp
template <typename T>
void wrapper(T&& x) noexcept(noexcept(g(std::forward<T>(x)))) {
    g(std::forward<T>(x));
}
```

`wrapper` is `noexcept` exactly when `g` is `noexcept` for the deduced argument type.

### Under the Hood

`noexcept` doesn't add runtime cost on the happy path. The compiler emits an exception table (for table-based EH like Itanium): when an exception propagates out, the runtime checks the table; if it crosses a `noexcept` boundary, `std::terminate` is invoked.

The presence of `noexcept` actually enables optimizations: the compiler doesn't need to emit unwinding handlers for `noexcept` functions, can inline more aggressively, and can use "moves" instead of "copies" in containers.

### Interview Questions

**Q: Show me a function with strong exception safety.**

```cpp
template <typename T>
void replace(std::vector<T>& v, std::size_t idx, T new_val) {
    if (idx >= v.size()) throw std::out_of_range("idx");
    T tmp(std::move_if_noexcept(new_val));    // copy or move into local
    v[idx] = std::move(tmp);                   // assignment may throw — but if it does,
                                               // v is in basic-valid state, NOT strong.
}
```

Wait — that's only basic. The strong version requires that, if anything fails, `v` is unchanged. With `vector` of arbitrary `T`, this is hard:

```cpp
template <typename T>
void replace_strong(std::vector<T>& v, std::size_t idx, T new_val) {
    if (idx >= v.size()) throw std::out_of_range("idx");
    std::vector<T> tmp(v);                     // full copy — may throw, but original unchanged
    tmp[idx] = std::move(new_val);             // may throw, but tmp is local
    v = std::move(tmp);                        // noexcept — commit
}
```

This is strong but has the cost of a full vector copy. Usually basic is enough for assignment-of-element.

**Q: When does `std::vector::push_back` provide the strong guarantee?**

When `T` is **copy-insertable** or **move-insertable** AND `T`'s move constructor is `noexcept`. The standard says `push_back` provides the strong guarantee if `T`'s copy/move ctor is `noexcept` (the relevant clause depends on whether allocation actually happens).

If `T`'s move could throw, `push_back` provides only the basic guarantee, because mid-move during reallocation could leave the vector with some elements in the new buffer and some in the old.

This is why `noexcept` on moves matters so much.

**Q: Why must destructors be `noexcept`?**

Because during stack unwinding from another exception, if a destructor throws, you have **two exceptions in flight simultaneously**. The standard's response: `std::terminate`.

By default, destructors are implicitly `noexcept(true)` (since C++11) if all members' destructors are `noexcept`. To opt out:

```cpp
~T() noexcept(false) { /* may throw */ }
```

Almost always a bad idea. If destruction can fail (e.g., closing a file might fail to flush), provide a separate `close()` method that returns an error:

```cpp
class File {
public:
    ~File() noexcept { try_close_silently(fd_); }
    int close() {                              // explicit, throws if needed
        int err = ::close(fd_);
        fd_ = -1;
        return err;
    }
};
```

**Q: A function calls three operations, each of which can throw. How do you make it strong?**

The general strategy:
1. Do all the throwing work on side data (locals, copies).
2. Commit the side data into the real state via `noexcept` operations (swap, move, pointer assign).

If you can't do step 2 noexcept, you can't easily provide strong. Sometimes you decompose: split the function into "build" (basic) and "commit" (noexcept). Callers can compose differently if they need strong.

**Q: What's the relationship between `noexcept` and exception specifications in C++03?**

C++03 had `throw()` (and `throw(T1, T2, ...)`), which was checked dynamically (any thrown type not in the list called `unexpected`). It was deprecated in C++11 and removed in C++17. `noexcept` is its modern replacement, checked statically (compile time) and enforced via `terminate` rather than runtime dispatch.

Don't write `throw()` in modern code. Don't write `noexcept(false)` — that's the default.

### Production Patterns

1. **All moves and swaps `noexcept`.** Non-negotiable for performance.

2. **All destructors `noexcept`.** Default since C++11; just don't override with `noexcept(false)`.

3. **Strong guarantee for "transactional" updates** — config updates, route table merges, atomic batches. Copy-and-swap is the workhorse.

4. **Basic guarantee for streaming / iterative work** — parsers, log readers. The "valid but partial" state is often the right answer.

5. **`noexcept` audits for performance-critical paths.** A `static_assert(noexcept(critical_op(x)))` near the operation enforces it.

6. **Plan failure modes for resources.** If `close()` can fail, the destructor can't reasonably handle it — provide an explicit method.

### Pitfalls

- **`noexcept` by default suppresses unwinding.** A throwing call inside a `noexcept` function calls `terminate`. Don't lie about exception specifications.

- **Inheriting non-noexcept moves.** If a base class has a non-noexcept move, your derived class's synthesized move is also non-noexcept. Audit the inheritance chain.

- **Calling a virtual function from a destructor** is legal but dispatches to the destructor's class, not the most-derived. Same issue as constructors. Don't do it.

- **Two-phase commit antipattern.** Some legacy code does:
  ```cpp
  void update() {
      part1();   // strong
      part2();   // strong
      part3();   // strong
  }
  ```
  Even if each part is strong, the *combined* operation is only basic — `part2`'s side effects are visible if `part3` throws. Strong composition requires explicit two-phase commit (build all, then commit all noexcept).

- **`throw` from inside a `catch` block** during stack unwinding doesn't double-throw — the original exception is *replaced* by the new throw. But if your destructor throws while another exception is propagating, that's `terminate`.

---

## 10. RAII Edge Cases

RAII (Resource Acquisition Is Initialization) is C++'s killer feature. The basic pattern is well-trod; this chapter focuses on the edges where senior engineers earn their keep.

### Failed construction

If a constructor throws, **the destructor does not run** for the partially-constructed object. The compiler tracks which subobjects (members and bases) successfully constructed, and unwinds those — but the *outer* object's destructor doesn't run, because the object never existed (its lifetime never began).

```cpp
struct A { A() { std::puts("A"); } ~A() { std::puts("~A"); } };
struct B { B() { std::puts("B"); throw std::runtime_error{"oops"}; } };

struct C {
    A a_;
    B b_;
    ~C() { std::puts("~C"); }
};

int main() {
    try { C c; }
    catch (...) { std::puts("caught"); }
}
// Output: A   B   ~A   caught     — note: no ~C
```

`a_` was fully constructed when `b_` threw, so `a_`'s destructor ran. `c`'s destructor did not — `c` never finished construction.

### What this means for resource management

If you allocate raw resources in a constructor, **you must ensure they're released if a later operation throws**. Two strategies:

**Strategy 1: Wrap each resource in its own RAII member.** Then if any constructor throws, the already-constructed members' destructors handle their resources.

```cpp
class FileWithLog {
    std::ofstream log_;
    std::ofstream data_;
public:
    FileWithLog(const std::string& log_path, const std::string& data_path)
        : log_(log_path),                          // throws? -> ctor failed, no resources held
          data_(data_path)                          // throws? -> ~log_ runs, data_path attempt aborted
    {}
};
```

This is the single most important rule for RAII: **one resource per object**. Compose, don't multiplex.

**Strategy 2: Manual cleanup if you must hold raw resources** (rare, usually a bad idea):

```cpp
class Bad {
    int* a_ = nullptr;
    int* b_ = nullptr;
public:
    Bad() {
        a_ = new int[100];
        try {
            b_ = new int[200];
        } catch (...) {
            delete[] a_;                            // manual rollback
            throw;
        }
    }
    ~Bad() { delete[] a_; delete[] b_; }
};
```

This is verbose and error-prone. Use strategy 1.

### Function-try-block in constructors

A constructor with a function-try-block can catch exceptions from member initialization:

```cpp
class T {
    Member m_;
public:
    T(int x)
    try : m_(make_member(x))
    {
        // body
    }
    catch (const std::exception& e) {
        std::cerr << "construction failed: " << e.what() << '\n';
        // exception is automatically rethrown after this catch
    }
};
```

Important: the catch block in a constructor's function-try-block **always rethrows** (you can't "absorb" the exception). The reason: the object was never fully constructed, so returning normally would lie. You can log; you cannot recover.

### Throwing destructors

Destructors should be `noexcept`. If a destructor throws while another exception is unwinding, `std::terminate` is called.

The exception: if your destructor calls a function that *might* throw but you handle it locally:

```cpp
~T() noexcept {
    try { flush_logs(); }
    catch (...) { /* swallow */ }
}
```

This is usually wrong design — if `flush_logs` can fail, expose an explicit `flush()` method that callers can call before destruction. Destructor-time failures are unrecoverable.

### Unique-ownership resource transfer

Move semantics extend RAII across functions. A factory returns a `std::unique_ptr<T>`, the caller takes ownership, the resource lives until the caller's variable goes out of scope. Combined with NRVO and mandatory elision, this is zero-cost.

```cpp
std::unique_ptr<Connection> connect(const Endpoint& ep);

void use_connection() {
    auto conn = connect("api.example.com");        // owns the connection
    conn->send("hello");
}                                                    // conn destroyed → connection closed
```

If `connect` throws, no connection is held. If `send` throws, the destructor runs, the connection is closed. RAII handles all the unwind paths transparently.

### Scope guards

For resources where the cleanup is ad-hoc and doesn't warrant a class:

```cpp
template <typename F>
class ScopeGuard {
    F f_;
    bool active_ = true;
public:
    explicit ScopeGuard(F f) : f_(std::move(f)) {}
    ~ScopeGuard() { if (active_) f_(); }
    void dismiss() { active_ = false; }

    ScopeGuard(const ScopeGuard&) = delete;
    ScopeGuard& operator=(const ScopeGuard&) = delete;
};

template <typename F>
auto make_scope_guard(F f) { return ScopeGuard<F>(std::move(f)); }
```

Usage:

```cpp
void install() {
    bool changes_made = false;
    auto guard = make_scope_guard([&] {
        if (!changes_made) rollback_partial_install();
    });

    do_step1();   // may throw
    do_step2();   // may throw
    changes_made = true;
    guard.dismiss();   // success — don't roll back
}
```

The standard hasn't (yet) added `std::scope_guard`. There's a popular version in `<experimental/scope>` and Boost's `BOOST_SCOPE_EXIT`.

### Under the Hood

Constructor failure unwinding is implemented via **cleanup ranges** in the exception table. Each constructor body has implicit ranges marking "after member i is constructed but before member i+1." If an exception escapes the body inside range i, the runtime invokes destructors for members 0..i-1.

Cost: zero on the happy path (modern table-based EH on Itanium / SEH on Windows). The runtime walks the table only when an exception propagates.

### Interview Questions

**Q: A constructor fails halfway through its body — what runs?**

Member destructors for already-constructed members (in reverse order of construction). Base class destructors for already-constructed bases. **The class's own destructor does not run.**

**Q: What's wrong with this RAII class?**

```cpp
class TwoFiles {
    FILE* a_;
    FILE* b_;
public:
    TwoFiles(const char* p1, const char* p2)
        : a_(fopen(p1, "r")),
          b_(fopen(p2, "r"))
    {
        if (!a_ || !b_) throw std::runtime_error{"fopen failed"};
    }
    ~TwoFiles() { fclose(a_); fclose(b_); }
};
```

Multiple problems:

1. **If `b_` opens but `a_` failed to open** (a_ is nullptr, b_ is not), the throw runs but `b_` leaks because we didn't construct member-by-member RAII.
2. **`fclose(nullptr)` is UB** in C — the dtor on `a_` if it failed will crash.
3. **Pointer ownership is mixed with raw pointers** — should be RAII wrappers.

The fix: wrap each file in its own RAII type (e.g., `unique_ptr<FILE, FileCloser>`), use that as members. Then the class is Rule of 0 and the failure cases handle themselves.

**Q: When is a function-try-block on a constructor useful?**

For **logging at construction failure**. You can't recover (the exception always rethrows), but you can log with full context before propagation.

In every other case, you want regular try/catch in the body — and ideally, you want each potentially-throwing operation in its own RAII member so failures handle themselves.

**Q: Is it ever OK for a destructor to throw?**

Almost never. The standard makes destructors `noexcept(true)` by default, and a thrown exception from a destructor during unwinding calls `terminate`.

The only legitimate case I've seen: a destructor that *can* throw if called explicitly (not during unwinding), distinguishable via `std::uncaught_exceptions()`:

```cpp
~Transaction() noexcept(false) {
    if (std::uncaught_exceptions() > 0) {
        // we're in an exception unwind — must NOT throw
        try { rollback_silently(); } catch (...) {}
    } else {
        // normal exit — caller wants commit failures reported
        commit_or_throw();
    }
}
```

This is exotic enough that it's usually a sign you should expose an explicit `commit()` method instead.

**Q: Implement a scope_exit utility.**

(See `make_scope_guard` above.)

### Production Patterns

1. **One resource per RAII type.** Compose. Never write a class that hand-manages two raw resources — extract one into its own type.

2. **Initialize members in declaration order.** The compiler will warn (`-Wreorder`) if your initializer list is in a different order than declaration. The members are *constructed* in declaration order regardless. Putting them in matching order avoids confusion.

3. **Member initializer lists, not body assignment.** This avoids constructing-then-assigning members and gets the failure semantics right.

4. **`std::unique_ptr` with custom deleter** for any C-API resource:
   ```cpp
   using SslCtx = std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)>;
   SslCtx make_ctx() {
       return SslCtx{SSL_CTX_new(TLS_method()), &SSL_CTX_free};
   }
   ```

5. **Scope guards for ad-hoc cleanup.** Especially useful for temporarily mutating global state and ensuring restoration.

### Pitfalls

- **Constructor failure with raw resources leaks.** Always wrap in RAII members.
- **Throwing destructors during unwinding** call `terminate`. Don't do it.
- **Calling virtual functions from constructors/destructors** dispatches to the local class, not the most-derived. The vtable is the local class's during ctor/dtor.
- **`= default`'d constructor with potentially-throwing member init** can propagate. The compiler's synthesized ctor isn't magic — if a member's ctor throws, so does the synthesized one.
- **Initializing reference members from temporaries** is treacherous if the reference's lifetime exceeds the temporary's:
  ```cpp
  struct T {
      const int& x_;
      T() : x_(get_int()) {}    // get_int returns int by value — temporary destroyed at end of T's ctor
  };                              // x_ now dangles for the rest of T's lifetime!
  ```

---


# Part III — Smart Pointer Internals

## 11. `unique_ptr` Internals

`std::unique_ptr<T, D>` is a zero-overhead wrapper around a raw pointer with a deleter. The "zero overhead" claim deserves scrutiny — it's true for stateless deleters, false for stateful ones.

### Layout

```cpp
template <typename T, typename D = std::default_delete<T>>
class unique_ptr {
    T* ptr_;
    D  deleter_;       // possibly via EBO when D is empty
    // ... methods ...
};
```

The size of `unique_ptr<T, D>`:
- **`D` is empty** (e.g., `std::default_delete<T>`): `sizeof(unique_ptr) == sizeof(T*)`. The compiler uses the **Empty Base Optimization** (EBO) or `[[no_unique_address]]` to give the empty deleter zero size.
- **`D` is non-empty** (a function pointer, a stateful lambda): `sizeof(unique_ptr) >= sizeof(T*) + sizeof(D)`, plus alignment.

This matters for cache locality and for code that puts many `unique_ptr`s in containers.

```cpp
struct StatelessDeleter {
    void operator()(int* p) const { delete p; }
};

struct StatefulDeleter {
    int marker;
    void operator()(int* p) const { delete p; }
};

static_assert(sizeof(std::unique_ptr<int>) == sizeof(int*));                       // 8 on x86-64
static_assert(sizeof(std::unique_ptr<int, StatelessDeleter>) == sizeof(int*));     // 8
static_assert(sizeof(std::unique_ptr<int, StatefulDeleter>) == 16);                // 8 + 4 + padding

// Function pointer deleter doubles size:
using FpDeleter = void(*)(int*);
static_assert(sizeof(std::unique_ptr<int, FpDeleter>) == 16);                      // 8 + 8

// Lambda deleter (stateless) is empty type:
auto stateless_lambda = [](int* p) { delete p; };
static_assert(sizeof(decltype(stateless_lambda)) == 1);                              // empty class minimum
static_assert(sizeof(std::unique_ptr<int, decltype(stateless_lambda)>) == 8);       // EBO collapses
```

### Default deleter

`std::default_delete<T>` is an empty struct that calls `delete p` on its argument:

```cpp
template <typename T>
struct default_delete {
    constexpr default_delete() noexcept = default;
    template <typename U> default_delete(const default_delete<U>&) noexcept
        requires std::is_convertible_v<U*, T*> {}
    void operator()(T* p) const { delete p; }
};

// Specialization for arrays
template <typename T>
struct default_delete<T[]> {
    void operator()(T* p) const { delete[] p; }
};
```

The array specialization is why `std::unique_ptr<T[]>` correctly calls `delete[]` (instead of `delete`, which would be UB).

### Custom deleters

For C-API handles, the canonical pattern:

```cpp
auto fclose_fn = [](FILE* f) { if (f) std::fclose(f); };
std::unique_ptr<FILE, decltype(fclose_fn)> file{
    std::fopen("data.bin", "rb"),
    fclose_fn
};
```

Notes:
- The deleter type is part of the `unique_ptr`'s type, so two `unique_ptr<FILE, ...>`s with different lambda deleters are different types.
- A function-pointer deleter (`std::unique_ptr<FILE, decltype(&std::fclose)>`) doubles the size to 16 bytes.
- A stateless lambda deleter has size 1 (or 0 with `[[no_unique_address]]`) and EBOs into the `unique_ptr` for `sizeof(T*)` total.

### Move-only

`unique_ptr` deletes copy and provides noexcept move:

```cpp
unique_ptr(const unique_ptr&)            = delete;
unique_ptr& operator=(const unique_ptr&) = delete;

unique_ptr(unique_ptr&& o) noexcept
    : ptr_(o.release()), deleter_(std::move(o.deleter_)) {}

unique_ptr& operator=(unique_ptr&& o) noexcept {
    reset(o.release());
    deleter_ = std::move(o.deleter_);
    return *this;
}
```

`release()` returns the raw pointer and sets the internal pointer to null without calling the deleter. `reset(p)` calls the deleter on the current pointer (if non-null) and stores `p`.

### `make_unique`

```cpp
template <typename T, typename... Args>
unique_ptr<T> make_unique(Args&&... args) {
    return unique_ptr<T>(new T(std::forward<Args>(args)...));
}
```

Why prefer it over raw `new`:

1. **Exception safety in old code.** Pre-C++17, an expression like `f(unique_ptr<A>(new A), unique_ptr<B>(new B))` had unspecified evaluation order; if `new B` threw after `new A` succeeded, A would leak. C++17 fixed evaluation order, but `make_unique` is still cleaner.

2. **No double-`new`.** `make_unique<T>(args...)` writes the type once.

3. **Doesn't allow custom deleters** (a feature). For custom-deleter cases, you write the constructor explicitly anyway.

`make_unique_for_overwrite<T>(n)` (C++20) creates a `unique_ptr<T[]>` with default-initialized (not value-initialized) elements — useful when you'll overwrite all elements anyway and want to skip zero-init.

### Under the Hood

A `unique_ptr<T>` with stateless deleter compiles to identical code to a raw pointer at the call site:

```cpp
void use(std::unique_ptr<int> p) { *p = 42; }
// Compiles to: mov dword [rdi], 42  (or equivalent)
```

The destructor lowers to:

```asm
; ~unique_ptr<int>
test rdi, rdi          ; ptr null?
je   .end
mov  rdi, [rdi]        ; (this is the implicit `delete` lowering — actually a call to operator delete)
call operator_delete
.end:
```

Or, more often, inlined directly into `delete p` if the compiler can see the type.

### Interview Questions

**Q: What's `sizeof(std::unique_ptr<int>)`?**

8 bytes on a 64-bit system. The default deleter is an empty type and EBOs to zero size.

**Q: What's `sizeof(std::unique_ptr<int, void(*)(int*)>)`?**

16 bytes. A function-pointer deleter is non-empty and adds `sizeof(void*)` to the layout.

**Q: Why does `std::unique_ptr<T[]>` use `delete[]` correctly?**

Because of the array partial specialization of `std::default_delete<T[]>`, which uses `delete[]` instead of `delete`. The compiler picks the correct specialization based on the template argument `T[]`. This is why `unique_ptr<int[]>` correctly cleans up `new int[10]`.

If you wrote `unique_ptr<int>` and assigned it `new int[10]`, the destructor would call `delete` (not `delete[]`), which is UB.

**Q: Implement `make_unique`.**

```cpp
template <typename T, typename... Args>
std::unique_ptr<T> make_unique(Args&&... args) {
    return std::unique_ptr<T>(new T(std::forward<Args>(args)...));
}

template <typename T>
std::unique_ptr<T> make_unique(std::size_t n)
    requires std::is_array_v<T> && std::is_unbounded_array_v<T>
{
    using Elem = std::remove_extent_t<T>;
    return std::unique_ptr<T>(new Elem[n]());
}
```

The array overload uses `()` for value-initialization (zero-init for trivial types).

**Q: When is `unique_ptr` *not* zero-overhead?**

When the deleter has state. Function pointers, capturing lambdas, `std::function` deleters all add to the size and (for `std::function`) also add an indirect call cost on destruction.

For the common case of `std::unique_ptr<T>` with the default deleter, it's the same size as `T*`, the same access cost (one indirection), and the destructor inlines to `delete`. The "abstraction tax" is zero.

**Q: Why is `std::unique_ptr<T, D>` not assignable from `std::unique_ptr<T, D2>`?**

Because the deleter type is part of the `unique_ptr`'s type. Different deleter types make different `unique_ptr` types, and they're not implicitly convertible. (You *can* explicitly construct one from the other if you provide a compatible deleter conversion.)

This means a function returning `std::unique_ptr<FILE, FCloser>` and another returning `std::unique_ptr<FILE, GCloser>` produce incompatible types, even though both manage `FILE*`.

The workaround: settle on a project-wide deleter type for each resource, or use `std::unique_ptr<T, std::function<void(T*)>>` (which type-erases the deleter at the cost of a virtual call and a heap allocation).

**Q: Is `std::unique_ptr<void>` legal?**

Compiles, but useless: `delete (void*)p` is undefined behavior (you can't call the destructor of `void`). The default deleter is essentially broken.

You can use `std::unique_ptr<void, void(*)(void*)>` with an explicit deleter that knows the type. But it's a code smell — usually you want a proper opaque handle pattern.

### Production Patterns

1. **Wrap every C-API resource in `unique_ptr` with a custom deleter.** SSL_CTX, FILE, X11 display, OpenGL handles, CUDA streams, posix_spawn_file_actions_t — all of them.

2. **Type alias the wrapper for ergonomics:**
   ```cpp
   namespace ssl {
       struct CtxFree { void operator()(SSL_CTX* p) const noexcept { SSL_CTX_free(p); } };
       using Ctx = std::unique_ptr<SSL_CTX, CtxFree>;
   }
   // ssl::Ctx ctx{SSL_CTX_new(TLS_method())};
   ```

3. **Stateless functor deleter, not function pointer.** Functor deleters are zero-size; function pointers double the `unique_ptr` size.

4. **Don't pass `unique_ptr<T>` by const reference** — that's a code smell. If you don't need ownership, take `T*` or `T&`. If you do, take `unique_ptr<T>` by value (sink semantics) or by `unique_ptr<T>&` (reseat semantics).

5. **Sink functions:**
   ```cpp
   void enqueue(std::unique_ptr<Job> job);     // takes ownership
   ```
   Caller: `enqueue(std::move(job));` — or `enqueue(std::make_unique<Job>(...));` directly.

### Pitfalls

- **`unique_ptr<T>` and `unique_ptr<T[]>` are different types.** The wrong one calls the wrong delete operator (UB).
- **Initializing `unique_ptr<T>` with `new T[n]`** compiles but UB on destruction.
- **Forwarding-reference constructors of `unique_ptr<T, D>`** can be tricky if `D` has copy/move issues. Stick to standard usage.
- **Returning `unique_ptr<T>` from a function with custom deleter** requires the call site to know the deleter type; the type leaks into the API. Either fix it project-wide or use type erasure.
- **`unique_ptr<T>` is not safe for cross-DLL use without a single allocator.** If two DLLs have different `operator new`/`operator delete` (Windows DLL boundaries), passing a `unique_ptr` between them deletes with the wrong allocator. Use a custom deleter that delegates to the DLL's own `delete`.

---

## 12. `shared_ptr` Internals

`std::shared_ptr<T>` is reference-counted shared ownership. Two ref counts (strong and weak), atomic operations for thread safety, and several layout choices that have performance implications.

### Layout

A `shared_ptr<T>` is **two pointers**:

```cpp
template <typename T>
class shared_ptr {
    T*            ptr_;            // observed pointer (may differ from object_)
    ControlBlock* ctl_;            // ref counts and deleter
};

static_assert(sizeof(std::shared_ptr<int>) == 2 * sizeof(void*));    // 16 on 64-bit
```

The `ptr_` is what `*sp` and `sp->` use. The `ctl_` is shared with all other `shared_ptr`s and `weak_ptr`s pointing to the same managed object.

### The control block

The control block contains:
- **Strong ref count** (atomic `long` or `size_t`). Reaches zero → destroy the managed object.
- **Weak ref count** (atomic). Reaches zero → destroy the control block.
- **Deleter** (type-erased — usually a small wrapper holding the actual deleter).
- **Allocator** (type-erased, used to allocate the control block itself).
- **Pointer to the managed object** (for some constructions, used internally).

A typical libstdc++ control block on 64-bit is ~24-32 bytes plus the deleter and allocator.

### Two layouts: `shared_ptr` from `new` vs. `make_shared`

When you construct a `shared_ptr` from a raw `new`:

```cpp
auto sp = std::shared_ptr<T>(new T(args));
```

There are **two allocations**:
1. `new T(args)` — the managed object.
2. The control block — separate allocation, holds a pointer to the managed object.

When you use `make_shared`:

```cpp
auto sp = std::make_shared<T>(args);
```

There is **one allocation**: the control block and the managed object are placed in a single block, with the managed object embedded in the control block.

The differences:
- **One allocation vs. two.** `make_shared` halves allocator pressure.
- **Better cache locality** — control block and object are adjacent.
- **Memory waste on weak_ptr expiration.** With `make_shared`, the managed object's storage can't be freed until the control block goes away (which requires all `weak_ptr`s to expire). With separate-allocation, the object's storage is freed when strong count hits zero, even if `weak_ptr`s remain.

For most code, `make_shared` is a win. For cases where the object is large and `weak_ptr`s might significantly outlive it, separate construction can save memory.

### `allocate_shared`

```cpp
auto sp = std::allocate_shared<T>(my_allocator, args...);
```

Same as `make_shared` but uses a custom allocator for the combined allocation. Useful for pool allocators, NUMA-aware allocators, etc.

### Atomic operations

The strong and weak counts are accessed via atomic RMW operations. Per `shared_ptr` operation:

| Operation | Atomic ops on strong | Atomic ops on weak |
|-----------|----------------------|-------------------|
| Construct from raw pointer | 0 | 0 |
| Copy construct/assign | 1 (++) | 0 |
| Move construct/assign | 0 | 0 |
| Destruct (count goes to N>0) | 1 (--) | 0 |
| Destruct (last reference) | 1 (--) | 1 (--) |
| `weak_ptr::lock()` | 1 (CAS-loop) | 1 (++ if successful) |

Atomic increments and decrements on x86-64 are typically `lock xadd` — about 10-20 cycles uncontended, much more under contention from multiple cores writing the same cache line. For high-throughput code, **avoid copying `shared_ptr` in inner loops**.

### Aliasing constructor

`shared_ptr` has an unusual constructor:

```cpp
template <typename U>
shared_ptr(const shared_ptr<U>& other, T* p) noexcept;
```

This creates a `shared_ptr<T>` that **shares ownership with `other`** but observes a different pointer `p`. Use case: you have a `shared_ptr<Container>` and want a `shared_ptr<Element>` that points to a member, with the container being kept alive as long as the element pointer exists.

```cpp
struct Container {
    std::vector<int> data;
};
auto cp = std::make_shared<Container>();
cp->data = {1, 2, 3};
std::shared_ptr<int> first(cp, &cp->data[0]);   // points to data[0]; keeps Container alive
```

The aliasing constructor is how you do "pointer-to-member-with-keepalive."

### Under the Hood

A `shared_ptr` copy compiles to (libstdc++ x86-64, simplified):

```asm
; sp1 = sp2  (copy assign)
mov  rax, [rsi+0]            ; rsi = &sp2; load sp2.ptr
mov  rdx, [rsi+8]             ; load sp2.ctl
mov  [rdi+0], rax             ; rdi = &sp1; store sp1.ptr
mov  [rdi+8], rdx             ; store sp1.ctl
test rdx, rdx                 ; ctl null?
je   .done
lock xadd dword [rdx+0], 1    ; atomic increment of strong count
.done:
```

The `lock xadd` is the cost of shared ownership.

### Interview Questions

**Q: Why is `make_shared<T>` preferred over `shared_ptr<T>(new T)`?**

1. **One allocation instead of two.** `make_shared` packs the control block and managed object into a single allocation. Halves allocator pressure.

2. **Exception safety.** Pre-C++17, `f(shared_ptr<A>(new A), shared_ptr<B>(new B))` could leak if interleaved evaluation throws. `make_shared` constructions are atomic.

3. **Better cache locality** — control block and object are adjacent.

The trade-off: `weak_ptr` expiration won't free the object's storage until the control block is freed, so memory footprint persists longer.

**Q: When is `make_shared` *worse* than `shared_ptr<T>(new T)`?**

Two cases:

1. **Large object + many `weak_ptr`s.** With separate allocations, the object is freed when strong count hits zero. With `make_shared`, the object's storage is held until weak count hits zero. If you have a 1MB object with `weak_ptr`s living long after, `make_shared` wastes 1MB.

2. **Custom allocator for control block.** `make_shared` uses the global allocator (or `allocate_shared` for custom). If you want the control block in a pool but the object on the heap, you need separate allocation.

**Q: What happens when a `shared_ptr` destructor runs?**

```cpp
~shared_ptr() {
    if (ctl_) {
        if (--ctl_->strong_count == 0) {        // atomic decrement
            ctl_->dispose();                     // destroy managed object (call deleter)
            if (--ctl_->weak_count == 0) {       // atomic; "weak_count" includes 1 implicit for strong>0
                ctl_->destroy();                 // destroy and free the control block itself
            }
        }
    }
}
```

The implicit `+1` to weak_count when strong>0 is a clever trick: it lets the object be destroyed (when strong hits 0) separately from the control block being freed (when weak also hits 0).

Atomic ops: 1 strong-decrement always; if last strong, 1 weak-decrement; if also last weak, control block is destroyed.

**Q: Is `shared_ptr` copy thread-safe?**

The standard guarantees: **the control block** is internally thread-safe — increments and decrements of the ref counts are atomic. So copying a `shared_ptr` from multiple threads (where each thread has its own `shared_ptr`) is safe.

But: the **`shared_ptr` object itself** is not thread-safe. Two threads accessing the *same* `shared_ptr` non-const concurrently is UB. To share a single `shared_ptr` across threads with mutation, use `std::atomic<std::shared_ptr<T>>` (C++20) or one of the atomic free functions on `shared_ptr` (deprecated in C++20).

```cpp
std::atomic<std::shared_ptr<T>> g_sp;          // C++20
// Multiple threads can do g_sp.load(), g_sp.store(), g_sp.exchange() safely
```

**Q: What's `enable_shared_from_this` and why does it exist?**

If a member function needs to hand out a `shared_ptr` to itself, the wrong way is:

```cpp
struct Bad : std::enable_shared_from_this<Bad> {
    std::shared_ptr<Bad> handle() { return std::shared_ptr<Bad>(this); }   // BUG
};
```

This creates a *new* control block, leading to two control blocks for the same object — both will try to delete it. Double-delete.

The right way:

```cpp
struct Good : std::enable_shared_from_this<Good> {
    std::shared_ptr<Good> handle() { return shared_from_this(); }
};
```

`shared_from_this()` finds the existing control block (registered when the first `shared_ptr<Good>` was constructed) and returns a new `shared_ptr` sharing that block.

**Caveats:**
- `shared_from_this()` only works if the object is *already* managed by a `shared_ptr`. Calling it from a constructor or from a stack object throws `std::bad_weak_ptr` (since C++17).
- C++17 added `weak_from_this()` for the case where you want a weak reference.

**Q: What does the aliasing constructor do?**

`shared_ptr<T>(other_sp, raw_ptr)` creates a `shared_ptr<T>` that:
- Shares the control block (and ref counts) with `other_sp`.
- Observes `raw_ptr` (which can be anything — typically a member of `other_sp`'s managed object).

So `*sp` returns `*raw_ptr`, but the keepalive is on `other_sp`'s managed object. When the last aliased `shared_ptr` is destroyed, `other_sp`'s managed object is destroyed.

Use case: a `shared_ptr<int>` to a member of a `shared_ptr<Container>`-managed container. The int can't outlive the container, but the int is what consumers want to point at.

**Q: How does `shared_ptr<T>::operator=` synchronize?**

The standard requires that copy/move assignment be implemented atomically with respect to operations on **other `shared_ptr` instances pointing to the same control block**. So if thread A is copying `sp1 → sp2` while thread B is reading `sp3` (all sharing the same control block), the operations are serialized.

What's *not* atomic: simultaneously assigning to the *same* `shared_ptr` from multiple threads. That's UB without external synchronization or `std::atomic<std::shared_ptr<T>>`.

### Production Patterns

1. **`make_shared<T>(args)` is the default.** Use it unless you have a specific reason not to.

2. **`shared_ptr` is the right tool for genuinely shared ownership.** Caches, observer lists, graphs (with `weak_ptr` for cycles).

3. **`shared_ptr` is the wrong tool when ownership is hierarchical.** Use `unique_ptr` for tree-like ownership; pass raw pointers or references for borrowed access.

4. **Avoid `shared_ptr` in hot inner loops.** Each copy is an atomic increment; under contention this dominates. Pass by reference where possible.

5. **For thread-safe shared state pointers, use `std::atomic<std::shared_ptr<T>>` (C++20)** or per-thread copies that synchronize at boundaries.

6. **`shared_ptr<const T>`** is the pattern for "immutable shared data." Multiple threads can read; updates create a new shared object and atomically swap pointers — a foundation of RCU-like patterns.

### Pitfalls

- **Cycles leak.** Two `shared_ptr`s pointing at each other never reach zero. Use `weak_ptr` for back-edges.
- **`shared_ptr<T>(this)` from inside a member function** creates a second control block. Always use `enable_shared_from_this` + `shared_from_this()`.
- **`make_shared` keeps the object's storage alive longer than necessary** when `weak_ptr`s persist. For very large objects, separate allocation may be better.
- **`shared_ptr` size is 2 pointers, not 1.** Putting many in a container costs.
- **Cross-thread `shared_ptr` mutation is UB without `std::atomic<>` wrapping.**
- **`shared_ptr` deleters with capturing lambdas** require the lambda to be type-erased into the control block. There's a small allocation involved (already done as part of `shared_ptr` construction, but still happening).

---

## 13. `weak_ptr` and `enable_shared_from_this`

`std::weak_ptr<T>` is a non-owning observer of a `shared_ptr`-managed object. It does not contribute to the strong count and cannot keep the object alive on its own.

### Layout and operations

A `weak_ptr<T>` has the same layout as `shared_ptr<T>`: two pointers (object pointer + control block pointer). The difference is what it does with them.

Construction from a `shared_ptr` increments the **weak count** (not strong). Destruction decrements the weak count. When weak count hits zero (and strong is also zero), the control block itself is freed.

### `weak_ptr::lock()`

The way to actually use a `weak_ptr<T>` is to promote it to a `shared_ptr<T>`:

```cpp
std::weak_ptr<T> wp = sp;

if (auto strong = wp.lock()) {       // shared_ptr<T>; null if expired
    strong->do_thing();
}
```

`lock()` is implemented atomically — it must check the strong count and, if non-zero, increment it. The standard requires this to be atomic to avoid the race where strong count drops to zero between the check and the increment.

Implementation (simplified):

```cpp
shared_ptr<T> lock() noexcept {
    long count = ctl_->strong_count.load(std::memory_order_relaxed);
    while (count != 0) {
        if (ctl_->strong_count.compare_exchange_weak(
                count, count + 1,
                std::memory_order_acquire,
                std::memory_order_relaxed))
        {
            return shared_ptr<T>(*this);   // success
        }
        // CAS failed; count was reloaded by compare_exchange_weak; retry
    }
    return shared_ptr<T>{};                 // expired
}
```

So `lock()` is a CAS loop. Uncontended, a single CAS; under contention, a few retries.

### `enable_shared_from_this`

A class that needs to hand out `shared_ptr`s to itself inherits from `std::enable_shared_from_this<T>`:

```cpp
class Connection : public std::enable_shared_from_this<Connection> {
    void on_data() {
        auto self = shared_from_this();   // shared_ptr<Connection>
        scheduler.post([self]() { self->process(); });
    }
};
```

How it works:

```cpp
template <typename T>
class enable_shared_from_this {
    mutable std::weak_ptr<T> weak_this_;

    template <typename U> friend class shared_ptr;
public:
    std::shared_ptr<T> shared_from_this() {
        return std::shared_ptr<T>(weak_this_);   // throws bad_weak_ptr if expired
    }
    std::weak_ptr<T> weak_from_this() noexcept {  // C++17
        return weak_this_;
    }
};
```

The `weak_this_` member is initialized when the first `shared_ptr<T>` constructs the object — the `shared_ptr` constructor detects (via SFINAE / concepts) that `T` derives from `enable_shared_from_this<T>` and initializes `weak_this_` to point at the new control block.

**Critical:** `shared_from_this()` only works if the object is *currently* managed by a `shared_ptr`. Otherwise, `weak_this_` is empty, and `shared_from_this()` throws `std::bad_weak_ptr` (C++17+).

This means:
- **Cannot call from a constructor.** No `shared_ptr` exists yet at that point.
- **Cannot call on stack-allocated objects** (no `shared_ptr` exists).
- **Always create the object via `make_shared` or assign it to a `shared_ptr` first** before calling member functions that use `shared_from_this()`.

### The "implicit shared_ptr-to-self" pattern

In async code (boost::asio, network frameworks), the idiom is:

```cpp
class Session : public std::enable_shared_from_this<Session> {
public:
    void start() {
        do_read();
    }

    void do_read() {
        auto self = shared_from_this();
        socket_.async_read_some(buffer_, [this, self](auto ec, auto n) {
            if (!ec) {
                process(n);
                do_read();                      // continue reading
            }
            // self goes out of scope here; if no other shared_ptr holds the session,
            // it's destroyed — connection naturally closes
        });
    }
};
```

The captured `self` keeps the session alive across the async callback. If the user disconnects and no one else holds a reference, the session destroys after the last in-flight callback completes.

This is the bedrock pattern for connection-oriented async servers in C++.

### Cycles

The classic cycle:

```cpp
struct Node {
    std::shared_ptr<Node> next;     // forward edge
    std::shared_ptr<Node> prev;     // back edge — LEAKS in a doubly-linked list
};
```

Two nodes pointing at each other keep each other alive forever. The fix: one direction `weak_ptr`:

```cpp
struct Node {
    std::shared_ptr<Node> next;
    std::weak_ptr<Node>   prev;     // breaks the cycle
};
```

Forward iteration uses `next` directly. Backward iteration uses `prev.lock()`, returning empty if the previous node was already destroyed.

### Under the Hood

A `weak_ptr` copy:

```asm
; wp1 = wp2
mov  rax, [rsi+0]
mov  rdx, [rsi+8]
mov  [rdi+0], rax
mov  [rdi+8], rdx
test rdx, rdx
je   .done
lock xadd dword [rdx+8], 1   ; weak count is at offset +8 in control block
.done:
```

`weak_ptr::lock()` is a CAS loop on the strong count. Uncontended ~20-30 cycles (one CAS). Under contention, retry until either success or strong reaches zero.

### Interview Questions

**Q: How do you break a cycle of `shared_ptr`s?**

Make one of the references a `weak_ptr`. Decide which direction is "primary ownership" and which is "back-reference"; the back-reference should be `weak_ptr`.

For doubly-linked structures: forward (`next`) is shared, back (`prev`) is weak. For parent-child trees: parent owns children (shared), child has weak ref to parent.

**Q: Why does `weak_ptr` need its own ref count separate from the strong count?**

Because the **control block** itself is a heap allocation that must be freed eventually. The strong count tells us when the *managed object* should be destroyed; the weak count tells us when the *control block* should be destroyed.

If we used only strong count, then: as soon as strong → 0, the control block would be freed, and any `weak_ptr` still pointing at it would have a dangling control-block pointer. Reading from such a `weak_ptr` would be UB.

The two-count design lets the object be destroyed (strong → 0) while the control block stays alive for any remaining `weak_ptr`s to query.

**Q: Implement `enable_shared_from_this` (sketch).**

```cpp
template <typename T>
class enable_shared_from_this {
    mutable std::weak_ptr<T> weak_this_;

    template <typename U, typename... Args>
    friend std::shared_ptr<U> std::make_shared(Args&&...);
    template <typename U> friend class std::shared_ptr;

public:
    std::shared_ptr<T> shared_from_this() {
        if (auto sp = weak_this_.lock()) return sp;
        throw std::bad_weak_ptr{};
    }
    std::shared_ptr<const T> shared_from_this() const {
        if (auto sp = weak_this_.lock()) return sp;
        throw std::bad_weak_ptr{};
    }
    std::weak_ptr<T> weak_from_this() noexcept { return weak_this_; }

protected:
    enable_shared_from_this() noexcept = default;
    enable_shared_from_this(const enable_shared_from_this&) noexcept = default;
    enable_shared_from_this& operator=(const enable_shared_from_this&) noexcept = default;
    ~enable_shared_from_this() = default;
};
```

The `shared_ptr<T>` constructor detects (via SFINAE or concepts) that `T` inherits from `enable_shared_from_this<T>` and writes `weak_this_` to itself.

**Q: When would `shared_from_this()` fail?**

When called on an object not managed by a `shared_ptr`. Since C++17, this throws `std::bad_weak_ptr`. Pre-C++17, this was undefined behavior.

Common ways to hit this:
- Calling `shared_from_this()` from a constructor (the object isn't fully constructed; no `shared_ptr` exists yet).
- Stack-allocated `T t; t.shared_from_this();` — never had a `shared_ptr`.
- Heap-allocated via `new` without wrapping: `T* t = new T; t->shared_from_this();` — never had a `shared_ptr`.

**Always construct via `make_shared` or assign to a `shared_ptr` immediately** before calling member functions that use `shared_from_this()`.

**Q: What's the lifetime of the control block?**

Until both ref counts hit zero. More precisely:
- **Strong count** counts strong owners (shared_ptr). When it hits 0, the **managed object** is destroyed (deleter called).
- **Weak count** counts weak observers (weak_ptr) **plus 1 implicit reference** for "strong count > 0." This means the weak count is decremented when strong hits 0 (the implicit reference is released). When weak hits 0, the **control block** is destroyed.

So the control block can outlive the managed object (if weak_ptrs exist after strong hits 0), but not vice versa.

### Production Patterns

1. **`std::weak_ptr` for back-references in graphs.** Always use `weak_ptr` for the "child → parent" edge in trees, "neighbor → me" edges in graphs.

2. **`enable_shared_from_this` for async callbacks.** Capturing `shared_from_this()` in a lambda extends the object's lifetime through the callback's execution. Standard idiom in network servers.

3. **Use `weak_ptr` for caches.** A cache that holds `weak_ptr<Object>` lets the object be destroyed when the application no longer needs it; the cache lookup checks `lock()` and removes expired entries lazily.

4. **`weak_ptr<this>` for "self-aware" callbacks.** When you can't be sure whether the object is still alive when the callback fires:
   ```cpp
   void register_callback() {
       std::weak_ptr<Self> weak_self = shared_from_this();
       framework.on_event([weak_self] {
           if (auto self = weak_self.lock()) {
               self->handle_event();
           }
           // else: object gone; quietly drop the event
       });
   }
   ```

### Pitfalls

- **`shared_from_this()` from constructor or destructor** doesn't work. The control block isn't fully linked yet (ctor) or already gone (dtor).
- **Cycles silently leak.** No exception, no warning — just unfreeable memory growing over time. Heap profilers (Valgrind massif, gperftools heap profiler) are the way to detect.
- **`weak_ptr::lock()` is not free.** It's a CAS loop. In hot paths, prefer holding a `shared_ptr` directly.
- **Multiple `enable_shared_from_this<T>` inheritance is a trap.** Diamond inheritance with `enable_shared_from_this<T>` on multiple paths leads to ambiguity. Inherit only once.
- **`weak_ptr` after move-from `shared_ptr`** still works (the control block is shared) — but `lock()` fails because strong count went to zero. Easy to confuse with "weak_ptr is broken."

---


# Part IV — Polymorphism Internals

## 14. The vtable

The vtable is the most-asked C++ interview topic at senior level. Knowing the *concept* is table stakes; senior questions probe layout, cost, ABI implications, and edge cases.

### What the vtable is

For each class with virtual functions, the compiler generates a static array of function pointers — the **virtual table** or **vtable**. Each instance of the class contains a hidden pointer to the class's vtable — the **vptr**. Calling a virtual function compiles to:

1. Load the vptr from the object.
2. Index into the vtable to find the function pointer for the virtual function being called.
3. Call indirectly through that pointer.

```cpp
struct Shape {
    virtual double area() const = 0;
    virtual ~Shape() = default;
};

struct Circle : Shape {
    double r;
    double area() const override { return 3.14159 * r * r; }
};
```

Conceptual layout:

```
Object layout for Circle c:
  +--------+
  |  vptr  |  ─────────────────► [Circle's vtable]
  +--------+                      ┌────────────────────┐
  |   r    |                      │ &Circle::area      │
  +--------+                      │ &Circle::~Circle   │ (complete-object dtor)
                                  │ &Circle::~Circle   │ (deleting dtor)
                                  └────────────────────┘
```

A virtual call:

```cpp
shape_ptr->area();
```

lowers to (Itanium ABI on x86-64):

```asm
mov rax, [rdi]       ; load vptr (first 8 bytes of object)
mov rax, [rax+0]     ; load function pointer at slot 0 (area)
call rax              ; indirect call
```

Three instructions. The cost vs. a direct call is one extra `mov` plus the indirect-call branch-predict.

### Itanium ABI specifics

The Itanium C++ ABI (used by GCC, Clang, Intel on Linux/macOS) specifies the vtable layout precisely. For a single-inheritance class with no virtual bases:

```
vtable layout:
  offset_to_top    (0 for primary base)
  RTTI pointer
  virtual fn 0
  virtual fn 1
  ...
```

The vptr in an object points to the *first virtual function slot* — not the start of the vtable. So `vtable[-1]` is the RTTI pointer (used by `dynamic_cast`), and `vtable[-2]` is the offset-to-top (used in multiple inheritance).

```cpp
// Approximate access:
auto* vtbl = reinterpret_cast<void**>(*reinterpret_cast<void**>(obj));
auto* rtti = vtbl[-1];                   // pointer to type_info
auto offset_to_top = (intptr_t)vtbl[-2]; // for MI; 0 for SI
```

For destructors, Itanium emits **two slots**:
- **Complete-object destructor** (D1): destroys the object and any virtual bases.
- **Deleting destructor** (D0): D1 + `operator delete`.

(There's also D2, "base-object destructor," which doesn't destroy virtual bases — used when the class is a base subobject.)

### vtable pointer size and cost

Per object: **8 bytes** on 64-bit (one pointer) for classes with any virtual functions or virtual destructor. Per virtual function: **8 bytes** in the vtable (one slot). The vtable itself is per-class, not per-instance — many instances share one vtable.

For an `std::vector<Shape*>` of a million shape pointers, the vtable cost is 8 bytes per object × 1M = 8 MiB just for vptrs. If alternative dispatch (function pointers, variants, CRTP) avoids virtual functions, that's 8 MiB saved.

### Virtual call cost

Direct call: `call <imm>` — 1 instruction, branch-predicted perfectly.
Virtual call: 2-3 instructions plus indirect-branch prediction. On modern x86 with good branch prediction, often within 1-2 cycles of a direct call. **Costs come up under high virtual-call dispatch where dynamic types are unpredictable** — branch misprediction penalty (~10-20 cycles) adds up.

The bigger cost is **lost optimization**: the compiler can't inline through a virtual call (without devirtualization, Chapter 17). For tight inner loops, this means the loop body can't be vectorized, hoisted, or fused. Removing virtual calls from a hot loop often gives 5-50× speedups, far beyond the per-call overhead.

### Under the Hood — vptr setup

In a constructor, the vptr is set on entry:

```cpp
struct B { virtual void f(); };
struct D : B { void f() override; };

D::D() { /* compiler-emitted: this->vptr = &D's_vtable; */ }
```

For derived classes, the vptr is **mutated during construction** — set to each class's vtable as that class's constructor runs. This is why virtual calls in constructors dispatch to the local class, not the most-derived (Chapter 2).

For destructors, the same mutation happens in reverse: each destructor sets its class's vtable on entry. Virtual calls in destructors dispatch to the local class.

### Interview Questions

**Q: Why are member function pointers larger than regular pointers?**

A pointer to a member function `void (T::*)()` may need to handle:
- Non-virtual member functions: just a function pointer.
- Virtual member functions: an offset into the vtable.
- Multiple inheritance: an adjustment to `this`.
- Virtual inheritance: a more complex offset lookup.

To accommodate all cases, member function pointers on most ABIs are **2 pointers wide** (16 bytes on 64-bit): a code-or-vtable-offset slot and a `this`-adjustment slot. MSVC's representation is even larger — up to 24 or 32 bytes — to handle multiple/virtual inheritance flexibly.

This is why `std::function<void(T::*)()>` member-pointer storage is often surprising in size.

**Q: What's the size of a class with one `int` and a virtual function?**

On 64-bit:
```cpp
struct A {
    virtual void f();
    int x;
};
sizeof(A) == 16;       // 8 (vptr) + 4 (int) + 4 (padding for alignment)
```

The vptr is the first member; the `int` follows; the class is padded to 8-byte alignment because the vptr is a pointer.

**Q: What's `dynamic_cast<Derived*>(base_ptr)` doing under the hood?**

It walks the RTTI metadata, accessible via `vtable[-1]`. The metadata describes the class's inheritance graph. For a downcast:

1. Look up `base_ptr`'s vtable, find its RTTI.
2. Check if `Derived` is reachable in the inheritance hierarchy.
3. If yes, compute the offset from `base_ptr` to `Derived` (could be non-zero in MI).
4. Return the adjusted pointer (or `nullptr`).
5. If no, return `nullptr`.

For `dynamic_cast` to a reference, throw `std::bad_cast` instead of returning null.

The cost is roughly proportional to the inheritance hierarchy depth and complexity. For deep hierarchies it can be slow. With `-fno-rtti`, `dynamic_cast` doesn't compile (and other RTTI features like `typeid` lose information).

**Q: What's the difference between the "complete-object destructor" and "deleting destructor"?**

Itanium ABI emits multiple destructor variants:

- **D2 (base-object dtor)**: destroys the object proper and any non-virtual bases. Used when the class is a base subobject of a more-derived class.
- **D1 (complete-object dtor)**: D2 + destruction of virtual bases. Used when the object is being destroyed standalone (not as a base subobject).
- **D0 (deleting dtor)**: D1 + `operator delete(this)`. Used in `delete obj_ptr`.

The vtable contains D1 and D0 (D2 is called directly from derived destructors, never through the vtable).

When you `delete shape_ptr;`, the call is dispatched through the vtable to D0, which destroys the object then deallocates.

**Q: What happens if a base class destructor isn't virtual and you `delete` through a base pointer?**

Undefined behavior. The compiler emits a direct call to the base's destructor (no vtable lookup, since the function isn't virtual). The derived class's members are not destroyed — leak (or worse, if those members hold resources).

```cpp
struct B { ~B() = default; };           // not virtual
struct D : B { std::vector<int> v; };

B* p = new D;
delete p;                                // UB — only ~B runs; D::v leaks
```

Always make a base class destructor virtual if you'll delete derived objects through base pointers. `-Wnon-virtual-dtor` warns about classes with virtual functions but non-virtual destructors.

**Q: Show me the cost of a virtual call.**

```cpp
extern void direct_fn();
struct V { virtual void virt_fn() = 0; };

void test_direct() { direct_fn(); }
void test_virtual(V* p) { p->virt_fn(); }
```

`test_direct` (with link-time optimization disabled):
```asm
jmp direct_fn               ; tail call
```

`test_virtual`:
```asm
mov rax, [rdi]              ; vptr
mov rax, [rax]              ; vtable[0]
jmp rax                     ; tail call (or call+ret)
```

Two memory loads vs. zero. On modern x86 with the vtable hot in cache, the cost is ~3-5 cycles. The bigger issue: branch misprediction if the dynamic type varies; loss of inlining/optimization in the surrounding code.

**Q: Can the compiler inline a virtual call?**

Sometimes — through **devirtualization** (Chapter 17). If the compiler can prove the dynamic type at the call site (e.g., `Derived d; Base* p = &d; p->f();`), it can replace the virtual call with a direct call to `Derived::f`. With link-time optimization (LTO), the analysis can span translation units.

For sealed types (`final` keyword), the compiler knows there are no further overrides, enabling more aggressive devirtualization:

```cpp
struct D final : B {
    void f() override { ... }
};

D d;
d.f();                                   // compiler knows D is final; direct call
```

### Production Patterns

1. **Use virtual functions for genuine type-based polymorphism.** Plugin systems, frameworks where the user provides derived classes.

2. **Avoid virtual functions in hot paths.** Per-packet dispatch in a router, per-element work in a tight loop. Use `std::variant` + `std::visit`, CRTP, or templates.

3. **`final` is free performance.** Marking leaf classes `final` enables devirtualization in more places. Same for `final` on individual virtual methods.

4. **Watch class size.** A class with vptr is 8 bytes minimum (16 with any other field due to alignment). For tiny value types — points, complex numbers, packet headers — virtuals are usually wrong. Use templates or stamp out specific types.

5. **Document why a destructor is virtual** vs. why it isn't. The default-virtual rule is "if any other function is virtual, dtor must be virtual." A class with only static methods and a virtual function but no virtual dtor is a code smell.

### Pitfalls

- **Calling virtual from constructor/destructor** dispatches to the local class (Chapter 2). Don't.
- **Slicing**: `Derived d; Base b = d;` copies only the base portion. The vptr in `b` points at `Base`'s vtable, not `Derived`'s. Pass derived objects by reference or pointer to preserve polymorphism.
- **vtable per class, not per object** — but `dynamic_cast` and RTTI are per-class metadata that adds binary size. `-fno-rtti` saves a few percent on binary size if you don't need them.
- **Virtual functions disable inlining** unless devirtualized. For tiny virtual methods (one-line getters), the cost is dominated by the dispatch.
- **Multiple translation units** can give different vtables for the same class if `-fvisibility=hidden` and inconsistent linkage hide them; tools like `-fvisibility-inlines-hidden` need careful use.

---

## 15. Multiple Inheritance and Object Layout

Multiple inheritance changes object layout, calls into question what `this` means at any given point, and produces ABI artifacts called **thunks**. Senior interviews on MI dig into all three.

### Layout for non-virtual MI

A class deriving from two non-virtual bases has each base subobject laid out contiguously, in declaration order:

```cpp
struct A { int a; virtual void fa(); };
struct B { int b; virtual void fb(); };
struct C : A, B {
    int c;
    void fa() override;
    void fb() override;
};
```

Object layout for `C`:

```
+------+
| vptr | ──► [C's primary vtable, used for A* dispatch and C's own virtuals]
+------+
|  a   |
+------+        (A subobject ends here)
| vptr | ──► [C's secondary vtable for B]
+------+
|  b   |
+------+        (B subobject ends here)
|  c   |
+------+
```

**Two vptrs.** Each base subobject has its own vptr because each can be cast to "look like" its base type (for passing to functions that take `A*` or `B*`). Internally, when you write `C* cp = ...; B* bp = cp;`, the compiler **adjusts the pointer** to point at the B subobject:

```cpp
B* bp = cp;        // compiler emits: bp = (char*)cp + offset_of(B in C)
```

That offset is a compile-time constant.

### Thunks

When a virtual function is overridden in a class with multiple bases, the vtable entry can't just be a direct function pointer — calls through the *base* vtable need to adjust `this` before jumping to the derived implementation. This is done via a **thunk**:

```cpp
// Conceptually, the secondary vtable for B (within C) has:
struct B_vtable_in_C {
    void (*fb)(B* this_b);          // entry actually points to a thunk:
    // thunk:
    //   sub rdi, offset_of(B in C)   ; adjust this from B* back to C*
    //   jmp C::fb                     ; tail-call the real implementation
};
```

So calling `bp->fb()` (where `bp` points to a `B` subobject of a `C`) hits the thunk, which adjusts `this` and jumps to `C::fb`. Two indirect jumps for one virtual call. Cost: a few extra cycles per call vs. single inheritance.

### `dynamic_cast` and offset-to-top

For each subobject, the vtable header includes the **offset-to-top** — the byte offset from this subobject's vptr back to the most-derived object's start. This lets `dynamic_cast` and `typeid` work correctly on any subobject pointer.

```
Primary vtable header (used through A*):
  offset_to_top: 0       (A subobject IS at the top)
  rtti pointer: ...

Secondary vtable header (used through B*):
  offset_to_top: -16     (B subobject starts 16 bytes from C's start)
  rtti pointer: ...
```

`dynamic_cast<C*>(b_ptr)` reads `b_ptr`'s vptr, looks up the offset-to-top, and rebases.

### `void*` cast vs. `static_cast`

A subtle MI trap:

```cpp
C c;
B* bp = &c;
void* vp = bp;
C* cp = static_cast<C*>(vp);          // BUG — vp points at B subobject, not C
C* cp2 = static_cast<C*>(static_cast<B*>(vp));   // OK — first cast to B*, then C*
```

`static_cast<C*>(void*)` does no offset adjustment — it just reinterprets the bits. To correctly recover a `C*` from a `void*` that came from a `B*`, you must first cast back to `B*` (which carries no info — you have to know) then `static_cast` to `C*` (which does the offset adjustment using the compile-time knowledge of layout).

For type-erased storage of polymorphic objects, this bites. Always store back-edges with the original type or use `dynamic_cast` (which uses runtime info).

### Under the Hood — vtable for MI

For class `C : A, B`, the compiler emits:

- **Primary vtable** (used through `C*` and `A*`): contains C's own virtuals and overrides of A's virtuals.
- **Secondary vtable** (used through `B*`): contains thunks for overrides of B's virtuals (since they need this-adjustment).

When you `B* bp = c_ptr;`, the compiler:
1. Adjusts `bp` to point at the B subobject (offset addition).
2. The B subobject's vptr (set by C's constructor) points at the secondary vtable.

When you call `bp->fb()`, the secondary vtable's `fb` slot is a thunk that subtracts the offset and jumps to `C::fb`.

### Interview Questions

**Q: How big is `sizeof(C)` for `struct C : A, B { int c; }` where A and B both have one int and one virtual function?**

On 64-bit:
- A subobject: 8 (vptr) + 4 (int) + 4 (padding) = 16
- B subobject: 8 (vptr) + 4 (int) + 4 (padding) = 16
- C's own data: 4 (int c) + 4 (padding) = 8
- Total: 40

(May be 48 with extra trailing padding to satisfy alignment if C inherits virtual bases — not in this case.)

**Q: What's a thunk and when is it generated?**

A thunk is a small piece of generated code that adjusts `this` before tail-calling a function. Generated when a virtual function from a non-primary base is overridden, because callers through the base type expect `this` to point at the base subobject, but the derived implementation expects `this` to point at the most-derived.

The thunk:
1. Subtracts a known offset from `this` (the offset of the base subobject within the derived).
2. Tail-jumps to the actual override.

Cost: one extra instruction per dispatch through the secondary vtable.

**Q: Show me what happens with this:**

```cpp
struct A { virtual void f() {} };
struct B { virtual void g() {} };
struct C : A, B {};

C c;
A* ap = &c;
B* bp = &c;
std::cout << (void*)ap << ' ' << (void*)bp << '\n';
```

The two pointers are **different addresses**. `ap` points to the start of `c` (where A's subobject begins). `bp` points 16 bytes (or so) into `c` (where B's subobject begins). The compiler inserts the offset adjustment automatically when converting between pointer types.

Implication: comparing `ap == bp` for "same object" doesn't work directly. Use `dynamic_cast<void*>(ap) == dynamic_cast<void*>(bp)` (which goes through RTTI to find the most-derived address).

**Q: Why is `static_cast<C*>(void_ptr)` dangerous in MI?**

Because `static_cast<C*>(void*)` doesn't adjust pointers — it just changes the static type. If `void_ptr` was originally a `B*` to a `B` subobject of a `C`, the resulting `C*` is wrong (offset by the size of A).

Always store the originally-typed pointer or use `dynamic_cast<void*>` to find the most-derived address before erasing to `void*`.

**Q: Should I use multiple inheritance?**

Mainly for **multiple interface inheritance** — implementing several pure-virtual interfaces. Single concrete base + multiple interfaces is the cleanest pattern.

Multiple **implementation** inheritance (deriving from multiple concrete classes with state) is rarely necessary, and when it is, it usually involves the diamond problem (Chapter 16) and virtual inheritance, which adds further overhead and complexity. Prefer composition.

### Production Patterns

1. **Interface inheritance is fine.** Multiple `virtual destructor + pure virtual` interfaces is a standard pattern. The overhead is one vptr per interface in the most-derived class.

2. **Mixin pattern via CRTP** instead of MI for behavioral composition. Type-safe, no runtime overhead.

3. **For Windows COM-like interfaces**, MI with all-pure-virtual bases is the canonical approach.

4. **Interface segregation principle** — many small interfaces beats one giant one. MI lets a class implement several.

### Pitfalls

- **Pointer arithmetic across subobject boundaries fails.** A `B*` to a `B` subobject of `C` plus 1 doesn't give "next C" — it gives "next B" but the offset within C is wrong.
- **`memcpy` of an MI class** that has virtual functions can corrupt vptrs if the source and destination are different *types*. Same type is fine; different types — UB.
- **Different-type pointer comparison is non-obvious.** As above.
- **`reinterpret_cast` between sibling base pointers** is wrong:
  ```cpp
  A* ap = ...;
  B* bp = reinterpret_cast<B*>(ap);          // BUG — no offset adjustment
  ```
  Use `dynamic_cast` or go through the most-derived type.
- **Thunks add ~1-2 cycles per dispatch through secondary base.** Usually negligible, sometimes noticeable.

---

## 16. Virtual Inheritance: vbtable, Cost, Layout

Virtual inheritance solves the **diamond problem** by ensuring a single shared base subobject. The cost is layout complexity, an extra level of indirection on virtual base access, and a non-trivial impact on construction.

### The diamond problem

```cpp
struct A { int a; virtual void f(); };
struct B : A { int b; };
struct C : A { int c; };
struct D : B, C { int d; };
```

Without virtual inheritance, `D` has **two `A` subobjects** — one inherited via B, another via C. Calls and accesses to `A` members from `D` are ambiguous:

```cpp
D d;
d.a;                    // ambiguous
d.B::a = 1;
d.C::a = 2;             // they're independent!
```

### Virtual inheritance

```cpp
struct A { int a; virtual void f(); };
struct B : virtual A { int b; };
struct C : virtual A { int c; };
struct D : B, C { int d; };
```

Now `B` and `C` *share* a single `A` subobject when assembled into `D`. `d.a` is unambiguous.

### Layout

The layout of a class with a virtual base is more complex. Each class with a virtual base has a **vbtable** (virtual base table), accessed via a hidden pointer (the **vbptr**), which gives the offset to find the virtual base subobject.

A typical layout for `D`:

```
+--------+
|  vptr  |  ─► D's vtable (combined for D + B's virtuals)
+--------+
|  vbptr | ─► B's vbtable in D (offset to A is here)
+--------+
|   b    |
+--------+
|  vbptr | ─► C's vbtable in D (offset to A is here)
+--------+
|   c    |
+--------+
|   d    |
+--------+
|  vptr  |  ─► A's vtable in D (used for A's virtuals)
+--------+
|   a    |
+--------+
```

(The exact layout differs by ABI; this is conceptual.)

To access `A`'s data from `B`'s code, you can't use a fixed offset — `A`'s position relative to `B` depends on whether `B` is being used standalone or as a subobject of `D`. The vbtable gives the correct offset at runtime.

### Construction

In the diamond case, only the **most-derived class** initializes virtual bases. `B` and `C`, when used as subobjects of `D`, do **not** invoke `A`'s constructor — `D` does, exactly once.

```cpp
struct A { A(int) {} };
struct B : virtual A {
    B() : A(1) {}                  // ignored when B is a subobject!
};
struct C : virtual A {
    C() : A(2) {}                  // ignored when C is a subobject
};
struct D : B, C {
    D() : A(99) {}                 // wins — A initialized once with 99
};
```

If you write a class deriving from `B` and forget to initialize `A`:

```cpp
struct E : B {};                   // forgot to init A
E e;                                // ERROR if A has no default ctor
```

This is a frequent bug source — adding a derived class without realizing it's responsible for virtual base initialization.

### Cost

Per object: **1 extra pointer per virtual base path** (the vbptr).

Per access to a virtual base member: **one extra indirection** through the vbtable to find the base offset, then add the offset to `this`. So `b.a` (where `b` is a `B&`) lowers to:

```asm
; access a from B*
mov rax, [rdi]              ; load vbptr
mov rdx, [rax+offset_to_a]  ; load offset to A in vbtable
mov eax, [rdi+rdx]          ; load A.a
```

Two extra memory loads per access. Negligible for occasional access; significant in tight loops.

### Under the Hood — vtable interaction

A class with virtual inheritance has both vptr (for virtual functions) and vbptr (for virtual bases). Some ABIs combine them; others keep them separate. Itanium typically uses a single vptr that points into a vtable structure that includes both virtual function slots and offsets-to-virtual-bases.

The **Itanium vtable** for a class with virtual base layout looks like:

```
[ vbase offset N ]      (for each virtual base, offset from this subobject to that vbase)
[ ... ]
[ vbase offset 1 ]
[ offset_to_top ]
[ rtti pointer ]
[ virtual function 0 ]   <-- vptr points here
[ virtual function 1 ]
...
```

Negative indices into the vtable yield the virtual-base offsets and meta info; non-negative indices are the function slots.

### Interview Questions

**Q: What is the diamond problem and how does C++ solve it?**

When two paths in a class hierarchy lead to the same base, that base appears twice in a most-derived class — leading to ambiguity in member access and disagreement about which base member function to call.

C++ provides **virtual inheritance** to merge the duplicated base into a single shared subobject. `struct B : virtual A` says "if I'm part of a class that inherits A through other paths too, share my A with theirs."

The cost is runtime indirection (vbptr), more complex construction (most-derived initializes the virtual base), and layout changes that may break ABI.

**Q: Who initializes the virtual base in a diamond?**

The most-derived class. Intermediate classes' initializers for the virtual base are **ignored** when those classes are used as subobjects of a most-derived class. This is the rule that makes diamond initialization unambiguous.

If the virtual base has no default constructor and the most-derived class doesn't initialize it explicitly, compilation fails. This is correct — the most-derived class must specify how the shared base is initialized.

**Q: What's the size cost of virtual inheritance?**

Each class that **virtually inherits** carries an extra pointer (vbptr) per virtual-base path. For a typical diamond:
- B has a vbptr (pointing to B's vbtable that locates A).
- C has a vbptr (pointing to C's vbtable that locates A).
- D inherits both vbptrs.

So `D` is at least `2 × pointer + B's data + C's data + D's data + A's data` plus alignment.

Each access to A's members through B or C costs one extra indirection.

**Q: When *should* you use virtual inheritance?**

Rarely. The classic case is the iostream library: `std::iostream` virtually inherits from `std::ios_base` because it's reachable through both `std::istream` and `std::ostream`.

Outside of that and a few framework patterns, virtual inheritance is usually a sign that the design has too much inheritance. **Prefer composition.**

**Q: What's the difference in object layout between MI without virtual inheritance and MI with virtual inheritance?**

Without virtual inheritance: shared bases are duplicated; each base subobject is at a fixed compile-time offset; access is direct.

With virtual inheritance: shared bases are merged; the merged base's offset is determined at construction (depends on the most-derived type); access goes through the vbtable.

You can see this with `offsetof` and printing addresses. The offsets in the virtual-inheritance case may differ between standalone construction and subobject construction.

### Production Patterns

1. **Avoid virtual inheritance when possible.** The complexity rarely pays off.

2. **For interface composition, use only abstract bases.** Multiple `pure virtual` interfaces don't have the diamond problem in practice (no data, no construction order issues).

3. **Document virtual inheritance carefully.** The construction order rule is unfamiliar to developers used to single inheritance.

4. **Test ABI stability.** Adding a virtual base changes layout — a binary-incompatible change for libraries.

### Pitfalls

- **Forgetting to initialize the virtual base in the most-derived class** when there's no default ctor → compile error.
- **Pointer adjustments are non-trivial.** `static_cast<A*>(d_ptr)` may need to consult the vbtable at runtime — slower than non-virtual MI casts.
- **`dynamic_cast` is more expensive** for virtual-inheritance hierarchies.
- **`memcpy` of polymorphic types with virtual bases** is wrong — vbptrs may differ between source and destination layouts.

---

## 17. Devirtualization and CRTP

Devirtualization is the compiler optimization that replaces a virtual call with a direct call when the dynamic type is known. CRTP (Curiously Recurring Template Pattern) sidesteps virtual functions entirely while preserving polymorphism's benefits.

### When the compiler devirtualizes

The compiler can devirtualize when it can prove the dynamic type at the call site. Key cases:

1. **Concrete static type:**
   ```cpp
   Derived d;
   d.virtual_fn();        // compiler knows it's Derived; direct call
   ```

2. **`final` class or method:**
   ```cpp
   struct D final : B {
       void f() override { /* ... */ }
   };
   B* p = make_d_or_subclass();   // wait — D is final, can't have subclasses
   p->f();                         // compiler knows: must dispatch to D::f
   ```

   Or method-level:
   ```cpp
   struct D : B {
       void f() final { /* ... */ }   // even if D itself can be derived from
   };
   ```

3. **Devirtualization through inlining:**
   ```cpp
   void use(B& b) { b.f(); }
   D d;
   use(d);                         // after inlining use(), the compiler may
                                    // see that b is bound to a D and devirtualize
   ```

4. **LTO across translation units:**
   With `-flto`, the optimizer sees the whole program and can devirtualize calls whose dynamic type is determined at link-time.

5. **Speculative devirtualization (PGO):**
   Profile-guided optimization can insert checks like "if dynamic type is X, use direct call; else virtual call." Works well when one type dominates.

### Marking `final`

`final` is "free performance" — adds zero cost, enables more devirtualization:

```cpp
struct Worker : Base {
    void process() final { /* ... */ }   // no further override possible
};
```

If you don't expect a method to be overridden further, mark it `final`. Same for leaf classes:

```cpp
class ConsoleLogger final : public ILogger { /* ... */ };
```

### CRTP — Curiously Recurring Template Pattern

CRTP is "static polymorphism via templates." Instead of virtual functions, the base is templated on the derived class and uses `static_cast<Derived*>(this)` to call the derived's methods:

```cpp
template <typename Derived>
struct Shape {
    double area() const {
        return static_cast<const Derived*>(this)->area_impl();
    }
};

struct Circle : Shape<Circle> {
    double r;
    double area_impl() const { return 3.14159 * r * r; }
};

struct Square : Shape<Square> {
    double s;
    double area_impl() const { return s * s; }
};

// Usage
template <typename T>
void print_area(const Shape<T>& shape) {
    std::cout << shape.area() << '\n';
}

Circle c{1.0};
Square s{2.0};
print_area(c);
print_area(s);
```

Each `Shape<Circle>::area()` directly calls `Circle::area_impl()`. No vtable, no indirect call. The compiler can fully inline and optimize.

### CRTP for shared interface

CRTP is particularly nice when you want a base class to provide derived-aware utilities:

```cpp
template <typename Derived>
struct Comparable {
    bool operator!=(const Derived& other) const {
        return !static_cast<const Derived*>(this)->operator==(other);
    }
    bool operator>(const Derived& other) const {
        return other < *static_cast<const Derived*>(this);
    }
};

struct Date : Comparable<Date> {
    int y, m, d;
    bool operator==(const Date& o) const { return y == o.y && m == o.m && d == o.d; }
    bool operator<(const Date& o) const { /* ... */ }
};
```

The base provides the "derived" comparisons in terms of `==` and `<`. No virtual calls — all inlined.

C++20's `<compare>` and the spaceship operator `<=>` make this less common, but CRTP for behavior injection remains useful.

### CRTP vs. virtual functions

| | CRTP | Virtual |
|---|------|---------|
| Dispatch | Compile-time | Runtime |
| Per-instance overhead | 0 | 1 vptr (8 bytes) |
| Per-call overhead | 0 (inlined) | 2-3 instructions + branch predict |
| Heterogeneous containers | No (each instantiation different type) | Yes (`std::vector<Base*>`) |
| Code size | Larger (one instantiation per Derived) | Smaller (one vtable per Base) |
| Use case | Performance-critical, single dispatch | Plugins, frameworks, runtime polymorphism |

For **closed sets of types** (you know all derivations at compile time), CRTP is usually better. For **open sets** (plugins, user-extensible), virtual functions are necessary.

### Hybrid: CRTP with type erasure

You can use CRTP for the implementation and provide a non-CRTP, type-erased interface:

```cpp
// Implementation via CRTP
template <typename Derived>
struct ShapeImpl {
    double area() const { return static_cast<const Derived*>(this)->area_impl(); }
};

struct Circle : ShapeImpl<Circle> { /* ... */ };

// Type-erased wrapper for heterogeneous collections
class AnyShape {
    struct Concept {
        virtual ~Concept() = default;
        virtual double area() const = 0;
    };
    template <typename T>
    struct Model : Concept {
        T data;
        Model(T t) : data(std::move(t)) {}
        double area() const override { return data.area(); }
    };
    std::unique_ptr<Concept> impl_;
public:
    template <typename T>
    AnyShape(T t) : impl_(std::make_unique<Model<T>>(std::move(t))) {}
    double area() const { return impl_->area(); }
};
```

Inside `Circle::area()`, no virtual dispatch. Only at the `AnyShape::area()` boundary is there a virtual call. This is the technique behind `std::function`, `std::any`, and many type-erasure utilities (Chapter 18).

### Interview Questions

**Q: What's CRTP and what problem does it solve?**

CRTP is a template technique where a class template `Base<T>` is instantiated with `T` being the derived class — `Derived : Base<Derived>`. It's used to:
1. **Avoid virtual function overhead** while still having polymorphic-looking code.
2. **Inject behavior into the derived class** (mixin).
3. **Provide compile-time interface checking** (the base can `static_cast` to derived and the calls must compile).

Compared to virtual functions: zero per-call overhead (fully inlinable), no per-object overhead (no vptr), but works only when the type set is known at compile time and uses static dispatch.

**Q: When can the compiler devirtualize?**

When it can determine the dynamic type. Concretely:
1. The static type is concrete (`Derived d; d.f();` always devirtualizes).
2. The type or method is `final`.
3. After inlining a function whose argument is a known concrete type.
4. Through link-time optimization (LTO) when the analysis can span TUs.
5. Speculative (PGO) — insert a type check, fall back to virtual on mismatch.

To help the compiler:
- Use `final` on leaf classes and methods.
- Enable LTO (`-flto`) for release builds.
- Keep critical loops monomorphic (one type at the dispatch site).

**Q: Show me the assembly difference between a virtual call and a CRTP-dispatched call.**

For virtual:
```asm
mov rax, [rdi]         ; vptr
call [rax+0]           ; vtable[0]
```

For CRTP, the compiler inlines through the static_cast and the implementation. The assembly for `Shape<Circle>::area()` looks identical to calling `Circle::area_impl()` directly — typically one or zero instructions (constant folded if the radius is known, or just the formula otherwise).

**Q: What's the downside of CRTP?**

Each derivation is a different type:

```cpp
Shape<Circle> c;
Shape<Square> s;
// Cannot put both in one container
```

Workarounds: type erasure (Chapter 18), or `std::variant<Circle, Square, ...>` for closed sets.

Other costs:
- **Larger code size** — every CRTP instantiation produces a separate set of functions. For many derivations, the binary grows.
- **More compile time** for the same reason.
- **Harder to use across module boundaries** — the template must be visible (header-only) at use sites.

**Q: What does `final` do for performance?**

`final` is a hint to the compiler that no further derivation is possible. Concretely:
- For a class: no class can derive from it.
- For a method: no class can override it further.

The compiler uses this to **devirtualize** — replace virtual calls with direct calls. If you mark a leaf class `final`, calls through a base pointer to a known-final type can become direct calls.

`final` is zero-cost at runtime; it just enables more optimization.

### Production Patterns

1. **Mark all leaf classes `final`.** Free optimization.

2. **CRTP for hot-path polymorphism.** Packet handlers in a switch fabric, signal-processing kernels with multiple algorithm variants known at compile time.

3. **Use `std::variant` + `std::visit`** for closed-set polymorphism without templates. The compiler often produces equivalent code to CRTP via inlining.

4. **Don't use virtual functions for static methods or for one-off implementations.** "I have a Derived; I'll call its method" is a static-dispatch problem.

5. **Profile before optimizing.** Sometimes virtual call overhead is genuinely irrelevant (a few calls in a non-hot path). Sometimes it's the bottleneck (per-pixel kernel). Measure.

### Pitfalls

- **CRTP base storing pointers to its own type isn't usable.** If `Base<Derived>` stores `Derived*` and you have multiple Deriveds, you can't have a unified container.
- **Forgot to mark `final`** — devirtualization doesn't happen.
- **Virtual through reference vs. through pointer** — both are virtual; the compiler can't generally devirtualize either without further info.
- **`final` on a destructor** prevents further derivation. Useful if you really want a leaf class.
- **CRTP and templates** are visible in headers — changing a CRTP base recompiles all derivations.

---

## 18. Type Erasure: Implementing `std::function`-like

**Type erasure** lets you store and operate on values of different types through a uniform interface, without requiring a common base class or template. `std::function`, `std::any`, `std::shared_ptr`'s deleter slot, and many libraries use it.

### The pattern

Three pieces:

1. **`Concept`** — abstract interface (virtual functions for each operation).
2. **`Model<T>`** — concrete derived class that wraps a `T` and forwards operations.
3. **Owning wrapper** — holds a `unique_ptr<Concept>` (or similar) and provides the public API.

```cpp
class AnyDrawable {
    struct Concept {
        virtual ~Concept() = default;
        virtual void draw(std::ostream& os) const = 0;
        virtual std::unique_ptr<Concept> clone() const = 0;
    };

    template <typename T>
    struct Model : Concept {
        T value_;
        explicit Model(T value) : value_(std::move(value)) {}

        void draw(std::ostream& os) const override { value_.draw(os); }
        std::unique_ptr<Concept> clone() const override {
            return std::make_unique<Model>(*this);
        }
    };

    std::unique_ptr<Concept> impl_;

public:
    template <typename T>
    AnyDrawable(T value)
        : impl_(std::make_unique<Model<T>>(std::move(value))) {}

    AnyDrawable(const AnyDrawable& o) : impl_(o.impl_->clone()) {}
    AnyDrawable(AnyDrawable&&) noexcept = default;

    AnyDrawable& operator=(const AnyDrawable& o) {
        impl_ = o.impl_->clone();
        return *this;
    }
    AnyDrawable& operator=(AnyDrawable&&) noexcept = default;

    void draw(std::ostream& os) const { impl_->draw(os); }
};

struct Circle { void draw(std::ostream& os) const { os << "Circle\n"; } };
struct Square { void draw(std::ostream& os) const { os << "Square\n"; } };

void render(const std::vector<AnyDrawable>& shapes) {
    for (const auto& s : shapes) s.draw(std::cout);
}

// Usage
std::vector<AnyDrawable> v;
v.emplace_back(Circle{});
v.emplace_back(Square{});
render(v);
```

`Circle` and `Square` don't share a base class. They don't even know they'll be erased into `AnyDrawable`. The only requirement: they have a `void draw(std::ostream&) const` member — a structural requirement, not a nominal one.

### Implementing `std::function`

```cpp
template <typename Sig>
class function;

template <typename R, typename... Args>
class function<R(Args...)> {
    struct Concept {
        virtual ~Concept() = default;
        virtual R invoke(Args... args) = 0;
        virtual std::unique_ptr<Concept> clone() const = 0;
    };

    template <typename F>
    struct Model : Concept {
        F f_;
        explicit Model(F f) : f_(std::move(f)) {}
        R invoke(Args... args) override { return f_(std::forward<Args>(args)...); }
        std::unique_ptr<Concept> clone() const override { return std::make_unique<Model>(f_); }
    };

    std::unique_ptr<Concept> impl_;

public:
    function() = default;

    template <typename F>
    function(F f) : impl_(std::make_unique<Model<F>>(std::move(f))) {}

    function(const function& o) : impl_(o.impl_ ? o.impl_->clone() : nullptr) {}
    function(function&&) noexcept = default;

    function& operator=(const function& o) {
        impl_ = o.impl_ ? o.impl_->clone() : nullptr;
        return *this;
    }
    function& operator=(function&&) noexcept = default;

    R operator()(Args... args) {
        return impl_->invoke(std::forward<Args>(args)...);
    }

    explicit operator bool() const noexcept { return bool(impl_); }
};
```

This is a roughly 30-line implementation of the core `std::function` semantics. Real `std::function` adds:
- **Small Buffer Optimization (SBO)** — small callables stored inline (no heap allocation) up to a few pointers' worth of size.
- More careful exception handling.
- Compatibility with `std::bind` and pointer-to-member-function.
- `target<T>()` and `target_type()` for introspection.

### SBO in `std::function`

Most implementations have a small buffer (typically 16-32 bytes) inside the `function` object. Callables that fit (small lambdas, function pointers, small-state functors) live there with no heap allocation; larger callables go to the heap.

The result: `std::function<void()>` is typically 32-64 bytes (depending on the implementation), and constructing one from a no-capture lambda is heap-allocation-free.

### Cost of type erasure

Each call through the type-erased wrapper incurs a virtual call. For `std::function<R(Args...)>`, the call site is:

```asm
mov rax, [rdi]             ; vptr
call [rax+vtable_offset]   ; invoke
```

Plus possibly an indirection through the impl pointer. Compared to a direct call: 2-3 extra instructions plus branch predict.

For tight loops, this matters. For one-off callbacks, it doesn't.

### `std::any`

`std::any` type-erases any copyable type:

```cpp
std::any a = 42;
a = std::string{"hello"};
a = std::vector{1.0, 2.0};

if (a.type() == typeid(int)) {
    int x = std::any_cast<int>(a);
}
```

Implementation similar to the `function` sketch — `Concept` with `clone`, `type_info()`, plus a `value()` slot. SBO is common.

### Under the Hood

The runtime overhead of type erasure is one virtual call per operation. If the wrapper is the bottleneck, alternatives:

- **`std::variant<T1, T2, ...>` + `std::visit`** — closed-set type erasure. Compiler often emits a jump table; each branch is direct code. Can outperform `function` for known-small type sets.
- **CRTP** — no type erasure, just uniform interface across known-at-compile-time types.
- **Concepts (C++20)** — write a generic algorithm; the call site picks the type without erasure.

### Interview Questions

**Q: Implement a minimal `function<R(Args...)>`.**

(See above.) Key points:
- `Concept` is an internal abstract interface with `invoke`, `clone`, virtual destructor.
- `Model<F>` wraps a callable.
- The owning wrapper holds `unique_ptr<Concept>` and forwards calls.
- For copy semantics, `Concept::clone()` returns `unique_ptr<Concept>`.

**Q: How does `std::function` avoid heap allocation for small callables?**

Small Buffer Optimization (SBO). The `function` object contains a fixed-size buffer (16-32 bytes typically). When constructed from a callable that fits, the callable is constructed in-place inside the buffer; otherwise, on the heap. The `function` keeps a tag (or vtable difference) to know which.

The "small callable" threshold is implementation-defined. libstdc++ and libc++ differ. A captureless lambda fits; a lambda capturing a `std::string` typically doesn't.

**Q: Why is `std::function` non-zero-overhead even for direct-callable types?**

Two reasons:
1. **Indirect call through vtable** — the call goes through the `Concept`'s virtual `invoke`, which is dispatched dynamically. Modern branch predictors handle this well, but compiler can't inline.
2. **Memory allocation** for non-SBO callables.

For "I just want to pass a function around" use cases where you control the type, prefer:
- A template parameter: `template <typename F> void run(F f) { f(); }` — zero overhead.
- A function pointer: `void (*f)()` — minimal overhead.
- `std::function` only when **type erasure** is genuinely needed (storing in a heterogeneous container, returning from a non-template function, etc.).

**Q: When would you prefer `std::variant` over a virtual base class?**

When the type set is **closed** (you know all the alternatives at compile time). `std::variant` advantages:
- **No heap allocation** — alternatives stored inline.
- **Compile-time exhaustiveness checking** — `std::visit` requires a callable that handles every alternative.
- **Faster dispatch** — typically a switch/jump table, not virtual call.
- **Value semantics** — no pointer ownership questions.

Disadvantages:
- Adding a new type requires changing the variant declaration (closed set).
- All alternatives' size is paid in every `variant` instance (`max(sizeof...)`).

**Q: How does `std::any_cast<T>(any_value)` know if the contained type is `T`?**

`std::any` stores a `type_info*` (or a function pointer that returns one) alongside the contained value. `any_cast<T>(a)` compares `typeid(T) == a.type()` and either extracts the value or throws `bad_any_cast` (for the reference form) / returns `nullptr` (for the pointer form).

The comparison uses `type_info::operator==`, which checks if two `type_info` objects refer to the same type — typically by comparing pointers (since `type_info` is unique per type within a program), but with a fallback to `name` comparison across DLL boundaries on some platforms.

### Production Patterns

1. **`std::function` for callbacks** — heterogeneous, occasionally-called handlers. Don't put it in inner loops.

2. **Custom type erasure for domain types** — when you have a stable set of operations across many concrete types, hand-rolling the `Concept`/`Model` pattern gives you control over allocation, SBO, and the operations.

3. **`std::variant` for closed sets** — message types in a parser, packet types in a network stack, AST node kinds.

4. **Type-erased shared_ptr deleter** — `std::shared_ptr<T>` doesn't include the deleter type in its type signature (unlike `unique_ptr`), because the deleter is type-erased into the control block. This makes `shared_ptr<T>` more uniform but adds a small allocation.

5. **`std::any` for heterogeneous configuration** — settings/registry systems where types are unknown at the registry layer.

### Pitfalls

- **`std::function` allocates** for non-trivially-small callables. In hot paths, prefer templates or function pointers.
- **Type erasure copies on construction.** If you erase a heavy lambda, you pay a copy.
- **`std::any` requires copyable types** (since C++17). Move-only types don't fit.
- **Lifetime of erased pointers/references** — if your `Model<T>` stores `T` by value, the erased object owns its T. If by pointer/reference, lifetime is the user's problem.
- **Custom type erasure with virtual functions doesn't compose** with SBO out of the box — you have to manage in-place new/destroy carefully if you want it.

---


# Part V — Templates and Metaprogramming

## 19. Two-Phase Name Lookup

When a template is parsed, the compiler does name lookup in **two phases**: once at template definition (for non-dependent names), and once at instantiation (for dependent names). The split is invisible until it bites — usually as a confusing "name not found" error or, worse, a silent ODR violation.

### Phase 1: at template definition

Names that **don't depend** on the template parameters are looked up immediately. If they aren't visible, you get an error at the point the template is defined:

```cpp
void log(const std::string& msg);   // visible

template <typename T>
void process(T value) {
    log("processing");              // non-dependent — looked up at parse time, finds log()
    nonexistent("oops");            // ERROR right here, even before any instantiation
}
```

### Phase 2: at instantiation

Names that **depend** on the template parameters (e.g., `T::value`, `t.method()`, types like `T::iterator`) are looked up at the point of instantiation, with the parameters substituted in:

```cpp
template <typename T>
void process(T value) {
    value.do_thing();               // dependent on T — looked up when process<X> is instantiated
}

struct Widget { void do_thing() {} };
process(Widget{});                  // instantiates process<Widget>; do_thing found here
```

### The two-pass trap

Within a class template, accessing inherited members from a dependent base requires `this->` or explicit qualification, because the inherited names aren't visible during phase 1:

```cpp
template <typename T>
struct Base {
    void f() {}
};

template <typename T>
struct Derived : Base<T> {
    void g() {
        f();                        // ERROR — f is not found at phase 1
                                    // (Base<T> is dependent; f isn't searched there yet)
        this->f();                  // OK — this is dependent, so the lookup is deferred to phase 2
        Base<T>::f();               // also OK
    }
};
```

This is one of the most-asked template questions: "why doesn't this compile?"

### `typename` for dependent types

When a template uses a name like `T::iterator`, the compiler doesn't know whether `iterator` is a type, a static member, or a typedef — it depends on `T`. By default, the compiler assumes it's a value, not a type. To say "trust me, it's a type," use `typename`:

```cpp
template <typename T>
void use(const T& container) {
    typename T::iterator it = container.begin();   // typename required
    auto x = it++;                                  // alternative — auto avoids the issue
}
```

C++20 relaxed this in some cases — when the context unambiguously requires a type, `typename` may be omitted (e.g., return types, function parameter types). But in the body of templates, `typename` is still often needed.

### `template` for dependent template names

When `T` has a member template, calling it requires the `template` keyword:

```cpp
struct Container {
    template <typename U> U get();
};

template <typename T>
void use(T& obj) {
    obj.get<int>();               // ERROR if T is a template parameter — < parsed as less-than
    obj.template get<int>();      // OK
}
```

This is rare in practice but does come up with allocator-aware utilities and similar patterns.

### Argument-Dependent Lookup (ADL)

Names referred to without qualification can be found via **ADL** — looking in the namespaces of the argument types:

```cpp
namespace ns {
    struct T {};
    void process(const T&);
}

template <typename U>
void use(const U& u) {
    process(u);                   // unqualified — found via ADL when U is ns::T
}

ns::T t;
use(t);                            // OK — process(ns::T) is found in ns via ADL
```

ADL is critical for generic algorithms: `swap(a, b)` finds `swap` in the namespace of `a`/`b` if such a function exists, before falling back to `std::swap`. The standard idiom is:

```cpp
using std::swap;
swap(a, b);                        // ADL first, std::swap as fallback
```

This is how custom `swap` overloads in user namespaces get selected automatically.

### Under the Hood

The compiler does separate name lookup tables for the template definition and for each instantiation. Phase 1 builds a "candidate set" of non-dependent names. Phase 2 augments with names found via dependent lookups + ADL based on the actual template arguments.

This is why templates are visible in headers — the compiler needs the source to do phase 1 at definition and phase 2 at instantiation. Without modules (C++20+), templates are essentially header-only.

### Interview Questions

**Q: Why does this fail to compile?**

```cpp
template <typename T>
struct Derived : std::vector<T> {
    void f() {
        size();                      // ERROR
    }
};
```

`std::vector<T>` is a **dependent base** (depends on `T`). At phase 1, `size` isn't visible — the compiler doesn't search dependent bases during phase 1.

Fix: use `this->size()` or `std::vector<T>::size()`. Both work because `this` and `std::vector<T>::` are dependent, so the lookup is deferred to phase 2 when `T` is known.

**Q: Why do I need `typename` here?**

```cpp
template <typename T>
typename T::value_type first(const T& container) {
    return *container.begin();
}
```

`T::value_type` could be a static data member, a function, or a type. Without context, the compiler assumes a value. `typename` declares "this is a type."

C++20 relaxed this in some unambiguous contexts (return type position is one), so the example above might compile without `typename` on a C++20 compiler. But adding it is portable and clear.

**Q: Walk me through ADL.**

When you call an unqualified function `f(arg)`:
1. The compiler looks for `f` in the current scope (local, then enclosing).
2. Then the namespaces of the argument types (associated namespaces) — including base classes' namespaces, etc.
3. The candidate sets are unified for overload resolution.

Example:

```cpp
namespace lib {
    struct T {};
    void process(T);
}

namespace user {
    void use() {
        lib::T t;
        process(t);                  // finds lib::process via ADL
    }
}
```

ADL is what makes `std::swap` and `std::begin` extensible — user types can provide their own `swap` and `begin` in their namespace, and generic code finds them.

**Q: What's the "two-step" idiom for ADL-friendly customization?**

The pattern used by `std::swap`, `std::begin`, etc., when calling them generically:

```cpp
using std::swap;
swap(a, b);
```

Step 1: bring `std::swap` into scope. Step 2: call `swap` unqualified. Now ADL can find user-namespace `swap` overloads, falling back to `std::swap` if none exist.

If you wrote `std::swap(a, b)` directly, the user's overload would be ignored — `std::swap` is an explicit qualification, no ADL.

C++20 introduced **customization point objects** (`std::ranges::swap`, etc.) that automate this dance.

**Q: What's a "non-dependent" name in a template?**

Any name whose resolution doesn't depend on the template parameters. Examples:
- Globals: `std::cout`.
- Names in the class scope (for class templates) that don't refer to dependent types.
- Function-local names not derived from template parameters.

Non-dependent names are looked up at template definition. They must be visible there — even if the template is never instantiated.

### Production Patterns

1. **Use `this->` in CRTP and class templates** when accessing inherited members from a dependent base.

2. **`using std::swap; swap(a, b);` for swap, `using std::begin; begin(c);` for ranges.** ADL-aware customization.

3. **`auto` instead of `typename T::iterator`** where possible — bypasses the parsing issue and is shorter.

4. **`requires` clauses (C++20)** instead of SFINAE — much clearer error messages and no two-phase issues with detection.

5. **Concept-based customization points (C++20)** — `std::ranges` style, where customization is via concept satisfaction rather than ADL of free functions.

### Pitfalls

- **Forgot `typename`** for a dependent type — confusing "expected ;" error.
- **Forgot `this->`** for inherited members — "f was not declared in this scope."
- **Specializations not visible** at the point of instantiation produce ODR violations rather than compile errors. Always include the headers that define the specializations.
- **ADL surprises** — calling an unqualified function picks up overloads from associated namespaces, sometimes unexpectedly. `boost::lexical_cast` and similar libraries can collide.

---

## 20. SFINAE and the Detection Idiom

**SFINAE** (Substitution Failure Is Not An Error) — when substituting template arguments produces an invalid type *in the immediate context* of a function signature, the candidate is silently dropped from overload resolution rather than producing a hard error. It enables "compile-time function dispatch by type properties."

### How SFINAE works

```cpp
template <typename T>
typename std::enable_if<std::is_integral_v<T>, T>::type
half(T x) { return x / 2; }

template <typename T>
typename std::enable_if<std::is_floating_point_v<T>, T>::type
half(T x) { return x * 0.5; }

half(10);          // calls the integral version
half(3.14);        // calls the floating-point version
half("hi");        // both substitutions fail — clean error: "no matching function"
```

The first overload's return type only "exists" when `T` is integral. For `T = std::string`, the substitution fails — `enable_if<false, T>::type` doesn't exist. SFINAE silently removes that candidate. Same for the second when `T` is integral.

### `enable_if` shapes

There are four common positions for the SFINAE constraint:

```cpp
// 1. Return type
template <typename T>
typename std::enable_if<cond, R>::type f(T x);

// 2. Default template argument (C++11+)
template <typename T, typename = std::enable_if_t<cond>>
R f(T x);

// 3. Default function argument
template <typename T>
R f(T x, std::enable_if_t<cond, int> = 0);

// 4. Non-type template parameter
template <typename T, std::enable_if_t<cond, int> = 0>
R f(T x);
```

Position 1 doesn't work for constructors (no return type). Position 2 collides if you instantiate the same `T` for two different conditions. Positions 3 and 4 are most flexible.

### The "immediate context" rule

SFINAE only fires for failures **in the function signature** — return type, parameter types, template parameters, default arguments. Failures inside the function body are hard errors.

```cpp
template <typename T>
void f(T x) {
    typename T::nonexistent y;   // hard error; not SFINAE
}
```

If you want body-level "if this isn't valid, drop the candidate," you need to lift the requirement up into the signature (via `decltype` or `enable_if`).

### `decltype(expr)` SFINAE

A more modern form: use `decltype` of a candidate expression as the return type. If the expression isn't valid, SFINAE drops the candidate:

```cpp
template <typename T>
auto multiply(T a, T b) -> decltype(a * b) {
    return a * b;
}
```

If `T` doesn't support `operator*`, `decltype(a * b)` substitution fails, and the function is removed. C++14 simplified with `auto` return:

```cpp
template <typename T>
auto multiply(T a, T b) {       // C++14: deduced; SFINAE on body? NO
    return a * b;
}
```

`auto` return doesn't SFINAE on the body. Stick with the trailing-return-type form for SFINAE.

### Detection idiom (C++17)

A standard pattern for "does T have member X" (without using concepts):

```cpp
#include <type_traits>

template <typename, typename = std::void_t<>>
struct has_size : std::false_type {};

template <typename T>
struct has_size<T, std::void_t<decltype(std::declval<T>().size())>>
    : std::true_type {};

template <typename T>
inline constexpr bool has_size_v = has_size<T>::value;

static_assert( has_size_v<std::vector<int>>);
static_assert(!has_size_v<int>);
```

How it works:
1. The primary template `has_size` defaults to `false_type`.
2. The specialization tries to substitute `decltype(std::declval<T>().size())` into `void_t<...>`. `void_t<X>` is `void` regardless of what `X` is — but only if `X` is a valid type.
3. If the substitution succeeds, the specialization is selected (true_type).
4. If it fails, SFINAE drops it; the primary (false_type) is selected.

`std::void_t` (C++17) and `std::declval<T>()` (which provides a "fake" `T` for use in unevaluated contexts) are the building blocks.

In C++20, **concepts** replace this pattern:

```cpp
template <typename T>
concept has_size = requires(T t) { t.size(); };
```

Much cleaner — and the error message is correspondingly cleaner (Chapter 21).

### `std::experimental::is_detected` and the C++23 detection-idiom

`std::experimental::is_detected` was a TS proposal (never standardized). C++23's `std::is_detected_v<...>` did not make it; concepts won. Modern code uses concepts; legacy code uses `void_t` + specialization.

### Tag dispatching with `enable_if`

A common pattern: pick an implementation based on type properties.

```cpp
template <typename Iter>
typename std::enable_if<
    std::is_base_of_v<std::random_access_iterator_tag,
                      typename std::iterator_traits<Iter>::iterator_category>,
    void>::type
sort_impl(Iter first, Iter last) {
    /* use random-access tricks */
}

template <typename Iter>
typename std::enable_if<
    !std::is_base_of_v<std::random_access_iterator_tag,
                       typename std::iterator_traits<Iter>::iterator_category>,
    void>::type
sort_impl(Iter first, Iter last) {
    /* fall back to merge sort */
}
```

In modern code, prefer concepts and **constrained overloads** (C++20) over this pattern.

### Under the Hood

SFINAE happens during **template argument deduction** and substitution. The compiler maintains a set of "candidates" for an overload set; for each, it tries substitution. If substitution fails in the immediate context, the candidate is removed. After all candidates are processed, normal overload resolution selects the best of the survivors.

The compiler does *real work* for each substitution attempt — instantiating types, evaluating `enable_if`. For overload sets with many SFINAE'd candidates, compile times suffer.

### Interview Questions

**Q: Implement `is_assignable<T, U>` using SFINAE.**

```cpp
template <typename, typename, typename = std::void_t<>>
struct is_assignable_impl : std::false_type {};

template <typename T, typename U>
struct is_assignable_impl<T, U,
    std::void_t<decltype(std::declval<T>() = std::declval<U>())>>
    : std::true_type {};

template <typename T, typename U>
inline constexpr bool is_assignable_v = is_assignable_impl<T, U>::value;
```

Standard library has `std::is_assignable` already, but this is a typical "implement a trait" interview question.

**Q: What's the immediate context, and why does it matter?**

The "immediate context" is the function signature: return type, parameters, template parameters, default arguments. SFINAE only fires for substitution failures *here*.

Failures in the function body are **hard errors**, not SFINAE. To make body requirements SFINAE-friendly, lift them into the signature with `decltype` or `enable_if`.

```cpp
// Body failure — hard error
template <typename T>
void f(T x) { x.foo(); }            // T without foo: hard error at instantiation

// Signature failure — SFINAE
template <typename T>
auto f(T x) -> decltype(x.foo()) { x.foo(); }   // T without foo: candidate dropped
```

**Q: How does `std::void_t` work?**

`std::void_t<Ts...>` is just `void`, regardless of `Ts...`:

```cpp
template <typename...>
using void_t = void;
```

The point: it's a type, and for it to be valid, all `Ts...` must be valid types. So you can use `void_t<decltype(some_expression)>` as a "test" — if the expression doesn't compile, `void_t<...>` is invalid, and SFINAE fires.

**Q: SFINAE vs. concepts — when should I use each?**

**Concepts (C++20+)** are the modern answer. Better error messages, simpler syntax, easier to read, and they integrate with overload resolution cleanly.

**SFINAE** remains useful when:
- Compiling for C++17 or earlier.
- Working with library code that uses traits.
- Implementing concepts themselves (which sometimes need `void_t`-style detection internally).

In greenfield C++20+ code, reach for concepts first.

**Q: Why does this fail?**

```cpp
template <typename T, typename = std::enable_if_t<std::is_integral_v<T>>>
void f(T x) { /* ... */ }

template <typename T, typename = std::enable_if_t<std::is_floating_point_v<T>>>
void f(T x) { /* ... */ }
```

The two overloads have the **same template signature** after default-argument adjustment — both are `template <typename T, typename = ...> void f(T)`. SFINAE on the default doesn't differentiate them; the compiler sees them as redeclaration of the same function.

Fix: use a non-type parameter or a positional parameter for `enable_if`:

```cpp
template <typename T, std::enable_if_t<std::is_integral_v<T>, int> = 0>
void f(T x);

template <typename T, std::enable_if_t<std::is_floating_point_v<T>, int> = 0>
void f(T x);
```

Now each overload has a distinct (but unnamed) non-type parameter.

### Production Patterns

1. **Concepts in C++20+ projects.** Chapter 21.

2. **`if constexpr` for body-level dispatch.** Inside one function template, use `if constexpr` to switch behavior:
   ```cpp
   template <typename T>
   void serialize(const T& x) {
       if constexpr (std::is_integral_v<T>) {
           write_int(x);
       } else if constexpr (std::is_floating_point_v<T>) {
           write_float(x);
       } else {
           x.serialize_to(out);
       }
   }
   ```
   Cleaner than overload-set SFINAE for many use cases.

3. **`std::void_t` detection** for legacy / library code.

4. **Avoid SFINAE for primary correctness** — if your template requires `T::value_type`, just write the requirement, get a clean error if violated.

### Pitfalls

- **SFINAE on default template arguments** of unconstrained functions is a redeclaration bug (above).
- **Hard errors vs. SFINAE** — body errors are hard. Move requirements to signature.
- **Compile-time bloat** — heavy SFINAE / `enable_if` chains slow compilation linearly with overload set size.
- **Cryptic errors** — pre-concepts, SFINAE failure messages can be a screen of template instantiation traces. Concepts give a one-line diagnostic.

---

## 21. Concepts in Production

C++20 concepts are named, composable predicates over types. They replace SFINAE for nearly all customization-by-type-property tasks and produce vastly cleaner error messages.

### Defining and using concepts

```cpp
#include <concepts>

template <typename T>
concept Numeric = std::integral<T> || std::floating_point<T>;

template <Numeric T>
T cube(T x) { return x * x * x; }

cube(2);            // OK — int is Numeric
cube(2.5);          // OK
// cube("hi");      // ERROR — not Numeric: clean message
```

Concepts can be:
- **Built-in standard concepts** (`std::integral`, `std::movable`, `std::same_as`, etc.).
- **Logical combinations** (`A && B`, `A || B`, `!A`).
- **Custom concepts** built with `requires`.

### `requires` expressions

The body of a `requires`-expression specifies what must be valid:

```cpp
template <typename T>
concept Sizeable = requires(T t) {
    { t.size() } -> std::convertible_to<std::size_t>;
};

template <typename T>
concept Hashable = requires(T t) {
    { std::hash<T>{}(t) } -> std::convertible_to<std::size_t>;
};

template <typename T>
concept Container = requires(T t) {
    typename T::value_type;
    typename T::iterator;
    { t.begin() } -> std::same_as<typename T::iterator>;
    { t.end()   } -> std::same_as<typename T::iterator>;
};
```

Inside `requires`:
- `expr;` — `expr` must be valid (compile).
- `{ expr } -> Concept;` — `expr` must be valid AND its type must satisfy `Concept`.
- `typename T::name;` — `T::name` must be a valid type.
- `requires (nested-concept);` — a nested `requires` clause.

### Constrained overloads

Multiple overloads with different concepts produce clean dispatch:

```cpp
template <std::integral T>     T abs(T x) { return x < 0 ? -x : x; }
template <std::floating_point T> T abs(T x) { return std::fabs(x); }
```

The compiler picks the more-constrained overload when multiple match. If both match equally, ambiguity error.

### `requires`-clause vs. `requires`-expression

These are different:

```cpp
template <typename T>
    requires Numeric<T>            // requires-CLAUSE (constraint)
T cube(T x) { return x * x * x; }

template <typename T>
concept Numeric = requires(T t) {  // requires-EXPRESSION (the body of a concept)
    t + t;
    t * t;
};
```

The **requires-clause** is a constraint applied to a template (or function). The **requires-expression** is a compile-time predicate. You can also nest them:

```cpp
template <typename T>
    requires requires(T t) { t.foo(); }   // requires-CLAUSE containing requires-EXPRESSION
void f(T t);
```

Slightly awkward syntax, but legal.

### `concept` vs. constraint composition

```cpp
template <typename T>
concept A = /* ... */;

template <typename T>
concept B = /* ... */;

template <typename T>
concept C = A<T> && B<T>;     // composition

template <typename T>
    requires A<T> && B<T>      // ad-hoc constraint
void f(T x);
```

Concepts compose. Constraints can use any boolean expression of concepts and `requires` expressions.

### Subsumption

A constraint `A && B` **subsumes** `A` — i.e., it's "more specific." When two overloads both match, the more-subsumed wins:

```cpp
template <typename T>
concept Movable = std::movable<T>;

template <typename T>
concept Copyable = std::copyable<T>;       // implies Movable

template <Movable T>  void f(T x) { /* generic */ }
template <Copyable T> void f(T x) { /* specialized */ }

f(int{});                                  // Copyable (more constrained) wins
```

Subsumption is checked structurally, not nominally. The compiler decomposes both constraints into atomic clauses and compares. `Copyable<T>` reduces to (roughly) `Movable<T> && std::is_copy_constructible_v<T>`, which subsumes `Movable<T>`.

### `std::ranges` and concepts in practice

C++20 ranges are built on concepts. Examples from the library:

```cpp
template <typename T>
concept range = requires(T& t) {
    std::ranges::begin(t);
    std::ranges::end(t);
};

template <typename T>
concept input_range = range<T> && std::input_iterator<std::ranges::iterator_t<T>>;

template <typename T>
concept random_access_range = range<T> &&
    std::random_access_iterator<std::ranges::iterator_t<T>>;
```

Algorithms constrain on these concepts, producing precise error messages when invariants break:

```cpp
template <std::ranges::random_access_range R>
void sort(R& r);                           // requires random access iterators

std::list<int> l = ...;
sort(l);                                    // ERROR: list iterator is bidirectional, not random-access
                                            //        clear, focused message
```

### Under the Hood

A concept is, at the implementation level, a `bool` value computed at compile time. The compiler evaluates each constraint to true or false, possibly deferring atomic constraints for subsumption analysis. Overload resolution is straightforward: viable overloads are those whose constraints are satisfied; the most-constrained wins.

Compilation time is comparable to or better than SFINAE for most cases — concepts are evaluated more directly, without the overhead of substituting into multiple `enable_if` chains.

### Interview Questions

**Q: Implement a concept `IndexableContainer` requiring `T::value_type`, `T::size()`, and `T::operator[]`.**

```cpp
template <typename T>
concept IndexableContainer = requires(T t, std::size_t i) {
    typename T::value_type;
    { t.size() } -> std::convertible_to<std::size_t>;
    { t[i] } -> std::same_as<typename T::value_type&>;
};
```

(Note: `operator[]` returning `T::value_type&` is appropriate for `vector`, but `string`'s and `bitset`'s differ. Adjust as needed.)

**Q: What's the difference between `std::same_as<T, U>` and `std::convertible_to<T, U>`?**

- `std::same_as<T, U>`: `T` and `U` are *exactly* the same type (after typedef stripping).
- `std::convertible_to<T, U>`: `T` is implicitly convertible to `U`.

For return-type checks in concepts, `convertible_to` is usually what you want — looser, allows implicit conversion to the expected type.

**Q: Why do concepts give better error messages than SFINAE?**

Because the compiler knows the *intent*. A SFINAE-based "no matching function" error means "we tried all overloads; none survived substitution; here's the trace of failures" — typically a screen of template instantiation context.

A concepts-based error means "the constraint `Sizeable<T>` failed because `T::size()` doesn't exist" — a focused, single-line diagnostic.

**Q: Implement a `function`-like concept that validates a callable signature.**

```cpp
template <typename F, typename R, typename... Args>
concept Callable = requires(F f, Args... args) {
    { f(args...) } -> std::convertible_to<R>;
};

template <typename T>
    requires Callable<T, void, int>
void run(T callable) { callable(42); }
```

Or use `std::invocable`:

```cpp
template <std::invocable<int> F>
void run(F f) { f(42); }
```

`std::invocable<F, Args...>` checks that `f` can be called with `Args...`.

**Q: When would I prefer `requires` clauses on overloads vs. `if constexpr` inside one function?**

- **`requires` clauses** when you want **distinct overloads** with different signatures or implementations. The compiler picks the right one at the call site; the call site is clean.
- **`if constexpr`** when you have **one logical function** with type-based branching internally. Useful when the branches share a lot of code or when you don't want the API to expose multiple overloads.

For "do different things based on T" with similar signatures, `if constexpr` is often cleaner. For "each `T` category needs a fundamentally different function," constrained overloads are better.

### Production Patterns

1. **Concepts on every public template.** Replaces "documentation in comments" with compiler-enforced contracts.

2. **`std::ranges` for new generic algorithms.** Built on concepts; clean error messages.

3. **`requires` clauses to disambiguate constructors:**
   ```cpp
   template <typename T>
   class Holder {
   public:
       template <typename U>
           requires std::constructible_from<T, U&&> &&
                    (!std::same_as<std::remove_cvref_t<U>, Holder>)
       Holder(U&& u);
   };
   ```
   The second condition prevents the forwarding-ref ctor from hijacking copy/move.

4. **`std::invocable` and `std::predicate`** for higher-order functions:
   ```cpp
   template <std::ranges::range R, std::predicate<std::ranges::range_value_t<R>> P>
   auto count_if(R&& r, P pred);
   ```

5. **Concept hierarchies that match domain semantics:**
   ```cpp
   template <typename T>
   concept Packet = requires(T p) {
       { p.length() } -> std::convertible_to<std::size_t>;
       { p.data()   } -> std::convertible_to<const std::byte*>;
   };

   template <Packet P>
   void enqueue(P&& packet);
   ```

### Pitfalls

- **Concept definitions can recursively reference themselves** in surprising ways. Stack overflow during compilation is a sign of recursive concept evaluation.
- **Subsumption rules** are intricate. If you're surprised by which overload won, the answer is usually "the more-constrained one"; if both are equally constrained, ambiguity.
- **`requires` followed by another `requires`** is the requires-requires syntax: the outer is a clause, the inner is an expression. Confusing but legal.
- **Concepts don't help dynamic polymorphism** — they're compile-time. For runtime "looks like a duck," use type erasure (Chapter 18).
- **Backwards compatibility:** code using concepts won't compile on C++17. If you need cross-version support, gate concept usage behind `#ifdef __cpp_concepts` or feature-test macros.

---

## 22. Variadic Templates, Packs, Fold Expressions

Variadic templates and parameter packs let templates accept any number of types or values. Fold expressions (C++17) collapse packs with operators. Together, they enable factory functions, type-list metaprogramming, and elegant variadic algorithms.

### Parameter packs

```cpp
template <typename... Ts>          // template parameter pack
void f(Ts... args) {                // function parameter pack
    constexpr std::size_t n = sizeof...(Ts);     // pack size
    constexpr std::size_t m = sizeof...(args);   // same
    static_assert(n == m);
}

f(1, 2.5, "hi");                    // Ts = {int, double, const char*}, n = 3
```

Packs aren't "types" you can pass around freely. You can:
- Take their size with `sizeof...(pack)`.
- Expand them with `pack...` in certain contexts.

### Pack expansion

The `pack...` syntax expands a pack in a comma-separated context:

```cpp
template <typename... Ts>
auto sum(Ts... args) { return (args + ...); }   // fold

template <typename... Ts>
void print(Ts... args) {
    log(args...);                                 // expands to log(arg1, arg2, ...)
}

template <typename... Ts>
auto make_tuple(Ts&&... args) {
    return std::tuple<std::decay_t<Ts>...>(std::forward<Ts>(args)...);
                                                  // expands type list AND argument list
}
```

Expansion contexts:
- Function call argument list: `f(args...)`.
- Initializer lists: `{args...}`.
- Template argument lists: `Tuple<Ts...>`.
- Base specifier lists: `class D : Bases... { };`.
- Capture lists in lambdas (C++20): `[args...]`.

### Patterns and pack expansion

The "pattern" before the `...` is repeated for each pack element:

```cpp
template <typename... Ts>
auto pair_each(Ts... args) {
    return std::make_tuple(std::pair{args, args}...);
    // Pattern: std::pair{args, args}
    // Expanded: std::pair{a1, a1}, std::pair{a2, a2}, ...
}
```

You can use functions in the pattern:

```cpp
template <typename... Ts>
void print_lengths(const Ts&... args) {
    ((std::cout << args.size() << '\n'), ...);
}
```

The `(... , ...)` is a fold over the comma operator.

### Fold expressions (C++17)

A **fold expression** collapses a pack with a binary operator. Four forms:

```cpp
( pack op ... )         // unary right fold:  p1 op (p2 op (p3 op ...))
( ... op pack )         // unary left fold:   ((... op p1) op p2) ...
( pack op ... op init ) // binary right fold
( init op ... op pack ) // binary left fold
```

```cpp
template <typename... Ts>
auto sum(Ts... args) { return (args + ...); }       // right fold

template <typename... Ts>
auto product(Ts... args) { return (... * args); }   // left fold

template <typename... Ts>
auto sum_init(Ts... args) { return (0 + ... + args); }  // binary left fold with init
                                                         // works on empty pack: returns 0
```

Why left vs right matters: floating-point addition isn't associative, so `(a + b) + c` differs from `a + (b + c)` in the LSBs.

### Empty pack handling

Unary folds on an empty pack are ill-formed for most operators, with three exceptions: `&&` (returns `true`), `||` (`false`), and `,` (returns `void()`):

```cpp
template <typename... Ts>
bool all_ok(Ts... t) { return (t && ...); }
all_ok();                  // true (empty fold)

template <typename... Ts>
auto sum_must_have(Ts... t) { return (t + ...); }
sum_must_have();           // ERROR: empty fold of + is ill-formed
```

Use binary folds (with init) to handle empty packs:

```cpp
template <typename... Ts>
auto sum_safe(Ts... t) { return (0 + ... + t); }
sum_safe();                // 0
```

### Comma fold (the workhorse)

```cpp
template <typename... Ts>
void print_each(Ts... args) {
    ((std::cout << args << '\n'), ...);
}
```

The pattern is `std::cout << args << '\n'` (returning a stream, used here as the comma operator's left operand). The fold expands to:

```cpp
((std::cout << arg1 << '\n'), ((std::cout << arg2 << '\n'), ...));
```

Each subexpression is a side-effect operation.

For clean per-element actions with exception safety, this is a common pattern:

```cpp
template <typename... Ts>
void apply_all(Ts&&... args) {
    (some_func(std::forward<Ts>(args)), ...);
}
```

### Pre-C++17: recursive variadic templates

Before fold expressions, variadics required recursion:

```cpp
void print() { std::cout << '\n'; }                  // base case

template <typename T, typename... Rest>
void print(const T& first, const Rest&... rest) {
    std::cout << first << ' ';
    print(rest...);                                   // recurse
}
```

Modern code uses fold expressions. Recursion is still needed for some patterns (heterogeneous accumulation, type-list manipulation) but is rarely the cleanest answer.

### Type-list metaprogramming

You can store a pack as the parameters of a class template (a "type list"):

```cpp
template <typename... Ts>
struct TypeList {};

using MyTypes = TypeList<int, double, std::string>;

template <typename TL>
struct length;

template <typename... Ts>
struct length<TypeList<Ts...>>
    : std::integral_constant<std::size_t, sizeof...(Ts)> {};

static_assert(length<MyTypes>::value == 3);
```

Operations on type lists (head, tail, indexing, transformation, filtering) are common in libraries. Boost.Hana and `boost::mp11` provide rich versions.

### Under the Hood

Pack expansion happens at compile time — there's no runtime cost. The compiler instantiates a separate function for each unique pack, just like with regular templates.

`sizeof...(pack)` is a compile-time constant. `(args + ...)` lowers to a left-associative chain of additions, exactly as if you wrote it by hand.

### Interview Questions

**Q: Implement a `make_unique`-like factory using variadics.**

```cpp
template <typename T, typename... Args>
std::unique_ptr<T> my_make_unique(Args&&... args) {
    return std::unique_ptr<T>(new T(std::forward<Args>(args)...));
}
```

Three things to notice:
1. **`Args&&...`** — pack of forwarding references.
2. **`std::forward<Args>(args)...`** — forward each element. The pattern is `std::forward<Args>(args)`; the `...` expands.
3. **Left-to-right ordering** — pack expansion preserves order.

**Q: Implement a print function that adds spaces between args.**

```cpp
template <typename First, typename... Rest>
void print(const First& first, const Rest&... rest) {
    std::cout << first;
    ((std::cout << ' ' << rest), ...);
    std::cout << '\n';
}
```

The fold prepends a space before each remaining arg.

**Q: How do you check that all types in a pack satisfy a concept?**

```cpp
template <typename... Ts>
concept AllIntegral = (std::integral<Ts> && ...);

template <AllIntegral... Ts>
auto sum(Ts... args) { return (args + ... + 0); }
```

`(std::integral<Ts> && ...)` is a fold over `&&`. For empty pack, returns `true`.

**Q: What's the difference between `f(args...)` and `f((args, ...))`?**

`f(args...)` — pack expansion: `f(arg1, arg2, ...)`. Each is a separate argument.

`f((args, ...))` — pack expansion of the **comma operator**: each `args` is evaluated, and only the **last** result is the value passed to `f`. Equivalent to `f((arg1, arg2, ..., argN))` which, due to comma-operator semantics, is `f(argN)` — only one argument.

The comma fold is occasionally useful when you want to evaluate side effects on each pack element but only pass one (or zero, with `void`) result onward.

**Q: Why does this print "5 4 3 2 1" instead of "1 2 3 4 5"?**

```cpp
template <typename... Ts>
void f(Ts... args) {
    int dummy[] = { (std::cout << args << ' ', 0)... };
}

f(1, 2, 3, 4, 5);                  // "1 2 3 4 5"
```

It actually prints "1 2 3 4 5" — *array initialization is evaluated left-to-right* (since C++17). Pre-C++17 there were some surprising orderings; the standard fixed evaluation order in many of these contexts.

If you saw "5 4 3 2 1" in old code, it was likely from function-call argument ordering (which was, and partly still is, unspecified in some cases).

### Production Patterns

1. **Variadic factories.** `make_unique`, `emplace_back`, custom factories.

2. **Variadic logging:**
   ```cpp
   template <typename... Args>
   void log(Args&&... args) {
       ((std::cerr << std::forward<Args>(args) << ' '), ...);
       std::cerr << '\n';
   }
   ```

3. **`std::tuple` and structured bindings.** Powerful for returning multiple values, type-list manipulation, and ad-hoc record types.

4. **Variadic `apply` / `invoke`:**
   ```cpp
   template <typename F, typename... Args>
   auto invoke_with_log(F&& f, Args&&... args)
       -> decltype(std::forward<F>(f)(std::forward<Args>(args)...))
   {
       log("call");
       return std::forward<F>(f)(std::forward<Args>(args)...);
   }
   ```

5. **Type-list metaprogramming** for compile-time DSLs and configuration.

### Pitfalls

- **Empty fold of an operator other than `&&`/`||`/`,`** is ill-formed. Use binary folds with init to be safe.
- **`std::forward<Args>(args)...` not `std::forward(args)...`** — the type must be specified.
- **Pack expansion order** is preserved (left to right). Side-effect ordering across the pack matters.
- **`sizeof...(pack)`** is a constant, but you can't iterate over packs at runtime — you have to expand or recurse at compile time.
- **Confusion between template parameter packs and function parameter packs** — they're paired (template `typename... Ts` with function `Ts... args`). Both are needed for variadic function templates.

---

## 23. Tag Dispatch and Policy Classes

Tag dispatch and policy classes are pre-concepts patterns for selecting algorithm behavior based on type properties. Concepts (Chapter 21) and `if constexpr` cover most of the ground today, but understanding tag dispatch is essential for reading library code and for cases where concepts aren't expressive enough.

### Tag dispatch

A **tag** is an empty type used to select an overload. The classic example: STL iterator categories.

```cpp
namespace std {
    struct input_iterator_tag {};
    struct output_iterator_tag {};
    struct forward_iterator_tag       : public input_iterator_tag {};
    struct bidirectional_iterator_tag : public forward_iterator_tag {};
    struct random_access_iterator_tag : public bidirectional_iterator_tag {};
    struct contiguous_iterator_tag    : public random_access_iterator_tag {};   // C++20
}
```

These tags carry no data; they exist purely to be used as overload selectors:

```cpp
template <typename Iter>
typename std::iterator_traits<Iter>::difference_type
distance_impl(Iter first, Iter last, std::random_access_iterator_tag) {
    return last - first;                       // O(1)
}

template <typename Iter>
typename std::iterator_traits<Iter>::difference_type
distance_impl(Iter first, Iter last, std::input_iterator_tag) {
    auto count = 0;
    while (first != last) { ++first; ++count; }
    return count;                              // O(n)
}

template <typename Iter>
auto distance(Iter first, Iter last) {
    using cat = typename std::iterator_traits<Iter>::iterator_category;
    return distance_impl(first, last, cat{});
}
```

Calling `distance(v.begin(), v.end())` for `vector` invokes the random-access version (O(1)); for `list`, the input version (O(n)). The dispatch happens at compile time, with **inheritance ensuring "fallback":** a `random_access_iterator_tag` IS-A `bidirectional_iterator_tag` IS-A `forward_iterator_tag` IS-A `input_iterator_tag`. So if only the `input_iterator_tag` overload is provided, vector iterators still match (via inheritance).

### When to use tag dispatch

In modern code, **`if constexpr`** is usually cleaner:

```cpp
template <typename Iter>
auto distance(Iter first, Iter last) {
    using cat = typename std::iterator_traits<Iter>::iterator_category;
    if constexpr (std::is_base_of_v<std::random_access_iterator_tag, cat>) {
        return last - first;
    } else {
        auto count = 0;
        while (first != last) { ++first; ++count; }
        return count;
    }
}
```

Or **concept-constrained overloads** in C++20:

```cpp
template <std::random_access_iterator Iter>
auto distance(Iter first, Iter last) { return last - first; }

template <std::input_iterator Iter>
auto distance(Iter first, Iter last) { /* O(n) version */ }
```

Tag dispatch remains useful when:
- The "tags" carry semantic meaning beyond a boolean check (categories, traits hierarchies).
- You need to use the tag at runtime as a value (rare).
- Compatibility with C++03/11/14 codebases that established tag-dispatch patterns.

### Policy classes

A **policy class** is a template parameter that carries behavior, not data. Classic example: `std::basic_string<CharT, Traits, Allocator>`, where `Traits` is a policy controlling character comparison and `Allocator` is a policy for memory.

```cpp
template <typename T,
          typename Allocator = std::allocator<T>>
class my_vector {
    // ... uses Allocator for all allocations ...
};
```

Policies trade off:
- **Pros:** flexibility, type-system-checked correctness, zero runtime overhead.
- **Cons:** the policy becomes part of the type signature; templates aren't drop-in compatible across policies.

### Comparator policies

```cpp
template <typename T,
          typename Compare = std::less<T>>
class sorted_set {
    std::vector<T> data_;
public:
    void insert(T x) {
        auto pos = std::lower_bound(data_.begin(), data_.end(), x, Compare{});
        data_.insert(pos, std::move(x));
    }
};

sorted_set<int> s1;                          // ascending
sorted_set<int, std::greater<>> s2;          // descending
```

The compare policy is a parameter; the implementation uses it for ordering decisions.

### Allocator policies

```cpp
template <typename T,
          typename Alloc = std::allocator<T>>
class buffer {
    Alloc                                            alloc_;
    typename std::allocator_traits<Alloc>::pointer  data_;
    std::size_t                                      size_;
public:
    buffer(std::size_t n, const Alloc& a = Alloc{})
        : alloc_(a), size_(n)
    {
        data_ = std::allocator_traits<Alloc>::allocate(alloc_, n);
    }
    ~buffer() {
        std::allocator_traits<Alloc>::deallocate(alloc_, data_, size_);
    }
};
```

Allocator policies let users customize memory acquisition: pool allocators, NUMA-aware allocators, debug-tracking allocators.

### Type traits as policies

A common pattern: the policy is a traits class with static functions. Used in `std::char_traits` for `std::basic_string`:

```cpp
template <>
struct char_traits<char> {
    using char_type = char;
    static constexpr int eq(char a, char b) noexcept { return a == b; }
    static constexpr int lt(char a, char b) noexcept { return a < b; }
    // ... many more ...
};
```

User code can specialize `char_traits` for custom string behavior (case-insensitive comparison, etc.) without subclassing.

### Under the Hood

Tag dispatch is pure compile-time; the dispatch is overload resolution at the call site. Policies are template parameters; each instantiation of the templated class is a fresh type with the policy baked in.

Both have **zero runtime overhead** when the policy or tag implementation is empty (Empty Base Optimization handles the empty-class storage; the compiler inlines through the static functions).

### Interview Questions

**Q: Implement `std::distance` using tag dispatch.**

(See above.)

**Q: When would you prefer tag dispatch over `if constexpr`?**

- When the dispatching is on a **type hierarchy** with semantically meaningful inheritance (iterator categories).
- When the implementations are large and you'd rather they be in separate functions (versus all in one with branches).
- When you're maintaining C++14 or earlier code.

For most new C++17+ code, `if constexpr` is simpler.

**Q: What's the cost of an empty policy class?**

Zero (with EBO and `[[no_unique_address]]`). An empty policy class adds no size to the containing object, and its static functions inline at the call site.

```cpp
template <typename T, typename Compare = std::less<T>>
class Set {
    [[no_unique_address]] Compare cmp_;     // C++20
    std::vector<T> data_;
};
// sizeof(Set<int>) == sizeof(std::vector<int>)
```

**Q: How do you write a policy class that carries state?**

Make the policy class non-empty and pass an instance:

```cpp
template <typename T, typename Compare = std::less<T>>
class Set {
    Compare cmp_;
    std::vector<T> data_;
public:
    Set(Compare cmp = Compare{}) : cmp_(std::move(cmp)) {}
};

auto cmp = [](int a, int b) { return std::abs(a) < std::abs(b); };
Set<int, decltype(cmp)> s(cmp);
```

Each `cmp_` is the lambda's closure; the type is captured in the template parameter.

**Q: What's the difference between policies and traits?**

- **Policies** carry **behavior** — algorithms, customization points, callable strategies.
- **Traits** carry **type information** — `iterator_traits<Iter>::value_type`, `numeric_limits<T>::max()`.

There's overlap (`char_traits` is more "trait" than "policy"), but the distinction is useful.

### Production Patterns

1. **Allocator policies for memory customization.** Standard containers all support this — `std::vector<T, MyAllocator>`. For pool-allocated, NUMA-aware, debug, or shared-memory contexts.

2. **Comparator policies for orderings.** `std::set`, `std::map`, `std::priority_queue`. Custom comparators for domain-specific orderings.

3. **Tag dispatch in the standard library:** iterator categories, execution policies (`std::execution::par`).

4. **Custom traits classes** for type-system extensions:
   ```cpp
   template <typename T> struct is_packet_type : std::false_type {};
   template <> struct is_packet_type<EthernetFrame> : std::true_type {};
   template <> struct is_packet_type<IPv4Packet>   : std::true_type {};
   ```

5. **Combining concepts and policies:** a constrained template with a customization point.

### Pitfalls

- **Tag dispatch with overload resolution requires that the tag types have correct inheritance.** Get the IS-A relationships wrong, and the wrong overload is selected.
- **Policy classes change the type.** `std::vector<int, Alloc1>` and `std::vector<int, Alloc2>` are different types and don't interconvert. Generic code that takes "any vector of int" must accept the allocator as a template parameter.
- **Stateful policies can change `sizeof`.** A vector with a stateful allocator may be larger than one with the default. Containers may not fit your assumption of "tiny by default."
- **EBO requires inheritance** for empty policies to be size-zero. C++20 `[[no_unique_address]]` is more flexible for member storage.

---


# Part VI — Concurrency at Depth

## 24. The C++ Memory Model

C++11 introduced a formal **memory model** specifying how multi-threaded programs behave. Before C++11, the language was silent on threads — pthread/Win32 code worked only because compiler vendors avoided certain optimizations. C++11 made the rules precise so portable lock-free programming is finally possible. Senior interviews drill on this material.

### Core concepts

- **Object** — a region of storage with a type.
- **Read** / **write** — accesses to an object.
- **Conflict** — two accesses to the same object where at least one is a write.
- **Data race** — a conflict on a non-atomic object without a happens-before relationship between the accesses.
- **Undefined behavior (UB)** — what a data race causes.

The model is built on **happens-before** — a partial order over operations across threads. If `A` happens-before `B`, then any thread that observes `B` must also observe the effects of `A`. If two operations are *not* ordered by happens-before and they conflict, you have a data race → UB.

### Building happens-before

Within a single thread, **sequenced-before** orders operations as written (with some exceptions for unsequenced expressions). Across threads, **synchronizes-with** edges connect operations through synchronization primitives:

- A `release` store on an atomic synchronizes-with an `acquire` load on the same atomic that observes it.
- A `mutex::unlock` synchronizes-with a subsequent `mutex::lock` on the same mutex.
- `std::thread::join` on thread T synchronizes-with the start of T (everything T did happens-before the post-join code).

Happens-before is the **transitive closure** of sequenced-before and synchronizes-with.

### What "synchronizes-with" buys you

Once `A` happens-before `B`, all of `A`'s side effects (including writes to non-atomic memory) are visible to `B`. This is what lets you:

```cpp
std::atomic<bool> ready{false};
int               data;

// Producer
data = compute();                                   // 1
ready.store(true, std::memory_order_release);      // 2

// Consumer
while (!ready.load(std::memory_order_acquire));    // 3
use(data);                                          // 4
```

If 3 reads `true`, then 2 happens-before 3 (release/acquire on the same atomic). 1 happens-before 2 (sequenced). 3 happens-before 4 (sequenced). Therefore 1 happens-before 4 — `use(data)` sees the value of `data` written by `compute()`. **Without** the atomic synchronization, the compiler and CPU may reorder, cache, or fail to publish the write to `data`, leading to UB.

### What's not in the model

- **Wall-clock ordering.** "After" and "before" in C++ are about happens-before, not absolute time. Two unrelated threads may see operations in different "orders" and the program is correct.
- **Speculative reads** "from the future." The model forbids causality cycles — a load can't observe a store that happens-before it via reasoning that depends on the load itself.

### Sequential consistency

`std::memory_order_seq_cst` (the default for `std::atomic` ops) imposes additional constraints: **all** seq_cst operations across all threads have a single, global, total order consistent with each thread's program order. This is the strongest (and most expensive) memory ordering.

Most operations on `std::atomic` default to `seq_cst` if you don't specify. For correct-but-not-fastest code, leave the default.

### Relaxed atomics

`std::memory_order_relaxed` provides only **atomicity** — no ordering. Reads and writes are atomic (no torn reads or writes), but the compiler and CPU are free to reorder them with other memory operations.

```cpp
std::atomic<int> counter{0};

// Each thread runs:
counter.fetch_add(1, std::memory_order_relaxed);
```

Counter increments are atomic — no lost updates. But `counter`'s value isn't ordered with anything else; you can't use it to gate other state.

### Under the Hood

On x86 (TSO — Total Store Order), most loads have natural acquire semantics and stores have natural release semantics. The exceptions:
- **`seq_cst` stores require a fence** (`mfence` or `lock`-prefixed instruction).
- **`seq_cst` loads** are normal loads (TSO already provides acquire).

On ARM (weakly ordered), `acquire` and `release` are not free — they require `dmb` fences or LDAR/STLR (acquire-load / release-store) instructions.

The cost of `relaxed` < `acquire`/`release` < `seq_cst`. Choose the weakest order that's correct.

### Interview Questions

**Q: What's a data race?**

Two threads accessing the same memory location, at least one of them writing, with no happens-before relationship between the accesses, on a non-atomic object. Result: undefined behavior. The compiler may produce **anything** — your program is no longer C++.

The key word is "non-atomic." Concurrent atomic operations are *not* data races (they are well-defined by the atomic ordering). Concurrent non-atomic operations without synchronization are data races.

**Q: Show me the simplest correct producer-consumer.**

```cpp
std::atomic<bool> ready{false};
std::string       data;

// Producer
data = "hello";
ready.store(true, std::memory_order_release);

// Consumer
while (!ready.load(std::memory_order_acquire));
std::cout << data;
```

The `release` on the producer's `ready.store` synchronizes-with the `acquire` on the consumer's `ready.load`. This makes the producer's write to `data` happen-before the consumer's read of `data`.

If you use `relaxed` instead of `release`/`acquire`, this is a data race on `data`.

**Q: What's "happens-before"?**

A partial order over operations in a multithreaded program. Defined as:
- **Sequenced-before** within a thread (the source-order, mostly).
- **Synchronizes-with** edges from atomic operations or mutex/thread primitives.
- The transitive closure of the above.

If `A` happens-before `B`, then a thread that observes `B` also observes everything `A` did. The compiler and CPU are required to preserve this; they're free to reorder operations *not* connected by happens-before.

**Q: Is `volatile` useful for multithreading?**

**No.** `volatile` was never meant for thread synchronization. It tells the compiler "this memory may change outside the program's control" — useful for memory-mapped I/O. It does not provide:
- Atomicity.
- Ordering with respect to other memory operations.
- Visibility across threads.

For multithreading in C++, use `std::atomic`. `volatile std::atomic<T>` exists for the rare case of atomic memory-mapped I/O.

**Q: What's the difference between `volatile` and `std::atomic`?**

| | `volatile T` | `std::atomic<T>` |
|---|---|---|
| Atomicity | No (read/write may tear) | Yes |
| Cross-thread ordering | No | Yes (per memory_order) |
| Compiler can elide redundant ops | No | Sometimes |
| Use case | Memory-mapped I/O, signal handlers | Multithreading |

`volatile` says "don't optimize this access." `atomic` says "this access is well-defined for concurrent use."

### Production Patterns

1. **Lock-based code first.** `std::mutex` + a regular variable is correct and simple. Reach for atomics only when profiling shows lock contention.

2. **`std::atomic<T>` for simple shared values:** counters, flags, single pointers. Pair `release`/`acquire` for handoff.

3. **Document memory ordering choices.** A `relaxed` operation is correct only in context — the comment that explains *why* is more important than the code.

4. **Design for happens-before clarity.** "Thread A computes X then publishes; thread B reads the publish then uses X" is clean. Anything more clever needs careful reasoning.

5. **Test under TSan.** ThreadSanitizer catches data races at runtime. Run your test suite under `-fsanitize=thread` regularly.

### Pitfalls

- **Volatile for threads.** Non-portable, broken on weakly-ordered architectures.
- **Assuming program order across threads.** "I wrote A then B; surely thread 2 sees them in that order." Not without synchronization.
- **Implicit `seq_cst` everywhere is correct but slow.** Profile; lower memory order where it's safe.
- **Mixing atomic and non-atomic accesses to the same object.** Mostly UB; the standard has narrow exceptions for object construction.

---

## 25. Memory Orderings — When to Use Each

`std::memory_order` has six values. Most code uses two (`seq_cst` and `relaxed`); two more (`acquire` and `release`) are common in lock-free; the last two (`consume`, `acq_rel`) are rare.

### The six orderings

| Order | What it guarantees |
|-------|---------------------|
| `relaxed` | Atomicity only. No ordering with other ops. |
| `consume` | Like acquire, but only orders dependent reads. (Effectively deprecated; treated as acquire.) |
| `acquire` | On loads: subsequent reads/writes can't be reordered before this load. |
| `release` | On stores: prior reads/writes can't be reordered after this store. |
| `acq_rel` | On RMW (read-modify-write): both acquire-on-load-side and release-on-store-side. |
| `seq_cst` | All seq_cst ops across all threads have a single global order. |

### When to use each

**`memory_order_seq_cst`** — the default; the safest. Use when you can't quickly reason that a weaker order is correct. The cost is one full fence on most architectures.

**`memory_order_relaxed`** — atomicity without ordering. Use cases:
- Counters that don't gate other state: `++stats.packets_received;`
- Flags read independently with no implication for other variables.
- Reference counts: incrementing a `shared_ptr` ref count is `relaxed` (the standard library uses this); decrement is `acq_rel` (the destructor must see all prior writes).

```cpp
std::atomic<long> counter{0};

void incr() { counter.fetch_add(1, std::memory_order_relaxed); }   // OK
long read() { return counter.load(std::memory_order_relaxed); }    // OK if independent of other state
```

**`acquire` / `release`** — paired for cross-thread handoff:

```cpp
std::atomic<bool> ready{false};
SomeData          data;

// Producer
data = produce();
ready.store(true, std::memory_order_release);     // publishes data

// Consumer
while (!ready.load(std::memory_order_acquire));   // sees publish
use(data);                                          // safe to read
```

The `release` on the producer's store synchronizes-with the `acquire` on a consumer's load that **observes** the released value.

**`acq_rel`** — for RMW operations that both acquire (visible from prior threads' releases) and release (made visible to subsequent threads' acquires):

```cpp
std::atomic<Node*> head;
Node* old_head = head.load(std::memory_order_relaxed);
Node* new_node = new Node(...);
new_node->next = old_head;
while (!head.compare_exchange_weak(old_head, new_node,
                                   std::memory_order_release,    // success
                                   std::memory_order_relaxed))   // failure
    new_node->next = old_head;
```

For "Treiber stack" pushes: success requires `release` (publish the new node); the load-side of CAS can be relaxed (the value is just for the next attempt). Some implementations use `acq_rel` to be conservative; `release` + `relaxed` is correct here.

**`memory_order_consume`** is technically defined to provide ordering only for "carries-a-dependency" reads. In practice, every compiler treats it as `acquire` because the dependency analysis is too hard. **Don't use `consume`** — write `acquire` instead. It's effectively deprecated.

### Cost on common architectures

| Architecture | `relaxed` | `acquire` / `release` | `seq_cst` |
|--------------|-----------|------------------------|-----------|
| x86-64 (TSO) | Free | Free (loads / stores natural) | Stores need `mfence` (or `lock`); ~10-30 cycles |
| ARMv8 | Free | LDAR / STLR (1-2 cycles) | DMB ISH on stores (3-10 cycles) |
| ARMv7 | Free | DMB ISH (10+ cycles) | DMB ISH (10+ cycles) |
| POWER | Free | lwsync (~5 cycles) | sync (~30 cycles) |

On x86, `acquire`/`release` cost the same as `relaxed`; you mostly pay only for `seq_cst`. On ARM, the gap between relaxed and acquire/release is small; the gap between acquire/release and seq_cst is significant.

### The "sequentially consistent" total order

`seq_cst` adds: not just per-pair synchronization, but a **single global order** of all seq_cst operations consistent with each thread's program order. The classic example showing why this matters is **Independent Reads of Independent Writes** (IRIW):

```cpp
std::atomic<int> x{0}, y{0};

// Thread 1: x.store(1, ...);
// Thread 2: y.store(1, ...);
// Thread 3: r1 = x.load(...); r2 = y.load(...);
// Thread 4: r3 = y.load(...); r4 = x.load(...);
```

With acquire/release, threads 3 and 4 might disagree about the order of x's and y's writes (legal). With seq_cst, they must agree (forbidden to disagree).

Most code doesn't need seq_cst's global agreement. But proving correctness with weaker orderings is hard, so seq_cst is the safe default.

### Under the Hood

Per-architecture lowering examples:

```cpp
// x86-64 lowering
atomic.load(relaxed)       → mov                     ; just a load
atomic.load(acquire)       → mov                     ; same — TSO gives acquire free
atomic.load(seq_cst)       → mov                     ; same — TSO

atomic.store(relaxed, x)   → mov                     ; just a store
atomic.store(release, x)   → mov                     ; same — TSO gives release free
atomic.store(seq_cst, x)   → xchg [mem], reg         ; or mov + mfence

atomic.fetch_add(relaxed, 1) → lock xadd
atomic.fetch_add(acq_rel, 1) → lock xadd             ; same
atomic.fetch_add(seq_cst, 1) → lock xadd             ; same — lock-prefix is full barrier
```

```cpp
// ARMv8 lowering
atomic.load(relaxed)       → ldr
atomic.load(acquire)       → ldar                    ; load-acquire register
atomic.load(seq_cst)       → ldar                    ; same

atomic.store(relaxed, x)   → str
atomic.store(release, x)   → stlr                    ; store-release register
atomic.store(seq_cst, x)   → stlr                    ; same — but extra fence may be needed for SC
```

### Interview Questions

**Q: Implement a thread-safe singleton with `std::atomic`.**

```cpp
class Singleton {
    static std::atomic<Singleton*> instance_;
    static std::mutex              mu_;
public:
    static Singleton* get() {
        Singleton* p = instance_.load(std::memory_order_acquire);
        if (!p) {
            std::lock_guard<std::mutex> lk(mu_);
            p = instance_.load(std::memory_order_relaxed);   // re-check under lock
            if (!p) {
                p = new Singleton{};
                instance_.store(p, std::memory_order_release);
            }
        }
        return p;
    }
};
```

This is **double-checked locking** done correctly. The acquire on the fast-path load synchronizes-with the release in the slow path's store, guaranteeing that `*p` is initialized before another thread reads it.

But — **just use `static Singleton instance;`** in a function. C++11+ guarantees thread-safe initialization of function-local statics. Simpler, faster, no atomics needed.

**Q: When is `relaxed` correct?**

When the value being read/written **doesn't gate other state**. Examples:
- Statistics counters (rx_packets, rx_bytes).
- A flag read once-and-only-once; nothing else depends on it.
- The `fetch_add` for `shared_ptr` ref counts (the standard library uses relaxed).

Counter-example: a "ready" flag for handoff is **not** safe with relaxed — the consumer reading "ready" must also see the data. Use `release`/`acquire`.

**Q: Why does `shared_ptr`'s ref-count increment use `relaxed` but decrement use `acq_rel`?**

Increment: the act of taking another shared_ptr increases the count. The new owner doesn't need to see anything special — it just wants atomicity. **Relaxed.**

Decrement: the act of releasing a shared_ptr might be the last release. If so, the destructor runs. The destructor needs to see all prior writes by other owners. So the decrement must be `acquire` (to see those writes). And the decrement is also a "release" of this owner's view. Hence `acq_rel`.

**Q: Show me code where `seq_cst` is needed but `acquire`/`release` is insufficient.**

The IRIW example, simplified — Dekker's algorithm:

```cpp
std::atomic<int> x{0}, y{0};
int r1, r2;

// Thread 1
x.store(1, std::memory_order_release);
r1 = y.load(std::memory_order_acquire);

// Thread 2
y.store(1, std::memory_order_release);
r2 = x.load(std::memory_order_acquire);
```

With release/acquire, both `r1 == 0` and `r2 == 0` are allowed (thread 1's load completes before thread 2's store; thread 2's load completes before thread 1's store; the orders are independent). With seq_cst, this outcome is forbidden — the global total order rules out both reads observing zero.

This matters for mutex implementations and a few other algorithms. Most code doesn't depend on it.

**Q: What's wrong with this lock-free code?**

```cpp
std::atomic<int> ready{0};
int data = 0;

// Thread A
data = 42;
ready.fetch_add(1, std::memory_order_relaxed);

// Thread B
while (ready.load(std::memory_order_relaxed) == 0);
std::cout << data;
```

Data race on `data`. The `relaxed` ordering doesn't establish happens-before between thread A's write of `data` and thread B's read. Thread B may see `ready == 1` but `data == 0` (or any other value).

Fix: `release` on the store, `acquire` on the load.

### Production Patterns

1. **Default to `seq_cst`.** Then profile. Lower the order only when (a) profiling shows it matters and (b) you can prove correctness with the weaker order.

2. **`relaxed` for stats counters.** Per-CPU counters with relaxed increments and a global sum on read.

3. **Release/acquire for handoff** between threads where one publishes data and another consumes. This is the bread-and-butter pattern.

4. **Don't use `consume`.** Use `acquire`.

5. **Document orderings in comments.** "Relaxed because counter is read independently of other state."

### Pitfalls

- **`relaxed` is dangerous when a flag gates other state.** Always check: "if I read this atomic, do I depend on other writes being visible?"
- **`seq_cst` everywhere is slow on weakly-ordered architectures.** Especially ARM. Profile.
- **Mixed orderings in a CAS**: success and failure can have different orderings. The failure must be no stronger than success. Get this consistent.
- **Compiler-only fences (`std::atomic_signal_fence`)** vs. **CPU fences (`std::atomic_thread_fence`)** differ. The signal fence is for signal handlers / coroutines on the same thread; the thread fence is for cross-thread synchronization.

---

## 26. CAS, ABA, and Lock-Free Stacks

Lock-free programming uses atomic operations — primarily **compare-and-swap (CAS)** — to coordinate threads without locks. The advantages: no priority inversion, no deadlock, often better tail latency. The pitfalls: subtle correctness bugs (ABA), tricky memory reclamation, and complexity.

### Compare-and-swap

```cpp
bool atomic<T>::compare_exchange_strong(T& expected, T desired,
                                        memory_order success,
                                        memory_order failure) noexcept;

bool atomic<T>::compare_exchange_weak(T& expected, T desired,
                                      memory_order success,
                                      memory_order failure) noexcept;
```

Semantics: **atomically**, if the current value equals `expected`, replace it with `desired` and return true; otherwise, write the actual current value into `expected` and return false.

`compare_exchange_weak` may **spuriously fail** even when the comparison would succeed — useful in tight retry loops because it generates better assembly on weakly-ordered architectures (no inner loop needed).

`compare_exchange_strong` does not spuriously fail. Use it when you don't need a loop or where spurious failure would be expensive.

### A canonical CAS loop

```cpp
std::atomic<long> sum;

void add_squared(long x) {
    long old = sum.load(std::memory_order_relaxed);
    long target = old + x * x;
    while (!sum.compare_exchange_weak(old, target,
                                       std::memory_order_relaxed)) {
        target = old + x * x;
    }
}
```

The loop:
1. Read the current value.
2. Compute the new value.
3. Try to swap; if someone else changed it, `old` is updated to their value, retry.

Under contention, the loop may spin many times. Lock-free **does not** mean wait-free or fast under heavy contention.

### Treiber stack — the canonical lock-free stack

```cpp
template <typename T>
class TreiberStack {
    struct Node {
        T value;
        Node* next;
    };
    std::atomic<Node*> head_{nullptr};

public:
    void push(T value) {
        Node* new_node = new Node{std::move(value), nullptr};
        new_node->next = head_.load(std::memory_order_relaxed);
        while (!head_.compare_exchange_weak(new_node->next, new_node,
                                             std::memory_order_release,
                                             std::memory_order_relaxed)) {
            // new_node->next was updated to current head; retry
        }
    }

    std::optional<T> pop() {
        Node* old_head = head_.load(std::memory_order_acquire);
        while (old_head &&
               !head_.compare_exchange_weak(old_head, old_head->next,
                                             std::memory_order_acquire,
                                             std::memory_order_acquire)) {
            // retry with updated old_head
        }
        if (!old_head) return std::nullopt;
        T value = std::move(old_head->value);
        delete old_head;                                // BUG — see below
        return value;
    }
};
```

The push is subtle but correct. The pop has a **major bug** related to ABA and memory reclamation.

### The ABA problem

```
Thread 1: pop reads head = A
Thread 1: gets preempted before CAS
Thread 2: pop A (head now B)
Thread 2: pop B (head now C)
Thread 2: push A' — a NEW node, allocated at the same address as A (memory recycled)
Thread 1: resumes; CAS sees head == A — it's a different A!
Thread 1: succeeds; sets head = original A->next (which is now garbage)
```

The CAS succeeded because the *pointer* matched, but the *node* was different. Thread 1 set head to a stale pointer.

This is the **ABA problem**: a value changed from A to B and back to A, and CAS can't tell. The bug is silent (no exception, no segfault immediately) and surfaces as memory corruption.

### Avoiding ABA

Several techniques:

1. **Tagged pointers**: pack a counter into the high bits of the pointer (or use a 128-bit CAS with a separate counter). Each modification increments the counter, so A → B → A' has a different tag than the original A.

   ```cpp
   struct TaggedPtr {
       Node* ptr;
       uintptr_t tag;
   };
   // Use double-CAS (cmpxchg16b on x86) or atomic<TaggedPtr> if T is small enough
   ```

2. **Hazard pointers**: each thread publishes pointers it's currently reading. Memory reclaimers don't free pointers that are hazardous.

3. **Epoch-based reclamation**: threads enter "epochs"; memory is freed only after all threads have left the epoch in which it was retired.

4. **Read-Copy-Update (RCU)**: similar to epochs; readers don't synchronize with writers; writers wait for readers to "pass a quiescent point" before freeing.

5. **Garbage collection** (e.g., `shared_ptr` with atomic ops): the standard library provides this with `std::atomic<std::shared_ptr<T>>` (C++20) — atomic ops on the shared_ptr handle the reclamation problem.

For most production use cases, the right answer is **don't roll your own lock-free containers**. Use a library: `boost::lockfree`, `folly`, `concurrentqueue`, or just use `std::mutex` with a regular container. Profile first.

### Memory reclamation in detail

The Treiber stack pop deletes `old_head` — but another thread might still be reading `old_head->next`. Concurrent reads of freed memory are UB.

A safe but slow fix: **defer deletion** until no one can be reading. Implementations:

- **Hazard pointers** (Maged Michael's algorithm): each thread has a small set of hazard pointers; before reading a node, mark it hazardous; after reading, clear. Reclaimer scans all threads' hazard pointers before freeing.

- **Epoch-based reclamation** (Crossbeam, others): nodes are added to a thread-local "retired" list; periodically, when all threads have advanced past the epoch in which the retirement occurred, the retired nodes are freed.

Both add overhead but allow safe reclamation. The trade-offs are subtle and beyond a single chapter.

### Under the Hood

CAS lowers to:
- x86: `lock cmpxchg [mem], reg`. ~20-30 cycles uncontended; much more under contention from other cores hitting the same cache line.
- ARMv8: `LDXR` (load exclusive) + `STXR` (store exclusive). The pair forms a transactional load-store; `STXR` may fail if another CPU touched the line between, requiring retry.

Both architectures use the **MESI cache coherence protocol** to serialize concurrent CAS attempts on the same cache line. Under heavy contention, the line bounces between cores' caches — performance crashes.

### Interview Questions

**Q: Implement a lock-free counter using `compare_exchange`.**

```cpp
std::atomic<long> counter{0};

void increment() {
    long old = counter.load(std::memory_order_relaxed);
    while (!counter.compare_exchange_weak(old, old + 1,
                                           std::memory_order_relaxed)) {}
}
```

Or, much simpler:

```cpp
counter.fetch_add(1, std::memory_order_relaxed);
```

The `fetch_add` is the canonical way and is just as efficient. CAS loops are for cases where the new value depends on the old in a non-trivial way.

**Q: What's the ABA problem?**

A value changes from A to B and back to A between a thread's read and CAS. CAS sees the pointer hasn't changed and succeeds — but the *underlying object* may be entirely different. Common in lock-free stacks/queues where memory is recycled.

Fixes: tagged pointers (a counter packed with the pointer; each modification increments), hazard pointers (publish what you're reading; reclaimers respect that), or epoch-based reclamation.

**Q: Why does `compare_exchange_weak` exist if it can spuriously fail?**

On weakly-ordered architectures (ARM, POWER), CAS is implemented as **load-linked / store-conditional** (LL/SC). The store-conditional may fail spuriously due to interrupts, cache events, or other architectural reasons unrelated to the value.

`compare_exchange_strong` would have to retry internally to hide spurious failures, generating extra code. `compare_exchange_weak` exposes spurious failure to the caller, who can incorporate it into the surrounding loop. For loops, weak generates better assembly. For one-shot CAS attempts (e.g., "claim this slot or give up"), use strong.

**Q: Implement a lock-free stack and discuss its problems.**

(See Treiber stack above.) The two issues:

1. **ABA**: pop may CAS-succeed on a recycled pointer, corrupting the linked list. Fix: tagged pointers or hazard pointers.

2. **Memory reclamation**: pop frees `old_head` while another thread might still be reading `old_head->next`. Use hazard pointers, epochs, or `std::shared_ptr`.

A safer (but slower) fix: don't free pop'd nodes; recycle them in a freelist (with their own ABA-handling). Or use `std::atomic<std::shared_ptr<Node>>` (C++20):

```cpp
std::atomic<std::shared_ptr<Node>> head_;
```

Each load gets a `shared_ptr` keeping the node alive; CAS operates atomically on the shared_ptr; memory is freed when the last reference goes away. Slower than raw atomic pointers but correct without manual reclamation.

**Q: Is lock-free always faster than mutex-based?**

No. Lock-free has zero contention overhead under no contention (which mutexes don't either). Under heavy contention, lock-free **CAS retries** can be more expensive than mutex sleep-and-wake. The "no priority inversion" property is the bigger win in many systems.

For low-contention paths: locks are fine. For shared mutable state with frequent contention: profile both. Lock-free is often complex enough that the bug rate exceeds the performance gain.

### Production Patterns

1. **Use `std::atomic<T>` for simple shared values.** Counters, flags, single-pointer publication.

2. **Reach for libraries for lock-free containers.** `boost::lockfree::queue`, `boost::lockfree::stack`, `moodycamel::ConcurrentQueue`. They've handled ABA, reclamation, memory ordering.

3. **For SPSC queues, you can roll your own** (Chapter 27) — the single-producer-single-consumer case is much simpler.

4. **`std::atomic<std::shared_ptr<T>>`** (C++20) for "atomic pointer to data" with automatic reclamation.

5. **Hazard pointers and epoch-based reclamation** are not in the C++23 standard; they may come in C++26. Until then, third-party libraries provide them.

### Pitfalls

- **ABA bugs are silent and rare.** Reproducing requires specific timing. Static analyzers can't catch them. Use proven libraries for non-trivial lock-free structures.
- **Memory reclamation is the hardest part.** Pop / dequeue / unlink operations need a way to defer free.
- **CAS loops can starve** under contention. Some threads may never make progress (lock-free, but not wait-free).
- **`compare_exchange_strong` for retrying** is a small inefficiency; prefer `weak`.
- **Don't share lock-free queue between unrelated subsystems** — locality matters; cache line contention from too many writers tanks performance.

---

## 27. SPSC and MPMC Queue Design

Queues between threads are the workhorse of multi-threaded systems. The implementation depends on the access pattern: how many producers, how many consumers, blocking vs. non-blocking. **SPSC** (single-producer single-consumer) is dramatically simpler than MPMC; design for what you actually need.

### SPSC ring buffer

A bounded queue with one producer and one consumer admits a beautifully simple lock-free implementation: a fixed-size ring with two atomic indices. The producer owns the head; the consumer owns the tail.

```cpp
template <typename T, std::size_t N>
class SpscRing {
    static_assert((N & (N - 1)) == 0, "N must be a power of 2");

    alignas(64) std::atomic<std::size_t> head_{0};   // producer writes
    alignas(64) std::atomic<std::size_t> tail_{0};   // consumer writes
    alignas(64) std::array<T, N> buf_{};

    static constexpr std::size_t mask = N - 1;

public:
    bool push(T value) {
        const auto h = head_.load(std::memory_order_relaxed);
        const auto next = (h + 1) & mask;
        if (next == tail_.load(std::memory_order_acquire))
            return false;                           // full
        buf_[h] = std::move(value);
        head_.store(next, std::memory_order_release);
        return true;
    }

    bool pop(T& out) {
        const auto t = tail_.load(std::memory_order_relaxed);
        if (t == head_.load(std::memory_order_acquire))
            return false;                           // empty
        out = std::move(buf_[t]);
        tail_.store((t + 1) & mask, std::memory_order_release);
        return true;
    }
};
```

Properties:
- **Wait-free** for both push and pop (no retries needed under any contention pattern with one producer and one consumer).
- **Power-of-2 size** lets `% N` become `& (N-1)` — measurable.
- **Cache-line padding** (`alignas(64)`) on `head_` and `tail_` prevents false sharing (Chapter 28). Without it, both indices share a line, and producer/consumer thrash each other.

### Why this is correct

The push reads its own index (head) relaxed — only it writes head, so no synchronization needed. Reads tail with `acquire` to know what the consumer has read (which is tail's published value). The store of head with `release` publishes the new value of `buf_[h]` — the consumer must observe `buf_[h]` before reading head, so `release` ensures the data is visible.

Symmetrically for pop.

### MPMC — much harder

Multi-producer multi-consumer queues require synchronization between producers (and between consumers). Many designs:

1. **Mutex-protected queue.** A `std::queue<T>` plus `std::mutex`. Always correct; under-contention performance is bounded by the lock. Fine for moderate throughput.

2. **Fine-grained locking.** Two locks (head and tail) — one for producers, one for consumers. Better throughput than one lock; more bugs.

3. **Lock-free MPMC** (e.g., Michael & Scott queue, LCRQ, MoodyCamel). Complex; ABA-prone; requires careful reclamation. Use libraries.

4. **Bounded MPMC ring** with sequence numbers (Vyukov's algorithm): each slot has a sequence number that producers and consumers compare-and-swap. Bounded, fast under moderate contention, more complex than SPSC.

For most applications: **a `std::mutex` + `std::condition_variable` + `std::queue<T>`** is the right MPMC implementation. Reach for lock-free only when profiling shows the lock is the bottleneck.

### Standard MPMC blocking queue

```cpp
template <typename T>
class BlockingQueue {
    std::mutex                  m_;
    std::condition_variable     cv_;
    std::queue<T>               q_;
    bool                        closed_{false};

public:
    void push(T item) {
        {
            std::scoped_lock lk{m_};
            q_.push(std::move(item));
        }
        cv_.notify_one();
    }

    std::optional<T> pop() {
        std::unique_lock lk{m_};
        cv_.wait(lk, [this]{ return !q_.empty() || closed_; });
        if (q_.empty()) return std::nullopt;
        T item = std::move(q_.front());
        q_.pop();
        return item;
    }

    void close() {
        {
            std::scoped_lock lk{m_};
            closed_ = true;
        }
        cv_.notify_all();
    }
};
```

This is the workhorse of producer-consumer code in most C++ services. Under contention up to a few thousand pushes/pops per second per thread, it's fine. Beyond that, custom solutions.

### Backpressure

A blocking queue should handle the case where producers outrun consumers. Two patterns:

1. **Bounded queue blocks producers** — `push` waits until there's room. Backpressure flows back to the producer; if the producer is upstream of an external system, that system may need its own backpressure.

2. **Unbounded queue + monitoring** — never blocks producers, but unbounded growth is a memory bomb. Monitor depth; alert / shed load if it grows.

For network data-plane code, dropping is often the correct response — better to drop a packet than to block an interrupt handler.

### Under the Hood

The SPSC ring's hot path is:

```asm
; push (assuming head, tail aligned to separate cache lines)
mov rax, [head]               ; load own index — relaxed
mov rcx, [tail]               ; acquire load
inc rax                       ; ... (with mask)
cmp rax, rcx                  ; full check
je  .full
mov [buf+rax*sizeof(T)], val  ; store data
mov [head], rax               ; release store — on x86, free
ret
```

~6 instructions, no atomic operation contention (each variable written by exactly one thread). On x86, this is essentially as fast as a single-threaded ring.

### Interview Questions

**Q: Implement a lock-free SPSC queue.**

(See above.) Key points:
- Two indices, one written by each thread.
- Power-of-2 size for cheap modulo.
- Cache-line padding to avoid false sharing.
- Release/acquire on the published index; relaxed on the owned index.

**Q: Why is SPSC easier than MPMC?**

In SPSC, each shared atomic is written by exactly one thread (the producer writes head; the consumer writes tail). No CAS, no ABA, no contention between writers. Reads are the only cross-thread synchronization, and they use simple acquire-load.

In MPMC, two producers may want to push at the same time. They must atomically claim a slot — a CAS or fetch_add operation that's contended. Same for consumers. Reclamation gets complicated when nodes are linked.

**Q: When would you use a lock-free queue vs. a mutex-based queue?**

Lock-free when:
- The mutex is a measured bottleneck under expected load.
- Tail-latency matters and lock acquisition's variance is high.
- Real-time constraints forbid blocking.

Mutex-based when:
- Throughput requirements are moderate.
- Code clarity and maintainability matter.
- The team isn't deeply familiar with lock-free programming.

For most application code: mutex-based queue, reach for `boost::lockfree::queue` or `moodycamel::ConcurrentQueue` if profiling shows the lock matters.

**Q: How do you handle backpressure in a producer-consumer system?**

Three patterns:
1. **Bounded queue, blocking push.** Producer blocks; backpressure flows upstream.
2. **Bounded queue, dropping push.** Producer drops on full; data loss but no stall.
3. **Unbounded queue, monitoring.** Track depth; alert on growth; producer rate-limits or sheds load reactively.

For data-plane network code: option 2 (drop packets). For business-logic queues: option 1 (block). For best-effort observability: option 3.

**Q: What's a "wait-free" algorithm vs. "lock-free"?**

- **Lock-free**: at least one thread always makes progress in finite steps. Other threads may starve in CAS retry loops.
- **Wait-free**: every thread always makes progress in finite steps. Stronger guarantee.

SPSC ring is wait-free. Treiber stack is lock-free but not wait-free (a thread can starve in the CAS loop under heavy contention).

### Production Patterns

1. **SPSC ring for high-frequency producer→consumer paths.** Network packet handoff between hardware-receive thread and processing thread. Audio buffer between callback and consumer.

2. **`BlockingQueue<T>` for general MPMC.** Mutex + condition_variable. Simple, correct, fast enough for most workloads.

3. **`folly::MPMCQueue` or `moodycamel::ConcurrentQueue`** for high-contention MPMC where you've measured the lock as the bottleneck.

4. **Channel/queue per "function" of the system.** Don't share one queue between unrelated tasks; cache-line contention between unrelated workloads is a needless cost.

5. **Always pad atomics to cache lines** when they're written by different threads. `alignas(64)` (or the platform's hardware destructive interference size, `std::hardware_destructive_interference_size` C++17).

### Pitfalls

- **False sharing of head and tail.** Without padding, even an SPSC ring serializes through cache coherence — performance crashes by 10×+.
- **Power-of-2 size requirement.** Forgot to use `mask = N - 1` and `% N` instead. Performance penalty on hot paths.
- **MPMC implemented from scratch is a project.** Don't.
- **`std::queue<T>::pop` returns void.** You need separate `front()` then `pop()`. Wrap in your own class.

---

## 28. False Sharing and Cache-Line Padding

A cache line is the unit of coherence between CPU cores. When two threads write **different** variables on the **same** cache line, their writes interfere through cache-coherence traffic — even though there's no logical conflict. This is **false sharing**, and it can crater throughput by 10-100× in code that looks single-threaded.

### What's happening

Modern CPUs have 64-byte cache lines (some Apple ARM use 128). A line is the unit at which the cache coherence protocol (MESI) operates: one core "owns" a line in modified state; another core wanting to write must invalidate the first core's copy and acquire ownership.

If thread A writes to `x` and thread B writes to `y`, and `x` and `y` are on the same cache line, every write requires bouncing the line between A's and B's caches. The bouncing costs ~30-50 cycles per round-trip (depending on the cache topology).

```cpp
struct Counters {
    std::atomic<std::uint64_t> a;     // bytes 0-7
    std::atomic<std::uint64_t> b;     // bytes 8-15
    // ... still in the same cache line up to byte 63 ...
};
Counters c;

// Thread A: c.a.fetch_add(1, relaxed);
// Thread B: c.b.fetch_add(1, relaxed);
```

Even though `a` and `b` are independent atomics, the cache line containing both bounces between A's and B's cores. Throughput drops to a fraction of what either thread could achieve alone.

### The fix: padding

```cpp
struct Counters {
    alignas(64) std::atomic<std::uint64_t> a;
    alignas(64) std::atomic<std::uint64_t> b;
};
```

`alignas(64)` ensures `b` starts on a new cache line. Each thread has exclusive ownership of its line; no false sharing.

Cost: extra memory (each `Counters` is now 128 bytes instead of 16). For per-CPU counters (one `Counters` per core), this is negligible.

### `std::hardware_destructive_interference_size`

C++17 introduced two constants:

- `std::hardware_destructive_interference_size` — minimum offset between two objects to **avoid** false sharing.
- `std::hardware_constructive_interference_size` — maximum offset for two objects to be on the **same** cache line (for intentional locality).

```cpp
struct Counters {
    alignas(std::hardware_destructive_interference_size)
    std::atomic<std::uint64_t> a;
    alignas(std::hardware_destructive_interference_size)
    std::atomic<std::uint64_t> b;
};
```

In practice, both are 64 on x86-64 and most ARM, 128 on Apple Silicon. Most code uses `alignas(64)` directly because the compile-time constant isn't always reliably available across compiler versions.

### Detection

Tools that find false sharing:
- **`perf c2c`** (Linux) — direct measurement of cache-line contention. The killer feature.
- **Intel VTune** — false-sharing analysis built in.
- **AMD μProf** — similar.

In code, common red flags:
- Atomic writes by different threads in the same struct without padding.
- Counters in arrays where each thread writes "its" slot but slots are smaller than a cache line.
- `std::vector<std::atomic<T>>` where threads write different indices.

### Per-CPU data

For "stats counters by CPU" patterns, allocate one cache line per slot:

```cpp
struct alignas(64) PerCpuCounter {
    std::atomic<std::uint64_t> count{0};
    char padding[64 - sizeof(std::atomic<std::uint64_t>)];
};

std::array<PerCpuCounter, 256> counters;     // up to 256 CPUs

// On a packet:
counters[sched_getcpu()].count.fetch_add(1, std::memory_order_relaxed);

// To read total:
std::uint64_t total = 0;
for (auto& c : counters) total += c.count.load(std::memory_order_relaxed);
```

Each CPU gets its own line. Increments are uncontended. The aggregate read is slow (256 loads from different lines) but happens rarely. This is the canonical pattern for high-throughput counters in kernel-bypass networking.

### Constructive sharing

The flip side: data that's accessed together should be on the same cache line. Splitting hot data across lines wastes bandwidth.

```cpp
struct Header {
    std::uint32_t length;
    std::uint16_t protocol;
    std::uint16_t flags;
    std::uint32_t checksum;
    // 12 bytes, fits comfortably in one cache line
};
```

If `Header` is allocated separately from `Body`, two cache misses to read both. Allocating them together (or co-locating in the same struct) is one miss.

### Under the Hood

A read of a non-cached line takes ~100-200 cycles (DRAM). A read from another core's cache via MESI is ~30-50 cycles. A read from local cache is ~3-5 cycles.

False sharing forces the coherence path (~30-50 cycles per cross-thread write). Eliminating it brings the access cost to local-cache speed.

### Interview Questions

**Q: What is false sharing and how do you fix it?**

When two threads write different variables on the same cache line, the cache coherence protocol serializes their writes — performance drops dramatically. The fix is to put each variable on its own cache line via `alignas(64)` (or `std::hardware_destructive_interference_size`).

**Q: Show me code that suffers from false sharing.**

```cpp
struct Counters { std::atomic<long> a, b; };
Counters c;

// Thread A: while (running) c.a++;
// Thread B: while (running) c.b++;
```

Both atomics are typically on the same cache line. Each thread's increment invalidates the other's cache. Throughput will be a fraction of what either thread can achieve in isolation.

Fix: `struct Counters { alignas(64) std::atomic<long> a, b; };`

**Q: How would you implement a per-CPU counter?**

```cpp
struct alignas(64) Slot { std::atomic<long> v{0}; };
std::array<Slot, MAX_CPUS> slots;

void incr() {
    slots[sched_getcpu()].v.fetch_add(1, std::memory_order_relaxed);
}

long total() {
    long s = 0;
    for (auto& slot : slots) s += slot.v.load(std::memory_order_relaxed);
    return s;
}
```

Each CPU writes its own line. Increments are uncontended. Total is the sum of all slots — slightly stale (because CPUs may be incrementing during the sum), but fast.

**Q: Why is `std::hardware_destructive_interference_size` not always 64?**

Apple Silicon (M1/M2) uses 128-byte cache lines. Some architectures (POWER) have 128. The constant lets the compiler / library choose the right value. Hardcoding 64 works on x86-64 and most ARM but pessimizes on systems with larger lines.

In practice, many production codebases hardcode 64 because they don't run on the larger-line systems. If you do, use the constant.

**Q: What's "constructive interference" and when does it matter?**

The opposite of false sharing: putting data that's accessed together on the same cache line so they're loaded as one unit. `std::hardware_constructive_interference_size` is the maximum distance for two items to fit on a single line.

It matters when you have hot fields in a struct and want to ensure they're contiguously laid out for one fetch. Less common than worrying about false sharing.

### Production Patterns

1. **Per-CPU counters for high-frequency stats.** Each core writes its own line; aggregate periodically.

2. **Split atomic head/tail in queues.** SPSC and MPMC queues should pad head and tail to separate lines (Chapter 27).

3. **`alignas(64)` on `std::atomic` members shared between threads.** Default unless they're cohorts intentionally co-located.

4. **Layout-sensitive structs for hot-path data.** Group hot fields; cold fields go later; pad if needed for cache discipline.

5. **`perf c2c` in CI / load testing.** Catch false sharing regressions before they hit production.

### Pitfalls

- **Aligning a struct to 64 doesn't pad its members.** You need per-member `alignas(64)` (and possibly trailing padding) to ensure adjacent objects in arrays don't collide.
- **`std::atomic<T>` with `T > 8 bytes`** can cross cache lines if not aligned. Some architectures don't even guarantee atomicity for unaligned atomics. Always align.
- **Padding wastes memory.** For per-CPU data this is fine; for `std::vector<std::atomic<...>>` of millions of elements, padding 64-byte each multiplies memory by 8×. Audit large allocations.
- **Compiler may merge `alignas`-marked variables** in the same struct without padding between. Add explicit padding bytes if you need guaranteed isolation:
  ```cpp
  struct Padded {
      std::atomic<long> v;
      char pad[64 - sizeof(std::atomic<long>)];
  };
  ```

---

## 29. Reader-Writer Patterns: `shared_mutex`, RCU, Hazard Pointers

For "many readers, occasional writer" workloads — routing tables, configuration, caches — a plain `std::mutex` serializes readers needlessly. Three families of patterns address this: reader-writer mutexes, Read-Copy-Update (RCU), and hazard pointers. Each trades complexity for performance.

### `std::shared_mutex`

C++17's `std::shared_mutex` allows multiple readers OR one writer:

```cpp
#include <shared_mutex>

class RouteTable {
    mutable std::shared_mutex                m_;
    std::map<Prefix, NextHop>                routes_;
public:
    std::optional<NextHop> lookup(const Prefix& p) const {
        std::shared_lock lk{m_};                       // multiple readers
        if (auto it = routes_.find(p); it != routes_.end())
            return it->second;
        return std::nullopt;
    }

    void install(const Prefix& p, NextHop nh) {
        std::unique_lock lk{m_};                        // exclusive writer
        routes_[p] = std::move(nh);
    }
};
```

`std::shared_lock<std::shared_mutex>` is the read-side guard; `std::unique_lock` is the write-side.

**Cost:** still atomic operations to acquire/release the shared lock — typically 1-2 atomic increments per read. Under heavy contention (many cores reading at once), the shared mutex's internal counter becomes the bottleneck. For very high read rates (millions per second per core), this is too slow.

When `shared_mutex` is the right answer: read rates of thousands-to-tens-of-thousands per second per thread, occasional writes.

### Read-Copy-Update (RCU)

RCU's central idea: **readers don't synchronize with writers**. Readers are free; writers do extra work.

The protocol:
1. **Readers** access data through a pointer; no locks, no atomics on the read path.
2. **Writers** allocate a new copy, modify it, then atomically swap the pointer.
3. **Old copies** can't be freed until all readers that might still see them have finished. Writers wait for a "grace period" — a state where every reader has reached a quiescent point — before freeing.

```cpp
// Pseudocode for RCU pattern
std::atomic<RouteTable*> current{new RouteTable()};

// Reader (fast path — no atomics on read of routes themselves):
RouteTable* rt = current.load(std::memory_order_acquire);
auto result = rt->lookup(prefix);

// Writer:
RouteTable* old = current.load(std::memory_order_relaxed);
RouteTable* updated = make_updated_copy(old);
current.store(updated, std::memory_order_release);
synchronize_rcu();         // wait for grace period — all readers have moved on
delete old;
```

`synchronize_rcu()` is the hard part. The Linux kernel's RCU implementation tracks per-CPU state to determine when "all readers" have passed a quiescent point. Userspace RCU (`liburcu`) provides this for application code.

**Read cost:** the cost of an atomic-pointer load (~1 cycle on x86 once cached). Effectively zero.

**Write cost:** allocation + copy + sync (~ms latency for the grace period in production implementations).

**Use case:** routing tables, configuration, security policy — data read at millions of operations per second, written at most a few times per second.

### Hazard Pointers

Hazard pointers (Maged Michael) are a different memory-reclamation strategy. Each thread publishes a small set of "hazardous" pointers — pointers it's currently dereferencing. Reclaimers, before freeing, scan all threads' hazard pointer lists and skip any pointer that's hazardous.

```cpp
// Pseudocode
thread_local Node* hazard;          // each thread has at least one slot

// Reader:
Node* p = head.load(std::memory_order_acquire);
do {
    hazard = p;                      // publish hazard
    Node* p2 = head.load(std::memory_order_acquire);
    if (p == p2) break;              // hazard is correctly published before re-checking
    p = p2;
} while (true);
// ... use *p ...
hazard = nullptr;                    // clear hazard

// Reclaimer:
for (Node* candidate : retired_list) {
    if (none_of(threads, [&](auto& t) { return t.hazard == candidate; })) {
        delete candidate;            // safe — no thread is reading
    }
}
```

Hazard pointers give:
- Bounded memory overhead (one slot per thread per concurrent dereference).
- Correctness even with arbitrary thread schedules.
- Per-read overhead of one store + one load (the hazard publish + re-check).

C++26 is expected to add `std::hazard_pointer` to the standard. Until then, third-party libraries (`folly::hazptr`) provide it.

### Atomic shared_ptr (C++20)

The simplest "concurrent pointer to current data" pattern:

```cpp
std::atomic<std::shared_ptr<RouteTable>> current{
    std::make_shared<RouteTable>()
};

// Reader
auto rt = current.load();           // returns shared_ptr — keeps RouteTable alive
auto r = rt->lookup(prefix);

// Writer
auto updated = std::make_shared<RouteTable>(/* with changes */);
current.store(updated);              // old shared_ptr's ref count decremented eventually
```

The `shared_ptr` keeps the table alive for the reader; when the reader's `rt` goes out of scope, ref count drops; eventually the old table is freed.

Cost: each `load()` is two atomic operations (load the pointer, increment the ref count). Slower than RCU's atomic-pointer-only reads, but **no manual reclamation** needed.

For most application code, `std::atomic<std::shared_ptr<T>>` is the right answer. Reach for RCU or hazard pointers only when you've measured the ref-count overhead as a bottleneck.

### Comparison

| | `shared_mutex` | RCU | Hazard pointers | `atomic<shared_ptr>` |
|--|--|--|--|--|
| Read overhead | 1-2 atomic incrs | None (after ptr load) | 1 store + 1 reload | 2 atomic ops |
| Write overhead | Acquire write lock | Copy + grace period | Per-pointer registry | shared_ptr swap |
| Reader scaling | Limited by atomic counter | Linear with cores | Linear with cores | Limited by ref-count contention |
| Memory overhead | Low | Old copies during grace | Per-thread hazard slots | shared_ptr control blocks |
| Implementation | Standard library | `liburcu`, `folly` | `folly::hazptr`, soon C++26 | Standard library (C++20) |
| Complexity | Low | High | Medium | Low |

### Under the Hood

`std::shared_mutex` typically has:
- A counter for active readers.
- A flag for writer-pending.
- Internal mutex / condition variable for blocking waiters.

Readers atomically increment the counter (acquire) and decrement (release). Writers wait for the counter to drop to zero, then exclusively hold a writer flag.

RCU implementations use per-CPU state to track quiescent periods. Linux kernel RCU is hyper-optimized; userspace RCU is somewhat slower but still fast.

### Interview Questions

**Q: When would you use `std::shared_mutex` vs. plain `std::mutex`?**

`std::shared_mutex` for read-heavy workloads where:
- Reads happen much more often than writes (10×+).
- Reads are non-trivial work (so read-side parallelism is a win).
- Read rate per thread is moderate (thousands per second; not millions).

For low-contention or balanced read/write workloads, `std::mutex` is simpler and often faster (no atomic counter overhead).

**Q: Implement a reader-writer pattern using `std::atomic<std::shared_ptr<T>>`.**

```cpp
class Config {
    std::atomic<std::shared_ptr<const Settings>> current_;
public:
    Config() : current_(std::make_shared<Settings>()) {}

    std::shared_ptr<const Settings> get() const {
        return current_.load();
    }

    void update(Settings new_settings) {
        current_.store(std::make_shared<const Settings>(std::move(new_settings)));
    }
};
```

Readers `get()` a snapshot; writers atomically swap in a new immutable settings. Old settings are freed when the last reader's snapshot goes out of scope.

**Q: What's RCU and when is it preferable to a reader-writer lock?**

RCU lets readers proceed with **no synchronization on the read path**. The cost is paid by writers (allocate, copy, wait for grace period). Use when:
- Read rate per thread is in the millions per second.
- Read scaling matters (many cores reading concurrently).
- Writes are rare and can tolerate latency.

`shared_mutex` doesn't scale to that read rate — its atomic counter becomes a contention point. RCU's read path has no such bottleneck.

The downside: RCU is much more complex; you need a library; reasoning about correctness is harder.

**Q: What's the "grace period" in RCU?**

A time window after a writer publishes a new pointer, during which any in-flight reader holding the old pointer must finish. Once all readers have moved past their critical sections (reached "quiescent points"), the grace period ends; the writer can free the old data.

Implementation: track per-CPU activity. When every CPU has gone through a context switch (or explicit "I'm done" signal), the grace period is over. Linux kernel RCU does this with extreme efficiency.

**Q: When are hazard pointers preferable to RCU?**

When grace periods are too long (writers can't tolerate ms-scale latency) or when you need fine-grained control over which pointers are protected. Hazard pointers reclaim memory more eagerly — as soon as no reader is holding the specific pointer, it can be freed.

Cost: reading is more expensive (one store + reload per dereference); managing the per-thread hazard slot is fiddly. Use when measured.

### Production Patterns

1. **Routing / forwarding tables: RCU or atomic_shared_ptr.** Read at line rate; updated at convergence rate.

2. **Configuration: atomic_shared_ptr.** Trivial to implement; correct; fast enough.

3. **Caches: shared_mutex** for moderate read rates; for extreme rates, consider sharded locks (one mutex per partition).

4. **Writes batched.** A flurry of small updates is often better as a single batch (one copy, one swap) than many small ones (many copies, many grace periods).

5. **Use libraries.** `liburcu`, `folly::ConcurrentHashMap`, `folly::hazptr`. Lock-free correctness is a project's worth of work; library implementations have been stress-tested.

### Pitfalls

- **`shared_mutex` doesn't scale infinitely.** Atomic counter contention puts a ceiling on read rate per machine.
- **RCU readers must not hold pointers across grace periods.** A reader that goes to sleep with an old pointer prevents reclamation. Keep critical sections short.
- **Hazard pointers require careful library use.** Get the publish + re-check sequence wrong and you have a use-after-free.
- **`atomic<shared_ptr>` has ref-count overhead.** For peak performance in read-heavy paths, RCU or hazard pointers are faster.
- **Mixing locking strategies** in one data structure is rarely correct. Pick one and stick to it.

---


## 30. `std::thread` and `std::jthread` Internals

`std::thread` is C++'s portable wrapper over the OS's threading primitives. On Linux it wraps pthreads; on Windows, the Win32 thread API. The standard's contract is uniform; the implementation varies.

### What `std::thread` actually is

```cpp
template </* impl-defined */>
class thread {
    /* impl-defined */ id_;             // typically pthread_t (Linux) or HANDLE (Windows)
public:
    thread() noexcept;
    template <class F, class... Args>
    explicit thread(F&& f, Args&&... args);

    void join();
    void detach();
    bool joinable() const noexcept;
    id   get_id() const noexcept;

    static unsigned int hardware_concurrency() noexcept;

    // not copyable; movable
    thread(const thread&)            = delete;
    thread(thread&&) noexcept;
};
```

A `std::thread` object is one of two states:
- **Joinable** — the OS thread it represents exists and may still be running.
- **Not joinable** — either default-constructed, moved-from, joined, or detached.

The destructor of a still-joinable thread calls `std::terminate`. This is the source of the most-asked thread question: "What happens if a `std::thread` goes out of scope without `join()` or `detach()`?" Answer: program terminates.

The reason is design intent: a thread quietly continuing to run after its `std::thread` object is destroyed is a recipe for use-after-free (the function captured by-reference, etc.). The standard chose loud failure over silent UB.

### How a `std::thread` constructor starts a thread

On Linux (libstdc++ wrapping glibc pthreads):

1. The constructor allocates a small heap-managed wrapper (a "shared state") containing the bound callable and arguments. Args are decay-copied (or moved if rvalue).
2. It calls `pthread_create(&id_, attrs, &thread_entry, &shared_state)`.
3. The OS schedules a new kernel thread on a fresh stack (default 8 MiB on Linux x86-64; configurable via `pthread_attr_setstacksize` — but `std::thread` doesn't expose this).
4. The new thread runs `thread_entry`, which invokes the bound callable, then frees the shared state.

The constructor returns once the thread has been created (not when it starts running). Any args you passed by reference must outlive the thread.

A common bug:

```cpp
void f() {
    std::string s = "hello";
    std::thread t([&s] { use(s); });    // s captured by reference
    // ... if t outlives f's stack frame, s is dangling
    t.join();                            // OK: we wait, so s is alive
}
```

If you `detach()` instead of `join()`, the lambda's reference to `s` outlives `s`. UB.

### Thread arguments are decay-copied

```cpp
void worker(const std::string& s);

std::string str = "data";
std::thread t1(worker, str);           // str is COPIED into thread's storage
std::thread t2(worker, std::ref(str)); // str passed by reference (must outlive t2)
std::thread t3(worker, std::move(str)); // str MOVED into thread's storage
```

The decay-copy is automatic and silent. If you want a true reference, you must wrap with `std::ref()`. This is one of the most-bitten C++ thread questions — engineers expect parameter-passing semantics to match function calls, but for threads they're decoupled.

### `std::jthread` (C++20)

`std::jthread` fixes two long-standing complaints about `std::thread`:

1. **Auto-join on destruction.** A still-joinable `jthread` is joined (not terminated) at destruction. RAII for threads.
2. **Cooperative cancellation via `std::stop_token`.**

```cpp
void worker(std::stop_token st) {
    while (!st.stop_requested()) {
        // ... work ...
    }
}

void main() {
    std::jthread jt(worker);
    // ... do other things ...
    // jt's destructor calls jt.request_stop() then jt.join()
}
```

The thread function can take a `std::stop_token` as its first argument; `jthread` passes one in automatically. The token's `stop_requested()` returns true after `request_stop()` is called on the `jthread`.

`std::stop_token` integrates with `std::condition_variable_any::wait` (note: `_any`, not the bare `condition_variable`) — a thread blocked in `wait(lock, st, predicate)` will be woken when stop is requested. This is the C++20 idiomatic way to cancel a sleeping thread.

### Stack size

The default thread stack size depends on the platform:
- Linux (glibc): 8 MiB.
- macOS: 512 KiB for non-main threads.
- Windows: 1 MiB default.

`std::thread` doesn't expose stack-size control. To set it, you fall back to platform APIs or use a thread pool that does the configuration.

For systems handling tens of thousands of threads (rare in modern C++ — usually you have a thread pool of N threads = cores), this matters: 10,000 threads × 8 MiB stack = 80 GiB of address space reserved. Default Linux pages-on-demand, so committed memory is much less, but address space matters in 32-bit and resource-limited environments.

### `hardware_concurrency()`

`std::thread::hardware_concurrency()` returns the **number of hardware threads** the system reports — including SMT/hyperthreading. On a 16-core machine with 2-way SMT, it returns 32.

Returns 0 if the value isn't computable. Always check for 0 before dividing.

For pure-CPU work, `hardware_concurrency()` is a reasonable thread-pool size. For I/O-bound work, you may want more (so threads can be parked on `read()` while others run). For real-time work on isolated cores, you want exactly the count of isolated cores.

### Thread IDs

`std::thread::id` is an opaque, comparable, hashable, streamable type:

```cpp
auto id = std::this_thread::get_id();
std::cout << "I am " << id << '\n';
```

The id of a default-constructed `std::thread` (or a moved-from / joined / detached one) compares equal to a default-constructed `id`. `id` from a running thread does not.

### Under the Hood

On Linux, `std::thread::id` is wrapping `pthread_t`. To get the kernel thread ID (TID, what `top` shows, what you'd use for `sched_setaffinity`), you need `gettid()` (since glibc 2.30) or `syscall(SYS_gettid)`. C++ doesn't expose this — you go to platform code.

For NUMA-aware code, you also need platform code:
- `sched_setaffinity(tid, mask)` — pin thread to a CPU set.
- `numa_run_on_node(node)` — pin to a NUMA node.
- `pthread_setname_np(tid, name)` — name the thread (visible in `top -H`, perf, gdb).

These are essential in production data-plane code; do them in a thin C-API shim that your `std::thread` worker calls on entry.

### Interview Questions

**Q: What happens if a `std::thread` goes out of scope while still joinable?**

`std::terminate` is called. The destructor of a joinable thread is required to abort, because silently joining could deadlock and silently detaching is dangerous (captured locals could go out of scope).

The fix in C++20: use `std::jthread`, which auto-joins on destruction.

**Q: How are arguments passed to `std::thread`?**

By **decay-copy** — same as `std::bind`. References decay to values. To pass a true reference, use `std::ref(x)` or `std::cref(x)`.

```cpp
void w(int& n);
int x = 0;
// std::thread t(w, x);        // ERROR: w wants int&, but x is decay-copied to a temporary int
std::thread t(w, std::ref(x));  // OK
```

**Q: Why is `std::jthread` better than `std::thread`?**

Two reasons:
1. **RAII cleanup.** `~jthread()` automatically requests stop and joins, instead of calling `terminate`.
2. **Cooperative cancellation.** `std::stop_token` lets the thread function check whether it's been asked to stop, and `condition_variable_any` integrates with stop tokens to wake sleeping threads.

For new code in C++20+, prefer `jthread` unless you have a specific reason (e.g., need to `detach`, or interop with non-jthread APIs).

**Q: Walk through what happens when `std::thread t(f, x);` is constructed.**

1. The constructor decay-copies `x` into a heap-allocated wrapper (or moves it, if rvalue).
2. The wrapper also stores `f` (or a pointer to it).
3. `pthread_create` (or equivalent) is called, passing the wrapper's address as the thread's argument.
4. The OS schedules a new kernel thread.
5. Control returns to the caller. The thread may or may not have started running.

The new thread, when it runs, calls `f(x)` (where `x` is the decay-copy), then frees the wrapper.

**Q: Can you `join` a thread from within itself?**

No. `pthread_join` (the underlying call on Linux) returns `EDEADLK` for a self-join. The C++ standard doesn't require this specific error, but the behavior is undefined or terminate-worthy.

**Q: What's `std::this_thread::yield()` for?**

A hint to the scheduler: "I'm willing to give up the CPU." Useful in spin-wait loops to reduce contention on shared cache lines. Not a guarantee of any kind — the scheduler may ignore it. On Linux, lowers to `sched_yield()`.

In modern code, prefer condition variables or atomic-wait (C++20) over spin-yield loops. Yield is mostly a legacy primitive.

### Production Patterns

1. **Thread pool, not per-task threads.** Each `std::thread` has stack and OS overhead. For typical workloads, a pool of N (≈ `hardware_concurrency()`) threads consuming a queue is the right shape.

2. **`jthread` for owned threads in C++20+.** Stops on destruction, automatic cancellation.

3. **Name your threads.** `pthread_setname_np(pthread_self(), "rx-worker-3")` makes profiles and core dumps massively easier to read. Do it as the first thing in the thread function.

4. **Pin worker threads to cores in data-plane code.** `sched_setaffinity` to one core, `mlock` the stack, run with `SCHED_FIFO` if you can. The DPDK / Linux RT style.

5. **Don't capture-by-reference into a thread function unless you control lifetime.** Prefer capture-by-value or move ownership in.

6. **Always `join` or `detach`** — never let a `std::thread` destructor see a joinable state in pre-C++20 code.

### Pitfalls

- **Joinable destruction calls `terminate`.** Easy to hit when an exception escapes the function holding the thread.
- **Decay-copy of arguments** silently changes by-reference semantics. Use `std::ref` deliberately.
- **`detach()` plus capture-by-reference** is a common UB factory.
- **`hardware_concurrency()` returns 0 sometimes.** Always check.
- **`std::thread::id` from a finished thread** compares equal to default-constructed only after `join()`/`detach()`. A still-joinable but completed thread keeps its id.
- **`jthread`'s stop is cooperative.** Code that doesn't check `stop_requested()` won't stop. The destructor's `request_stop()` is a no-op for non-cooperating workers, then `join()` blocks indefinitely.

---

## 31. Mutex Types, the Futex, and Priority Inversion

C++ provides several mutex types: `std::mutex`, `std::recursive_mutex`, `std::timed_mutex`, `std::recursive_timed_mutex`, and `std::shared_mutex`. Each has a different cost profile and different correctness implications. On Linux, all are built on the **futex** (Fast Userspace muTEX).

### `std::mutex` — the basic mutex

```cpp
std::mutex m;
m.lock();            // blocks until acquired
// critical section
m.unlock();
```

Standard guarantees:
- Default-constructible (no init parameters).
- **Not** recursive — same thread locking twice is UB.
- **Not** copyable, **not** movable.
- `lock()` / `unlock()` may throw (`std::system_error`) on system-level failure (rare on healthy systems).
- `try_lock()` is non-blocking; returns true on success.

The Itanium ABI on Linux maps `std::mutex` to a small atomic word that uses the **futex** syscall to block on contention.

### Futex mechanics (Linux)

The "fast path" of acquiring an uncontended `std::mutex` is a single atomic instruction:

```asm
; lock() on uncontended mutex (libstdc++ pthread fast path)
mov   eax, 0
mov   edx, 1
lock cmpxchg [mutex], edx        ; atomic compare-and-swap: if 0 → 1, "locked"
jne   .slow_path                  ; if was non-zero, contended → enter slow path
```

That's about 10–20 cycles uncontended on modern x86. No syscall, no kernel involvement.

The slow path:
```c
if (atomic_cas(&mutex, 0, 1)) return; // tried fast path
do {
    syscall(FUTEX_WAIT, &mutex, expected_value, ...);
} while (atomic_cas(&mutex, 0, 1) != 0);
```

`FUTEX_WAIT` puts the thread to sleep in the kernel; the CPU is free to do other work. When `unlock()` runs, it wakes one waiter via `FUTEX_WAKE`.

The cost shape:
- Uncontended lock+unlock: ~40–50 cycles on modern x86.
- Contended (need syscall): microseconds to milliseconds (depends on scheduler).

### `std::recursive_mutex`

Same thread can lock multiple times without deadlock; tracks an internal owner thread ID and a counter. `unlock()` must be called as many times as `lock()`.

```cpp
std::recursive_mutex rm;
rm.lock();
rm.lock();             // OK: counter goes to 2
foo();
rm.unlock();           // counter to 1
rm.unlock();           // counter to 0; mutex released
```

**Cost:** higher than `std::mutex` (extra owner-tracking and counter). On most platforms ~2× the uncontended cost.

**When to use:** rarely. The need for `recursive_mutex` usually signals a design problem — a function calls itself or another that re-acquires the same mutex. The fix is usually to refactor: split the function into a public (locks) and private (assumes locked) version.

```cpp
// Bad
class Cache {
    std::recursive_mutex m_;
public:
    void put(K k, V v) {
        std::lock_guard g(m_);
        if (size() > MAX) evict();    // if evict() also takes m_, we'd deadlock without recursive
        // ...
    }
    std::size_t size() const { std::lock_guard g(m_); return data_.size(); }
};

// Good
class Cache {
    std::mutex m_;
    std::size_t size_unlocked() const { return data_.size(); }
    void evict_unlocked() { /* ... */ }
public:
    void put(K k, V v) {
        std::lock_guard g(m_);
        if (size_unlocked() > MAX) evict_unlocked();
    }
};
```

### `std::timed_mutex` and friends

```cpp
std::timed_mutex tm;
if (tm.try_lock_for(std::chrono::milliseconds(100))) {
    // ... acquired within 100ms
    tm.unlock();
} else {
    // timed out
}
```

Adds `try_lock_for` and `try_lock_until` to the basic interface. Cost is similar to plain `std::mutex` plus the timer setup (a few extra cycles in the slow path).

Useful for code that must not block indefinitely — e.g., a watchdog wakes every second to check progress; if it can't acquire the state lock, it logs and moves on.

### `std::shared_mutex` (C++17)

A reader-writer lock. Multiple readers share the lock; writers are exclusive.

```cpp
std::shared_mutex sm;

void read() { std::shared_lock l(sm); /* read */ }
void write() { std::unique_lock l(sm); /* write */ }
```

Cost: more expensive than `std::mutex` even uncontended, because the implementation tracks reader count plus writer state. Roughly 2-3× the uncontended cost.

The classic "use `shared_mutex` when reads dominate" advice is often wrong in practice. For data structures small enough to fit in cache, a plain `mutex` is faster because the contention window is so small. `shared_mutex` wins when readers do real work while holding the lock (e.g., serializing data, doing some computation). See Chapter 29 on RCU for an alternative when reads massively dominate.

### Priority inversion

A classic real-time problem:

1. Low-priority thread L acquires mutex M.
2. High-priority thread H tries to acquire M; blocks.
3. Medium-priority thread M2 (unrelated) starts running and **preempts L**.
4. H is stuck waiting for L, which is preempted by M2.
5. The system has effectively inverted priorities: M2 runs, H waits.

The standard `std::mutex` does not address this. Solutions exist at the OS level:
- **Priority inheritance** — when H blocks on M, L's priority is temporarily raised to H's. Linux: `pthread_mutexattr_setprotocol(PTHREAD_PRIO_INHERIT)`.
- **Priority ceiling** — every mutex has an associated priority; locking it raises your priority to that.

Neither is exposed by `std::mutex`. For real-time code, you drop to `pthread_mutex_t` directly with the inheritance attribute set, or use a real-time framework.

The famous "Mars Pathfinder" bug was a priority inversion. The fix VxWorks shipped enabled priority inheritance on the affected mutex.

### Under the Hood

Linux futex syscall taxonomy:

| Op | Effect |
|----|--------|
| `FUTEX_WAIT` | Block until the futex value changes. |
| `FUTEX_WAKE` | Wake N waiters. |
| `FUTEX_REQUEUE` | Wake some, requeue rest to a different futex. |
| `FUTEX_WAIT_BITSET` / `FUTEX_WAKE_BITSET` | Selective wake by bitmask. |
| `FUTEX_LOCK_PI` / `FUTEX_UNLOCK_PI` | Priority-inheriting variants. |

`std::mutex` typically uses the simple `WAIT`/`WAKE` form. `condition_variable` uses `REQUEUE` to atomically move waiters from CV to mutex on `notify`.

### Interview Questions

**Q: What's the difference between `std::mutex` and `std::recursive_mutex`?**

`std::mutex` is non-recursive — the same thread locking twice is UB (likely deadlock). `std::recursive_mutex` allows the same thread to lock multiple times, with an internal counter; you must unlock as many times as you locked.

`recursive_mutex` is more expensive (owner tracking + counter) and usually signals a design smell. Refactor toward "private functions assume locked, public functions lock once" instead.

**Q: Walk through the cost of an uncontended `std::mutex::lock()`.**

About 10-20 cycles on x86-64: a single `lock cmpxchg` to atomically transition the futex word from 0 (unlocked) to 1 (locked-no-waiters). No syscall.

If contended: another atomic CAS to mark "locked-with-waiters", then a `FUTEX_WAIT` syscall to sleep in the kernel. Microseconds to milliseconds depending on how long the lock holder takes.

**Q: What is the futex?**

The Fast Userspace muTEX, a Linux kernel facility. It provides two primitives: `FUTEX_WAIT(addr, expected)` to sleep until the value at `addr` differs from `expected`, and `FUTEX_WAKE(addr, n)` to wake up to `n` waiters on that address.

Mutexes built on futex have a fast path that's pure userspace (one atomic instruction on success), and a slow path that goes to the kernel only when contention requires sleeping.

**Q: When would you use `std::shared_mutex` vs `std::mutex`?**

`shared_mutex` (reader-writer) is appropriate when:
- Readers do **substantial work** while holding the lock (otherwise the contention window for the regular mutex is too small to benefit from sharing).
- Reads massively outnumber writes (>10:1 ratio).

For tiny critical sections, `std::mutex` is often faster because:
- It's cheaper uncontended.
- Modern hardware does cache-coherence well; brief exclusive access doesn't bottleneck.

For very read-heavy workloads, look beyond `shared_mutex` — RCU, `seqlock`, copy-on-write with atomic pointer swap.

**Q: What's priority inversion and how do you fix it?**

When a high-priority thread is blocked on a mutex held by a low-priority thread, and a medium-priority thread preempts the low-priority one, the high-priority thread is effectively waiting on the medium one — priorities are inverted.

Fixes:
- **Priority inheritance** — promote the lock holder to the highest priority among blocked waiters.
- **Priority ceiling** — every lock has a priority; locking raises you to that.

`std::mutex` does not support these; for real-time code, drop to `pthread_mutex_t` with `PTHREAD_PRIO_INHERIT`.

### Production Patterns

1. **Default to `std::mutex`.** It's the cheapest, simplest, and most predictable. Reach for fancier types only with measured justification.

2. **Lock granularity matters.** Too coarse: contention. Too fine: overhead and deadlock potential. Profile.

3. **`std::shared_mutex` only if reads dominate AND readers do real work.** Otherwise, `std::mutex`'s simpler state is faster.

4. **Hot data plane: avoid mutexes altogether.** Per-thread queues, lock-free ring buffers, RCU. The cost of even an uncontended futex is significant at 10ns budgets.

5. **Real-time code: drop to `pthread_mutex_t` with priority inheritance.** Document that the C++ wrapper is intentionally bypassed.

6. **Watch for cache-line contention even on uncontended mutexes.** A mutex shared between cores ping-pongs the cache line. Padding helps; per-CPU sharded data structures help more.

### Pitfalls

- **`std::recursive_mutex` is not free.** Owner tracking + counter overhead.
- **`std::shared_mutex` writer starvation** — many implementations let new readers in even when a writer is waiting, starving writers under heavy reader load. Check your implementation.
- **`try_lock` and ABA-like issues** — `try_lock` can spuriously fail (return false even when no other thread holds the lock). Always check return; don't assume linear semantics.
- **Throwing from a critical section** is fine if you use RAII locks (`lock_guard`, `unique_lock`). If you call `m.lock()` / `m.unlock()` manually, an exception between them leaves the mutex locked.
- **Static (global) `std::mutex`** in a shared library can have init-order issues. Use function-local statics or `constinit`.
- **`std::mutex::lock()` is `noexcept(false)`.** It can throw `std::system_error`. In practice, only on resource exhaustion or bugs. Most code treats it as nothrow.

---


## 32. Lock Guards and Deadlock Prevention

C++ provides four RAII lock wrappers, each with different capabilities. Senior interviews probe when to use which, and how to prevent deadlock when multiple locks are needed.

### The four lock wrappers

| Wrapper | C++ version | Movable | Re-locking | Multi-mutex | Cost |
|---------|-------------|---------|------------|-------------|------|
| `std::lock_guard<M>` | C++11 | No | No | No (one mutex) | Lowest |
| `std::unique_lock<M>` | C++11 | Yes | Yes | No | Higher (state) |
| `std::scoped_lock<Ms...>` | C++17 | No | No | Yes | Per mutex |
| `std::shared_lock<M>` | C++14 | Yes | Yes | No | Like unique_lock for shared mutex |

### `std::lock_guard`

The simplest. Locks on construction, unlocks on destruction. No moving, no manual control. Use this whenever the lock's lifetime exactly matches a scope.

```cpp
void update(Cache& c) {
    std::lock_guard g(c.m_);            // CTAD picks std::lock_guard<std::mutex>
    c.data_++;
}                                         // unlocks automatically
```

Cost: zero overhead beyond the underlying `mutex::lock()`/`unlock()`. The wrapper is essentially a `mutex&` with a destructor.

### `std::unique_lock`

Adds:
- `unlock()` / `lock()` — release and re-acquire within the lifetime.
- `release()` — give up the mutex without unlocking (transfer responsibility).
- Move semantics.
- Deferred / try / adopting locking via tag arguments: `std::defer_lock`, `std::try_to_lock`, `std::adopt_lock`.

Used when:
1. You need to **temporarily release** the mutex within the critical section (e.g., to avoid holding it across a slow operation).
2. You need to pass the lock to a **`std::condition_variable::wait()`** (which requires `unique_lock`, not `lock_guard`).
3. You need to lock conditionally or **transfer ownership** between scopes/threads.

```cpp
void worker() {
    std::unique_lock lk(m_);
    while (!ready_) {
        cv_.wait(lk);                   // CV releases lk, waits, re-acquires lk on return
    }
    process();
}
```

The state tracking inside `unique_lock` (a bool for "currently owns") makes it slightly more expensive than `lock_guard`, but the difference is negligible (a few cycles).

### `std::scoped_lock` (C++17)

Locks **multiple mutexes** atomically with deadlock avoidance:

```cpp
std::mutex m1, m2;

void transfer(Account& a, Account& b, int amount) {
    std::scoped_lock lk(a.m_, b.m_);   // both locked, no deadlock possible
    a.balance -= amount;
    b.balance += amount;
}
```

Internally uses `std::lock(m1, m2, ...)` — an algorithm that locks all the mutexes using a deadlock-avoidance protocol (try-lock-and-back-off).

For **single-mutex** locking, prefer `lock_guard` (or `scoped_lock` with one mutex — also fine in C++17+). For multiple mutexes, `scoped_lock` is the go-to.

### Deadlock — the four conditions

Deadlock requires all four:
1. **Mutual exclusion** — resources can't be shared.
2. **Hold and wait** — a thread holds resources while waiting for more.
3. **No preemption** — resources can't be forcibly taken.
4. **Circular wait** — a cycle exists in the "thread T holds resource R and waits for resource S" graph.

Removing any one breaks deadlock. The four canonical strategies:

1. **Eliminate mutual exclusion** — use lock-free data structures.
2. **Eliminate hold-and-wait** — acquire all needed locks at once (`std::scoped_lock`).
3. **Allow preemption** — `try_lock` with backoff; release on failure.
4. **Eliminate circular wait** — establish a global lock ordering.

### Lock ordering (eliminating circular wait)

The simplest pragmatic strategy: **always acquire locks in a fixed order**. If every thread takes locks in the same order, no cycle can form.

```cpp
void transfer(Account& a, Account& b, int amount) {
    // Without ordering: deadlock possible
    // std::lock_guard la(a.m_);
    // std::lock_guard lb(b.m_);

    // With ordering by address — same order regardless of which is "from" or "to"
    auto& first  = (&a < &b) ? a : b;
    auto& second = (&a < &b) ? b : a;
    std::lock_guard l1(first.m_);
    std::lock_guard l2(second.m_);

    a.balance -= amount;
    b.balance += amount;
}
```

C++17's `std::scoped_lock` does the equivalent automatically:

```cpp
void transfer(Account& a, Account& b, int amount) {
    std::scoped_lock lk(a.m_, b.m_);    // implementation deadlock-free
    a.balance -= amount;
    b.balance += amount;
}
```

### `std::lock` algorithm

`std::lock(m1, m2, ..., mn)` acquires all listed mutexes without deadlock. The standard algorithm: try-lock all in order; if one fails, release all and retry. This avoids the hold-and-wait condition.

```cpp
void transfer(Account& a, Account& b) {
    std::unique_lock la(a.m_, std::defer_lock);  // doesn't lock yet
    std::unique_lock lb(b.m_, std::defer_lock);
    std::lock(la, lb);                            // locks both atomically
    // ...
}
```

The pre-C++17 way to do what `scoped_lock` does in one shot.

### Hierarchical mutexes (advanced)

For complex systems with many mutexes where address-ordering isn't natural, you can build a **lock hierarchy** mutex that enforces order at runtime:

```cpp
class hierarchical_mutex {
    std::mutex                m_;
    unsigned long             hier_;                  // this mutex's level
    unsigned long             previous_;              // level held before this lock
    static thread_local unsigned long held_level;     // current thread's level

public:
    explicit hierarchical_mutex(unsigned long h) : hier_(h), previous_(0) {}

    void lock() {
        if (held_level <= hier_) {                   // can only lock lower hierarchies
            throw std::logic_error("lock hierarchy violated");
        }
        m_.lock();
        previous_ = held_level;
        held_level = hier_;
    }

    void unlock() {
        held_level = previous_;
        m_.unlock();
    }

    bool try_lock() {
        if (held_level <= hier_) return false;
        if (!m_.try_lock()) return false;
        previous_ = held_level;
        held_level = hier_;
        return true;
    }
};
```

Threads start at level `~0UL`. Acquiring a hierarchical mutex enforces that the thread is currently at a level *higher* than the mutex's, then sets the thread's level to the mutex's. Attempting to lock a same-or-higher-level mutex throws.

Use case: complex systems where lock ordering by address doesn't capture intent. Books/codebase often have layers (network → connection → session → transaction); each layer has a level.

### `try_lock` and back-off

When you can't establish ordering (e.g., locks are dynamic, or you don't know which will be needed), use `try_lock` with back-off:

```cpp
bool acquire_two(std::mutex& m1, std::mutex& m2) {
    while (true) {
        std::lock_guard l1(m1);
        if (m2.try_lock()) {
            std::lock_guard adopt(m2, std::adopt_lock);
            // success: do work
            return true;
        }
        // m2 contended; back off, retry
        std::this_thread::yield();
    }
}
```

This avoids deadlock at the cost of **livelock potential** — two threads continually backing off each other. Add randomized delays in retries to mitigate.

### Under the Hood

`std::lock_guard<M>` is roughly:
```cpp
template <class M>
class lock_guard {
    M& m_;
public:
    explicit lock_guard(M& m) : m_(m) { m_.lock(); }
    ~lock_guard() { m_.unlock(); }
    lock_guard(const lock_guard&) = delete;
};
```

Stateless except for the reference. Sized as one pointer.

`std::unique_lock<M>` is:
```cpp
template <class M>
class unique_lock {
    M*    m_     = nullptr;
    bool  owns_  = false;
public:
    // ... ctors that may or may not lock ...
    ~unique_lock() { if (owns_) m_->unlock(); }
};
```

Two pointers worth of state plus a bool. Slightly larger; same algorithmic cost when locked.

`std::scoped_lock<M1, M2, ...>` uses parameter packs and `std::lock` internally.

### Interview Questions

**Q: When do you use `lock_guard` vs `unique_lock` vs `scoped_lock`?**

- **`lock_guard`** — single mutex, simple lock-on-construction-unlock-on-destruction. Cheapest. Default choice.
- **`unique_lock`** — when you need to manually unlock/relock within the scope, or pass to `condition_variable::wait`, or transfer ownership.
- **`scoped_lock`** (C++17) — locking multiple mutexes atomically with deadlock avoidance. Use this whenever you have N>1 mutexes to lock.

**Q: How does `std::scoped_lock` avoid deadlock?**

It uses `std::lock`, which implements a try-lock-and-back-off algorithm: try to lock each mutex in order; if any fails, release all previously-locked and retry from the start. This breaks the hold-and-wait condition.

The standard doesn't mandate the algorithm but requires the result: no deadlock.

**Q: Show me a deadlock and fix it.**

```cpp
// Deadlock-prone:
void f1() { std::lock_guard l1(m1); std::lock_guard l2(m2); /* ... */ }
void f2() { std::lock_guard l1(m2); std::lock_guard l2(m1); /* ... */ }

// f1 takes m1 then m2; f2 takes m2 then m1. Concurrent execution can deadlock.
```

Fix #1 — global ordering:
```cpp
void f1() { std::scoped_lock lk(m1, m2); /* ... */ }
void f2() { std::scoped_lock lk(m1, m2); /* ... */ }    // same order
```

Fix #2 — `scoped_lock` with both:
```cpp
void f1() { std::scoped_lock lk(m1, m2); /* ... */ }
void f2() { std::scoped_lock lk(m2, m1); /* ... */ }   // also fine; scoped_lock handles order
```

**Q: What's the cost of `lock_guard` vs `unique_lock`?**

Both lower to the same `mutex::lock()`/`unlock()` calls. `unique_lock` adds a bool field for "currently owns" and a few branches in the destructor. The difference is in the noise — pick based on capability, not perf.

**Q: What's `std::adopt_lock` for?**

Tells a lock wrapper "this mutex is already locked by the current thread; just take ownership and unlock on destruction":

```cpp
m.lock();
std::unique_lock lk(m, std::adopt_lock);   // wrapper does NOT call lock()
// lk's destructor will call m.unlock()
```

Used when `std::lock` has already locked a set of mutexes and you want RAII unlocking:

```cpp
std::unique_lock l1(m1, std::defer_lock);
std::unique_lock l2(m2, std::defer_lock);
std::lock(l1, l2);                          // locks both
// l1 and l2 are now in "owns" state; their destructors will unlock
```

`std::defer_lock` says "construct without locking; I'll lock later." `std::try_to_lock` says "try-lock; check `owns_lock()` to see if it succeeded."

**Q: What's lock convoying?**

When many threads contend on the same lock and end up serialized: only one thread holds the lock at a time, so they execute one after another, each waiting. Throughput becomes bounded by the critical section length × thread count.

Mitigations: shrink critical sections, shard data so different threads use different locks, switch to lock-free structures.

### Production Patterns

1. **`scoped_lock` for any time you lock 2+ mutexes.** Simpler than `std::lock` + adopt-lock and avoids deadlock by construction.

2. **Hold locks for the minimum time.** Compute outside the critical section; copy data out under lock; do slow I/O outside.

3. **Document the lock order in your codebase.** A simple comment block listing mutexes in their canonical order.

4. **Per-resource mutexes when possible.** A `Cache` with one mutex serializes all access; a `Cache` with per-bucket mutexes parallelizes.

5. **`try_lock` + retry for code that can fall back.** E.g., metric updates that are "best-effort."

6. **Never call user code while holding a mutex.** User code can call into your code, take other locks, deadlock. Save the data, release the lock, then call user code with the saved data.

### Pitfalls

- **Forgetting CTAD parameters.** `std::lock_guard lg(m)` works in C++17; pre-C++17 you need `std::lock_guard<std::mutex> lg(m)`.

- **`unique_lock`'s `release()` is "release ownership," not unlock.** `release()` returns the mutex pointer and abandons the lock — you become responsible for unlocking. Easy to confuse with `unlock()`.

- **Passing `lock_guard` to `condition_variable::wait`** doesn't compile — `wait` requires `unique_lock` (which can release/re-acquire).

- **Locking inside a `notify`** — if you `notify_one()` while holding the mutex, the woken thread re-acquires it immediately (which is fine, but can be slightly slower than notifying after release).

- **Lock leaks via early return** — RAII handles this; manual `m.lock()`/`m.unlock()` doesn't.

- **`scoped_lock` with **zero** mutexes is legal** (does nothing). With one, it's `lock_guard`-equivalent.

---

## 33. Condition Variables in Depth

`std::condition_variable` is C++'s building block for "wait until something becomes true." It's also one of the most error-prone primitives in the standard library — spurious wakeups, lost wakeups, predicate races, and exception-safety quirks all show up in interviews.

### The basic pattern

```cpp
std::mutex             m;
std::condition_variable cv;
bool                   ready = false;

// Producer:
{
    std::lock_guard l(m);
    ready = true;
}
cv.notify_one();

// Consumer:
{
    std::unique_lock l(m);
    cv.wait(l, []{ return ready; });    // wait until predicate is true
    // ready == true here
}
```

The standard contract:
1. **Mutex held during predicate evaluation.** `wait` releases the mutex while sleeping and re-acquires before checking the predicate.
2. **Spurious wakeups allowed.** `wait` may return without `notify_*` having been called. The predicate check protects against this.
3. **Predicate-form `wait`** (`wait(lock, predicate)`) loops internally until the predicate is true — equivalent to `while (!pred()) cv.wait(lock);`.

### The lost wakeup problem

Without the mutex protecting both predicate update and `notify`:

```cpp
// BUGGY:
ready = true;       // no mutex
cv.notify_one();    // notify

// Consumer:
std::unique_lock l(m);
if (!ready) cv.wait(l);   // race: producer set ready and notified between
                            // the check and the wait
```

If the producer sets `ready` and notifies between the consumer's check and `wait`, the notify is **lost** — there's no waiter yet. The consumer then blocks indefinitely.

The fix is to hold the same mutex while updating the predicate state and to use the predicate-form `wait` (which atomically rechecks). This is why every `cv.wait` should use the predicate form, not the bare form.

### Spurious wakeups

`cv.wait` may return for reasons other than `notify`:
- OS-level signal interrupting the underlying syscall.
- Implementation choices (FUTEX_WAIT can return spuriously in the kernel).
- Cross-platform consistency.

The predicate check handles this transparently. Code that uses bare `wait()` and assumes "I was woken because someone notified" is broken.

### Predicate state must be protected by the mutex

The predicate (`ready` in our example) is shared state. It must be:
- Written under the mutex.
- Read under the mutex (which `wait`'s predicate-form does — the predicate is invoked while holding the lock).

```cpp
class WorkQueue {
    std::mutex                  m_;
    std::condition_variable     cv_;
    std::queue<Task>            tasks_;
    bool                        stopping_ = false;

public:
    void push(Task t) {
        {
            std::lock_guard l(m_);
            tasks_.push(std::move(t));
        }
        cv_.notify_one();
    }

    std::optional<Task> pop() {                    // returns nullopt on shutdown
        std::unique_lock l(m_);
        cv_.wait(l, [&]{ return !tasks_.empty() || stopping_; });
        if (tasks_.empty()) return std::nullopt;   // stopping_ became true
        Task t = std::move(tasks_.front());
        tasks_.pop();
        return t;
    }

    void stop() {
        {
            std::lock_guard l(m_);
            stopping_ = true;
        }
        cv_.notify_all();                          // wake all waiters
    }
};
```

Notes:
- Lock released before `notify`. Some prefer this for slightly lower latency (woken thread doesn't immediately contend on the lock the notifier still holds). The standard works either way.
- `notify_all` on shutdown — ensures every waiting consumer gets a chance to see `stopping_`.
- Predicate also checks `stopping_` so consumers don't miss shutdown.

### `notify_one` vs `notify_all`

- **`notify_one`** — wake **one** waiter (implementation chooses which). Use when only one waiter can usefully proceed (e.g., one item produced, one consumer should pick it up).
- **`notify_all`** — wake **all** waiters. Use when state change might satisfy multiple waiters (e.g., shutdown, or multiple items produced at once).

The "thundering herd" antipattern: `notify_all` when only one item is available causes all waiters to wake, fight for the lock, find one item, and most go back to sleep. Use `notify_one` for unit-by-unit production; reserve `notify_all` for state changes that genuinely affect all waiters.

### Wait with timeout

```cpp
auto result = cv.wait_for(l, std::chrono::seconds(5), []{ return ready; });
// result is bool: true if predicate became true; false if timed out
```

Or `wait_until` with an absolute deadline.

The cv-based wait is **safer** than a sleep-loop with `try_lock`: with the latter, a thread polls; with the former, it sleeps until either the deadline or a notification.

### `condition_variable_any`

Takes any lock type that has `lock()` / `unlock()`, not just `unique_lock<mutex>`. Useful when you want a custom mutex (recursive, hierarchical) or with `std::shared_lock`.

C++20 added `cv_any.wait(lock, stop_token, predicate)` — integrates with `jthread`'s cooperative cancellation. A waiting thread can be woken when stop is requested.

```cpp
void worker(std::stop_token st) {
    std::unique_lock l(m);
    if (cv.wait(l, st, []{ return work_available; })) {
        // work_available is true
    } else {
        // stop requested
    }
}
```

Plain `condition_variable::wait` does **not** support stop tokens — only `condition_variable_any`.

### Exception safety

If the predicate throws, `wait` rethrows from the wait call, with the lock held (the predicate was evaluated under the lock). Standard exception-safety rules apply.

If `notify_*` is called from a thread holding the same mutex, on the standard's interpretation no deadlock occurs — the notified thread re-acquires the mutex on its own time.

If you `notify` after release and a notification is lost (you set the predicate without holding the mutex), see the lost-wakeup discussion above. Always update the predicate state under the mutex.

### Under the Hood

Linux libstdc++ implements `std::condition_variable::wait` roughly:

```c
// Pseudocode for cv.wait(lock):
while (true) {
    int seq = atomic_load(&cv_seq);
    lock.unlock();
    futex_wait(&cv_seq, seq);   // sleep until cv_seq changes
    lock.lock();
    return;                       // caller's predicate loop will re-check
}
```

`notify_one`:
```c
atomic_fetch_add(&cv_seq, 1);     // bump the sequence
futex_wake(&cv_seq, 1);           // wake one waiter
```

The sequence-number trick prevents a notify between the `unlock` and the `futex_wait` from being lost: if `cv_seq` has changed, `futex_wait` returns immediately without sleeping.

Implementations also use `FUTEX_REQUEUE` to atomically transfer waiters from the CV's futex to the mutex's futex on `notify`, reducing thundering-herd contention on the mutex.

### Interview Questions

**Q: Why does `cv.wait(lock)` always need to be in a loop?**

To handle **spurious wakeups**. The OS / implementation may wake a waiter without `notify` having been called. Without the loop, you'd proceed assuming the predicate is true when it isn't. The predicate-form `wait(lock, pred)` does the loop internally — preferred.

**Q: What's the lost-wakeup problem?**

A producer sets the shared state and calls `notify` between the consumer's check of "should I wait?" and its actual `wait` call. The notify happens with no waiter; it's lost. The consumer enters wait and blocks indefinitely.

Prevention: update shared state and check it under the same mutex that `wait` releases; use predicate-form `wait` (which atomically re-checks).

**Q: When do you use `notify_all` vs `notify_one`?**

- `notify_one` when one waiter can proceed (typical producer-consumer).
- `notify_all` when state change affects all waiters (shutdown, multi-item production, broadcast events).

`notify_all` is safer (no missed wakeups) but causes thundering herd — most woken threads will go right back to sleep after one wins the resource.

**Q: Why does `wait` need a `unique_lock` and not a `lock_guard`?**

Because `wait` must release the mutex to sleep, then re-acquire it. `lock_guard` doesn't expose `unlock()`. `unique_lock` does. The standard's API requires `unique_lock<mutex>` for `condition_variable::wait` and any `Lock` type with `lock()`/`unlock()` for `condition_variable_any::wait`.

**Q: Can I notify outside the lock or inside?**

Both work. Outside is theoretically slightly faster (the notified thread doesn't immediately contend). Inside is simpler to reason about. Both are correct.

The standard text: notifications synchronize-with the next wait. Whether the lock is held during notification is irrelevant to correctness.

**Q: How do you cancel a thread waiting on a condition variable?**

Two common ways:

1. **Set a flag and notify.** A "shutting_down" boolean checked in the predicate; `notify_all` after setting.

2. **C++20 stop tokens.** `cv_any.wait(lock, stop_token, predicate)` returns when stop is requested.

The "cancel a sleeping system call" pattern doesn't apply directly — `cv.wait` is a userspace loop on top of `futex_wait`, not a single syscall.

### Production Patterns

1. **Always use predicate-form `wait`.** Prevents spurious wakeups and lost wakeups.

2. **Update state under the mutex; notify after release** is the canonical shape:
   ```cpp
   { std::lock_guard l(m); state = new_state; }
   cv.notify_one();
   ```

3. **`notify_all` on shutdown.** Ensure every waiter sees the shutdown signal.

4. **Don't notify inside a long critical section.** The notified thread blocks on the same mutex you're still holding.

5. **For C++20+ owned threads, use `condition_variable_any` + stop_token** for clean shutdown.

6. **Producer-consumer queue is the canonical CV pattern.** A bounded queue with two CVs (not-full and not-empty) is a textbook design.

### Pitfalls

- **Bare `cv.wait(lock)` without predicate** — assumes no spurious wakeups, which is wrong.

- **Predicate evaluation that touches state outside the mutex** — race. The predicate must read only state protected by the same mutex.

- **`notify_one` for a state change that affects multiple waiters** — only one waiter wakes, others miss the change.

- **Holding the lock across `notify`** for too long — works but wastes a thread's wake-up.

- **CV and mutex mismatch.** Using two different mutexes with the same CV is allowed but rarely correct. The `wait`'s mutex is what gets re-acquired after wake, regardless of who notified.

- **`condition_variable` (not `_any`) does not support stop tokens.** For C++20 cancellation, use `condition_variable_any`.

---

## 34. Futures, Promises, and `std::async` — Internals

The future/promise pair is C++'s primitive for communicating a single value (or exception) from one thread to another. Building on top: `std::async` (high-level), `std::packaged_task` (mid-level), and the bare `std::promise`/`std::future` pair (low-level).

### The shared state

A future and promise share a heap-allocated object — the **shared state** — containing:
- Status: ready, not-ready, or "deferred" for async-deferred.
- The value (or exception, if the producer signaled failure).
- A condition variable + mutex for blocking waits.
- Reference counts (one for promise, one for future, possibly more for shared_future).

When the producer calls `promise.set_value(v)`:
1. The shared state's mutex is locked.
2. The value is stored.
3. Status is set to ready.
4. The CV is notified.

When the consumer calls `future.get()`:
1. The shared state's mutex is locked.
2. If status isn't ready, wait on the CV.
3. Status is ready: extract the value (or rethrow the exception).
4. Mark the future as consumed.

Cost: one heap allocation (the shared state) per future/promise pair; mutex + CV for blocking. For high-frequency communication, futures are too heavy; use a queue or atomic ring buffer instead.

### `std::promise` / `std::future`

```cpp
std::promise<int> p;
std::future<int>  f = p.get_future();        // tied to p

std::thread producer([&p] {
    int result = compute();
    p.set_value(result);                      // signals f
});

int v = f.get();                              // blocks until set_value (or exception)
producer.join();
```

Properties:
- **`future` is move-only.** `f.get()` consumes the future; calling `.get()` twice is UB.
- **`shared_future`** allows multiple consumers and multiple `.get()` calls. Convert via `f.share()`.
- **Setting twice** on the same promise throws `std::future_error(promise_already_satisfied)`.
- **Destroying the promise without setting** stores a `std::future_error(broken_promise)` in the shared state; `f.get()` rethrows it.

### `std::packaged_task`

Wraps a callable so its result goes to a future. Useful for posting tasks to a thread pool:

```cpp
std::packaged_task<int()> task([]{ return 42; });
std::future<int> f = task.get_future();

std::thread t(std::move(task));               // task is move-only
int v = f.get();
t.join();
```

The packaged_task itself is callable: invoking it runs the wrapped function, sets the result on the future, and signals.

For a thread pool:

```cpp
template <typename F>
auto submit(F f) -> std::future<std::invoke_result_t<F>> {
    using R = std::invoke_result_t<F>;
    auto task = std::make_shared<std::packaged_task<R()>>(std::move(f));
    auto fut  = task->get_future();
    queue_.push([task]{ (*task)(); });
    return fut;
}
```

The `make_shared` is because `packaged_task` is move-only but we want to put it into a `std::function` (which requires copyable). `shared_ptr` lets multiple lambdas refer to the same task, even though only one runs.

### `std::async`

Highest-level interface. Launches a function and returns a future.

```cpp
auto f = std::async(std::launch::async, []{ return compute(); });
int v = f.get();                              // blocks if not ready
```

Two launch policies:
- **`std::launch::async`** — function runs on a separate thread.
- **`std::launch::deferred`** — function runs synchronously when `f.get()` is called.

The default (`std::launch::async | std::launch::deferred`) lets the implementation choose — a footgun, because you may get either behavior. **Always specify the launch policy explicitly**.

### The destructor surprise

`std::async`'s returned future has a special property:

```cpp
{
    auto f = std::async(std::launch::async, []{ slow_work(); });
    // ... do other things ...
}                                             // f's destructor blocks until slow_work() returns!
```

The destructor of an `async`-returned future **blocks** for the task to complete. This is the standard's compromise to ensure the function isn't running with no one to consume its result.

Effectively, `std::async` futures serialize their work at the end of their scope. The pattern:

```cpp
auto f1 = std::async(std::launch::async, work1);
auto f2 = std::async(std::launch::async, work2);
auto f3 = std::async(std::launch::async, work3);
// f1, f2, f3 destruct here in reverse order — but if their tasks aren't done,
// the destructors block. The total time is dominated by the slowest task.
```

This is fine for "fire-and-await" parallelism but surprising if you expected fire-and-forget. **`packaged_task` + `std::thread::detach()`** is the workaround if you genuinely want fire-and-forget — but consider whether you really do.

### Exceptions across futures

If the wrapped function throws, the exception is captured in the shared state and rethrown by `future::get`:

```cpp
std::future<int> f = std::async(std::launch::async, []{
    throw std::runtime_error("boom");
    return 0;
});

try {
    f.get();
} catch (const std::runtime_error& e) {
    std::cerr << e.what();
}
```

Mechanism: `promise::set_exception(std::current_exception())` on the producer side; `future::get` calls `std::rethrow_exception` if the shared state holds an exception.

### `when_all`, `when_any`

C++ standard library does **not** include `when_all` / `when_any` (concurrency TS proposed it; not in the IS). For combining multiple futures, you either:
- Roll your own with a counter and a CV.
- Use a library — `folly::Future`, `boost::future`, `cppcoro`, etc.
- Move to coroutines (next chapter).

### Under the Hood

The shared state object is approximately:

```cpp
struct SharedState {
    std::mutex                   mutex;
    std::condition_variable      cv;
    std::variant<std::monostate, T, std::exception_ptr> value;
    std::atomic<bool>            ready{false};
    std::atomic<int>             refcount{2};      // promise + future
    bool                         retrieved{false};  // get() called?
};
```

Allocated by `promise::get_future()`. Lives until both promise and future (and any shared_futures) are destroyed.

### Interview Questions

**Q: What's the difference between `std::async`, `std::packaged_task`, and `std::promise`?**

- **`std::promise<T>`** — pure communication primitive. You set the value yourself; future receives it.
- **`std::packaged_task`** — a callable bound to a future. Calling the task computes and sets the future.
- **`std::async`** — runs a function asynchronously and returns a future. Combines packaged_task with thread launching.

Lower-level → higher-level. Use the highest level that fits your needs.

**Q: Why is `std::async` with default launch policy a footgun?**

The default is `std::launch::async | std::launch::deferred` — implementation may pick either. If it picks deferred, your code that expected async behavior runs sequentially when `.get()` is called.

Always specify: `std::async(std::launch::async, f)`.

**Q: What's the destructor blocking issue with `std::async`?**

Futures returned by `std::async(std::launch::async, ...)` **block in their destructor** until the launched task completes. This is intentional — the standard wanted to prevent the function from running with no result consumer.

If you want fire-and-forget, use `packaged_task` + `thread::detach()` instead.

**Q: How is an exception propagated from an async task to its caller?**

Internally:
1. The task throws.
2. The runtime catches it via `std::current_exception()`.
3. Stores the exception_ptr in the shared state.
4. Sets the future to ready.
5. `future.get()` checks the shared state; if there's an exception, calls `std::rethrow_exception`.

**Q: Implement a thread pool's `submit` that returns a future.**

(See packaged_task example above.)

**Q: Why is `future::get` move-only?**

Because once you've consumed the value, the shared state is empty. Calling `.get()` twice would either return a moved-from value or be UB. The standard chose: `.get()` invalidates the future. Use `shared_future` if multiple consumers need the value.

### Production Patterns

1. **`std::async` for one-off tasks where the destructor's blocking is fine** (or even desired).

2. **`std::packaged_task` + thread pool** for proper async work. Avoids the destructor surprise.

3. **`std::shared_future` when multiple consumers need the same value.**

4. **Avoid futures in tight loops.** Each future-promise pair is a heap allocation + mutex + CV. For high-frequency communication, use a lock-free queue or atomic ring buffer.

5. **Coroutines (Ch 36) supersede futures for many use cases.** `co_await` on awaitables is more composable than chained futures.

6. **For complex combinator patterns (when_all, when_any, then),** use a futures library (`folly`, `cppcoro`) or migrate to coroutines.

### Pitfalls

- **`std::async` default launch policy** — always specify.
- **`std::async` future destructor blocks** — surprising in cleanup paths.
- **`future::get` consumes the future** — call once.
- **`packaged_task` is move-only** — wrap in `shared_ptr` if you need a copyable task.
- **`broken_promise`** — destroying a promise without setting it makes `future::get` throw `std::future_error(broken_promise)`.
- **Setting twice** on a promise throws `promise_already_satisfied`. Use `set_value_at_thread_exit` for thread-cleanup-bound completion.

---

## 35. C++20 Synchronization Primitives — `latch`, `barrier`, Semaphores

C++20 added several long-missing synchronization primitives: `std::latch` (one-shot countdown), `std::barrier` (reusable phase synchronization), and `std::counting_semaphore` / `std::binary_semaphore`. They fill gaps that previously required hand-rolled solutions.

### `std::latch`

A countdown latch. Initialized to N; `count_down()` decrements; `wait()` blocks until count reaches zero. **Single-use** — once at zero, can't be reused.

```cpp
#include <latch>

std::latch all_started{n};

for (int i = 0; i < n; ++i) {
    std::thread([&all_started]{
        do_setup();
        all_started.count_down();              // signal "I'm ready"
        all_started.wait();                    // wait for all to be ready
        do_work();
    }).detach();
}
```

Use cases:
- **Startup synchronization** — all threads must initialize before any begins work.
- **Test fixtures** — wait for N async operations to complete.
- **Phased computation** with one-time barriers.

```cpp
void run_test() {
    std::latch ready{2};                       // 2 threads to coordinate
    std::thread t1([&]{ setup1(); ready.arrive_and_wait(); work1(); });
    std::thread t2([&]{ setup2(); ready.arrive_and_wait(); work2(); });
    t1.join();
    t2.join();
}
```

`arrive_and_wait()` is shorthand for `count_down(); wait();`.

### `std::barrier`

Like `latch` but **reusable**. After N threads call `arrive_and_wait`, they all proceed; the barrier resets to N for the next round.

```cpp
#include <barrier>

std::barrier sync_point{n_workers, []{ /* completion function, called by one thread */ }};

void worker() {
    for (int phase = 0; phase < num_phases; ++phase) {
        compute_phase(phase);
        sync_point.arrive_and_wait();          // wait for all workers to finish phase
    }
}
```

The completion function (passed as the second constructor argument) runs **once** per round, on whichever thread happens to be the last to arrive. Use it for between-phase bookkeeping.

Use cases:
- **Iterative parallel algorithms** (gradient descent, BSP-style).
- **Phased simulations** where each step requires all workers' results.
- **Pipelines with synchronized stages.**

### `std::counting_semaphore<N>`

A counting semaphore. Initialized to a count; `acquire()` decrements (blocking if zero); `release()` increments (waking a waiter). Generalizes mutexes (a binary semaphore is a mutex with no owner tracking).

```cpp
#include <semaphore>

std::counting_semaphore<10> slots{3};         // up to 10; starts at 3

// Producer:
slots.acquire();                               // block if zero
add_to_pool();

// Consumer:
remove_from_pool();
slots.release();                               // wake an acquirer
```

The template parameter `N` is the maximum count. `std::counting_semaphore<>` (no number) defaults to `PTRDIFF_MAX`.

**Differences from a mutex:**
- No owner tracking — any thread can release (semaphore as a "permit" abstraction).
- Counting — can have multiple permits simultaneously.

Use cases:
- **Resource pool with limit** — N database connections, N file handles.
- **Producer-consumer with bounded buffer** — one semaphore for "slots free," another for "items present."
- **Rate limiting**.

### `std::binary_semaphore`

`std::counting_semaphore<1>` aliased. Equivalent to a mutex you can release from a different thread than acquired — useful for signaling.

```cpp
std::binary_semaphore work_ready{0};

std::thread producer([&]{
    prepare_work();
    work_ready.release();                      // signal
});

std::thread consumer([&]{
    work_ready.acquire();                      // wait for signal
    do_work();
});
```

You could do this with a mutex + CV + boolean, but `binary_semaphore` is one line.

### Atomic wait/notify (also C++20)

`std::atomic<T>` gained `wait`, `notify_one`, and `notify_all`. Builds a CV-like primitive without a separate CV object.

```cpp
std::atomic<int> state{0};

// Waiter:
int expected = 0;
state.wait(expected);                          // block while state == expected

// Notifier:
state.store(1);
state.notify_all();
```

Lower-level than CV; useful for spin-then-block patterns and for state machines where the "predicate" is just a value compare.

On Linux, lowers to `FUTEX_WAIT_BITSET` / `FUTEX_WAKE_BITSET` directly — slightly cheaper than a CV's mutex+CV pair.

### Under the Hood

All four (latch, barrier, both semaphores) use atomic counters with futex wait/wake on Linux:

- `latch::count_down()`: atomic decrement; if reaches zero, futex_wake_all.
- `latch::wait()`: while count > 0, futex_wait.
- `barrier`: more complex — needs "phase" tracking so a thread that arrives "early" for round 2 isn't immediately released by round 1's wake. Often implemented with two counts (per-phase).
- `counting_semaphore::acquire()`: atomic decrement if positive; otherwise futex_wait.
- `counting_semaphore::release()`: atomic increment; futex_wake.

### Interview Questions

**Q: When would you use `std::latch` vs `std::barrier`?**

- **`latch`** — single use, countdown to zero. Startup or teardown synchronization.
- **`barrier`** — reusable, N threads sync repeatedly. Phased iterative algorithms.

You can simulate a barrier with `latch` per phase (allocating a new one each time), but it's less efficient and harder to reason about.

**Q: How do you implement a producer-consumer with a `counting_semaphore`?**

```cpp
std::counting_semaphore<N> slots_free{N};      // initially N slots free
std::counting_semaphore<N> items_ready{0};     // initially no items
std::queue<T>              q;
std::mutex                 m;

void produce(T item) {
    slots_free.acquire();                      // wait for a slot
    { std::lock_guard l(m); q.push(std::move(item)); }
    items_ready.release();                     // signal an item
}

T consume() {
    items_ready.acquire();                     // wait for an item
    T item;
    { std::lock_guard l(m); item = std::move(q.front()); q.pop(); }
    slots_free.release();                      // signal a free slot
    return item;
}
```

The two-semaphore pattern handles bounded buffers cleanly without a CV.

**Q: What's the difference between `std::binary_semaphore` and `std::mutex`?**

- **mutex** — owner-tracked; only the locking thread can unlock. Mismatched lock/unlock from different threads is UB.
- **binary_semaphore** — no owner; any thread can release. Permits "release-by-another-thread" signaling that mutex doesn't.

A semaphore is for **signaling**; a mutex is for **mutual exclusion**. Different intents; conflating them leads to bugs.

**Q: What's `atomic::wait`?**

C++20 added wait/notify on `std::atomic<T>`. `atomic.wait(expected)` blocks while the atomic equals `expected`; `notify_one`/`notify_all` wake waiters.

It's a building block — lower-level than `condition_variable`. Useful for state machines or atomic-flag-based synchronization without the CV+mutex overhead.

**Q: What does the barrier's completion function do?**

Runs **once** per round, on the last-arriving thread, after all threads have arrived but before any are released. Use it for between-phase bookkeeping (e.g., update shared state that all next-phase threads will read).

### Production Patterns

1. **Use `latch` for startup synchronization** in tests and worker setup.

2. **Use `barrier` for parallel iterative algorithms** with synchronization between iterations.

3. **Use `counting_semaphore` for bounded resource pools.**

4. **Prefer `binary_semaphore` over CV+mutex+bool for one-shot signaling.**

5. **Use atomic wait/notify for state machines** with atomic states.

### Pitfalls

- **`latch` is single-use.** Reusing a depleted latch is UB. Use `barrier` for repeated synchronization.

- **`barrier::arrive_and_drop()`** lets a thread permanently drop out (subsequent rounds use N-1 threads). Easy to misuse.

- **`counting_semaphore<N>`** maximum is the template parameter; releasing beyond `N` is UB.

- **Semaphore release without prior acquire** is legal, just increments the count. Bug-friendly.

- **Atomic wait can have spurious wakeups** — like CV, check the state after waking.

---

## 36. Coroutines — `co_await`, Promise Types, Awaitables

C++20 coroutines are a language feature for writing asynchronous and generator-style code in a synchronous-looking style. Unlike most C++ features, coroutines are a **language plumbing** — the standard provides the keywords and the customization points; the standard library (mostly) doesn't provide ready-to-use coroutine types. You either bring a library (`cppcoro`, `unifex`, asio) or write your own.

For senior interviews, the depth expected is: understand the customization points, know what `co_await` lowers to, know the trade-offs vs. callbacks.

### What a coroutine is

A function containing `co_await`, `co_yield`, or `co_return`. The compiler:
1. Identifies it as a coroutine.
2. Generates a hidden state machine (the **coroutine frame**) that holds local variables and the resumption point.
3. Replaces the function body with code that creates and manages the frame.

```cpp
Task<int> compute() {
    int x = co_await some_awaitable;          // suspends until the awaitable signals
    co_return x * 2;
}
```

The function returns immediately (returning a `Task<int>`); the body runs lazily as the awaitable resolves.

### The customization points

A coroutine's return type must satisfy specific requirements. The compiler looks up:

- **`promise_type`** — a nested type or specialization of `std::coroutine_traits`. The promise is the bridge between the coroutine's body and its caller.
- **`std::coroutine_handle<promise_type>`** — a handle to resume/destroy the coroutine.

The promise must provide:
- `auto get_return_object();` — what the coroutine "returns" to its caller (typically a Task<>, Generator<>, etc.).
- `auto initial_suspend() noexcept;` — controls whether the coroutine starts running immediately or is suspended at start.
- `auto final_suspend() noexcept;` — controls cleanup after `co_return`.
- `void return_void();` or `void return_value(T)` — handles `co_return`.
- `void unhandled_exception();` — handles thrown exceptions.

### Awaitables

An expression `co_await expr` requires `expr` to be an **awaitable**. The compiler looks up:

- `bool await_ready();` — return true to skip suspension (synchronous fast path).
- `void/bool/coroutine_handle<> await_suspend(coroutine_handle<>);` — called when suspending. Receives the suspended coroutine's handle. Decides what to do next.
- `T await_resume();` — called when the coroutine resumes. Returns the value of `co_await expr`.

Three styles for `await_suspend`:
- **`void`** — suspended; the coroutine resumes when someone calls `handle.resume()`.
- **`bool`** — return true to suspend, false to skip suspension.
- **`coroutine_handle<>`** — the returned handle is resumed (symmetric transfer / tail-call coroutine).

### Frame layout

The compiler synthesizes a state machine. The frame contains:
- The promise object.
- All locals that are alive across suspension points.
- A resumption pointer (or state index).
- The arguments passed to the coroutine.

For a coroutine like:

```cpp
Task<int> f(int n) {
    int sum = 0;
    for (int i = 0; i < n; ++i) {
        sum += co_await async_compute(i);
    }
    co_return sum;
}
```

The frame stores `n`, `sum`, `i`, the promise, the resume pointer. Heap-allocated by default; potentially elidable to the stack by the compiler if the lifetime is provably contained (P0664 HALO — heap allocation elision optimization).

### Symmetric transfer

The `coroutine_handle<>` return type for `await_suspend` enables tail-call style: the suspending coroutine's "next step" is to resume some other coroutine, in O(1) stack depth. Without this, deep coroutine chains could overflow the stack.

```cpp
struct ResumeNextAwaiter {
    std::coroutine_handle<> next;
    bool await_ready() noexcept { return false; }
    std::coroutine_handle<> await_suspend(std::coroutine_handle<>) noexcept {
        return next;                          // tail-resume `next`
    }
    void await_resume() noexcept {}
};
```

This is how `cppcoro::task`'s `co_await chained_task` chains efficiently.

### A minimal Generator

Generators (Python-style yield) are the simplest motivating example:

```cpp
template <typename T>
struct Generator {
    struct promise_type {
        T current_value;

        Generator get_return_object() {
            return Generator{std::coroutine_handle<promise_type>::from_promise(*this)};
        }
        std::suspend_always initial_suspend() { return {}; }
        std::suspend_always final_suspend() noexcept { return {}; }
        void return_void() {}
        void unhandled_exception() { std::terminate(); }

        std::suspend_always yield_value(T v) {
            current_value = std::move(v);
            return {};
        }
    };

    std::coroutine_handle<promise_type> handle_;

    explicit Generator(std::coroutine_handle<promise_type> h) : handle_(h) {}
    ~Generator() { if (handle_) handle_.destroy(); }

    Generator(const Generator&) = delete;
    Generator(Generator&& o) noexcept : handle_(std::exchange(o.handle_, {})) {}

    bool next() {
        if (!handle_ || handle_.done()) return false;
        handle_.resume();
        return !handle_.done();
    }
    T value() { return handle_.promise().current_value; }
};

Generator<int> ints(int n) {
    for (int i = 0; i < n; ++i) co_yield i;
}

void use() {
    auto gen = ints(5);
    while (gen.next()) std::cout << gen.value() << ' ';
    // 0 1 2 3 4
}
```

Important details:
- `initial_suspend` returns `suspend_always` — the coroutine doesn't run until `resume()`.
- `yield_value` stores the value, returns `suspend_always` — pauses after each yield.
- `return_void` because the coroutine ends with `co_return;` (implicit) or no `co_return` at all. For generators that yield values, you don't `co_return` a value.

### A minimal Task

Async tasks are more involved. Sketch:

```cpp
template <typename T>
struct Task {
    struct promise_type {
        std::variant<std::monostate, T, std::exception_ptr> result;
        std::coroutine_handle<>                              continuation;

        Task get_return_object() { return Task{handle_t::from_promise(*this)}; }
        std::suspend_always initial_suspend() { return {}; }
        struct FinalAwaiter {
            bool await_ready() noexcept { return false; }
            std::coroutine_handle<> await_suspend(handle_t h) noexcept {
                return h.promise().continuation;       // resume awaiter
            }
            void await_resume() noexcept {}
        };
        FinalAwaiter final_suspend() noexcept { return {}; }
        void return_value(T v) { result = std::move(v); }
        void unhandled_exception() { result = std::current_exception(); }
    };

    using handle_t = std::coroutine_handle<promise_type>;
    handle_t handle_;

    // ... awaitable interface so you can co_await a Task<T> ...
    bool await_ready() { return handle_.done(); }
    void await_suspend(std::coroutine_handle<> awaiter) {
        handle_.promise().continuation = awaiter;
        handle_.resume();
    }
    T await_resume() { /* return value or rethrow */ }
};
```

This is a (heavily simplified) sketch; production task types handle move semantics, scheduling, cancellation, etc. Use `cppcoro::task` or your runtime's task type.

### Performance characteristics

- **Frame allocation** — heap alloc by default. Compilers elide it (HALO) when lifetime is contained, but coverage is uneven. For high-rate coroutines, custom allocators are common.
- **Resumption** — typically a function-pointer indirect call to the resume function plus a state-machine dispatch. Comparable to a virtual call.
- **`co_await` overhead** — a few branches and indirect calls per await; significant if doing high-frequency awaits in tight loops, negligible for typical I/O.

### Under the Hood

The compiler turns:

```cpp
Task<int> f() {
    int x = co_await g();
    co_return x + 1;
}
```

into roughly (vastly simplified):

```cpp
struct __f_frame {
    promise_type promise;
    std::coroutine_handle<> resume_addr;
    int x;
    /* state index, etc. */
};

Task<int> f() {
    auto* frame = new __f_frame;
    auto handle = std::coroutine_handle<promise_type>::from_promise(frame->promise);
    auto task = frame->promise.get_return_object();

    // initial_suspend
    if (frame->promise.initial_suspend().await_ready()) {
        // run synchronously
    } else {
        // suspend; task is returned
    }
    return task;
}

// On resume:
void __f_resume(__f_frame* frame) {
    switch (frame->state) {
    case 0: { /* before co_await */
        auto awaitable = g();
        if (awaitable.await_ready()) { /* skip suspend */ }
        else {
            frame->state = 1;
            awaitable.await_suspend(handle);
            return;                             // suspended
        }
    }
    case 1:
        frame->x = awaitable.await_resume();
        frame->promise.return_value(frame->x + 1);
        // final_suspend
    }
}
```

The actual generated code is more complex (handles exceptions, multiple awaits, etc.), but this gives the shape.

### Interview Questions

**Q: What does `co_await expr` actually do?**

Conceptually:
1. If `expr.await_ready()` returns true, skip suspension. Call `expr.await_resume()` and use that as the value.
2. Else, save the coroutine's state (frame), call `expr.await_suspend(handle)` passing the current coroutine's handle. Three return styles:
   - `void` → coroutine is suspended; runtime resumes it later.
   - `bool` → returns true to suspend, false to skip.
   - `coroutine_handle<>` → tail-resume that handle.
3. When resumed, call `expr.await_resume()` to get the value.

**Q: What's the coroutine frame?**

A heap-allocated (by default) object holding:
- The promise.
- All locals alive across suspension points.
- A resume pointer / state index.
- Arguments to the coroutine.

Allocated on coroutine entry; freed on `coroutine_handle::destroy()` (or implicitly at `final_suspend` for some types).

**Q: What's HALO?**

Heap Allocation eLision Optimization (P0664). The compiler can elide the coroutine frame heap allocation when the coroutine's lifetime is entirely contained within the enclosing scope. Like RVO for coroutines.

Coverage varies by compiler and is sensitive to details (frame escapes, lifetime extent). In practice, the optimization triggers for some patterns but not others; for high-rate coroutine-heavy code, profile and tune.

**Q: What's the difference between `std::suspend_always` and `std::suspend_never`?**

Both are awaitables. `suspend_always` always suspends; `suspend_never` never suspends. They're standard library helpers commonly used for `initial_suspend`/`final_suspend`/`yield_value`.

For `initial_suspend`:
- `suspend_never` — coroutine starts running immediately on call.
- `suspend_always` — coroutine returns to caller without running; caller resumes it explicitly.

The choice affects whether the coroutine is "lazy" (suspend_always) or "eager" (suspend_never).

**Q: Why would a coroutine library define `final_suspend` to return `suspend_always`?**

To allow the caller to inspect the result before destruction. With `suspend_never`, the coroutine destroys itself at completion; with `suspend_always`, it stays alive (in the "done" state) until someone calls `destroy()`. This lets the caller read the promise's stored result.

Most Task-like types use `suspend_always` for `final_suspend`, with destruction tied to the Task object's lifetime.

**Q: What's symmetric transfer?**

`await_suspend` returning a `coroutine_handle<>` instead of `void`. The compiler tail-calls into resuming that handle, avoiding stack growth. Critical for chains of awaiting tasks — without it, each `co_await task` adds a stack frame and deep chains overflow.

### Production Patterns

1. **Don't roll your own coroutine types unless you have to.** Use `cppcoro`, `unifex`, asio's coroutine support, or `boost::cobalt`.

2. **Generators for lazy sequences.** Cleaner than callback-based iteration.

3. **Tasks for async I/O.** Particularly elegant for network code.

4. **`co_await timeout(ms)`** patterns in async code — far cleaner than callback chains.

5. **Custom allocators for coroutine frames** in latency-critical paths. Use `operator new` overload in `promise_type` for per-frame customization.

### Pitfalls

- **Coroutine frame allocation is invisible.** Easy to underestimate. Profile and use `-fno-exceptions` carefully (some coroutine implementations inflate frame size for exceptions).

- **Capturing references in coroutine arguments** is dangerous if the coroutine outlives the caller's stack frame. Pass by value or use shared ownership.

- **`co_await` in a destructor or constructor** is ill-formed.

- **`co_return` after non-trivial work** can have surprising lifetime semantics — cleanup runs at `final_suspend`, not at the `co_return` site.

- **Mixed coroutine/non-coroutine functions** — a function with `co_await` is a coroutine; without, it isn't. Adding/removing `co_await` changes the function's type and ABI.

- **Coroutine types are often move-only;** moving a Task transfers the handle ownership. Copying would double-destroy.

---

## 37. Race Detection — TSan, Helgrind, and Production Patterns

Concurrency bugs are notoriously hard to reproduce and debug — the bug appears once in a million runs, or only in production. The right tools dramatically reduce hunting time. Senior engineers know not just how to write correct concurrent code but how to verify it.

### ThreadSanitizer (TSan)

A compiler-instrumented race detector. Built into GCC and Clang.

```sh
g++ -fsanitize=thread -O1 -g program.cpp -o program
./program
```

How it works: TSan instruments every memory access and synchronization operation. It maintains a **happens-before graph** for shared memory accesses. When two unsynchronized accesses to the same memory location occur and at least one is a write, it reports a race.

Sample output:
```
WARNING: ThreadSanitizer: data race (pid=12345)
  Write of size 4 at 0x... by thread T1:
    #0 worker thread.cc:23
    #1 std::thread thread.cc:38
  Previous read of size 4 at 0x... by main thread:
    #0 main thread.cc:42
  Location is global 'g_counter' of size 4 at 0x... (a.out+0x123)
```

Catches:
- Unsynchronized reads/writes to shared memory.
- Mutex misuse (locked-but-never-unlocked, double-unlock).
- Some deadlock patterns (lock-order violations).

Doesn't catch:
- All possible races — TSan finds races in the actual execution paths exercised. Untested code paths aren't checked.
- Misuses of memory orderings (sees `relaxed` ops as synchronized, even when they shouldn't be).
- Some lock-free patterns that genuinely look like races (use `[[clang::no_sanitize("thread")]]` to suppress).

### TSan overhead

- **~5-15× slowdown** in instrumented code.
- **~5-10× memory increase** (shadow memory for tracking).
- **Compatible with most code**, but not with libraries that themselves do clever lock-free tricks.

You don't run TSan in production. You run it in CI with sufficient test coverage to exercise concurrent paths.

### Stress testing

TSan only catches races it sees. To exercise more paths:
- **Run tests many times in parallel** — timing variations.
- **Inject random delays** between operations.
- **Vary thread counts** (1, 2, 8, 64).
- **Use different stress modes** — `rr` for record-and-replay, `cmpxchg` interception.

A typical CI:
```sh
# Run TSan-instrumented tests under varied conditions
for stress in 1 4 16; do
    TSAN_OPTIONS="halt_on_error=1" ./tests --threads=$stress --iterations=1000
done
```

### Helgrind (Valgrind)

Older but still useful. Pure-tracing race detector. Doesn't require recompilation but slower (~50-100× slowdown).

```sh
valgrind --tool=helgrind ./program
```

Detects similar issues as TSan but with different trade-offs:
- No recompilation needed.
- Slower.
- Catches issues TSan misses (different algorithm).
- Less precise on lock-free code.

For C++ code, prefer TSan. For binary-only code or where recompilation isn't an option, Helgrind.

### AddressSanitizer (ASan) — adjacent

Not a race detector, but in concurrent code, races often manifest as:
- Use-after-free (one thread frees while another reads).
- Heap buffer overflow (race on size, then write past).
- Double-free.

ASan catches these. Often the first thing to do when you've got "weird crashes under load" is run ASan.

```sh
g++ -fsanitize=address -O1 -g program.cpp -o program
```

Lower overhead than TSan (~2-3×). Run alongside TSan in CI for full coverage.

### UndefinedBehaviorSanitizer (UBSan)

Catches integer overflow, signed shift bugs, null pointer derefs, etc. Some of these manifest under high concurrency (race-conditioned overflow).

```sh
g++ -fsanitize=undefined -O1 -g program.cpp -o program
```

### Memory-debugging tools comparison

| Tool | Detects | Overhead | Setup |
|------|---------|----------|-------|
| TSan | Data races, deadlocks | 5-15× | Recompile |
| Helgrind | Data races, deadlocks | 50-100× | None |
| ASan  | Memory errors | 2-3× | Recompile |
| UBSan | UB | 1-2× | Recompile |
| MSan | Uninitialized reads | 3× | Recompile (need libstdc++ rebuilt) |
| rr | Record/replay debugging | 1.5-2× | None (Linux only) |

You combine: **ASan + UBSan in CI's main suite; TSan in a dedicated concurrent-test suite; rr when reproducing a hard bug**.

### Common race patterns and fixes

**1. Unsynchronized counter:**
```cpp
// BUG
int counter = 0;
// thread 1: ++counter;
// thread 2: ++counter;
```
Fix: `std::atomic<int> counter{0};` and `counter.fetch_add(1, std::memory_order_relaxed);`

**2. Read-write of shared bool:**
```cpp
bool ready = false;
// Producer: ready = true;
// Consumer: while (!ready) {}
```
Even on x86, the compiler may hoist the read out of the loop (because `ready` isn't volatile/atomic). UB.
Fix: `std::atomic<bool> ready{false};` with appropriate memory order.

**3. Initialization race:**
```cpp
// Lazy init with a pointer:
T* getInstance() {
    if (!instance) instance = new T;
    return instance;
}
```
Race if called from multiple threads. Fix: `std::atomic<T*>` with double-checked locking, OR a function-local static (Meyers singleton — thread-safe since C++11).

**4. Iterator invalidation race:**
Vector growing in one thread; another iterating. Fix: `shared_mutex` or copy-on-write.

**5. Stale data race:**
```cpp
// Producer:
data[0] = ...; data[1] = ...;
flag = true;
// Consumer:
if (flag) use(data[0], data[1]);
```
Without synchronization, the consumer may see `flag == true` but stale `data`. Fix: `std::atomic<bool> flag` with `release/acquire`, or a mutex.

### Lock contention profiling

Once correctness is verified, performance matters. Tools:

- **`perf` (Linux)** — `perf record -g`; look for `__lll_lock_wait` / `pthread_mutex_lock` in profiles. High counts = contention.
- **`mutrace`** — specifically tracks mutex contention.
- **`atomic_relaxed::fetch_add` showing in profile** — false sharing or contention.
- **TSan's `mutex contention` output** in some versions.

### Under the Hood

TSan's instrumentation: each load/store is replaced with a function call into the TSan runtime, which updates the shadow memory tracking happens-before. Each synchronization primitive (mutex, atomic op, thread create) updates "vector clocks" — per-thread logical timestamps.

The shadow memory uses one byte per shadow-tracked memory cell, with the TID and clock packed in. Memory cost: ~50% additional RAM.

### Interview Questions

**Q: How do you find concurrency bugs?**

Multi-step strategy:
1. **TSan in CI** — the primary tool. Catches happens-before violations.
2. **Stress tests** with varied thread counts and timings.
3. **ASan** for use-after-free and similar memory bugs that surface under concurrency.
4. **Code review** for synchronization correctness — TSan only catches what's exercised.
5. **`rr`** to reproduce hard bugs deterministically.

**Q: What does TSan report? What does it miss?**

Reports: data races (unsynchronized concurrent access where ≥1 is a write), mutex misuse, deadlocks (some patterns).

Misses: races on paths not exercised, races involving custom synchronization the runtime doesn't know about (custom atomics, unusual orderings), some lock-free correctness issues (sees relaxed ops as synchronized).

**Q: A test passes 999 of 1000 times under TSan. Is it correct?**

Almost certainly **no**. Concurrent bugs are inherently nondeterministic; flaky pass rates indicate timing-dependent behavior. Investigate.

**Q: How do you tell if your test is exercising a particular race window?**

Inject a delay (`std::this_thread::sleep_for`) at the suspected race point and run under stress. If the bug appears more often, you've found a likely path. Then design a synchronization fix and re-verify with TSan.

**Q: What's the difference between a data race and a race condition?**

- **Data race** — two threads access the same memory location without synchronization, and at least one is a write. **Always UB** in C++.
- **Race condition** — observable behavior depends on timing. May or may not be a bug.

A data race causes a race condition, but not all race conditions involve data races. (E.g., a check-then-act on a shared `std::atomic<bool>` is a race condition without being a data race.)

### Production Patterns

1. **TSan + ASan + UBSan in CI** as separate test runs. Don't combine all in one — they conflict.

2. **Stress tests with parameterized concurrency.** `--threads=N` flag.

3. **`perf` for contention profiling** in production-like workloads.

4. **Document synchronization invariants** — what each mutex protects, lock order, who owns what.

5. **Fuzz concurrent code** with libraries like `loom` (Rust's tool, but the technique applies) or schedule-shuffling tools.

6. **Code reviews emphasize concurrency invariants.** "What protects this access? What can race with this read?"

### Pitfalls

- **Running TSan only in tests that don't exercise concurrency** finds nothing.
- **`-fsanitize=thread` requires `-O1`+** for accurate reports; `-O0` makes it unreliable.
- **TSan + LTO** issues — TSan needs to instrument library code; LTO can interfere. Disable LTO for TSan builds.
- **Custom lock-free code** may report false positives in TSan — use `[[clang::no_sanitize("thread")]]` sparingly.
- **`volatile` is not for concurrency.** It prevents compiler optimization but doesn't add memory barriers. Use `std::atomic`.
- **`assert` in concurrent code** can hide races — the assert may pass on the test path but the race exists.

---

# Part VII — Senior Interview Question Bank

## 38. 50+ Q&A Across Memory, Polymorphism, Templates, Concurrency

This chapter is a deliberate sweep of senior-level interview questions, organized by topic. Many of these synthesize multiple chapters; some are deeper variants of questions seen earlier. Each answer is the kind of response that signals senior-level depth — not a one-liner, but a paragraph or two with the right reasoning.

For each question, the goal in an actual interview is to **think out loud**: state the premise, walk the mechanism, mention the trade-offs, give a concrete example. Interviewers want to see how you reason, not whether you've memorized the answer.

---

### Memory model, value categories, and lifetime

**Q1. A coworker writes `T&& x = make_T();` followed by use of `x`. Is that safe?**

Yes, and the temporary's lifetime is extended to `x`'s scope. Binding a `T&&` (or `const T&`) to a prvalue at variable initialization extends the temporary. The reference-bound temporary lives until `x`'s scope ends — same as if you'd written `T x = make_T();`.

The trap is **subobject extension**: `const T& y = make_pair().first;` does NOT extend the pair's lifetime. The pair temporary dies at end of full expression; `y` dangles. Same for range-for over a function returning by value (mostly fixed in C++26 by P2718R0).

**Q2. Walk me through what `std::move` does at runtime.**

Nothing. `std::move(x)` is `static_cast<remove_reference_t<T>&&>(x)` — a compile-time cast. It changes the expression's value category from lvalue to xvalue. The actual "move" only happens if a subsequent overload-resolution selects an rvalue-reference overload (e.g., a move ctor). If overload resolution picks the copy ctor (because there's no move ctor, or it's deleted), the cast is harmless and the operation is a copy.

The wider point: `std::move` is a **promise** — "I'm done with this object; the next overload may steal its guts." The actual stealing is in whatever overload runs next.

**Q3. Why is `auto&&` the safe default in generic code?**

Because it's a forwarding reference: it deduces `T&` for lvalues and `T&&` for rvalues. So it works for any value category without copying. Compare:
- `auto x = expr;` — copies (or moves, if expr is a prvalue).
- `auto& x = expr;` — works for lvalues; fails for prvalues (can't bind non-const ref to temporary).
- `const auto& x = expr;` — works for everything but disallows mutation.
- `auto&& x = expr;` — works for everything, mutable, no copies.

For range-for over generic ranges (where the range may yield references or values), `auto&&` is the canonical choice.

**Q4. What's the strict aliasing rule and when does it bite?**

You can access an object only through a glvalue whose type is "compatible" with the object's actual type, with narrow exceptions (signed/unsigned variant, base class, byte-types like `char`/`unsigned char`/`std::byte`). The rule lets the compiler assume two pointers of unrelated types don't alias, enabling significant optimization.

It bites when you reinterpret-cast between unrelated types: `int n; float* fp = (float*)&n; *fp = ...;` is UB. The compiler may keep `n` in a register across the `*fp` write. The fix is `std::memcpy` or `std::bit_cast<T>(x)` — both legal type punning.

**Q5. What's the dynamic type of `*this` inside a base class constructor?**

It's the base class type, not the most-derived. The standard says virtual function calls during construction of a class's base subobject dispatch to that class's override (or the base if no override). Itanium implements this by mutating the vptr at each constructor's entry — the vptr points to the local class's vtable until that constructor returns.

The reason: derived-class members don't exist yet when the base ctor runs. Dispatching to a derived override could read uninitialized memory. The language's choice is correct, just sometimes counterintuitive.

**Q6. Show me code where copy elision changes observable behavior.**

```cpp
struct Tracer {
    Tracer() { std::puts("ctor"); }
    Tracer(const Tracer&) { std::puts("copy"); }
    Tracer(Tracer&&) noexcept { std::puts("move"); }
    ~Tracer() { std::puts("~"); }
};

Tracer make() { return Tracer{}; }
int main() { Tracer t = make(); }
```

C++17 mandatory elision: prints `ctor`, `~`. One construction, one destruction.
Pre-C++17: depending on compiler/optimization, may print `ctor`, `move` (or `copy`), `~`, `~` or get elided.

The standard explicitly permits elision even when the elided constructor has side effects. This is unusual — most "as-if" rules require preserving side effects. The exception is licensed specifically so the compiler can elide.

**Q7. Why is `return std::move(local)` a pessimization?**

Two layered reasons. First, returning a named local of class type already triggers **implicit move** (C++11+) — the compiler treats the return expression as an rvalue, so the move ctor is selected over copy. Adding `std::move` doesn't change anything.

Second, `std::move(local)` produces an xvalue, not a prvalue, which **disables NRVO**. Without `std::move`, the compiler is allowed (and usually does) elide the move entirely — constructing the local directly into the caller's return slot. With `std::move`, NRVO can't apply; you guarantee a move where elision was possible.

Net effect: at best, a redundant cast; at worst, a real extra move. Just `return local;`.

---

### Special members, exception safety, RAII

**Q8. I added a destructor. My class still compiles. What changed?**

The implicit move constructor and move assignment are now **deleted** (technically, "not declared"). The class is silently slower: code that previously moved now copies. There's no warning.

Mitigation: `static_assert(std::is_nothrow_move_constructible_v<T>);` after the class definition. Or always defaulting all five members when you declare any of them: the Rule of 5.

Better still: don't add a destructor. If you need cleanup, wrap the resource in a small RAII type and use that as a member — your "real" class stays at Rule of 0.

**Q9. Why must moves be `noexcept`?**

Because `std::vector` and `std::deque` use `std::move_if_noexcept` during reallocation. If `T`'s move can throw, `move_if_noexcept` falls back to copy — to preserve the strong exception guarantee on reallocation. For a vector of 1M elements, this is the difference between 1M pointer copies and 1M deep copies.

The performance cliff is brutal and silent. Always mark moves `noexcept`. If your move can't be `noexcept`, redesign the class — usually by replacing problematic members with `unique_ptr` or similar.

**Q10. Implement a copy-and-swap assignment operator. Why is it strong-exception-safe?**

```cpp
Buf& operator=(const Buf& o) {
    Buf tmp(o);                    // 1. copy (may throw)
    swap(tmp);                      // 2. noexcept swap — commit point
    return *this;
}
void swap(Buf& o) noexcept {
    std::swap(data_, o.data_);
    std::swap(size_, o.size_);
}
```

Step 1 may throw (allocation, copy ctor). If it does, `*this` is unchanged — strong guarantee. Step 2 is `noexcept`. After step 2, our state has the new contents and `tmp` has the old; `tmp` is destroyed at scope exit. Result: we either commit fully or leave `*this` untouched.

Cost: one full copy. For small/medium objects, fine. For large objects in hot paths, prefer separate copy-assign and move-assign for direct mutation.

**Q11. When is a destructor "trivial"?**

When all of these hold:
- Not user-declared (or declared `=default` and meeting the conditions).
- Not virtual.
- Direct base classes have trivial destructors.
- Non-static data members have trivial destructors.

A class with only a trivial destructor allows several optimizations: skipping destructor calls on container teardown, eligibility for some `memcpy` tricks, ability to put in a union.

`std::is_trivially_destructible_v<T>` is the test. It's a strong property — if you make a member non-trivially destructible, the whole class loses triviality.

**Q12. Should every base class have a virtual destructor?**

Only if you'll delete derived objects through a base pointer. If your base is meant for polymorphic ownership (`std::unique_ptr<Base>` holding a `Derived`), then yes — without a virtual destructor, deleting through the base pointer is UB.

If your base is purely for code reuse (composition, mixin-style) and won't be polymorphically owned, a non-virtual destructor is fine — and saves a vptr.

A common pattern: `class Mixin { protected: ~Mixin() = default; };` — protected, non-virtual. Forces only derived classes to delete; no polymorphic deletion.

**Q13. Walk through what happens when a constructor throws halfway through a body.**

The compiler tracks which subobjects (members and bases) have completed construction. When the body throws:

1. Already-completed members' destructors run, in reverse order of construction.
2. Already-completed bases' destructors run, in reverse order of construction.
3. The class's own destructor does **not** run — the object never finished construction, so it never had a lifetime.
4. The exception propagates to the caller.

The implication: each member that owns a resource must be RAII-wrapped on its own. If you hand-manage a raw resource and a later operation throws, you leak. Compose RAII wrappers; don't hand-manage.

---

### Smart pointers

**Q14. `sizeof(std::shared_ptr<int>)`?**

16 on a 64-bit system. Two pointers: the observed pointer and the control-block pointer. Note this is per-`shared_ptr`-instance; the control block itself is a separate heap allocation shared among all `shared_ptr`s/`weak_ptr`s pointing to the same object.

**Q15. Implement `make_shared` semantics by hand. Why is it different from `shared_ptr<T>(new T)`?**

Conceptually:

```cpp
template <typename T, typename... Args>
shared_ptr<T> make_shared(Args&&... args) {
    // Allocate one block big enough for control + T
    auto* combined = new char[sizeof(ControlBlock) + sizeof(T)];
    auto* cb = new (combined) ControlBlock{ /* counts, deleter */ };
    auto* obj = new (combined + sizeof(ControlBlock)) T(std::forward<Args>(args)...);
    return shared_ptr<T>(obj, cb);   // private ctor that takes both
}
```

Key differences from `shared_ptr<T>(new T)`:
1. **One allocation instead of two.** Halves allocator pressure.
2. **Better cache locality** — control block and object adjacent.
3. **Exception-safe by construction** — no possibility of leak between `new T` and the `shared_ptr` ctor.

Trade-off: with `make_shared`, the object's storage stays alive until the *control block* is freed (i.e., until the last `weak_ptr` expires). With separate allocation, the object is freed when the last `shared_ptr` releases. For huge objects + long-lived weak_ptrs, the separate-allocation form may save memory.

**Q16. What's the bug?**

```cpp
class Server : public std::enable_shared_from_this<Server> {
public:
    Server() {
        scheduler_.post([self = shared_from_this()] { self->run(); });
    }
};
```

`shared_from_this()` is being called from the constructor. At this point, the `shared_ptr` managing this object doesn't exist yet (the constructor is still running). `weak_this_` (the internal `weak_ptr` in `enable_shared_from_this`) is empty. C++17+ throws `std::bad_weak_ptr`; pre-C++17 was UB.

Fix: **don't do this in the constructor**. Move it to a `start()` method called after construction, when the object is already managed by a `shared_ptr`:

```cpp
void start() {
    scheduler_.post([self = shared_from_this()] { self->run(); });
}

auto srv = std::make_shared<Server>();
srv->start();
```

**Q17. How do `weak_ptr::lock()` and `expired()` differ?**

`expired()` returns a boolean — "is the strong count zero?" Cheap (one atomic load), but the answer can be stale by the time you act on it.

`lock()` atomically checks the strong count and, if non-zero, increments it — returning a `shared_ptr`. If zero, returns empty `shared_ptr`. More expensive (CAS loop) but the only correct way to *use* the pointed-to object: you need a strong reference held while you dereference.

`expired()` is rarely the right thing on its own. Use `lock()` and check for emptiness.

**Q18. Why is `unique_ptr<T, D>` not implicitly convertible to `unique_ptr<T, D2>` even when they manage the same `T`?**

Because the deleter is part of the type signature. `unique_ptr<FILE, FCloser>` and `unique_ptr<FILE, GCloser>` are different types. The compiler can't synthesize a conversion because converting from one to the other would require running the wrong deleter on destruction.

Workaround: pick a project-wide deleter type for each resource. Or use type erasure: `unique_ptr<T, std::function<void(T*)>>` accepts any deleter, at the cost of a virtual call and possible heap allocation in the function. Or `shared_ptr<T>`, which type-erases its deleter into the control block.

**Q19. When does `shared_ptr` copy require a full atomic operation?**

Always — every copy increments the strong count atomically. On x86: `lock xadd` (~20-30 cycles uncontended). On ARMv8: `LDADD` or `LDXR/STXR` loop.

This is why `shared_ptr` in hot loops is a performance trap. Pass by reference (`const shared_ptr<T>&` or just `T&`) when you don't need ownership. If the function genuinely needs to keep the object alive, take `shared_ptr<T>` by value — the caller move-constructs into the parameter (no atomic op for that move).

---

### Polymorphism

**Q20. What's the cost of a virtual function call?**

On x86 with the vtable hot in cache:
- Load vptr from the object: ~3-5 cycles (L1 hit).
- Load function pointer from the vtable: ~3-5 cycles.
- Indirect call: 1 cycle if branch-predicted correctly, ~10-20 if mispredicted.

Total: ~5-10 cycles for predicted calls, ~20-30 for mispredicted. Compared to a direct call (~3-5 cycles), the per-call overhead is modest.

The bigger cost is **lost optimization**: the compiler can't inline through the call, so the surrounding code can't be vectorized, hoisted, or fused. For tight inner loops, this can be a 10-100× difference. Devirtualization (Chapter 17) helps when the dynamic type is known.

**Q21. How does `dynamic_cast<Derived*>(base_ptr)` work?**

It uses RTTI metadata accessible via the vtable. Each polymorphic class has a `type_info` reachable from `vtable[-1]` (under Itanium ABI). The metadata describes the class's inheritance graph.

For a downcast:
1. Read `base_ptr`'s vtable, find the RTTI.
2. Walk the class hierarchy looking for `Derived`.
3. If found, compute the offset from `base_ptr` to `Derived` (non-zero in MI; vbtable lookup for virtual inheritance).
4. Return the adjusted pointer or nullptr.

Cost is roughly proportional to inheritance depth and complexity. For a single-inheritance hierarchy, fast. For a deep diamond hierarchy with virtual bases, can be hundreds of cycles. `-fno-rtti` removes this capability and saves binary size.

**Q22. Implement type erasure (a `function`-like) and explain the cost.**

(See Chapter 18 for the full implementation.) Briefly:

```cpp
template <typename Sig> class function;
template <typename R, typename... Args>
class function<R(Args...)> {
    struct Concept { virtual R invoke(Args...) = 0; virtual ~Concept() = default; };
    template <typename F> struct Model : Concept { F f; R invoke(Args... a) override { return f(a...); } };
    std::unique_ptr<Concept> impl_;
public:
    template <typename F> function(F f) : impl_(std::make_unique<Model<F>>(std::move(f))) {}
    R operator()(Args... a) { return impl_->invoke(std::forward<Args>(a)...); }
};
```

Cost per call: one virtual call. Plus, for non-trivially-small callables, a heap allocation at construction. Real `std::function` adds Small Buffer Optimization — small callables stored inline, no heap. The threshold is implementation-defined, typically 16-32 bytes.

For known-type code where you don't need erasure, prefer templates: `template <typename F> void run(F f) { f(); }` — zero overhead, full inlining.

**Q23. Why are member function pointers larger than regular function pointers?**

A pointer-to-member-function may need to handle non-virtual methods, virtual methods (via vtable offset), multiple inheritance (with `this`-adjustment), and virtual inheritance (with vbtable lookup). To represent all cases in one type, member function pointers are typically 2 pointers wide (16 bytes on 64-bit) on Itanium ABI, and even larger on MSVC.

This is why storing many member-function pointers in containers is expensive, and why generic interfaces often use `std::function` (type-erased) rather than method pointers directly.

**Q24. Show the assembly difference between virtual call and CRTP.**

Virtual call (~3 instructions):
```asm
mov rax, [rdi]         ; vptr
call [rax]             ; vtable[0]
```

CRTP (1 direct call, often inlined to zero):
```asm
call _ZN6CircleC1EPK1B   ; or just inlined formula
```

CRTP's win isn't just the per-call instruction count; it's that the compiler can inline the body. For trivial methods (one-line getters), CRTP is essentially free; virtual is a few cycles plus lost optimization opportunities downstream.

**Q25. When would you use `std::variant` instead of inheritance?**

When the type set is **closed** (you know all alternatives at compile time). Advantages:
- **Value semantics** — no pointer ownership; alternatives stored inline.
- **Compile-time exhaustiveness** — `std::visit` requires a callable handling every alternative; missing one fails to compile.
- **Often faster** — switch/jump table dispatch instead of vtable indirection; no heap allocation.
- **No vptr per instance** — saves 8 bytes per object.

Use inheritance when:
- The type set is **open** (extensible by users, plug-ins, dynamically loaded modules).
- You need cross-DLL interfaces.
- Existing legacy code expects an inheritance hierarchy.

For compiled-in domain types — message kinds, AST nodes, packet variants — `variant` is usually better.

---

### Templates and metaprogramming

**Q26. Why does the compiler require `typename` for dependent types?**

Because in a context like `T::iterator x = ...`, the compiler can't tell whether `iterator` is a type, a static member, or a template. Without context, the C++ grammar defaults to **value**: `T::iterator * x` parses as multiplication, not pointer declaration. `typename` says "this is a type."

C++20 relaxed the requirement in unambiguous contexts (e.g., return-type position), but in template bodies it's often still needed. The simpler workaround: use `auto` instead of `typename T::iterator`.

**Q27. What's the "two-phase name lookup" rule?**

Names in a template are resolved in two phases:

**Phase 1 (definition)**: non-dependent names are looked up at the point of template definition. They must be visible there. Errors caught immediately.

**Phase 2 (instantiation)**: dependent names (those involving template parameters) are looked up when the template is instantiated. Augmented with ADL based on actual argument types.

The trap: inheritance through a dependent base. `struct Derived : Base<T> { void g() { f(); } };` — `f` from `Base<T>` isn't found at phase 1 because `Base<T>` is dependent. Use `this->f()` or `Base<T>::f()` to defer the lookup to phase 2.

**Q28. Implement a concept that checks for a `serialize(Buffer&)` method.**

```cpp
template <typename T>
concept Serializable = requires(T t, Buffer b) {
    { t.serialize(b) };
};

template <Serializable T>
void process(const T& obj) { /* ... */ }
```

Or with return-type checking:

```cpp
template <typename T>
concept Serializable = requires(T t, Buffer b) {
    { t.serialize(b) } -> std::same_as<void>;
};
```

The advantage over SFINAE: clean error message if `T` doesn't have `serialize`. Pre-concepts, the same check would require `void_t` and partial specializations and produce a screen of template instantiation backtrace on failure.

**Q29. SFINAE vs. concepts vs. `if constexpr` — when to use which?**

- **`if constexpr`**: when one function template should branch internally on type properties. The cleanest answer for "do different things based on T" inside one function.

- **Constrained overloads (concepts, C++20+)**: when you want **distinct functions** with different signatures or mutually exclusive type sets. The compiler picks the right one at the call site.

- **SFINAE**: legacy. Use only for C++17 or earlier. Concepts produce vastly cleaner error messages.

For new C++20+ code:
- Body-level branching: `if constexpr`.
- Overload selection: concepts on the template parameter or `requires` clauses.
- Don't reach for SFINAE.

**Q30. Implement a perfect-forwarding wrapper.**

```cpp
template <typename F, typename... Args>
decltype(auto) timed_call(F&& f, Args&&... args) {
    auto t0 = std::chrono::steady_clock::now();
    if constexpr (std::is_void_v<std::invoke_result_t<F, Args...>>) {
        std::forward<F>(f)(std::forward<Args>(args)...);
        log_duration(std::chrono::steady_clock::now() - t0);
    } else {
        decltype(auto) result = std::forward<F>(f)(std::forward<Args>(args)...);
        log_duration(std::chrono::steady_clock::now() - t0);
        return result;
    }
}
```

Critical pieces:
- `F&&` and `Args&&...` — forwarding references.
- `std::forward<F>(f)` and `std::forward<Args>(args)...` — preserve value categories.
- `decltype(auto)` return — preserves reference-ness of the wrapped function's return.
- `if constexpr` to handle void return (can't bind `decltype(auto)` to void result on all paths).

The wrapper passes any combination of lvalues and rvalues through to the wrapped function with no copies.

**Q31. What's the cost of using `std::variant<T1, T2, T3>`?**

- **Size**: `max(sizeof(T1), sizeof(T2), sizeof(T3))` plus a small index (usually 1-8 bytes plus alignment padding). The variant is monomorphic — every instance has the max size, regardless of which alternative is currently held.
- **Construction**: places the active alternative in the storage; sets the index.
- **`std::visit`**: typically a switch/jump table on the index; each branch is direct code. Often inlines fully. Can be faster than virtual dispatch.
- **No heap allocation** by default; all alternatives are stored in-place.

Compared to `std::shared_ptr<Base>` polymorphism: usually cheaper per-access, but every variant pays the size of the largest alternative — a problem if alternatives differ wildly in size.

**Q32. What's the difference between `std::same_as<T, U>` and `std::is_same_v<T, U>`?**

- `std::is_same_v<T, U>`: a `bool` constant. True iff `T` and `U` are the same type. Exists since C++11.
- `std::same_as<T, U>`: a **concept**. Same boolean evaluation, but usable in `requires` clauses and concept compositions. C++20.

Functionally equivalent for the boolean test. `same_as` integrates with the concepts machinery, gives better error messages, and supports subsumption. Prefer `same_as` in C++20 code.

---

### Concurrency

**Q33. Why is `volatile` not appropriate for thread synchronization?**

`volatile` tells the compiler "this memory may change outside the program's control" — useful for memory-mapped I/O. It does **not** provide:
- Atomicity (read/write may tear).
- Cross-thread ordering (no fences emitted).
- Visibility guarantees (the CPU's cache coherence isn't engaged).

For threading, use `std::atomic`. `volatile std::atomic<T>` exists for the rare case of memory-mapped I/O of an atomic value.

**Q34. Walk me through a producer-consumer with `std::atomic`.**

```cpp
std::atomic<bool> ready{false};
std::string       data;

// Producer
data = "hello";
ready.store(true, std::memory_order_release);

// Consumer
while (!ready.load(std::memory_order_acquire)) std::this_thread::yield();
std::cout << data;
```

The release on the producer's store and the acquire on the consumer's load establish a synchronizes-with edge: when the consumer reads `ready == true`, all of the producer's preceding writes (including the write to `data`) are visible.

If you used `relaxed` instead, the consumer might see `ready == true` but `data` not yet updated — data race, UB.

**Q35. What's the ABA problem in lock-free structures?**

A pointer (or value) `A` is read by thread 1; it's then changed to `B` and back to `A` by other threads (with the underlying object possibly reallocated). When thread 1 does CAS expecting `A`, the CAS succeeds — but the underlying object may be entirely different. Thread 1 acts on the wrong object, causing memory corruption.

Fixes:
- **Tagged pointers**: pack a counter with the pointer; each modification increments. Detects A→B→A' as a tag mismatch.
- **Hazard pointers**: each thread publishes pointers it's reading; reclaimers respect those.
- **Epoch-based reclamation**: defer freeing until all threads have passed a quiescent point.
- **Garbage collection**: e.g., `std::atomic<std::shared_ptr<T>>`.

**Q36. When is `memory_order_relaxed` correct?**

When the atomic operation doesn't need to **synchronize with** other memory. Examples:
- **Counters that don't gate other state.** `++stats.packets_received;` — readers don't depend on other writes being visible.
- **`shared_ptr` strong-count increment.** The new owner doesn't need to see anything special; just atomicity.

Counter-example: a "ready" flag that signals other state is ready. The reader of `ready` must also see the data — that's `release`/`acquire`, not `relaxed`.

The litmus test: "if I read this atomic, do I depend on prior writes by the writer being visible?" If yes, you need acquire (and the writer needs release). If no, relaxed is correct.

**Q37. Explain false sharing with a concrete example.**

```cpp
struct Counters {
    std::atomic<long> a;        // bytes 0-7
    std::atomic<long> b;        // bytes 8-15
};
Counters c;

// Thread A: while(running) c.a++;
// Thread B: while(running) c.b++;
```

Both atomics live on the same cache line. Each thread's increment requires exclusive ownership of that line, forcing the line to bounce between A's and B's caches via MESI cache coherence. Throughput drops to ~1/10 of what either thread could achieve alone.

Fix: `struct Counters { alignas(64) std::atomic<long> a, b; };` — each atomic on its own line.

Detection: `perf c2c` on Linux directly measures cache-line contention.

**Q38. Write a thread-safe singleton.**

```cpp
Singleton& get_singleton() {
    static Singleton instance;
    return instance;
}
```

C++11+ guarantees thread-safe initialization of function-local statics. The compiler emits a guard variable plus an acquire/release dance: first caller initializes; subsequent callers fast-path past the already-initialized check. Cost on the fast path: one byte load, one branch (~3 cycles).

Don't roll your own with double-checked locking. The function-local static is correct, fast, and concise.

**Q39. Implement a lock-free SPSC ring buffer.**

```cpp
template <typename T, std::size_t N>
class SpscRing {
    static_assert((N & (N - 1)) == 0, "N must be a power of 2");
    alignas(64) std::atomic<size_t> head_{0};
    alignas(64) std::atomic<size_t> tail_{0};
    alignas(64) std::array<T, N> buf_{};
public:
    bool push(T v) {
        auto h = head_.load(std::memory_order_relaxed);
        auto next = (h + 1) & (N - 1);
        if (next == tail_.load(std::memory_order_acquire)) return false;
        buf_[h] = std::move(v);
        head_.store(next, std::memory_order_release);
        return true;
    }
    bool pop(T& out) {
        auto t = tail_.load(std::memory_order_relaxed);
        if (t == head_.load(std::memory_order_acquire)) return false;
        out = std::move(buf_[t]);
        tail_.store((t + 1) & (N - 1), std::memory_order_release);
        return true;
    }
};
```

Key points: each index written by exactly one thread (relaxed for own index, acquire for the other's); release on the published index publishes the data write; cache-line padding prevents false sharing between head/tail; power-of-2 size lets `% N` become `& (N-1)`.

**Q40. When would you choose RCU over `shared_mutex`?**

When read rates are extreme — millions per second per core — and you need linear scaling with cores. `shared_mutex`'s atomic-counter increment becomes a contention point at high read rates; reads scale sub-linearly. RCU has zero atomic ops on the read path; reads scale linearly with cores.

Cost: RCU is much more complex. Writers do extra work (allocate, copy, wait for grace period). You need a library (`liburcu`, `folly`).

For most application code: `std::shared_mutex` or `std::atomic<std::shared_ptr<T>>` is fine. RCU is for hot paths (kernel-bypass networking, packet processing) where every cycle matters.

**Q41. What's the difference between `compare_exchange_weak` and `compare_exchange_strong`?**

`compare_exchange_weak` may **spuriously fail** even when the value matches — a wart of LL/SC implementations on weakly-ordered architectures (ARM, POWER), where the SC instruction may fail for architectural reasons (interrupts, cache events). `weak` exposes this; `strong` retries internally.

For CAS in a loop (the common case), use `weak` — your loop already retries; making the CAS itself retry adds nothing. For one-shot CAS attempts ("claim this slot or move on"), use `strong`.

On x86, both compile to the same `lock cmpxchg` — the distinction is irrelevant. The choice still matters for portability to ARM/POWER.

**Q42. What's a memory fence and when do you need one?**

A memory fence (or "barrier") imposes ordering between memory operations without itself being a memory operation. `std::atomic_thread_fence(order)` is the C++ way.

Uses are rare in modern code because `std::atomic` operations carry their own ordering. The remaining cases:
- **Coordinating with non-atomic memory under specific protocols** (e.g., kernel-bypass DMA where you write data then a doorbell; the order matters and you can't use atomic ops on the DMA buffer).
- **Custom synchronization primitives** where you separate "publish data" from "set flag" into two atomic operations and need ordering between them.
- **Signal handlers** — `std::atomic_signal_fence` orders operations on the same thread (no inter-thread cost) for handler synchronization.

In application code, almost always prefer the implicit fences in atomic operations. Explicit fences are an expert tool.

---

### Synthesis and design questions

**Q43. Critique this code:**

```cpp
class CacheEntry {
    std::string             key_;
    std::vector<std::byte>  value_;
    std::mutex              lock_;
public:
    CacheEntry(std::string k, std::vector<std::byte> v)
        : key_(std::move(k)), value_(std::move(v)) {}
};

std::vector<CacheEntry> cache;
cache.push_back(CacheEntry{"k", {1,2,3}});
```

Multiple problems:

1. **`std::mutex` makes `CacheEntry` non-movable.** `std::vector::push_back` needs to move (during reallocation, etc.). Compilation fails.

2. **Even if you fixed the move, putting a mutex inside a value type that lives in `std::vector`** is questionable: the vector may reallocate, invalidating any thread holding a reference to the cache entry's mutex.

3. **The lock is never used in this snippet**, so its purpose is unclear. If it's meant to protect `value_`, you also need to expose locked accessors.

Better design: one mutex protecting the cache-as-a-whole (or sharded for parallelism), with `CacheEntry` as a Rule-of-0 value type without its own lock.

**Q44. A coworker says "let's make every method `noexcept` for performance." What do you tell them?**

`noexcept` doesn't make code faster on the happy path — modern table-based exception handling (Itanium / SEH) has zero cost when no exception is thrown. The benefits of `noexcept` come from:
1. **Container algorithms select move-instead-of-copy** when `T`'s move is `noexcept`. (`std::vector` reallocation, etc.)
2. **Compiler can omit unwind tables** for `noexcept` functions, slightly reducing binary size.
3. **Documentation contract** that callers can rely on.

The danger: `noexcept` functions that throw call `std::terminate`. Marking a function `noexcept` when it can throw is **lying** to the compiler and crashes the program.

So: mark moves, swaps, destructors, and known-non-throwing functions `noexcept`. Don't blanket-apply it.

**Q45. Walk me through how you'd design a lock-free MPMC queue.**

I'd start by **not designing one**. Then I'd:

1. **Identify access pattern.** SPSC? Use a ring (Chapter 27, simple). MPSC or SPMC? Some lock-free options. Genuine MPMC at high contention? Hard.

2. **Choose existing library.** `boost::lockfree::queue` (Michael-Scott based), `moodycamel::ConcurrentQueue` (Vyukov-inspired, very fast), `folly::MPMCQueue` (bounded, sequence-number based). All have been stress-tested; my from-scratch implementation will not be.

3. **If I really must roll my own**: bounded queue with sequence numbers per slot. Each slot has a sequence number. Producers `fetch_add` an index, then publish their data and advance the sequence number. Consumers similarly. Memory reclamation is sidestepped because the queue is bounded — no nodes to free.

4. **Verify with stress tests** under TSan, Helgrind, and high-thread-count load. Even "obviously correct" lock-free code is rarely correct.

The honest answer to the interview question: "Use a library; the engineering effort to roll my own correctly is rarely justified."

**Q46. Design a route table for a software router that handles 1M lookups/sec.**

Constraints: high read rate, occasional updates (route convergence), correct cross-thread visibility, low tail latency.

Design:
- **Data structure**: longest-prefix-match trie or hash table of `Prefix → NextHop`. Read-only during lookups.
- **Concurrency**: `std::atomic<std::shared_ptr<RouteTable>> current`. Lookups load the shared_ptr and use it; updates build a new table and swap atomically.
- **Update**: copy old table, modify, swap. Old table's storage freed when last lookup's `shared_ptr` releases.

For 1M lookups/sec across, say, 8 threads, this gives ~125k lookups/sec/thread. The shared_ptr's atomic load+ref-bump (~30 cycles) is well under the budget.

If pushed to 10M+ lookups/sec, switch to RCU: the table is exposed as a raw pointer; readers don't atomic-bump anything; updates wait for a grace period. Requires liburcu and careful integration.

For per-flow updates (DSCP rewrites etc., not topology changes), a separate per-flow data structure with finer-grained synchronization. Don't rebuild the route table for per-flow state.

**Q47. A hot loop is 30% slower than expected. Where do you look?**

Methodical investigation:

1. **Microarchitectural counters.** `perf stat -d` to see IPC, cache misses, branch mispredicts. Low IPC + high cache miss rate → memory-bound. Low IPC + high branch miss → branch prediction problem.

2. **Profile.** `perf record` + `perf report`. Look for hot spots that aren't in the expected functions. Surprising hot functions are often the answer.

3. **Memory access patterns.** Are we touching memory in a cache-friendly order? `vector` walks are good; pointer-chasing is bad. False sharing? Run `perf c2c`.

4. **Virtual calls in the loop?** If yes, can devirtualization apply? Mark `final` if possible. Replace with template/CRTP/variant if the call dominates.

5. **Aliasing.** Are pointers in the inner loop aliased in a way that prevents the compiler from keeping values in registers? `__restrict__` hints can help (GCC/Clang).

6. **Vectorization.** Is the loop auto-vectorized? `-fopt-info-vec` shows. If not, what blocks it? Pointer aliasing, data dependencies, function calls, complex control flow.

7. **Allocator.** Each iteration calling `malloc/free`? Pre-allocate; pool; reserve.

8. **Standard library overhead.** `std::map` insertions are O(log n) heap allocations. `std::unordered_map` chases pointers. Consider flat structures: `boost::flat_map`, `absl::flat_hash_map`.

The investigation is iterative; the answer often surprises.

**Q48. How do you decide between `std::vector<T>`, `std::list<T>`, and `std::deque<T>`?**

Default: `std::vector<T>`. Cache-friendly, contiguous, fastest for almost all access patterns. Reserve if you know the size.

`std::list<T>` only for:
- Frequent insertion/removal in the middle, AND iterator stability matters.
- Splicing nodes between lists (O(1) `splice`).

In nearly every other "I want to insert in the middle" case, `std::vector<T>` with `erase` + `insert` is faster despite being O(n) — cache locality dominates.

`std::deque<T>` for:
- Push/pop at both ends (O(1)).
- Element addresses must be stable (deque doesn't reallocate everything on growth — chunks are stable).
- Memory cost of vector's geometric growth is unacceptable.

Avoid `deque` for general-purpose use; the chunk-pointer indirection makes it slower than vector for sequential access. It exists to provide a specific API (push_front + push_back) cheaply.

**Q49. When would you reach for `std::pmr` (polymorphic memory resources)?**

For algorithms or data structures that should be **allocator-pluggable** without baking the allocator into the type. `std::pmr::vector<T>` is a `std::vector<T, std::pmr::polymorphic_allocator<T>>`; the actual allocation strategy is selected at runtime via a `memory_resource*`.

Use cases:
- **Per-request arena**: a server handler allocates from an arena that's blown away at the end of the request. No individual frees; one bulk reset.
- **Stack-allocated buffers**: `std::pmr::monotonic_buffer_resource` with a stack-array backing — small allocations don't touch the heap.
- **Pool allocators**: `std::pmr::synchronized_pool_resource` for bounded per-size pools.

Cost: the allocator becomes a virtual call (the `memory_resource` is a base class with `do_allocate` / `do_deallocate`). For tiny allocations, this is real overhead. For large or batched allocations, negligible.

**Q50. You're reviewing a colleague's PR adding 200 lines of complex template metaprogramming to handle a configuration-loading problem. They argue it's "compile-time correct" and "zero runtime overhead." Your response?**

Several questions before approving:

1. **Is the complexity justified by the problem?** Configuration loading is usually done at startup. The "zero runtime overhead" claim is meaningless at startup — even a slow JSON parser is invisible.

2. **What's the maintenance cost?** TMP code is read by fewer people than runtime code. If only the author understands it, the team has a bus-factor problem.

3. **What's the compile-time cost?** Heavy TMP can add seconds-to-minutes to clean builds. For a configuration system that runs once at startup, this trade-off is unfavorable.

4. **Could `if constexpr` and concepts achieve the same with less code?** Often yes; the colleague may have written this in C++14-style and not updated.

5. **Are the error messages useful when the config is wrong?** TMP errors are notoriously bad. A runtime parser with a clear diagnostic is often more user-friendly.

6. **Are there simpler alternatives?** A code-generated config (Python script generating a header) is sometimes cleaner than TMP.

The general principle: **the more powerful the technique, the higher the bar for using it.** TMP shines when it's solving a problem that genuinely can only be solved at compile time (type-system enforcement, zero-cost abstractions in hot paths). For a config loader run once at startup, simpler is better.

---

### Performance and systems

**Q51. The team's per-packet processing latency is 1.5μs but the budget is 800ns. Where would you look?**

Itemize the budget. At ~3 GHz, 800ns is ~2400 cycles. Likely consumers:

1. **Per-packet allocations.** Any `new`/`malloc` or `std::vector` push? Allocator alone can be 50-200 cycles. **Pool everything.**

2. **Cache misses.** Is the packet data structure spread across multiple cache lines? Co-locate hot fields. Use prefetch.

3. **Branch mispredicts.** Is the packet-classification logic data-dependent in a way the predictor can't learn? Use sorted/branchless versions where possible (`std::lower_bound`, branchless compare).

4. **Virtual calls in the inner loop.** Each call costs ~5-10 cycles plus lost optimization. Replace with `std::variant` + `std::visit`, or CRTP, or templates.

5. **Function call overhead.** 800ns is not many cycles. Inline everything that's hot. `inline` keyword is mostly a hint; what really matters is the compiler seeing the function's body.

6. **Atomic ops.** If multi-threaded, atomic increments and CAS are 20-50 cycles each. Batch where possible. Per-CPU counters (Chapter 28).

7. **System calls.** Any per-packet `gettimeofday`, `read`, `write`? Replace with batched / VDSO / cached versions.

8. **Memory bandwidth.** Larger packets (jumbo frames) saturate the bus. For 64-byte packets at 10 Gb/s, you have ~50ns per packet for a single thread.

If after profiling each of these the budget still isn't met: **architecture change**. Batch packets (process 8 at a time). Move to userspace networking (DPDK, AF_XDP). Pin threads to cores; isolate from OS interruption.

**Q52. The same code runs 3× faster on x86 than ARM. Why might that be?**

Several possibilities:

1. **Memory ordering cost.** `std::atomic` with `seq_cst` is essentially free on x86 (TSO) but requires `dmb` fences on ARM. If the code does heavy atomic work, the ARM cost shows up.

2. **CAS implementation.** ARM uses LL/SC (`ldxr`/`stxr`); x86 uses `lock cmpxchg`. LL/SC has spurious failures; under high contention, ARM's CAS retry overhead dominates.

3. **Branch prediction.** Different microarchitectures predict differently; code optimized for x86's predictor may stall on ARM.

4. **Vectorization.** ARM NEON has a different model than x86 SSE/AVX. Code that auto-vectorizes well on x86 may not on ARM.

5. **Cache topology.** ARM's cache hierarchies and inclusion policies differ. Code that fits in L2 on x86 may overflow on ARM.

6. **Memory subsystem.** Apple Silicon ARM uses 128-byte cache lines; x86 is 64. False-sharing patterns differ.

7. **Compiler quality.** GCC and Clang have historically been better-tuned for x86 than ARM, though this is changing rapidly.

Profile on the slow target with the target's tools (`perf` on Linux ARM is similar to x86). The bottleneck may be different on each.

**Q53. Why is `std::list<int>` often slower than `std::vector<int>` even for "list-favorable" operations like insertion?**

Cache locality. `std::vector<int>` packs ints contiguously: a sequential scan reads one cache line for 16 ints (on 64-byte lines). `std::list<int>` allocates each node separately: a node is `{int, prev*, next*}` = 24 bytes plus allocator overhead, scattered across the heap.

For 1000 ints:
- Vector: 4000 bytes, 63 cache lines, sequential prefetching works.
- List: 1000 separate allocations, ~48000 bytes total, pointer-chasing, no prefetching.

A "list-favorable" op like insert-in-middle is O(1) for list (vs. O(n) for vector). But finding the insertion point in list is O(n) **with a cache miss per node**, while vector is O(n) **memory-bound at peak speed**. Vector wins for n up to thousands of elements in nearly every realistic benchmark.

Use list only when (a) you need iterator stability across insertions, or (b) you need O(1) splice between lists. Otherwise, vector.

**Q54. When would you reach for SIMD intrinsics directly?**

When auto-vectorization fails and the operation is performance-critical. Auto-vectorization requires the compiler to prove:
- No aliasing between loop-carried memory.
- No data dependencies preventing parallel execution.
- The loop trip count can be partitioned.
- The operations are vector-friendly (no calls, no exceptions, no complex control flow).

If any condition is violated and the loop is hot, hand-coding with intrinsics or libraries (`xsimd`, `Highway`, Eigen, `std::simd` in C++26) is the answer.

For everyday code: prefer `__restrict__` hints, `#pragma omp simd`, restructuring the loop to be vectorizer-friendly. SIMD intrinsics are the last resort because they're tied to specific architectures (SSE, AVX, NEON), reduce portability, and increase maintenance cost.

---

### Closing

The questions above cover the territory I've found most-asked at C++ senior, staff, and principal interviews over the past several years. The pattern-of-questioning is consistent:

1. **Probe foundations.** "What's a value category?" "Why must moves be `noexcept`?"
2. **Probe internals.** "How does `dynamic_cast` work?" "What's the layout of `shared_ptr`?"
3. **Probe trade-offs.** "Lock-free vs. lock-based?" "RCU vs. shared_mutex?"
4. **Probe synthesis.** "Design a route table." "Where's the latency?"

The answers I'd score highly:

1. **State the mechanism in a sentence**, before going into depth.
2. **Reach for the specific** — Itanium ABI, MESI protocol, `lock xadd`, `move_if_noexcept` — when relevant.
3. **Acknowledge trade-offs.** "It's faster, but at the cost of..." There's usually a cost.
4. **Identify the canonical pattern.** Many answers reduce to "use `make_shared`" or "use a `std::mutex`" — saying that confidently shows judgment.
5. **Be willing to say "I'd profile."** Senior engineers don't guess at performance; they measure.

Areas this guide deliberately under-covers — to be added in future revisions:

- **Build/link/ABI internals**: ODR, `inline`, COMDAT, name mangling, symbol visibility, dynamic init order. Critical for cross-DLL/library work.
- **STL container internals**: `vector` growth strategies, `string` SBO across implementations, `unordered_map` collision handling and load factors.
- **Allocator design**: pool, arena, NUMA-aware. Both classical and `std::pmr`.
- **Coroutines**: a chapter on its own — the machinery (promise type, awaitable, suspend point) and production use (async I/O, generators).
- **`std::execution` / senders+receivers** (P2300, expected in C++26): the next-generation async model.
- **Advanced design patterns in C++**: visitor, observer, command — adapted to modern C++ idioms.
- **Library-quality API design**: lifetime contracts, move-from-state guarantees, ABI stability.

For now: this is the foundation. Six parts, thirty chapters, fifty-plus questions. It's a starting point for senior interview prep, not the final word — but it covers the territory where most senior interviews live.

---

## Colophon

**Construction**: built across multiple turns, each chapter following a consistent pattern (concept refresher → under the hood → interview Q&A → production patterns → pitfalls). Code targets `g++ -std=c++23 -Wall -Wextra -Wpedantic`. ABI references follow the Itanium C++ ABI used by GCC, Clang, and Intel on Linux/macOS; MSVC differs in concrete layouts but the conceptual content holds.

**Companion document**: this guide's chapters are organized around the same topical structure as *Modern C++ Study Guide (Playlist Edition)* (the broader-but-shallower guide built from Mike Shah's playlist). Where that guide says "use this idiom," this one explains the ABI, the cycle counts, the failure modes.

**Errata**: spotted an error or want a topic covered in greater depth? The guide is designed to be extended. Future revisions will fill in the under-covered areas listed above.

---

