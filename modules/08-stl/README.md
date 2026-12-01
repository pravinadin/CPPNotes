# Module 08 · The Standard Library: Containers, Iterators, Algorithms

> **Trainer's framing:** know **one** container deeply, `std::vector`, and use it until a profiler tells you otherwise.
> Contiguous memory beats clever data structures on modern CPUs (cache lines, prefetching). Then learn the complexity
> guarantees and the **iterator invalidation** rules. That's where the bugs are.

## Learning objectives

- [ ] Pick a container from access pattern and complexity: `vector` ≫ `deque` > `list`; `unordered_map` vs `map`
- [ ] State the **iterator invalidation** rules for `vector`, `deque`, `list`, `map` and `unordered_map`
- [ ] Use non-owning views: `std::string_view`, `std::span`, and know their lifetime traps
- [ ] Replace raw loops with algorithms and ranges (`std::ranges::sort`, `find_if`, `erase_if`, `views::filter`)
- [ ] Use `reserve`, `emplace_back`, and heterogeneous lookup to avoid hidden allocations

## Reading order

Start with the cheatsheet, then the core containers. Treat the rest as a reference.

| # | Note | Priority |
|---|------|----------|
| 0 | [STL cheatsheet](00-stl-cheatsheet.md) | ⭐ start here |
| 1 | [`std::array`](01-array.md) | ⭐ |
| 2 | [`std::vector`](02-vector.md) | ⭐⭐ master this one |
| 3 | [`std::deque`](03-deque.md) | |
| 4 | [`std::list`](04-list.md) | |
| 5 | [`std::forward_list`](05-forward-list.md) | |
| 6 | [`std::string`](06-string.md) | ⭐ |
| 7 | [`std::string_view`](07-string-view.md) | ⭐ lifetime traps |
| 8 | [`std::span`](08-span.md) | ⭐ the C `(ptr, len)` pair, typed |
| 9 | [`std::pair`](09-pair.md) | |
| 10 | [`std::stack`](10-stack.md) | adapter |
| 11 | [`std::queue`](11-queue.md) | adapter |
| 12 | [`std::priority_queue`](12-priority-queue.md) | timers, Dijkstra/SPF |
| 13 | [`std::set`](13-set.md) | |
| 14 | [`std::multiset`](14-multiset.md) | |
| 15 | [`std::map`](15-map.md) | ⭐ ordered, range queries |
| 16 | [`std::multimap`](16-multimap.md) | |
| 17 | [`std::unordered_set`](17-unordered-set.md) | |
| 18 | [`std::unordered_multiset`](18-unordered-multiset.md) | |
| 19 | [`std::unordered_map`](19-unordered-map.md) | ⭐ |
| 20 | [`std::unordered_multimap`](20-unordered-multimap.md) | |

### Deep dive in the reference guide

