# Module 07 · Templates & Generic Programming

> **Trainer's framing:** the kernel gets generic code from macros (`list_for_each_entry`, `min_t`, `DEFINE_HASHTABLE`)
> and `void *`. Templates give you the same zero-cost specialisation **with type checking**, and C++20 **concepts** give
> readable errors and documented requirements. There are no standalone notes yet; the reference guide covers it all,
> and this README gives you a path through it.

## Learning objectives

- [ ] Write function and class templates; understand instantiation (code is generated per type, in headers)
- [ ] Use non-type template parameters (`template <std::size_t N>`), defaults, and CTAD
- [ ] Specialise templates (full; partial for classes)
- [ ] Constrain templates with **concepts** and `requires`; read a concept error
- [ ] Use variadic templates, fold expressions and `if constexpr`
- [ ] Recognise SFINAE and `enable_if` in older code, and know concepts replace them

## Reading order (reference guide)

[§93 Templates Introduction](../../reference/modern-cpp-guide.md#93-templates-introduction) · [§94 Function Templates](../../reference/modern-cpp-guide.md#94-function-templates) · [§95 Multiple and Non-Type Template Parameters](../../reference/modern-cpp-guide.md#95-multiple-and-non-type-template-parameters) · [§96 Template Specialization](../../reference/modern-cpp-guide.md#96-template-specialization) · [§97 Variadic Templates](../../reference/modern-cpp-guide.md#97-variadic-templates) · [§98 Class Templates](../../reference/modern-cpp-guide.md#98-class-templates) · [§99 Class Templates with Static Data Members](../../reference/modern-cpp-guide.md#99-class-templates-with-static-data-members) · [§100 CTAD — Class Template Argument Deduction](../../reference/modern-cpp-guide.md#100-ctad--class-template-argument-deduction) · [§101 Template Class Default Parameters](../../reference/modern-cpp-guide.md#101-template-class-default-parameters) · [§102 `if constexpr`, Type Traits, Free Functions](../../reference/modern-cpp-guide.md#102-if-constexpr-type-traits-free-functions) · [§103 SFINAE](../../reference/modern-cpp-guide.md#103-sfinae) · [§104 C++20 Concepts](../../reference/modern-cpp-guide.md#104-c20-concepts) · [§105 Template Metaprogramming: type_traits, enable_if](../../reference/modern-cpp-guide.md#105-template-metaprogramming-type_traits-enable_if) · [§106 Fold Expressions and Parameter Packs](../../reference/modern-cpp-guide.md#106-fold-expressions-and-parameter-packs)

Also: [Perfect forwarding & universal references](../../reference/modern-cpp-guide.md#34-perfect-forwarding--universal-references) (revisit it now).

## More material

- **Modern C++ Study Guide (single-file course):** [§31 Function Templates](../../reference/modern-cpp-study-guide.md#31-function-templates) · [§32 Class Templates](../../reference/modern-cpp-study-guide.md#32-class-templates) · [§33 Template Specialization](../../reference/modern-cpp-study-guide.md#33-template-specialization) · [§34 Variadic Templates & Parameter Packs](../../reference/modern-cpp-study-guide.md#34-variadic-templates--parameter-packs) · [§35 SFINAE, `if constexpr`, and Type Traits](../../reference/modern-cpp-study-guide.md#35-sfinae-if-constexpr-and-type-traits) · [§36 C++20 Concepts](../../reference/modern-cpp-study-guide.md#36-c20-concepts) · [§37 CRTP — Curiously Recurring Template Pattern](../../reference/modern-cpp-study-guide.md#37-crtp--curiously-recurring-template-pattern)
- **Senior Interview & Design Companion (go deeper):** [Part V: Templates and Metaprogramming](../../reference/senior-cpp-interview-design-companion.md#part-v--templates-and-metaprogramming)

## Kernel / systems lens

| Kernel macro idiom | C++ template |
|---|---|
| `min_t(type, a, b)` / `max()` type-check tricks | `std::min<T>(a, b)`; templates are type-checked |
| `container_of(ptr, type, member)` | rarely needed: templates and inheritance keep the type |
| `DECLARE_KFIFO(name, type, size)` | `Ring<T, N>` (see the lab) |
| `BUILD_BUG_ON_NOT_POWER_OF_2(n)` | `requires std::has_single_bit(N)` |
| `_Generic` | overloading + `if constexpr` |

Templates bloat code once per instantiation, the same cost as macro expansion. Watch binary size (`size`, `bloaty`),
and use **type erasure** or a non-template base when it matters.

## Lab: a ring buffer, a checksum, a logger

[`exercises/07-templates/lab.cpp`](../../exercises/07-templates/lab.cpp)

1. `Ring<T, N>`: constrain `N` to a power of two with a concept and `T` with `std::movable`. Verify that `Ring<int, 6>` fails to compile, and read the error.
2. `adler32(const ByteRange auto&)`: accept `std::string`, `std::vector<uint8_t>`, `std::span<std::byte>`… and reject `std::vector<int>`.
3. `log_line(args...)`: a variadic template with a fold expression.
4. A variable template specialised per type (`wire_name<uint32_t>`).

Stretch: give `Ring` iterators so that `std::ranges::for_each(ring, f)` works (see guide §126).

## Self-check

<details><summary>1. Why do template definitions usually go in headers?</summary>

The compiler needs the definition at every point of instantiation. The alternative is explicit instantiation in one .cpp (`template class Ring<int, 8>;`).
</details>

<details><summary>2. Which is better: <code>static_assert</code> inside the template, or a <code>requires</code> clause?</summary>

A `requires` clause takes part in overload resolution (the template "doesn't exist" for bad types) and documents the interface. `static_assert` fires only after the template has been selected. Prefer concepts for interface requirements and `static_assert` for internal invariants.
</details>

**Next:** [Module 08 · The Standard Library](../08-stl/README.md)
