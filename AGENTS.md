# mx

Read @./README.md

`mx` is a MusicXML C++ library. The product surface is `mx::api`, a simplified and narrowed
interface of MusicXML backed by the strongly-typed `mx::core` model.

Quickstart: `make core-roundtrip-test` (fast corert gate) - `make fmt` (format) - `make help` (all
targets). Everything runs in the `mx-sdk` Docker image unless `MX_TOOLCHAIN=native`.

If a Markdown file has `llm-edit: false` or `llm_edit: false` in its frontmatter, it means the owner
does *not* want you to automatically edit prose. The owner will ask you if prose edits are desired.
You should, however, automatically fix stale code examples.

## Repository layout

```
mx/
  .claude/skills/                <- agent skills; every skill name starts with mx-
  Makefile                       <- top-level build driver
  cmake/                         <- CMake helpers and the backend-pugixml consumer project
  scripts/                       <- scripts the Makefile runs (vendoring, mxbench, output checks)
  Dockerfile                     <- mx-sdk image with toolchains and dev tools
  deslag.toml                    <- prose lint config; `make fmt-check` runs deslag
  data/                          <- MusicXML test corpus (large, see data/README.md)
  docs/ai/design/                <- design docs
  docs/musicxml-4.0-ed15c23.xsd  <- the current musicxml.xsd schema
  src/include/mx/api/            <- the public mx::api headers; mx's public interface
  src/private/mxpugi/            <- pugixml 1.16 in the mxpugi namespace, for the tests (generated)
  src/private/mx/xml/            <- the XML seam; text/ is the default, pugixml/ is optional
  src/private/mx/core/           <- mx::core's hand-written runtime
  src/private/mx/core/generated/ <- MusicXML XSD C++ typed model (generated, see gen/cpp)
  src/private/mx/api/            <- mx::api implementation
  src/private/mx/impl/           <- the api to core translation layer
  src/private/mx/utility/        <- helpers
  src/private/mx/examples/       <- api example programs
  src/private/mxtest/core/       <- mx::core unit tests (small)
  src/private/mxtest/corert/     <- core roundtrip test over the test corpus
  src/private/mxtest/import/     <- normalization shared by corert and api tests
  src/private/mxtest/api/        <- tests for the mx::api layer
  src/private/mxtest/impl/       <- tests for the mx::impl layer
  src/private/mxtest/file/       <- file-walking infrastructure for the mx::api tests
  src/private/cpul/              <- vendored Catch2 test runner
  gen/                           <- code generator system (see gen/README.md)
  gen/cpp/                       <- C++ target (the product): config.toml + templates
  gen/schema/                    <- JSON Schema target
  gen/test/                      <- toy Go and C targets that validate the generator
  audit/                         <- MusicXML feature-audit tool (see audit/README.md)
```

## Feature audit (`audit/`)

`make audit` inventories corpus feature usage (`*.features.xml` sidecars + `data/corpus.xml`,
checked in; the test suites skip them). See `audit/README.md`.

## Performance (`mxbench`)

`mxbench` (`src/private/mxbench/`, with `scripts/bench.py`) counts what each step of a read and a
write allocates, and times it. Allocation counts are the same on every run, so they show small
changes that time cannot. CI does not run it. Use it when a change is meant to make mx faster or
smaller, natively (`MX_TOOLCHAIN=native`):

1. `make bench` measures every step on the bench set and a generated orchestral score.
   `ARGS='--file <path> --no-generated'` narrows it to one file.
2. `make bench-heap STEP=<step> FILE=<path>` draws flame graphs of the step's allocations;
   `make bench-cpu` does the same for time.
3. `make bench-compare BASE=<ref>` builds both refs and prints what changed.

`make bench-test` checks the tool itself. `docs/ai/design/mxbench.md` explains the steps and the
numbers.

## Build system