**Containers:** [§107 STL Overview](../../reference/modern-cpp-guide.md#107-stl-overview) · [§119 Container Adapters](../../reference/modern-cpp-guide.md#119-container-adapters) · [§120 Container High-Level Review](../../reference/modern-cpp-guide.md#120-container-high-level-review)
**Iterators:** [§123 Iterators: Introduction](../../reference/modern-cpp-guide.md#123-iterators-introduction) · [§124 Iterator Categories](../../reference/modern-cpp-guide.md#124-iterator-categories) · [§125 Range-Access Functions](../../reference/modern-cpp-guide.md#125-range-access-functions) · [§126 Writing a Custom Iterator](../../reference/modern-cpp-guide.md#126-writing-a-custom-iterator) · [§127 Iterator Invalidation](../../reference/modern-cpp-guide.md#127-iterator-invalidation)
**Algorithms (pick as needed):** [§128 Algorithms — Introduction & Generic Design](../../reference/modern-cpp-guide.md#128-algorithms--introduction--generic-design) · [§136 Erase-Remove Idiom; `std::erase` / `erase_if` (C++20)](../../reference/modern-cpp-guide.md#136-erase-remove-idiom-stderase--erase_if-c20) · [§141 `transform`](../../reference/modern-cpp-guide.md#141-transform) · [§143 Sorting](../../reference/modern-cpp-guide.md#143-sorting) · [§145 Binary Search](../../reference/modern-cpp-guide.md#145-binary-search) · [§155 `reduce` (Parallel Fold) and `transform_reduce`](../../reference/modern-cpp-guide.md#155-reduce-parallel-fold-and-transform_reduce)
**Ranges (C++20):** [§172 Ranges Part 1 — Problems They Solve](../../reference/modern-cpp-guide.md#172-ranges-part-1--problems-they-solve) · [§173 Ranges Part 2 — Parts of a Range](../../reference/modern-cpp-guide.md#173-ranges-part-2--parts-of-a-range) · [§174 Views and Adaptors; `ranges::to`](../../reference/modern-cpp-guide.md#174-views-and-adaptors-rangesto)
**Formatting & I/O:** [§157 `std::format` (C++20)](../../reference/modern-cpp-guide.md#157-stdformat-c20) · [§160 `std::print` (C++23)](../../reference/modern-cpp-guide.md#160-stdprint-c23) · [§167 Binary I/O](../../reference/modern-cpp-guide.md#167-binary-io) · [§168 Serialize and Deserialize a `struct`](../../reference/modern-cpp-guide.md#168-serialize-and-deserialize-a-struct)

## More material

- **Playlist example code:** [`stdarray.cpp`](../../exercises/playlist-examples/stdarray.cpp) · [`string.cpp`](../../exercises/playlist-examples/string.cpp) · [`stdmap.cpp`](../../exercises/playlist-examples/stdmap.cpp) · [`stdumap.cpp`](../../exercises/playlist-examples/stdumap.cpp) (see the [examples index](../../exercises/playlist-examples/README.md) for trainer's notes)
- **Modern C++ Study Guide (single-file course):** [§38 Containers Overview & Big-O](../../reference/modern-cpp-study-guide.md#38-containers-overview--big-o) · [§39 Sequence Containers](../../reference/modern-cpp-study-guide.md#39-sequence-containers) · [§40 Associative & Unordered Containers](../../reference/modern-cpp-study-guide.md#40-associative--unordered-containers) · [§41 Container Adapters](../../reference/modern-cpp-study-guide.md#41-container-adapters) · [§42 Iterators & Iterator Categories](../../reference/modern-cpp-study-guide.md#42-iterators--iterator-categories) · [§43 Algorithms — "No Raw Loops"](../../reference/modern-cpp-study-guide.md#43-algorithms--no-raw-loops) · [§46 Structured Bindings & `if`/`switch` with Init](../../reference/modern-cpp-study-guide.md#46-structured-bindings--ifswitch-with-init) · [§48 `std::string_view` & `std::span`](../../reference/modern-cpp-study-guide.md#48-stdstring_view--stdspan) · [§50 Ranges (C++20)](../../reference/modern-cpp-study-guide.md#50-ranges-c20) · [§55 File I/O Streams](../../reference/modern-cpp-study-guide.md#55-file-io-streams)
- **C++ Summary (quick recap):** [4. Standard Template Library (STL)](../../reference/cpp-summary.md#4-standard-template-library-stl)

## Kernel / systems lens

| Kernel | C++ |
|---|---|
| `struct list_head` (intrusive doubly linked list) | `std::list` is **non-intrusive** (it allocates a node per element). For intrusive lists see Boost.Intrusive |
| `hlist` / `rhashtable` | `std::unordered_map` (node-based, chained; slower than open-addressing tables like `absl::flat_hash_map`) |
| `rbtree` | `std::map` / `std::set` are red-black trees in every major implementation |
| `kfifo` | `std::deque` (general) or a fixed `Ring<T,N>` (Module 07) |
| `fib_trie` (LC-trie) for LPM | the lab's hash-per-length LPM is a first step |
| `(ptr, len)` parameter pairs | `std::span<T>` / `std::string_view` |

## Lab: a longest-prefix-match routing table

[`exercises/08-stl/lab.cpp`](../../exercises/08-stl/lab.cpp)

1. Implement LPM with `std::array<std::unordered_map<uint32_t, std::string>, 33>` (one table per prefix length).
2. Use `std::map::lower_bound` for range queries ("all flows in 10.1.0.0/16").
3. Use `std::erase_if` and the iterator-returning `erase` idiom without invalidation bugs.
4. Replace loops with `accumulate`, `count_if`, `ranges::sort`, `ranges::equal_range`.
5. Prove that `reserve()` keeps element pointers valid while you push.

Stretch: benchmark lookup against a sorted `std::vector<std::pair<prefix, nh>>` with binary search per length, for 1M random routes.

## Self-check

<details><summary>1. You hold <code>auto&amp; x = v[0];</code> and then call <code>v.push_back(...)</code>. Is <code>x</code> valid?</summary>

Only if `size() < capacity()` before the push. A reallocation invalidates all references, pointers and iterators into the vector.
</details>

<details><summary>2. Which containers keep references to elements valid across inserts?</summary>

`list`, `forward_list`, `map`/`set` and their multi variants, and `unordered_*` (references stay valid; *iterators* are invalidated by a rehash). Also `deque`, but only for insertion at either end.
</details>

<details><summary>3. <code>std::string_view sv = std::string("abc") + "d";</code> What's wrong?</summary>

The temporary string is destroyed at the end of the statement, so `sv` dangles.
</details>

**Next:** [Module 09 · Error Handling, constexpr & Safety](../09-errors-and-compile-time/README.md)
