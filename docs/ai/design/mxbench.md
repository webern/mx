# Measuring mx's performance (`mxbench`)

Motivating issue: webern/mx#624.

## Background

mx turns MusicXML text into a typed model and back. A read goes through four representations, and
a write goes back through them in reverse:

```
MusicXML text  <->  XML tree (pugixml)  <->  mx::core::Document  <->  mx::api::ScoreData
```

The project's tests (the core and api round trips) check correctness; none measure cost.

The corpus under `data/` holds 459 real-world files ("wild" in the audit's terms) and 395 small
synthetic ones. The feature audit (`audit/`) records which elements and attributes each file uses,
in a `*.features.xml` sidecar next to it.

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
  way. For a read this is roughly the size of the loaded document. It is negative when a step
  frees more than it keeps, as a write does when it consumes the `ScoreData` moved into it.
- Bench set: the corpus files `mxbench` runs on.
- Generated score: a large `ScoreData` that `mxbench` builds in code, so that large-score
  behavior can be measured without checking in a large file.
- Run: one invocation of `mxbench`, which writes one results file.
- Toolchain: the compiler and C++ standard library a build uses. In the `mx-sdk` image this is
  GCC 14 with libstdc++; a native macOS build uses Clang with libc++.
- Instruction count: how many machine instructions the program executed in user mode during a
  step. Unlike time, it barely depends on what else the machine is doing.
- Profile: a record of where, by call stack, a program spent its time or made its allocations.
- Flame graph: a picture of a profile. Each box is a function, its width is that function's share
  of the total, and the boxes above it are the functions it called.
- Folded stacks: the plain-text profile format flame graph tools read, one line per distinct call
  stack, with the frames separated by semicolons and followed by a count.

## Problem

Issue #624 showed why performance matters: writing a large orchestral score needed about 2.9 GB
at its peak, which fails in a WebAssembly build limited to 2 GB. The fixes for it (#627, #628)
were measured with a throwaway program that read the process's peak memory (`ru_maxrss`), by
hand. That has three weaknesses:

1. It is not repeatable. Peak resident memory moves by tens of megabytes between runs, and time
   moves more, so a change that saves 2% is lost in noise.
2. It sees only the whole process, not which step the memory went to.
3. It is ad hoc. Ideas that are cheap to try, such as interning strings in `mx::core`, need a
   before and after that costs one command.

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

The last two rows are the operations users run; their peak is the one a memory limit sees. An
operation is not the sum of its steps: `read` and `write` also do the work the public calls do
around the steps, such as checking ids and stamping the version, and they destroy the `MusicXml`
they pass through before they end.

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

`make bench-compare` builds both refs with the toolchain at hand. Results are not checked in, and
CI does not run `mxbench`: it is a tool for development.

Wall-clock time is also recorded, as the median of several repetitions, because it is the number
users feel. It is noisy, and the comparison marks it as such. Where the processor's counters can
be read, `mxbench` also records each step's instruction count, the repeatable stand-in for time.

Everything above runs natively, with no Docker: it needs the compiler, CMake and Python that any
mx build already needs. The `mx-sdk` image is a convenience for matching CI's toolchain, not a
requirement.

The numbers say which step is expensive and whether a change helped, but not which functions are
responsible. For that, `mxbench` also serves as the program a profiler runs. Given one step and
one file, it repeats just that step many times, so a profile shows only that step:

```
$ make bench-heap STEP=core-read FILE=logicpro/logic01a_homoSapiens.xml
wrote build/bench/profile/heap-count.folded and heap-count.svg
wrote build/bench/profile/heap-bytes.folded and heap-bytes.svg
```

`make bench-heap` draws flame graphs of allocations, weighted by count and by bytes. `mxbench`
records the call stacks itself, in its counting `operator new`, so this works the same on every
platform. `make bench-cpu` draws a flame graph of time, using the sampling profiler the platform
has: `samply` on macOS, `perf` on Linux.

Work on an optimization goes in a loop:

1. `make bench` finds the expensive step.
2. `make bench-heap` or `make bench-cpu` finds the functions that make it expensive.
3. The code changes.
4. `make bench-compare` confirms that the step improved and that no other step got worse.

The bench set is chosen for variety of MusicXML elements. From the audit sidecars, a greedy
selection picks the wild file that adds the most elements and element-attribute pairs not yet
covered, and repeats until every element and attribute used in any wild file is covered. Today
that is 61 files. The two largest wild files are in the set for size whether or not the selection
picks them, which makes 62 files and 48 MB in all. The generated score stands in for the large
orchestral scores in #624.

## Design

### Layout

```
src/private/mxbench/
  main.cpp               the command line: run, profile, list, selftest
  AllocationCounter.*    the counting operator new/delete and the pugixml hooks
  AllocationStacks.*     records allocation call stacks and writes folded stacks
  InstructionCounter.*   reads the processor's instruction counter (Linux, macOS)
  Steps.*                one function per step and operation
  Profile.*              the profiling mode's loop
  Json.*                 writes the results file's strings and numbers
  Callgrind.h            Callgrind's client requests, or nothing without Valgrind's header
  SelfTest.*             checks of the counter, the steps and the stacks against exact values
  GeneratedScore.*       builds the generated ScoreData
  bench-set.txt          the bench set, one data/-relative path per line (generated)
scripts/bench.py         compares results files; draws flame graphs from folded stacks
audit/bench_set.py       selects the bench set (python3 -m audit bench-set)
```

`mxbench` is a CMake target behind `MX_BENCH` (off by default). It links `mx`, as `mxtest` does.

### Counting allocations

`AllocationCounter.cpp` defines every replaceable global `operator new` and `operator delete`
form: array, nothrow, aligned, sized and unsized.

Each allocation asks `std::malloc` for the requested size plus room for a small header, places the
block at the requested alignment after the header, records the requested size and the address
`malloc` returned in the header, and returns the block. Each deallocation reads both back, counts
the size as freed and passes the original address to `std::free`.

This makes live-byte accounting work on every platform, including for unsized `delete` and
over-aligned types, without `malloc_size` or `malloc_usable_size`. The header is not counted.

The counter keeps allocation count, allocated bytes, live bytes and the high-water mark of live
bytes in relaxed atomics. An `AllocationScope` resets the high-water mark when it starts and
returns the four totals, relative to its start, when it finishes.

pugixml allocates with `malloc` through its hooks, not with `operator new`. When the backend is
pugixml (vendored or stock, through `MX_XML_PUGI_NAMESPACE`), `mxbench` points
`set_memory_management_functions` at the same counters. With a custom backend the results file
records `"xmlTreeCounted": false`.

### Repeatable numbers

Some allocations happen only the first time code runs, such as static initialization and locale
setup, so each step runs once uncounted before the counted run. Timing runs follow, `--repeat N`
times (default 5), and their median is reported.

Every step gets a fresh copy of its input, made outside the measurement. For example, `api-write`
gets a `ScoreData` produced by `getScore` before the scope starts, and moves it into `fromScore`.

A failed step is recorded with its error, and the steps that need its output as skipped. The run
still prints its table and writes its results file, then exits with status 3, so a file that
stops loading is noticed.

### The generated score

`GeneratedScore.cpp` builds a `ScoreData` deterministically from its parameters. It looks like an
orchestral score to the code that processes it: many parts, harp and piano with two staves, notes
in several voices, chords, beams, ties, slurs, dynamics, tempo directions, lyrics in one part, and
key and time signature changes.

It takes its variation from a small random number generator of
its own, so that the score is the same with every standard library. The defaults, 33 parts and
1200 measures, produce about 60 MB of MusicXML, the size of the score in #624;
`--generate parts=P,measures=M` overrides them, and `--no-generated` leaves the score out. In the results, the generated score is
named `generated:parts=P,measures=M`.

The write steps use the generated `ScoreData` directly; the read steps read it after an
uncounted write.

### Results file

A run writes one JSON file: a header with the commit (from `gitSha` in `mx/core/Version.h`), the
toolchain (from `__clang_version__`, `__GNUC__`, `_LIBCPP_VERSION`, `__GLIBCXX__`), the build
type, the XML backend, `xmlTreeCounted`, `instructionsCounted` and `repeat`, then one record per
file and step with its status and the six metrics. A metric that was not measured is `null`.
`--commit SHA` sets the recorded commit where the build cannot ask git, as in `mx-sdk`.

### Comparing runs

`scripts/bench.py compare BEFORE.json AFTER.json` matches results by file and step, prints each
metric's change sorted by peak live bytes, and totals each step. It refuses results whose
toolchain, build type or XML backend differ, unless given `--force`. Records that failed or are
missing on one side are listed apart from the comparison.

### Choosing the bench set

`python3 -m audit bench-set` runs the greedy selection over the wild files' sidecars, breaking
ties toward the smaller file. It takes each file's path from where its sidecar sits, not from the
path recorded inside it.

It then adds the two largest wild files, `logicpro/logic01a_homoSapiens.xml` (19 MB) and
`foundsuite/Berlioz_Le_Corsaire.xml` (10 MB), unless the selection already picked them, and
writes `bench-set.txt`. A file that mx cannot read is kept out through the `EXCLUDED` table in
`audit/bench_set.py`. The synthetic files are
left out: they are a few hundred bytes each, so per-file overhead would dominate their numbers.

Only `make bench-set` regenerates the bench set; `make audit` does not touch it.

### Profiling mode

`mxbench profile --step S --file F --loop N` prepares the step's input once, then runs the step N
times (default 50), so one step dominates what a profiler sees. A step that consumes its input
gets a fresh copy before each run. Fifty copies of a large score made ahead of the loop would not
fit in memory, so the copies are made between runs, and the program prints what share of the
loop's time they took. `--file` also accepts a generated score's name.

With `--alloc-stacks`, the counting `operator new` also captures each allocation's call stack with
`backtrace()` (macOS and glibc) and adds its count and bytes to a table keyed by stack. The table
uses `std::malloc`, and a thread-local flag keeps the hook from recording it.

At exit the stacks are symbolized with `dladdr` and `abi::__cxa_demangle`, and written as two
folded-stacks files, one weighted by count and one by bytes, with the counter's frames and those
below `main` trimmed. Counts are the same on every run, so `make bench-heap` loops once.

Profiles use a separate `RelWithDebInfo` build with `-fno-omit-frame-pointer`. On Linux `dladdr`
sees only exported functions, so `mxbench` names the frames inside its own executable from the
executable's full symbol table, which it reads from `/proc/self/exe`. `dladdr` remains for shared
libraries and for a stripped binary, where a function it cannot name appears as its module and
offset.

Inlined functions appear as their callers, as they run in the build users run. The copies of a
function that GCC makes when it specializes one are counted as that function, and a template's
name is written without its return type, so the box in the flame graph starts with the name.

Flame graphs are drawn by `scripts/bench.py flame IN.folded OUT.svg`, a small self-contained
renderer, so no tool needs to be installed. The folded files also open in speedscope.

`make bench-cpu` runs the same profiling mode, without `--alloc-stacks`, under a sampling
profiler:

| Platform | Profiler | Output |
|---|---|---|
| macOS | `samply record` | saves the profile and opens it in the Firefox Profiler, which draws the flame graph |
| Linux | `perf record -g` | `perf script --no-inline` output folded by `scripts/bench.py`, then drawn as an SVG |

If the profiler is missing, the target prints how to install it. `perf` needs
`kernel.perf_event_paranoid` at 2 or lower, or `SUDO=1`, and the `mx-sdk` image does not carry it,
so `make bench-cpu` is meant to run natively; `make bench-heap` runs anywhere.

A CPU profile finds hot functions; it does not measure a change. `make bench-compare` does.

### Make targets

| Target | What it does |
|---|---|
| `make bench` | Builds `mxbench` in Release under `build/bench/`, runs it on the bench set and the generated score, prints the table, and writes `build/bench/results.json`. |
| `make bench-compare BASE=<ref>` | Builds `<ref>` (default `main`) from a worktree under `build/bench/base-src/`, runs both builds, and prints the comparison. |
| `make bench-set` | Regenerates `bench-set.txt`. |
| `make bench-heap STEP= FILE=` | Runs `mxbench profile --alloc-stacks` and draws the flame graphs under `build/bench/profile/`. |
| `make bench-cpu STEP= FILE=` | Runs `mxbench profile` under `samply` or `perf`. |
| `make bench-instructions FILE= [STEP=]` | Runs `mxbench` on one file under Callgrind and writes each step's counts under `build/bench/profile/callgrind/`. |
| `make bench-test` | Runs `mxbench selftest` and the Python tests of `scripts/bench.py`. |

All of them honor `MX_TOOLCHAIN`, so they run natively or in `mx-sdk`, and pass `ARGS` to
`mxbench`. `bench-compare` gives both builds the working tree's bench set, so a change to the set
never shows up as a change in performance. The base ref has to contain `mxbench`. In `mx-sdk`,
where git cannot follow a worktree, the base is built from a `git archive` of the ref.

### Counting instructions

Instructions are counted two ways. The first reads the processor's hardware counter of retired
instructions around each counted step, natively:

| Platform | Interface | Needs |
|---|---|---|
| Linux | `perf_event_open` with `PERF_COUNT_HW_INSTRUCTIONS`, user mode only | `kernel.perf_event_paranoid` at 2 or lower, or root; a hardware counter, which many virtual machines hide |
| macOS | the `kperf` framework (`kpc_get_thread_counters`), loaded with `dlopen` | root |

Docker's default seccomp profile refuses `perf_event_open`, so instructions are counted in native
runs only, and `SUDO=1` is refused with `MX_TOOLCHAIN=docker`. A read that the kernel could not
complete is recorded as `null`, not as zero. On an Intel processor with two kinds of core that
can happen when the thread moves between them; `taskset` avoids it. On macOS the event is looked up by name in the system's event database and placed on a
configurable counter, because only those can be limited to user mode.

`kperf` is a private Apple framework, the same one Instruments uses for its CPU Counters. Apple does
not publish a header for it, so `InstructionCounter.cpp` declares the few functions it calls and loads them
at run time. If the framework, a function or the permission is missing, the run carries on
without the metric, the results file records `"instructionsCounted": false`, and `mxbench` prints
why. Counting takes the counters for the whole machine while it runs, so `mxbench` hands them
back when it exits, including when it is interrupted. `make bench` passes `--instructions` and runs `mxbench` with `sudo` when `SUDO=1` is given.

Hardware counts are repeatable to within a small fraction of a percent, not exactly: interrupts and
page faults add a little. They also depend on the instruction set, so, like allocation counts,
they are compared only between runs on the same platform and toolchain.

The second way is Callgrind, which simulates the processor and counts every instruction exactly,
per function. Its client requests zero the counts before each counted step and dump them after it
as a numbered part labelled with the file and step.

`make bench-instructions` takes one file,
because Callgrind is some fifty times slower than a plain run. It prints each part's total, writes
a `callgrind_annotate` summary next to it, and the parts open in KCachegrind or QCachegrind as a
call graph with exact costs. Valgrind does
not run on recent macOS, so `make bench-instructions` runs natively on Linux with Valgrind
installed and through `mx-sdk` everywhere else. On a Mac it is the one part of `mxbench` that
needs Docker; the hardware counts cover the same need natively, with less detail.

## Plan

1. The rig. `mxbench` with the allocation counter, the six steps and two operations, the
   results file, `scripts/bench.py compare`, `make bench` and `make bench-compare`, running on an
   initial bench set: the two large files plus a short hand-picked list.
2. Variety and scale. `python3 -m audit bench-set` and `make bench-set` replace the
   hand-picked list with the selected one; the generated score is added.
3. Profiles. `mxbench profile`, allocation stacks, `scripts/bench.py flame`, `make bench-heap`
   and `make bench-cpu`.
4. Hardware instruction counts. `InstructionCounter`, `--instructions` and the
   `instructions` metric in results and comparisons, on Linux and macOS.
5. Callgrind. Valgrind joins the `mx-sdk` image, and `make bench-instructions` runs `mxbench`
   under Callgrind and keeps its per-function output.
