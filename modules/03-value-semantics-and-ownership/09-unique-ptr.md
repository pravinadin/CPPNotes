# std::unique_ptr

> 📍 [Module 03 · Value Semantics, Move & Ownership](README.md) · ← [RAII](08-raii.md) · [std::shared_ptr](10-shared-ptr.md) →

video: https://youtu.be/DHu0tv2qTYo?si=K8ddduOJCFVx2I_g

Summary:
 * Raw Pointer Problems: The video starts by explaining the dangers of raw pointers, such as forgetting to deallocate memory, incorrect deletion (using delete vs. delete[]), and issues with shared ownership leading to dangling pointers and memory corruption.
 * Smart Pointers as Solution: Smart pointers are presented as a way to automate memory deallocation and manage ownership, thus reducing memory leaks and pointer errors.
 * Unique Pointers - Exclusive Ownership: The video focuses on std::unique_ptr, highlighting its key features:
   * No Sharing: Unique pointers ensure exclusive ownership, preventing multiple pointers from managing the same memory.
   * Automatic Deallocation (RAII): Memory is automatically deallocated when the unique_ptr goes out of scope, eliminating manual delete calls and preventing memory leaks.
   * Move Semantics: Ownership can be transferred using move semantics, but copying is not allowed.
   * Usage: The video demonstrates how to declare and initialize unique_ptr using new and the preferred make_unique function (for exception safety and simplified syntax).
Key Takeaway:
std::unique_ptr is a smart pointer that provides exclusive ownership and automatic memory management in C++, making code safer and more robust compared to using raw pointers. The video emphasizes its role in preventing memory leaks and simplifying resource management through RAII.

## Core usage

```cpp
#include <memory>
#include <cstdio>

struct Route { int prefix_len; };

std::unique_ptr<Route> make_route(int len) {
    return std::make_unique<Route>(Route{len});      // returned by move: no copy, no leak
}

int main() {
    auto r  = make_route(24);
    // auto r2 = r;                // error: copy constructor is deleted
    auto r2 = std::move(r);        // ownership transferred; r is now nullptr
    if (!r) std::puts("r is empty");

    auto arr = std::make_unique<int[]>(64);   // array form: calls delete[]
    arr[0] = 42;

    Route* raw = r2.get();         // non-owning observer, valid while r2 lives
    (void)raw;
    r2.reset();                    // destroy the Route now
}
```

## Custom deleters: RAII for any C resource

```cpp
#include <cstdio>
#include <memory>
#include <unistd.h>

// Stateless deleter: sizeof(unique_ptr) == sizeof(raw pointer)
struct FileCloser { void operator()(std::FILE* f) const noexcept { if (f) std::fclose(f); } };
using FilePtr = std::unique_ptr<std::FILE, FileCloser>;

FilePtr open_cfg() { return FilePtr{std::fopen("/etc/hostname", "r")}; }

static_assert(sizeof(FilePtr) == sizeof(std::FILE*));
```

A function-pointer deleter (`std::unique_ptr<FILE, int(*)(FILE*)>`) works too, but it stores
the pointer and doubles the size. Prefer a stateless functor or a captureless lambda type.

## Passing `unique_ptr` around (ownership in the signature)

| Signature | Meaning |
|-----------|---------|
| `void f(std::unique_ptr<T> p)` | f **takes ownership** (the caller must `std::move`) |
| `void f(std::unique_ptr<T>& p)` | f may **reseat** the caller's pointer (rare) |
| `void f(T& t)` / `void f(T* t)` | f just **uses** the object; ownership isn't f's business |
| `std::unique_ptr<T> f()` | f **produces** an owned object (a factory) |

## Pitfalls

- `std::unique_ptr<T> p{new T[10]};` calls `delete` instead of `delete[]`, which is undefined behaviour. Use `unique_ptr<T[]>`.
- Two `unique_ptr`s built from the same raw pointer free it twice. Only wrap a pointer you just allocated.
- Polymorphic `unique_ptr<Base>` needs a `virtual ~Base()`. See [virtual destructors](../04-inheritance-and-polymorphism/05-virtual-destructors.md).
- Avoid `release()`: it hands back a raw owning pointer and you're back to manual management.

> **Kernel lens:** the kernel's `__free()` / `DEFINE_FREE()` cleanup helpers (`linux/cleanup.h`,
> since 6.5) are close relatives of `unique_ptr`: scope-bound release built on the compiler's
> `__attribute__((cleanup))`. `no_free_ptr()` / `return_ptr()` play the role of `release()` and move.

---

> 📍 [Module 03 · Value Semantics, Move & Ownership](README.md) · ← [RAII](08-raii.md) · [std::shared_ptr](10-shared-ptr.md) →
