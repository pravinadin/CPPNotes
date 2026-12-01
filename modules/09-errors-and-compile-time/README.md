# Module 09 · Error Handling, `constexpr` & Safety

> **Trainer's framing:** the kernel returns `-ENOMEM` and checks it on every path (or uses `ERR_PTR`). C++ gives
> you four tools: **exceptions**, `std::error_code`, `std::optional`, and `std::expected` (C++23). Senior engineers know
> when to use which. Meanwhile `constexpr` and `static_assert` move checks to compile time, where bugs can't reach production.

## Learning objectives

- [ ] Explain exceptions, stack unwinding and RAII, and the exception-safety guarantees (basic, strong, nothrow)
- [ ] Use `noexcept` correctly, and know what happens when a `noexcept` function throws (`std::terminate`)
- [ ] Map `errno` onto `std::error_code` and create a custom `error_category`
- [ ] Return `std::expected<T, E>` and chain with `and_then` / `transform` / `or_else`
- [ ] Use `constexpr`, `consteval`, `constinit` and `static_assert` to run tests at compile time
- [ ] Use attributes: `[[nodiscard]]`, `[[maybe_unused]]`, `[[likely]]`, `[[fallthrough]]`

## Choosing an error strategy

| Situation | Use |
|---|---|
| A programming bug (violated precondition) | `assert` / contracts; crash early |
| A rare failure the immediate caller can't handle (out of memory, corrupt config at start-up) | **exception** |
| An expected failure on a hot path (parse error, `EAGAIN`, packet dropped) | **`std::expected<T, E>`** or an `error_code` |
| "No result" is normal and needs no reason | `std::optional<T>` |
| A system call failed | `std::error_code{errno, std::system_category()}` |
| Code built with `-fno-exceptions` (embedded, some kernels and game engines) | `expected` / `error_code` only |

### Deep dive in the reference guide

[§73 `constexpr`](../../reference/modern-cpp-guide.md#73-constexpr) · [§74 `consteval` (C++20)](../../reference/modern-cpp-guide.md#74-consteval-c20) · [§75 `constinit` (C++20)](../../reference/modern-cpp-guide.md#75-constinit-c20) · [§76 `assert` and `static_assert`](../../reference/modern-cpp-guide.md#76-assert-and-static_assert) · [§178 The Zero-Overhead Principle](../../reference/modern-cpp-guide.md#178-the-zero-overhead-principle) · [§179 Language-Level Safety](../../reference/modern-cpp-guide.md#179-language-level-safety) · [§180 Attributes (`[[nodiscard]]`, `[[noreturn]]`, …)](../../reference/modern-cpp-guide.md#180-attributes-nodiscard-noreturn-) · [§181 Prefer `explicit` and `{}`-Initialization](../../reference/modern-cpp-guide.md#181-prefer-explicit-and--initialization) · [§182 Exceptions: Introduction](../../reference/modern-cpp-guide.md#182-exceptions-introduction) · [§183 Exceptions and RAII](../../reference/modern-cpp-guide.md#183-exceptions-and-raii) · [§184 Stack Unwinding](../../reference/modern-cpp-guide.md#184-stack-unwinding) · [§185 Why Some People Hate Exceptions](../../reference/modern-cpp-guide.md#185-why-some-people-hate-exceptions) · [§187 `std::stacktrace` (C++23)](../../reference/modern-cpp-guide.md#187-stdstacktrace-c23) · [§188 Function-Try-Block](../../reference/modern-cpp-guide.md#188-function-try-block) · [§189 Custom `std::exception`](../../reference/modern-cpp-guide.md#189-custom-stdexception) · [§190 Error Codes — `std::error_code`](../../reference/modern-cpp-guide.md#190-error-codes--stderror_code) · [§191 `std::optional` and Monadic Operations (C++23)](../../reference/modern-cpp-guide.md#191-stdoptional-and-monadic-operations-c23)

## More material

- **Modern C++ Study Guide (single-file course):** [§5 `const`, `constexpr`, `consteval`, `constinit`](../../reference/modern-cpp-study-guide.md#5-const-constexpr-consteval-constinit) · [§47 `std::optional`](../../reference/modern-cpp-study-guide.md#47-stdoptional) · [§49 `std::expected` (C++23)](../../reference/modern-cpp-study-guide.md#49-stdexpected-c23) · [§54 Exception Handling](../../reference/modern-cpp-study-guide.md#54-exception-handling)
- **Senior Interview & Design Companion (go deeper):** [Part II: The Special Member Functions and Exception Safety](../../reference/senior-cpp-interview-design-companion.md#part-ii--the-special-member-functions-and-exception-safety)

## Kernel / systems lens

| Kernel | C++ |
|---|---|
| `return -EINVAL;` | `return std::unexpected{Err::invalid};` |
| `ERR_PTR(-ENOMEM)` / `IS_ERR()` / `PTR_ERR()` | `std::expected<T*, std::error_code>`, with no pointer tricks |
| `goto out_unlock;` cleanup | RAII: unwinding (normal or exceptional) runs destructors |
| `__must_check` | `[[nodiscard]]` |
| `BUILD_BUG_ON` | `static_assert` |
| `likely()` / `unlikely()` | `[[likely]]` / `[[unlikely]]` |
| `WARN_ON_ONCE` / `BUG_ON` | `assert` (debug), or a logging check that always runs |

## Lab: four error strategies, side by side

[`exercises/09-errors/lab.cpp`](../../exercises/09-errors/lab.cpp) (C++23; needs GCC 12+, or Clang 19+ with libc++)

1. `parse_port(std::string_view) -> std::expected<uint16_t, CfgErr>`, `constexpr`, tested with `static_assert`.
2. Chain with `.transform()` into a listen address.
3. Plug `CfgErr` into `std::error_code` with a custom category, and compare with `std::errc`.
4. Wrap `open(2)` to return an `error_code` from `errno`.
5. Throw from a constructor and show RAII cleaning up.

Stretch: compile the lab with `-fno-exceptions`. Which parts must change?

## Self-check

<details><summary>1. A destructor throws during stack unwinding. What happens?</summary>

`std::terminate()`. Destructors are implicitly `noexcept`. Never let an exception escape one.
</details>

<details><summary>2. <code>constexpr</code> vs <code>consteval</code> vs <code>constinit</code>?</summary>

`constexpr`: *may* be evaluated at compile time. `consteval`: *must* be (an immediate function). `constinit`: the variable must be *initialised* at compile time (it avoids the static-initialisation-order fiasco) but isn't const.
</details>

**Next:** [Module 10 · Concurrency & the Memory Model](../10-concurrency/README.md)
