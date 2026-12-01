# Module 00 · Toolchain, Build Model & Debugging

> **Why first?** Most C++ bugs aren't syntax errors; they're undefined behaviour that "works on my machine".
> A kernel engineer doesn't trust code until it has run under KASAN/KCSAN/lockdep. A C++ engineer shouldn't
> either. Set up the tools before writing code, and every later lab will catch your mistakes for you.

## Learning objectives

- [ ] Explain the pipeline: preprocess → compile → assemble → link, and what each stage outputs (`-E`, `-S`, `-c`, `nm`, `objdump -d`)
- [ ] Explain the **One Definition Rule**, header/source separation, and why `inline` functions and variables may live in headers
- [ ] Turn on a "strict by default" warning set and treat warnings as errors in CI
- [ ] Use **ASan, UBSan, LSan, TSan** and read their reports
- [ ] Debug with `gdb` (breakpoints, `bt`, `frame`, `p`, watchpoints) and inspect codegen on Compiler Explorer

## Reading order

There are no standalone notes for this module yet; the material lives in the reference guide.

[§2 The C++ Compilation Pipeline](../../reference/modern-cpp-guide.md#2-the-c-compilation-pipeline) · [§3 The Many Versions of C++](../../reference/modern-cpp-guide.md#3-the-many-versions-of-c) · [§4 Hello, World](../../reference/modern-cpp-guide.md#4-hello-world) · [§35 Header (`.hpp`) vs Implementation (`.cpp`)](../../reference/modern-cpp-guide.md#35-header-hpp-vs-implementation-cpp) · [§36 Macros, `__LINE__`, `std::source_location`](../../reference/modern-cpp-guide.md#36-macros-__line__-stdsource_location) · [§37 Command-Line Arguments](../../reference/modern-cpp-guide.md#37-command-line-arguments) · [§39 Effective Compiler Flags & Style Guides](../../reference/modern-cpp-guide.md#39-effective-compiler-flags--style-guides) · [§26 Pointer Pitfalls + AddressSanitizer + GDB](../../reference/modern-cpp-guide.md#26-pointer-pitfalls--addresssanitizer--gdb)
[§16 ThreadSanitizer (TSan) — Catching Data Races](../../reference/concurrency-guide.md#16-threadsanitizer-tsan--catching-data-races)

## Your daily build flags

```bash
# Development: catch everything
g++ -std=c++20 -O1 -g -Wall -Wextra -Wpedantic -Wshadow -Wconversion \
    -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined  main.cpp

# Concurrency work (TSan can't be combined with ASan)
g++ -std=c++20 -O1 -g -fsanitize=thread  main.cpp

# Release hardening worth knowing
-O2 -D_FORTIFY_SOURCE=3 -D_GLIBCXX_ASSERTIONS -fstack-protector-strong -fstack-clash-protection
```

## More material

- **Modern C++ Study Guide (single-file course):** [§1 Toolchain & Compilation Model](../../reference/modern-cpp-study-guide.md#1-toolchain--compilation-model) · [§10 Preprocessor & `std::source_location`](../../reference/modern-cpp-study-guide.md#10-preprocessor--stdsource_location) · [§58 Header vs Implementation Files](../../reference/modern-cpp-study-guide.md#58-header-vs-implementation-files)
- **Related repo:** [gdbMCP](https://github.com/pravinadin/gdbMCP) is your MCP server for gdb post-mortem core-file diagnostics. Use it alongside the gdb material here (private repo).

## Kernel / systems lens

| You know (kernel) | C++ user-space equivalent |
|---|---|
| KASAN | ASan (`-fsanitize=address`); the same shadow-memory design |
| UBSAN (`CONFIG_UBSAN`) | UBSan (`-fsanitize=undefined`) |
| KCSAN | TSan (`-fsanitize=thread`) |
| kmemleak | LeakSanitizer (on by default with ASan on Linux) |
| `pahole`, `objdump -d vmlinux` | the same tools work on your binaries, plus <https://godbolt.org> |
| `make W=1` | `-Wall -Wextra -Wpedantic` (+ `clang-tidy`) |
| Kbuild | CMake (`exercises/CMakeLists.txt` is a small, realistic example) |

## Lab: the sanitizer drill

[`exercises/00-toolchain/bugs.cpp`](../../exercises/00-toolchain/bugs.cpp) has five deliberate bugs.
**Don't read the source first.** Build it, run each mode, and work out the bug from the sanitizer report alone.

```bash
cmake -S exercises -B build && cmake --build build --target sanitizer_drill
for m in overflow uaf ub leak; do ./build/sanitizer_drill $m; done
cmake -S exercises -B build-tsan -DSANITIZER=tsan && cmake --build build-tsan --target sanitizer_drill
./build-tsan/sanitizer_drill race
```

Stretch: build `overflow` **without** sanitizers at `-O2`. Does it crash? Why is "it didn't crash" worthless as evidence?

## Self-check

<details><summary>1. A function is defined in a header without <code>inline</code> and the header is included in two .cpp files. What happens?</summary>

A link error: multiple definition (an ODR violation). Mark it `inline`, make it a template, or move the definition into one .cpp file.
</details>

<details><summary>2. Why <code>-fno-omit-frame-pointer</code> with ASan?</summary>

So the sanitizer (and `perf`) can unwind the stack quickly and give complete stack traces.
</details>

<details><summary>3. Which sanitizer finds a data race, and why can't it run together with ASan?</summary>

TSan. Both rely on their own shadow-memory layout and runtime, so they're mutually exclusive. Build twice.
</details>

**Next:** [Module 01 · Language Fundamentals](../01-language-fundamentals/README.md)