The `Makefile` is the entrypoint for all build processes; it drives `cmake` and runs everything
inside the `mx-sdk` Docker image unless `MX_TOOLCHAIN=native` (see the README's Build section). Lean
on it and suggest improvements when it doesn't have what you need. Run `make help` for the target
list. Extend the `mx-sdk` image when new tools are needed. Without Docker, run
`MX_TOOLCHAIN=native make <target>`; `make doctor` reports which targets this machine can run.

## The corert (core roundtrip) test

Runs with `make core-roundtrip-test`. Deserializes and reserializes the test corpus with `mx::core`.
It compiles without `mx::impl`/`mx::api`, so you can iterate on `gen/cpp` and the generated core and
defer fixing the `mx::impl` integration until you are ready.

### Flow (same in all three languages)

1. **Discover** eligible `.xml`/`.musicxml` files under `data/` (excluding certain directories and
   marker files; see `data/README.md`). Files with a sibling `.invalid` marker are skipped as
   unparseable.
2. For each file: Load the XML into a DOM, make certain expected alterations, parse it with
   `mx::core`, serialize it back to XML, normalize the output, and compare the two DOMs.
3. Report pass/fail per file.

## Generator (`gen/`)

`gen/` is a Python code generator (`python3 -m gen`) that reads the MusicXML XSD and emits typed
serialization/deserialization libraries. See:
- `gen/AGENTS.md`: your entrypoint
- `gen/DESIGN.md`: how it was designed
- `gen/README.md`: human summary

What you need to know right now is that `gen/cpp` is where our MusicXML types are coming from. Run
`make gen-cpp` to regenerate the C++ types.

## C++ coding rules

Do not add new anonymous namespaces (`namespace { }`); many existing files still have them and they
are being retired as touched. Anonymous namespaces give internal linkage, which is correct for a
normal one-TU-per-file build but causes redefinition errors in unity builds (where multiple `.cpp`
files are compiled as a single translation unit). Use a named helper function or per-type name
instead:

- For file-local helper functions: name them after the type or file, e.g. `tokenIsNameChar`,
  `clampedTenths`.
- For file-local constants (arrays, string_views): use a per-type prefix, e.g. `kYesNoWire`,
  `kSmuflAccidentalGlyphNamePrefix`.
- In code generator templates (`gen/cpp/templates/`): use `{{ident}}` to make names unique, e.g.
  `k{{ident}}Wire`, `isNameChar{{ident}}`.

Unity builds can be tested with CMake's built-in support; contributors do not need to change
`CMakeLists.txt`. To verify, configure with:

```
cmake -S . -B build/unity -DCMAKE_UNITY_BUILD=ON -DCMAKE_UNITY_BUILD_BATCH_SIZE=0
cmake --build build/unity --target mx
```

`BATCH_SIZE=0` puts all files in a target into one translation unit, which is the strictest test.

## Building core elements in `mx::impl`

A core element keeps its members in one block of memory (see the top of
`src/private/mx/core/Pack.h`). The writers in `mx::impl` build a score in the arena of one
`core::PackContext`, which `ScoreWriter::buildScore` returns with the score. When you write or
change a writer:

- Construct every core element with the context: `core::Note note{myPackContext};`. An element
  built without it still works, but its blocks come from the allocator one by one, and they are
  copied out of the arena again later. No test fails when you forget it. Only the allocation counts
  of `make bench` show it.
- An element that was moved from is empty and has lost its context. To use the variable again,
  assign a new element built with the context to it.
- A setter on a packed element opens it, which moves all of its members. A reference, an `OptRef`
  or a span taken from it before the setter is not valid after it. A new element and a copy are not
  packed. What a parser returns is packed, and so is an element that was moved out of another one.
- Core headers declare the classes of their members and do not include their headers. To use a
  member's value, such as `note.stem()->defaultY()`, include the header of its class (`Stem.h`).
  The headers that still include are those of choices that are not flattened, `Document.h` and the
  union types, because they need the size of what they hold.
- `Note::choice()` and `Note::editorialVoice()` return read-only views of groups that the note
  keeps in its own block (`flatten-types` in `gen/cpp/config.toml`). Build such a group with the
  context and set it once. To change one that is set, copy it out with
  `core::EditorialVoiceGroup{note.editorialVoice()}`, change the copy and set it back.

## mx::api conventions (presence/absence)

`mx::api` is the public product surface: plain-old-data structs that make MusicXML easier to use
than the strongly-typed `mx::core` model. No core type may appear in a public api header.

- New fields that can be absent: use `std::optional<T>` (values and sub-structs alike). Precedent:
  `NoteData::tieLetRing`, `PartData::transposition`, `MeasureData::partSymbol`.
- Exception, enums: an absent-able enum gets an `unspecified` enumerator as its first value and
  default, never `std::optional<SomeEnum>`. This includes the ternary
  `Bool { unspecified, yes, no }` in `ApiCommon.h`; use it, never `std::optional<bool>`.
- Do not mass-migrate existing `bool is...Specified` / `has...` flags or `-1` sentinels; they are
  legacy (issue #249). Migrations are separate, deliberate breaking changes.
- Every new field needs a default value and a matching `MXAPI_EQUALS_MEMBER(field)` line
  (`MXAPI_DOUBLES_EQUALS_MEMBER` for doubles) in the type's equality block. A missed line silently
  drops the field from equality and round-trip checks.

### Design doctrine

Before designing or changing anything in `mx::api`, read the `mx-api-doctrine` skill
(`.claude/skills/mx-api-doctrine/SKILL.md`): the seven design principles, the failure model (no UB,
no exceptions, `Result` quarantined), choice types, and comment rules.

The MusicXML `<level>` element (not to be confused with the spanner numbering level attributes) is
oddly named and hard for users to understand. If you are working on `level` or `editorial`
`./docs/level-element-explained.md` is a good read.

## Quality gates

Run `make fmt` to format. `make fmt-check` is the formatting and prose gate: it runs clang-format
and `deslag check` (which reads `deslag.toml`), and it does not build or run tests. Fix what deslag
reports by its advice; only the owner changes its limits or adds an `allow` entry.

Run `make core-roundtrip-test` for corert (especially `mx/core` work) before pushing core work.
`make api-test` runs the api/impl suite + examples; `make api-roundtrip` and the gen/audit gates run
separately. `make test-all` runs every C++ suite at once (core roundtrip + unit + api-test +
api-roundtrip + api-wellformed), the deep gate CI runs on Linux (see `make help` / CI).

`make api-wellformed` writes every corpus file and checks the output with a strict XML parser.
`WriteBytesTest.cpp` checks the exact bytes that mx writes. When a test only asks whether an element
was written, use `WrittenXml.h`, which does not depend on the layout.

Adding/removing a `data/` file: bump the expected count in `CoreRoundtripTest.cpp`, run `make audit`
(regenerates `corpus.xml` + `*.features.xml`), confirm round-trip via `make core-roundtrip-test`.

`ApiLoadSmokeTest` proves a file imports without crashing, not that the data is correct. The
read->write->read gate (`make api-roundtrip` / `roundtrip-baseline.txt`) is the correctness check;
add a fixture there to defend a feature.

Normalization that only the api round-trip harness uses, such as accepting another order of
`<notations>` children, lives in `src/private/mxtest/apiroundtrip/`. The core round-trip does not
use it.

The storage of core elements (`src/private/mx/core/Pack.h`) manages memory by hand. When you change
it, run `make core-unit-sanitize`, which runs the core unit tests under AddressSanitizer and
UndefinedBehaviorSanitizer.

`make wasm-test` builds `mx::api` for Emscripten and runs the examples and a few tests under Node:
CI's check that mx still compiles and works client-side in a browser (a consumer, denigma, depends
on this; issue #386). `make symbol-check` fails when the default build of mx has a symbol of pugixml
in it. `make backend-pugixml-test` runs the core suites on an mx that reads and writes through a
stock pugixml (`MX_XML_BACKEND=pugixml`). See `docs/ai/design/xml-backend.md`.

A scheduled workflow fuzzes the XML reader and opens an issue when a document fails. The issue has
the command to replay it. See "The fuzzer" in `docs/ai/design/xml-backend.md`.

Look at what will run in CI `.github/workflows/ci.yaml` and anticipate issues there when coding
locally. Code coverage is not part of the normal CI run; trigger it on demand with a `/coverage`
comment on a PR or the Coverage workflow's "Run workflow" button
(`.github/workflows/coverage.yaml`).

## Key files to understand

| File                                              | What it is                                                                                        |
|---------------------------------------------------|---------------------------------------------------------------------------------------------------|
| `src/include/mx/api/MusicXml.h`                   | The public API entry point: fromFile, fromStream, fromScore, getScore, intoScore, clone, writeTo* |
| `src/include/mx/api/ScoreData.h`                  | The primary api data model (ScoreData, PartData, MeasureData, ...)                                |
| `src/private/mx/api/MusicXml.cpp`                 | API implementation: error channel, parse/serialize orchestration                                  |
| `src/private/mx/impl/ScoreReader.cpp`             | Translates mx::core -> mx::api ScoreData                                                          |
| `src/private/mx/impl/ScoreWriter.cpp`             | Translates mx::api ScoreData -> mx::core                                                          |
| `src/private/mx/impl/NoteReader.cpp`              | Core -> api note translation (one of the largest impl files)                                      |
| `src/private/mx/impl/NoteWriter.cpp`              | Api -> core note translation                                                                      |
| `src/private/mx/core/generated/Document.h`        | The core document model (parse, serialize, Document class)                                        |
| `src/private/mxtest/corert/CoreRoundtripImpl.cpp` | The corert test runner (discover, parse, serialize, compare)                                      |
| `src/private/mxtest/corert/Compare.cpp`           | DOM normalization and comparison engine used by corert and api tests                              |

## Git Authorship

The git commit Author and Committer fields are for the user's information, not yours. No
Co-Authored-By either.

Correct:

```text
Author: The User <the.user@gmail.com>
Date:   Sat Jun 20 10:31:06 2026 +0000

    Blah
```

Incorrect:

```text
Author: Claude <noreply@anthropic.com>
Date:   Sat Jun 20 10:31:06 2026 +0000

    Blah

    Co-Authored-By: Claude Opus 4.8 (1M context) <noreply@anthropic.com>
    Claude-Session: https://claude.ai/code/session_01S42a2LXrZb5GUk9cY7Hdru
```
