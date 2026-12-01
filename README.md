# C++ Notes: a Modern C++ Curriculum for Systems Engineers

Study notes, worked examples and **compilable, sanitizer-checked labs** for learning modern C++ (C++20/23),
organised as a 12-module curriculum. The notes started as Obsidian notes from the
[Modern C++ video series](https://www.youtube.com/playlist?list=PLvv0ScY6vfd8j-tlhYVPYgiIyXduu6m-L); they have since been
reorganised, corrected where needed, and extended with a **systems / Linux-kernel lens**: every module maps the C++
idea onto the kernel C idiom you may already know (`kref` → `shared_ptr`, `net_device_ops` → vtable,
`smp_store_release` → `memory_order_release`, …).

## How to use this repo

1. Follow the modules **in order**. Each module's `README.md` has learning objectives, a reading order, links into
   the long-form reference guides, a kernel ↔ C++ map, a lab, and self-check questions with hidden answers.
2. Do the **lab** for each module before moving on. Labs live in [`exercises/`](exercises/), build with CMake, and run
   under ASan/UBSan or TSan. See [`exercises/README.md`](exercises/README.md).
3. Use the [12-week roadmap](ROADMAP.md) if you want a schedule, checkpoints and capstone projects.

## Curriculum

| # | Module | Notes | Lab | Highlights |
|---|--------|:-----:|-----|------------|
| 00 | [Toolchain, Build Model & Debugging](modules/00-toolchain-and-debugging/README.md) | guide | sanitizer drill | ASan/UBSan/TSan, ODR, build flags |
| 01 | [Language Fundamentals](modules/01-language-fundamentals/README.md) | 5 | `array_len`, decay | references, `static`, `using` |
| 02 | [Classes & the Object Model](modules/02-object-model/README.md) | 16 | `Ipv4`/`Prefix` value type | init rules, `explicit`, `const`, `<=>` |
| 03 | [Value Semantics, Move & Ownership](modules/03-value-semantics-and-ownership/README.md) | 11 | `UniqueFd`, `PacketBuffer` | Rule of 0/3/5, RAII, smart pointers |
| 04 | [Inheritance & Runtime Polymorphism](modules/04-inheritance-and-polymorphism/README.md) | 10 | `net_device_ops` vs vtable | vptr cost, NVI, `final` |
| 05 | [Types, Casts & Memory Layout](modules/05-types-casts-and-memory-layout/README.md) | 5 | UB-free IPv4 header parser | padding, strict aliasing, `bit_cast`, `variant` |
| 06 | [Callables & Lambdas](modules/06-callables-and-lambdas/README.md) | 5 | timer wheel | captures, lifetime, `std::function` |
| 07 | [Templates & Generic Programming](modules/07-templates-and-generic-programming/README.md) | guide | `Ring<T,N>` with concepts | concepts, folds, `if constexpr` |
| 08 | [The Standard Library](modules/08-stl/README.md) | 21 | longest-prefix-match table | containers, invalidation, algorithms, ranges |
| 09 | [Error Handling, `constexpr` & Safety](modules/09-errors-and-compile-time/README.md) | guide | four error strategies | `expected`, `error_code`, exceptions |
| 10 | [Concurrency & the Memory Model](modules/10-concurrency/README.md) | 8 | 8 TSan-checked programs | `jthread`, stop tokens, latch/barrier/semaphore, atomics, actors |
| 11 | [Design, Idioms & API Engineering](modules/11-design-and-api/README.md) | 2 + guide | pImpl'd routing library | pImpl, ABI, patterns |

"guide" means the module is taught from the reference guides through a curated reading path; standalone notes can be added over time.

## Reference guides (long form)

| Guide | Scope |
|-------|-------|
| [Modern C++ comprehensive guide](reference/modern-cpp-guide.md) | 193 sections: language, OOP, templates, STL, algorithms, I/O, ranges, safety |
| [Concurrency guide](reference/concurrency-guide.md) | 19 sections following the concurrency video series |
| [Design patterns guide](reference/design-patterns-guide.md) | 38 sections: creational, behavioural, structural, ECS, a 60-day plan |
| [Modern C++ Study Guide](reference/modern-cpp-study-guide.md) | 60 sections in one file: a compact course over the same playlist, adding CRTP, modules and coroutines |
| [Senior Interview & Design Companion](reference/senior-cpp-interview-design-companion.md) | Depth over breadth: object model, special members, smart-pointer and vtable internals, templates, concurrency, plus an interview question bank |
| [C++ Summary](reference/cpp-summary.md) | A short recap of fundamentals, memory, OOP and the STL |

The module READMEs link into these guides section by section (under **More material**), so you rarely need to read them cover to cover.

## Repository layout

```
.
├── README.md                ← you are here
├── ROADMAP.md               ← 12-week plan, checkpoints, capstones
├── modules/
│   └── NN-topic/
│       ├── README.md        ← objectives, reading order, kernel lens, lab, self-check
│       └── NN-note.md       ← individual notes (prev/next navigation at top and bottom)
├── exercises/               ← CMake project: one lab per module, run as tests
│   └── playlist-examples/   ← small programs from the video series (formerly the MikeShahCpp repo)
├── reference/               ← the long-form guides and companions
├── tools/                   ← link checker, nav generator, snippet sync, playlist transcript downloader
└── .github/workflows/ci.yml ← builds labs (GCC+ASan, GCC+TSan, Clang), checks links
```

## Related repositories & further resources

**Your other repositories** (separate on purpose, linked from the relevant modules):

| Repo | What it is | Where it connects |
|------|------------|-------------------|
| [SystemProgramming](https://github.com/pravinadin/SystemProgramming) | *Inside the Linux Kernel*: 11 chapters plus C example programs | Module 10 (threads & futexes, epoll/io_uring, timers); Modules 01/05 (kernel C idioms appendix) |
| [gdbMCP](https://github.com/pravinadin/gdbMCP) | MCP server for gdb post-mortem core-file diagnostics | Module 00 (debugging) |
| [meta-interview-prep](https://github.com/pravinadin/meta-interview-prep), [InterviewPrep](https://github.com/pravinadin/InterviewPrep) | Interview preparation, including C++ LeetCode solutions | After the curriculum, alongside the [Senior Interview & Design Companion](reference/senior-cpp-interview-design-companion.md) |

**Community resources** (upstream projects; your forks of them are mirrors):

- [fffaraz/awesome-cpp](https://github.com/fffaraz/awesome-cpp): curated list of C++ libraries and tools
- [yuchdev/CppBooks](https://github.com/yuchdev/CppBooks): C++ book list
- [ErdemOzgen/Cpp-Learning-Archive](https://github.com/ErdemOzgen/Cpp-Learning-Archive): C++ learning resources
- [pllk/cphb](https://github.com/pllk/cphb): *Competitive Programmer's Handbook*
- [ljeng/cheat-sheet](https://github.com/ljeng/cheat-sheet): software-engineering knowledge base
- [modern-cpp-features](https://github.com/pravinadin/modern-cpp-features) (your fork): cheat sheet of C++11–C++20 language and library features

## Conventions

- ⚠️ **Trainer's correction** / **Trainer's note** call-outs flag places where the original notes were wrong or
  incomplete (for example padding arithmetic, type punning through `reinterpret_cast` or unions, MMIO without `volatile`).
- **Kernel lens** call-outs map a concept onto the Linux kernel equivalent.
- Code blocks in Module 10 are generated from `exercises/` by `tools/sync_snippets.py`, so they always compile.

## Maintaining the repo

```bash
python3 tools/update_nav.py      # regenerate prev/next links from each module README's reading order
python3 tools/sync_snippets.py   # refresh code blocks that mirror exercises/*.cpp
python3 tools/check_links.py     # verify every relative link and #anchor
```

To add a note: create `modules/NN-topic/NN-name.md` with a `# Title`, add it to that module's README reading-order table,
then run `update_nav.py`. Links are plain relative Markdown, so they work on GitHub **and** in Obsidian (open the repo
as a vault; "Use [[Wikilinks]]" can stay off).
