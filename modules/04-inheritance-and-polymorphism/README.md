# Module 04 · Inheritance & Runtime Polymorphism

> **Trainer's framing:** you already use runtime polymorphism every day: `struct file_operations`,
> `struct net_device_ops` and `struct proto_ops` are hand-written vtables. C++ `virtual` makes the compiler build
> and wire that table, and type-checks it. The lab implements both side by side.

## Learning objectives

- [ ] Model "is-a" with public inheritance; know what protected and private inheritance mean
- [ ] Control construction and destruction order through a hierarchy
- [ ] Explain dynamic dispatch, the **vptr/vtable** layout, and the cost (an indirect call, lost inlining, one pointer per object)
- [ ] Always give a polymorphic base a `virtual` (or protected non-virtual) destructor
- [ ] Use `override`, `final`, and pure-virtual interfaces; use the non-virtual interface (NVI) idiom
- [ ] Recognise multiple and virtual inheritance (the diamond), and prefer composition

## Reading order

| # | Note | Focus |
|---|------|-------|
| 1 | [Inheritance introduction](01-inheritance-introduction.md) | |
| 2 | [Inheritance access specifiers](02-inheritance-access-specifiers.md) | public/protected/private bases |
| 3 | [Calling base constructors](03-base-constructor-calls.md) | construction order |
| 4 | [Virtual functions & dynamic dispatch](04-virtual-functions.md) | `override`, `final` |
| 5 | [Virtual destructors](05-virtual-destructors.md) | **the** classic bug |
| 6 | [The vtable](06-vtable.md) | what the compiler generates |
| 7 | [Interfaces (pure virtual)](07-interfaces.md) | abstract classes |
| 8 | [Multiple inheritance](08-multiple-inheritance.md) | |
| 9 | [Virtual inheritance & the diamond](09-virtual-inheritance-diamond.md) | |
| 10 | [Composition vs inheritance](10-composition-vs-inheritance.md) | the default choice |

### Deep dive in the reference guide

[§51 Inheritance Introduction](../../reference/modern-cpp-guide.md#51-inheritance-introduction) · [§52 Inheritance Access Levels: `public`, `protected`, `private`](../../reference/modern-cpp-guide.md#52-inheritance-access-levels-public-protected-private) · [§53 Inheritance Constructor Calls](../../reference/modern-cpp-guide.md#53-inheritance-constructor-calls) · [§54 Virtual Functions / Dynamic Dispatch](../../reference/modern-cpp-guide.md#54-virtual-functions--dynamic-dispatch) · [§55 Virtual Destructors](../../reference/modern-cpp-guide.md#55-virtual-destructors) · [§56 The vtable](../../reference/modern-cpp-guide.md#56-the-vtable) · [§57 Pure Virtual Functions / Interfaces](../../reference/modern-cpp-guide.md#57-pure-virtual-functions--interfaces) · [§58 Multiple Inheritance — Caution](../../reference/modern-cpp-guide.md#58-multiple-inheritance--caution) · [§61 Composition vs Inheritance](../../reference/modern-cpp-guide.md#61-composition-vs-inheritance) · [§62 Virtual Inheritance / Diamond Revisited](../../reference/modern-cpp-guide.md#62-virtual-inheritance--diamond-revisited)

## More material

- **Modern C++ Study Guide (single-file course):** [§24 Inheritance](../../reference/modern-cpp-study-guide.md#24-inheritance) · [§25 Virtual Functions, vtables & Dynamic Dispatch](../../reference/modern-cpp-study-guide.md#25-virtual-functions-vtables--dynamic-dispatch) · [§26 Abstract Classes & Interfaces](../../reference/modern-cpp-study-guide.md#26-abstract-classes--interfaces) · [§27 Multiple Inheritance & the Diamond Problem](../../reference/modern-cpp-study-guide.md#27-multiple-inheritance--the-diamond-problem)
- **Senior Interview & Design Companion (go deeper):** [Part IV: Polymorphism Internals](../../reference/senior-cpp-interview-design-companion.md#part-iv--polymorphism-internals)
- **C++ Summary (quick recap):** [3. C++ Classes and Object-Oriented Programming (OOP)](../../reference/cpp-summary.md#3-c-classes-and-object-oriented-programming-oop)

## Kernel / systems lens

| Kernel C | C++ |
|---|---|
| `const struct net_device_ops *netdev_ops;` in each object | the hidden **vptr** |
| one `static const struct net_device_ops foo_ops = {...}` per driver | one **vtable** per class (in `.rodata`) |
| `dev->netdev_ops->ndo_open(dev)` | `dev->open()`: load vptr, load slot, indirect call |
| `container_of(ptr, struct my_priv, dev)` | `static_cast<Derived*>(base)` (checked: `dynamic_cast`) |
| optional ops (`if (ops->ndo_foo)`) | non-pure virtual with a default implementation |
| retpolines and the indirect-call cost | the same cost; `final` and LTO enable **devirtualization** |

Remember: in the kernel you choose where the ops pointer goes and may share one across objects. C++ fixes it as a
per-object vptr. For millions of small objects that's 8 bytes each; consider type erasure, `std::variant`
(Module 05) or data-oriented layouts instead.

## Lab: one driver interface, two implementations

[`exercises/04-polymorphism/lab.cpp`](../../exercises/04-polymorphism/lab.cpp)

1. Implement a C-style `c_netdev` with an ops table and a "derived" struct that embeds the base.
2. Implement the same thing as an abstract `NetDevice` with `Loopback` and `Dummy` subclasses.
3. Use **NVI**: public non-virtual `xmit()` does the accounting and calls a private virtual `do_xmit()`.
4. Prove the vptr's cost with `sizeof`, and show `dynamic_cast` returning `nullptr` for a wrong downcast.

Stretch: compile with `-O2 -fno-rtti` and inspect `objdump -d -C` for `Loopback::open`. Find the vtable symbol (`_ZTV8Loopback`).
Then mark `Loopback` non-`final` and check whether the call inside the loop is still devirtualized.

## Self-check

<details><summary>1. <code>Base* p = new Derived; delete p;</code> where <code>~Base</code> isn't virtual. What happens?</summary>

Undefined behaviour. In practice only `~Base` runs, so `Derived`'s members leak or corrupt state. Make the destructor public and virtual, or protected and non-virtual.
</details>

<details><summary>2. Why does calling a virtual function from a constructor not dispatch to the derived override?</summary>

During `Base`'s constructor the object *is* a `Base`: the vptr points at `Base`'s vtable, because `Derived`'s members don't exist yet.
</details>

<details><summary>3. When should you reach for inheritance instead of composition?</summary>

When you need substitutability (callers must work through the base interface) and the hierarchy is stable. For code reuse alone, compose.
</details>

**Next:** [Module 05 · Types, Casts & Memory Layout](../05-types-casts-and-memory-layout/README.md)
