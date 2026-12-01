# Exercises & labs

One CMake project with a lab per module. Each lab is a self-checking program: `assert`s and `static_assert`s are the
acceptance tests, so a lab "passes" when it runs to completion (and CTest reports it green).

**How to study with them:** read the module README's *Lab* section, write your own version first (in a scratch file
or a branch), and only then compare with the reference solution here. Copy the asserts into your version: they're the spec.

## Build & run

Requirements: CMake ≥ 3.20 and GCC ≥ 12 or Clang ≥ 16 (C++20). Lab 09 needs a C++23 `<expected>` (GCC 12+, or Clang with libc++ 16+);
CMake detects it and skips the lab otherwise.

```bash
# Default: ASan + UBSan
cmake -S exercises -B build
cmake --build build -j
ctest --test-dir build --output-on-failure

# ThreadSanitizer build (for Module 10)
cmake -S exercises -B build-tsan -DSANITIZER=tsan
cmake --build build-tsan -j && ctest --test-dir build-tsan -R conc_ --output-on-failure

# Options
#   -DSANITIZER=asan|tsan|none     (default asan)
#   -DWERROR=ON                    treat warnings as errors (CI does)
#   -DCMAKE_CXX_COMPILER=clang++
```

`assert` stays active in every build type (`-UNDEBUG`), because the labs rely on it.

## Index

| Dir | Module | Target(s) |
|-----|--------|-----------|
| `00-toolchain/` | 00 | `sanitizer_drill` (deliberately buggy; **not** a test) |
| `01-fundamentals/` | 01 | `lab01_fundamentals` |
| `02-object-model/` | 02 | `lab02_object_model` |
| `03-ownership/` | 03 | `lab03_ownership` |
| `04-polymorphism/` | 04 | `lab04_polymorphism` |
| `05-memory-layout/` | 05 | `lab05_memory_layout` |
| `06-callables/` | 06 | `lab06_callables` |
| `07-templates/` | 07 | `lab07_templates` |
| `08-stl/` | 08 | `lab08_stl` |
| `09-errors/` | 09 | `lab09_errors` (C++23) |
| `10-concurrency/` | 10 | `conc_amdahl`, `conc_jthread_cancellation`, `conc_locks`, `conc_condition_variable`, `conc_latch_barrier_semaphore`, `conc_futures`, `conc_atomics`, `conc_message_passing` |
| `11-design/` | 11 | `rib` (library) + `lab11_design` |
| `playlist-examples/` | 02, 03, 08, 10 | `ex_*`: 13 small programs from the video series, kept verbatim (see its [README](playlist-examples/README.md)); built with sanitizers but relaxed warnings |

Module 10's notes embed these sources verbatim. After editing a `.cpp` there, run `python3 tools/sync_snippets.py`.
