# Playlist example programs

Small programs written while working through Mike Shah's
[Modern C++ playlist](https://www.youtube.com/playlist?list=PLvv0ScY6vfd8j-tlhYVPYgiIyXduu6m-L). They were merged in from the former
`MikeShahCpp` repository. **The source files are unchanged** except for one added line (the missing `#include <thread>` in `stdasync.cpp`, which otherwise fails to link); the notes below point out what each one demonstrates, and where a
program has a bug or a portability problem worth learning from.

The transcript downloader that came with them is now [`tools/download_playlist_transcripts.py`](../../tools/download_playlist_transcripts.py)
(it needs `pip install yt-dlp youtube-transcript-api`).

## Build & run

They're part of the main CMake project (`exercises/CMakeLists.txt`) as `ex_<name>` targets. They build under the same sanitizers as the labs, but with
relaxed warnings (they predate the lab warning set and are kept verbatim):

```bash
cmake -S exercises -B build && cmake --build build -j
./build/ex_stdmap
ctest --test-dir build -R '^ex_'      # every example except stdasync (it runs for about 20 s)
```

## Index

| File | Topic | Module & note | Trainer's notes |
|------|-------|---------------|-----------------|
| [`Vector.cpp`](Vector.cpp) | operator overloading (`operator+`) | [02 · Operator overloading](../../modules/02-object-model/16-operator-overloading.md) | ⚠️ **Bug:** `operator+` starts `res` at zero and adds only `rhs`, so `a + b == b`. Write `res.x = x + rhs.x;` (and the same for y and z), make the operator `const`, or better, implement `+=` and build `+` from it. `main` never calls `+`, so the bug is silent. |
| [`array.cpp`](array.cpp) | copy constructor, copy assignment, self-assignment check | [03 · Copy constructor & assignment](../../modules/03-value-semantics-and-ownership/01-copy-constructor-and-assignment.md), [Rule of three](../../modules/03-value-semantics-and-ownership/02-rule-of-three.md) | Instrumented so you can *see* which special member runs (`Array y = x;` → copy ctor; `z = x;` → copy assignment). Because the member is a `std::vector`, all three hand-written members could be deleted (Rule of 0). That's a good exercise. |
| [`uniq.cpp`](uniq.cpp) | `std::unique_ptr`, `make_unique<T[]>` | [03 · `std::unique_ptr`](../../modules/03-value-semantics-and-ownership/09-unique-ptr.md) | `make_unique<UDT[]>(100)` constructs 100 objects and destroys them with `delete[]`: watch the counter. |
| [`shared.cpp`](shared.cpp) | `std::shared_ptr`, `use_count()` | [03 · `std::shared_ptr`](../../modules/03-value-semantics-and-ownership/10-shared-ptr.md) | `use_count()` is only a snapshot. Fine for teaching, never use it for program logic in threaded code. |
| [`weak.cpp`](weak.cpp) | `std::weak_ptr`, `expired()` | [03 · `std::weak_ptr`](../../modules/03-value-semantics-and-ownership/11-weak-ptr.md) | Prefer `if (auto sp = w.lock())` over `expired()` followed by `lock()`: the separate check is a TOCTOU race once threads are involved. |
| [`stdarray.cpp`](stdarray.cpp) | `std::array::size()` | [08 · `std::array`](../../modules/08-stl/01-array.md) | `std::array<int,10> arr;` leaves its elements **uninitialised** (as a C array would). Write `arr{}` to zero them. `size()` is fine because it's a compile-time constant. |
| [`string.cpp`](string.cpp) | `std::string` size/capacity (SSO), `std::string_view`, `find` | [08 · `std::string`](../../modules/08-stl/06-string.md), [`std::string_view`](../../modules/08-stl/07-string-view.md) | Uses `std::string_view` without `#include <string_view>` (it compiles only through a transitive include, which isn't portable). A short string's `capacity()` shows the small-string buffer (15 on libstdc++). |
| [`stdmap.cpp`](stdmap.cpp) | `std::map`, `insert` + structured bindings, custom comparator | [08 · `std::map`](../../modules/08-stl/15-map.md) | ⚠️ `EdgeCompare` orders by `v1 + v2`, so `Edge(1,6)` and `Edge(3,4)` are **equivalent keys**: the second insert overwrites the first. A comparator defines equality for a map. Use `std::tie(lhs.v1, lhs.v2) < std::tie(rhs.v1, rhs.v2)`. |
| [`stdumap.cpp`](stdumap.cpp) | `std::unordered_map` with a custom key (hash + `==`) | [08 · `std::unordered_map`](../../modules/08-stl/19-unordered-map.md) | Shows that a custom key needs **both** a hash and `operator==`, and that the two must agree. |
| [`stdthread.cpp`](stdthread.cpp) | `std::thread`, `std::mutex`, 1000 threads | [10 · Mutexes & RAII locks](../../modules/10-concurrency/03-mutexes-and-raii-locks.md) | Missing `#include <mutex>` (transitive include). Manual `lock()`/`unlock()` leaks the lock if the critical section throws: use `std::scoped_lock`. One thread per increment costs far more than the increment itself (Amdahl in practice). |
| [`stdtrylock.cpp`](stdtrylock.cpp) | `std::mutex::try_lock` | [10 · Mutexes & RAII locks](../../modules/10-concurrency/03-mutexes-and-raii-locks.md) | Output depends on scheduling. `job2` sleeps 5 s before retrying. `std::unique_lock lk{m, std::try_to_lock}` is the RAII form. |
| [`stdasync.cpp`](stdasync.cpp) | `std::async(std::launch::async)`, `wait_for` polling | [10 · Futures, promises & tasks](../../modules/10-concurrency/06-futures-promises-and-tasks.md) | ⚠️ **Fixed:** printing `std::this_thread::get_id()` needs `<thread>`. The original included only `<future>` and failed to link with libstdc++. Runs for about 20 s (200 × 100 ms), so it's built but not run by CTest. The explicit `std::launch::async` is what makes the `wait_for` polling loop safe (see the deferred-policy trap in the note). |
| [`stdfuture.cpp`](stdfuture.cpp) | `std::async` + `future::get` | [10 · Futures, promises & tasks](../../modules/10-concurrency/06-futures-promises-and-tasks.md) | No launch policy, so the implementation may run `square` **deferred**, on the main thread inside `get()`. Harmless here, but it's exactly the trap the note describes. |
