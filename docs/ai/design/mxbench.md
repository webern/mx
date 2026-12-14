# Measuring mx's performance (`mxbench`)

Motivating issue: webern/mx#624.

## Background

mx turns MusicXML text into a typed model and back. A read goes through four representations, and
a write goes back through them in reverse:

```
MusicXML text  <->  XML tree (pugixml)  <->  mx::core::Document  <->  mx::api::ScoreData
```

Until now the project's tests have been about correctness: the core round trip (corert) and the
api round trip check that a file survives each layer. Nothing measures what a read or a write
costs.

The corpus under `data/` holds 854 files. 459 of them are real-world files ("wild" in the audit's
terms) exported by notation programs; the other 395, under `data/synthetic/`, are small files
built to exercise the schema one element at a time. The feature audit (`audit/`) records which
elements and attributes each file uses, in a `*.features.xml` sidecar next to it.

### Glossary

- Step: one translation between two neighboring representations, such as XML tree to
  `mx::core`. A step is the smallest unit `mxbench` measures.
- Operation: a public api call that users make, made of several steps: a read
  (`MusicXml::fromStream` then `getScore`) or a write (`fromScore` then `writeToStream`).
- Allocation count: how many times memory was requested during a step or operation.
- Allocated bytes: the total size of those requests.
- Peak live bytes: the most memory held at once during a step or operation, counted from what
  was already held when it started. This is the measure that a memory limit, such as
  WebAssembly's, runs into.
- Retained bytes: the memory still held when the step or operation ends, counted the same
  way. For a read this is roughly the size of the loaded document.
- Bench set: the corpus files `mxbench` runs on.
- Generated score: a large `ScoreData` that `mxbench` builds in code, so that large-score
  behavior can be measured without checking in a large file.
- Run: one invocation of `mxbench`, which writes one results file.
- Toolchain: the compiler and C++ standard library a build uses. In the `mx-sdk` image this is
  GCC 14 with libstdc++; a native macOS build uses Clang with libc++.

## Problem

