# Module 05 · Types, Casts & Memory Layout

> **Trainer's framing:** this is where kernel instincts help most, and where they can **hurt**. The kernel builds
> with `-fno-strict-aliasing` and relies on GCC extensions, so pointer casts that are fine in kernel C are **undefined
> behaviour** in portable C++. This module teaches the legal ways to reinterpret bytes, which cost nothing at run time.

## Learning objectives

- [ ] Predict `sizeof`/`alignof`/`offsetof` for a struct, then **prove** it with `static_assert`
- [ ] Choose the right cast: `static_cast`, `dynamic_cast`, `const_cast`, `reinterpret_cast`, `std::bit_cast`; never a C-style cast
- [ ] State the **strict aliasing** rule and the exceptions (`char`, `unsigned char`, `std::byte`)
- [ ] Parse wire formats safely: `memcpy` into an aligned struct, then handle endianness explicitly
- [ ] Replace tagged C unions with `std::variant` and `std::visit`

## Reading order

| # | Note | Focus |
|---|------|-------|
| 1 | [Class data layout](01-class-data-layout.md) | padding ⚠️ *contains a trainer's correction* |
| 2 | [`static_cast` vs `dynamic_cast`](02-static-vs-dynamic-cast.md) | |
| 3 | [`reinterpret_cast`](03-reinterpret-cast.md) | ⚠️ *two trainer's corrections (aliasing, MMIO)* |
| 4 | [Unions](04-unions.md) | ⚠️ *type punning is UB in C++* |
| 5 | [`std::variant`](05-std-variant.md) | type-safe sum types |

### Deep dive in the reference guide

[§66 Class Data Layout (Optimizing for Size)](../../reference/modern-cpp-guide.md#66-class-data-layout-optimizing-for-size) · [§78 Casting Overview](../../reference/modern-cpp-guide.md#78-casting-overview) · [§79 Casting — What Could Go Wrong](../../reference/modern-cpp-guide.md#79-casting--what-could-go-wrong) · [§81 `static_cast` and `dynamic_cast`](../../reference/modern-cpp-guide.md#81-static_cast-and-dynamic_cast) · [§82 `reinterpret_cast`](../../reference/modern-cpp-guide.md#82-reinterpret_cast) · [§83 Type Punning](../../reference/modern-cpp-guide.md#83-type-punning) · [§84 `std::bit_cast` (C++20)](../../reference/modern-cpp-guide.md#84-stdbit_cast-c20) · [§85 Print a Double in Binary (Exercise)](../../reference/modern-cpp-guide.md#85-print-a-double-in-binary-exercise) · [§121 `union`s](../../reference/modern-cpp-guide.md#121-unions) · [§122 `std::variant`](../../reference/modern-cpp-guide.md#122-stdvariant)

## More material

- **Modern C++ Study Guide (single-file course):** [§29 Casts](../../reference/modern-cpp-study-guide.md#29-casts) · [§30 Unions & `std::variant`](../../reference/modern-cpp-study-guide.md#30-unions--stdvariant)
- **Related repo:** *Inside the Linux Kernel*, appendix A: [Kernel C idioms](https://github.com/pravinadin/SystemProgramming/blob/main/book/A-kernel-c-idioms.md) (SystemProgramming, private repo).

## Kernel / systems lens

| Kernel habit | Portable C++ |
|---|---|
| `struct iphdr *iph = (struct iphdr *)skb->data;` | `std::memcpy(&hdr, data, sizeof hdr);` (compiles to the same loads) |
| `__packed` + direct field access | naturally aligned struct + `static_assert(offsetof)`; or `__packed` with **copy-out** reads |
| `get_unaligned_be32(p)` | `std::memcpy` + `std::byteswap` (C++23), or a `be32()` helper |
| `ntohl()` / `be32_to_cpu()` | check `std::endian::native` (C++20) at compile time |
| `union { u32 v; u8 b[4]; }` punning | `std::bit_cast<std::array<std::uint8_t, 4>>(v)` |
| `BUILD_BUG_ON(sizeof(x) != 20)` | `static_assert(sizeof(x) == 20);` |
| `pahole vmlinux` | `pahole ./a.out` works on any binary with DWARF |

## Lab: an IPv4 header parser with no UB

[`exercises/05-memory-layout/lab.cpp`](../../exercises/05-memory-layout/lab.cpp)

1. Define `Ipv4HdrWire` and prove with `static_assert` that it's exactly 20 bytes with `saddr` at offset 12.
2. Parse from a **deliberately misaligned** buffer (an odd address) using `memcpy`, not `reinterpret_cast`.
3. Validate version, IHL and TTL, and compute the RFC 1071 checksum over a `std::span<const std::byte>`.
4. Return `std::variant<Ok, Dropped>` and handle it with `std::visit` + `if constexpr`.
5. Prove the `BadLayout` = 24 / `Good` = 16 sizes from note 1.

Stretch: run the lab under `-fsanitize=alignment` and swap in the `reinterpret_cast` version to watch UBSan catch it.

## Self-check

<details><summary>1. Is <code>*reinterpret_cast&lt;uint32_t*&gt;(&amp;f)</code> on a <code>float f</code> legal?</summary>

No: it's a strict-aliasing violation, so UB. Use `std::bit_cast<uint32_t>(f)` or `memcpy`.
</details>

<details><summary>2. When does <code>dynamic_cast</code> return <code>nullptr</code>, and when does it throw?</summary>

A pointer cast returns `nullptr` on failure; a reference cast throws `std::bad_cast`. Both need a polymorphic type and RTTI.
</details>

**Next:** [Module 06 · Callables & Lambdas](../06-callables-and-lambdas/README.md)