Correctness came first, and with the round-trip suites pinned, performance is now the next
question. Issue #624 showed why it matters: writing a large orchestral score needed about 2.9 GB
at its peak, which fails in a WebAssembly build limited to 2 GB. The fixes for it (#627, #628)
were measured with a throwaway program that read the process's peak memory (`ru_maxrss`), once
per build, three runs each, by hand. That worked, but it has three weaknesses that will matter
more as optimization continues:

1. It is not repeatable. Peak resident memory moves by tens of megabytes between runs of the
   same binary, and wall-clock time moves more, depending on what else the machine is doing. A
   change that saves 2% cannot be told apart from noise.
2. It sees only the whole process. It cannot say which step the memory went to, so each
   finding still needs reading code to explain it.
3. It is ad hoc. Each comparison means building two refs and writing a harness again. Ideas
   that are cheap to try, such as interning strings in `mx::core` or writing XML without
   building a tree, need a before and after that costs one command.

Allocation counts and byte counts do not have the first problem: for a given build of a given
toolchain they are the same on every run and every machine. They are also close to what most
optimizations in mx change. Every copy #627 and #628 removed was a set of allocations.

## Solution

`mxbench` is a program, built with the rest of mx, that runs each step and operation on each file
of the bench set and records what it allocated. It counts allocations by replacing the global
`operator new` and `operator delete` in its own executable, and by giving pugixml counting
allocation functions. The library itself is not changed and does not know it is being measured.

For each file, `mxbench` prepares each step's input without counting it, then counts the step:

| Step | From | To | What runs |
|---|---|---|---|
| `xml-parse` | text in memory | XML tree | `mx::xml::Document::loadString` |
| `core-read` | XML tree | `mx::core::Document` | `mx::core::parse` |
| `api-read` | `MusicXml` | `ScoreData` | `getScore` |
| `api-write` | `ScoreData` | `MusicXml` | `fromScore(std::move(score))` |
| `core-write` | `mx::core::Document` | XML tree | `mx::core::serialize` |
| `xml-save` | XML tree | text in memory | `mx::xml::Document::save` |
| `read` | text in memory | `ScoreData` | `MusicXml::fromStream`, then `getScore` |
| `write` | `ScoreData` | text in memory | `fromScore(std::move(score))`, then `writeToStream` |

The last two rows are the operations users run. Their numbers include whatever happens between
the steps, and their peak is the one a memory limit sees.

A run prints a table and writes a JSON results file. A comparison of two runs prints the change
for each file and step:

```
$ make bench-compare BASE=main
toolchain: clang 17.0.0, libc++, Release, vendored pugixml (both runs)

file                                 step        allocs            peak live bytes
logicpro/logic01a_homoSapiens.xml    write       1,204,331 -> 803,118 (-33.3%)   1.41 GB -> 0.72 GB (-49.0%)
logicpro/logic01a_homoSapiens.xml    api-write     612,004 -> 211,240 (-65.5%)   0.69 GB -> 0.31 GB (-55.1%)
...
total (63 files)                     read        ...
```

The numbers above only show the format.

`mxbench` works with any toolchain. The counts depend on the standard library: libstdc++ keeps
strings of up to 15 characters inside the string object and libc++ up to 22, so the same code
allocates a different number of times. Results are therefore compared only between two runs made
with the same toolchain.

`make bench-compare` guarantees that by building both refs with the toolchain at hand and running
them back to back. Results are not checked in, and CI does not run `mxbench`: it is a tool for
development.

Wall-clock time is also recorded, as the median of several repetitions, because it is the number
users feel. It is noisy, and the comparison marks it as such.

The bench set is chosen for variety of MusicXML elements. From the audit sidecars, a greedy
selection picks the wild file that adds the most elements and element-attribute pairs not yet
covered, and repeats until every element and attribute used in any wild file is covered. Today
that is 61 files, 28 MB in all. Two large files are added for size, and the generated score
stands in for the large orchestral scores in #624.

## Design

### Layout

```
src/private/mxbench/
  main.cpp               the command line: run, list
  AllocationCounter.h    the counting operator new/delete and the pugixml hooks
  AllocationCounter.cpp
  Steps.h                one function per step and operation
  Steps.cpp
  GeneratedScore.h       builds the generated ScoreData
  GeneratedScore.cpp
  bench-set.txt          the bench set, one data/-relative path per line (generated)
scripts/bench.py         compares two results files
audit/bench_set.py       selects the bench set (python3 -m audit bench-set)
```

`mxbench` is a CMake target behind a new option, `MX_BENCH` (off by default, requires `MX_API`).
It links `mx` and includes private headers, as `mxtest` does. The C++ rules in AGENTS.md apply; in
particular, file-local helpers are named, not put in anonymous namespaces.

### Counting allocations

`AllocationCounter.cpp` defines every replaceable global allocation function: `operator new` and
`operator new[]` in their plain, `std::nothrow_t`, `std::align_val_t` and nothrow-aligned forms,
and the matching `operator delete` and `operator delete[]` forms, sized and unsized.

Each allocation asks `std::malloc` for the requested size plus room for a small header, places the
block at the requested alignment after the header, records the requested size and the address
`malloc` returned in the header, and returns the block. Each deallocation reads both back, counts
the size as freed and passes the original address to `std::free`.

This makes live-byte accounting
work on every platform, including for unsized `delete` and over-aligned types, without depending
on `malloc_size`, `malloc_usable_size` or `aligned_alloc`. The counters record requested sizes,
so the header itself is not counted.

The counter keeps four values in relaxed atomics: allocation count, allocated bytes, live bytes,
and the high-water mark of live bytes. A scope object marks the start and end of a measurement:

```cpp
struct AllocationTotals
{
    std::uint64_t allocations;
    std::uint64_t allocatedBytes;
    std::uint64_t peakLiveBytes;     // high-water mark minus live bytes at start
    std::int64_t retainedBytes;      // live bytes at end minus live bytes at start
};

AllocationScope scope;   // resets the high-water mark to the current live bytes
runStep();
AllocationTotals totals = scope.finish();
```

pugixml allocates its tree with `malloc` through its own hooks, not with `operator new`. When the
XML backend is pugixml (the vendored `mxpugi` or a stock pugixml, both reachable through
`MX_XML_PUGI_NAMESPACE`), `mxbench` calls `set_memory_management_functions` once at startup with
functions that use the same header scheme and the same counters. With a custom backend those
allocations are not seen; the results file records `"xmlTreeCounted": false`, and the comparison
prints it.

### Repeatable numbers

Some allocations happen only the first time code runs: static initialization, iostream buffers,
locale setup. Each step therefore runs once uncounted before the counted run. The counted run is
the one whose numbers are reported. Timing runs follow, `--repeat N` times (default 5), and their
median is reported. Counted and timed runs are separate, so the counter's bookkeeping does not
distort the timing.

Every step gets a fresh copy of its input, made outside the measurement. For example, `api-write`
gets a `ScoreData` produced by `getScore` before the scope starts, and moves it into `fromScore`.

When a step fails (a load error, or a `fromScore` refusal), it is recorded as failed with its
error message, and the steps that need its output are recorded as skipped.

### The generated score

`GeneratedScore.cpp` builds a `ScoreData` with a fixed shape and no randomness: a given set of
parameters always produces the same score. It is meant to look like an orchestral score to the
code that processes it: many parts, one of them with two staves, notes in several voices, chords,
beams, ties, slurs, dynamics, tempo directions, lyrics in one part, and key and time signature
changes. The defaults are sized to produce about 60 MB of MusicXML, the size of the score in
#624; `--generate parts=P,measures=M` overrides them. In the results, the generated score is
named `generated:parts=P,measures=M`.

For the write steps, `mxbench` uses the generated `ScoreData` directly. For the read steps, it
first writes the generated score to text, uncounted, and reads that.

### Results file

```json
{
  "mxbench": 1,
  "git": { "commit": "7eef4d34", "dirty": false },
  "toolchain": { "compiler": "clang 17.0.0", "stdlib": "libc++", "buildType": "Release" },
  "xmlBackend": "vendored",
  "xmlTreeCounted": true,
  "repeat": 5,
  "results": [
    {
      "file": "logicpro/logic01a_homoSapiens.xml",
      "step": "api-read",
      "status": "ok",
      "allocations": 0,
      "allocatedBytes": 0,
      "peakLiveBytes": 0,
      "retainedBytes": 0,
      "medianNanoseconds": 0
    }
  ]
}
```

The compiler and standard library are taken from predefined macros (`__clang_version__`,
`__GNUC__`, `_LIBCPP_VERSION`, `__GLIBCXX__`) and the commit from the existing `gitSha` in
`mx/core/Version.h`.

### Comparing runs

`scripts/bench.py compare BEFORE.json AFTER.json` matches results by file and step and prints, for
each metric, the before value, the after value and the percent change. It refuses to compare
results whose toolchain or XML backend differ, unless given `--force`. It sorts by the largest
change in peak live bytes, and prints totals per step over all files. `--metric` picks what to
show, and `--file` and `--step` filter.

### Choosing the bench set

`python3 -m audit bench-set` reads the sidecars, taking each corpus file's path from where its
sidecar sits rather than from the path recorded inside it, keeps the wild files, and repeats a greedy step:
take the file that adds the most features (elements, and element-attribute pairs) not yet
covered, breaking ties toward the smaller file. It stops when every feature used in a wild file is
covered.

It then adds the two largest wild files, `logicpro/logic01a_homoSapiens.xml` (37 MB) and
`foundsuite/Berlioz_Le_Corsaire.xml` (19 MB), if the greedy step did not pick them, and writes
`src/private/mxbench/bench-set.txt` with a comment header saying how it was made. The synthetic
files are left out: they are a few hundred bytes each, so per-file overhead would dominate their
numbers, and the wild files already cover what real exports use.

The bench set is regenerated by hand with `make bench-set`. `make audit` does not touch it, so
adding a corpus file does not change what is measured.

### Make targets

| Target | What it does |
|---|---|
| `make bench` | Builds `mxbench` in Release under `build/bench/`, runs it on the bench set and the generated score, prints the table, and writes `build/bench/results.json`. |
| `make bench-compare BASE=<ref>` | Checks out `<ref>` into a git worktree under `build/bench/base-src/`, builds it under `build/bench/base/`, runs both builds on the current bench set, and prints the comparison. `BASE` defaults to `main`. |
| `make bench-set` | Regenerates `bench-set.txt`. |

All three honor `MX_TOOLCHAIN` like every other target, so they run in `mx-sdk` or natively.
`ARGS` is passed to `mxbench`, for example `ARGS="--file logicpro/logic01a_homoSapiens.xml
--repeat 1"`. `bench-compare` gives both builds the same bench set, the one in the working tree,
so a change to the set never shows up as a change in performance. The base ref has to contain
`mxbench`, so the first comparison possible is between the commit that adds it and a later one.

## Plan

1. The rig. `mxbench` with the allocation counter, the six steps and two operations, the
   results file, `scripts/bench.py compare`, `make bench` and `make bench-compare`, running on an
   initial bench set: the two large files plus a short hand-picked list.
2. Variety and scale. `python3 -m audit bench-set` and `make bench-set` replace the
   hand-picked list with the selected one; the generated score is added.
3. Instruction counts. Valgrind joins the `mx-sdk` image, and `make bench-instructions` runs
   `mxbench` under Callgrind, adding an `instructions` metric to the results.

Callgrind's client requests zero its counters before each counted step and dump them after it.
This works on any host through `mx-sdk`. Instruction counts do not depend on the machine's speed
or load, which makes them the repeatable stand-in for time.
