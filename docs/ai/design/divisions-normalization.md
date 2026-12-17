# Divisions in the api round trip

Tracking issues: webern/mx#586 (the comparison), webern/mx#590 (an example of the bugs it must
expose).

## Background

MusicXML measures time in divisions: `<divisions>` in `<attributes>` says how many divisions make a
quarter note, and every duration after it is counted in those units. There is no score-wide value.
Each part declares its own, and a part may change it partway through.

`mx::api` has one clock for the whole score, `ScoreData::ticksPerQuarter`. The reader sets it to the
least common multiple of every `<divisions>` value in every part and measure, each rounded to an
integer, falling back to the largest value when the multiple does not fit an `int`
(`findMaxDivisionsPerQuarter` in `src/private/mx/impl/ScoreReader.cpp`). Each duration is converted
to that clock with `Cursor::convertDurationToGlobalTickScale` (`src/private/mx/impl/Cursor.cpp`).
The writer emits the one value in the first measure of every part
(`src/private/mx/impl/MeasureWriter.cpp`) and writes every length in those ticks.

The api round trip (`make api-roundtrip`) reads each baseline corpus file through `mx::api`, writes
it back, and compares the two documents element by element. Before comparing, the harness brings the
source into the shape the api writes wherever the difference does not change the music (see
`docs/ai/design/notations-order.md` for a precedent). The core round trip is strict and is not part
of this design.

### Glossary

- Divisions in effect (D): the `<divisions>` value that applies at a point in a part, which is the
  last one declared before it in document order.
- Score scale (S): the one divisions value the harness converts a whole score to.
- Length: a value the schema types as `divisions` or `positive-divisions` that counts time, such as
  `<duration>` or `<offset>`.
- Declaration: a value typed `divisions` that states divisions per quarter rather than a length:
  the `divisions` attribute of `<sound>` and `<barline>`.
- Factor: S / D for a part at a point.
- Expected side, actual side: the source document and the document `mx::api` wrote.

## Problem

A score whose parts use different divisions comes back with one value everywhere and every length
rescaled. The music is the same, but the text differs, so the strict comparison fails. In the corpus
(853 eligible files), 20 files declare different divisions in different parts and 3 change
divisions within a part; one file does both, so 22 files are affected. The comparison
fails each of them on `<divisions>` and `<duration>` alone.

The fix cannot be a relaxed comparison. A bug in the harness must not hide a bug in the product. One
example is a reader that copies a `<direction>` or `<harmony>` `<offset>` as written, in the part's
divisions, instead of converting it to the score clock (#590). A normalization that borrowed the
reader's conversion, or that skipped offsets, would make that kind of bug invisible.

## Solution

Before comparing, the harness converts the expected side to the score scale, the way a careful
person would by hand: compute S, walk each part tracking D, multiply every length by S / D, and set
every `<divisions>` to S. The written side is never touched, and the harness does not use `mx::impl`
code.

```xml
<!-- source, part P1, D = 8, S = 24 -->      <!-- expected side after the rescale -->
<divisions>8</divisions>                     <divisions>24</divisions>
<direction>...<offset>4</offset>             <direction>...<offset>12</offset>
<note>...<duration>8</duration>              <note>...<duration>24</duration>
```

A written side that keeps `<offset>4</offset>` there fails at the offset, so the comparison reports
an offset that mx did not convert.

The rescale is all or nothing per document, and exact only. If any step would need rounding or
guessing, the harness leaves the expected side exactly as it was, and the comparison reports the
difference.

The set of lengths comes from the MusicXML XSD. The harness keeps the list in code and a unit test
derives the same set from `docs/musicxml-4.0-ed15c23.xsd`, so an item the list misses is a test
failure. The set:

| Item                        | Owner elements                          | Kind        |
|-----------------------------|-----------------------------------------|-------------|
| `<divisions>`               | `<attributes>`                          | scale       |
| `<duration>`                | `<note>`, `<backup>`, `<forward>`, `<figured-bass>` | length |
| `<offset>`                  | `<direction>`, `<harmony>`, `<sound>`, `<listening>` | length |
| `make-time` attribute       | `<grace>`                               | length      |
| `attack`, `release` attrs   | `<note>`                                | length      |
| `offset` attribute          | `<release>` (in `<bend>`)               | length      |
| `bezier-offset`, `bezier-offset2` | `<slur>`, `<tied>`                | length      |
| `divisions` attribute       | `<sound>`, `<barline>`                  | declaration |

Nothing else in the schema derives from `divisions`: `positive-divisions` restricts it, and the
complex type `offset` extends it.

## Design

The code is `normalizeDivisions(mxpugi::xml_node scoreRoot)` in
`src/private/mxtest/apiroundtrip/Divisions.cpp`, namespace `mxtest::apiroundtrip`, with the field
list in the same file and exposed to tests.

### The score scale

S is the least common multiple of every `<divisions>` value in the document, in every part and
measure. That is the smallest value at which any whole-number length in any part stays whole, which
is what MusicXML needs, and it is also what the reader computes when it is exact. The harness
declines (leaves the document alone) when:

- any `<divisions>` is not a positive integer. The reader rounds a decimal such as 2.5 to an
  integer, which moves notes in time; the harness does not copy that approximation, so the file
  fails the comparison and the rounding stays visible. The corpus has zero decimal `<divisions>`.
- S exceeds the `int` range. The reader then falls back to the largest value and rounds lengths in
  the other parts, which again is an approximation the comparison should report. The corpus has zero
  such files.

A document without any `<divisions>`, or where every D equals S, is left alone, which
covers most of the corpus.

### The walk

Each part is walked in document order with its own D, starting unknown. A `<divisions>` sets D, even
mid-measure. For `score-partwise` that is each `<part>` in turn; for `score-timewise` it is each
`<measure>` in turn, with D kept per part `id` across measures (timewise sources round-trip as
timewise; no timewise corpus file mixes divisions).

- A length is multiplied by S / D using exact decimal arithmetic. The result must be an integer
  that fits an `int`, since api ticks are `int`; otherwise the harness declines. A source length
  that is a decimal, such as a duration of 1.5 at D = 2 with S = 4, becomes the integer 3 and is
  accepted.
- A length in a part whose D equals S is left as written and not checked.
- A length before the part's first `<divisions>` has an unknown D. MusicXML does not define it, so
  the harness declines. (The reader assumes S; copying that would hide a product guess.)
- A declaration equal to D becomes S. A declaration that differs from D means something the harness
  cannot convert, so it declines. The corpus has 4 such attributes, all in synthetic files with
  uniform divisions.
- Negative lengths, allowed for offsets, `attack` and `release`, scale the same way.

Every change is computed first and applied only when the whole document passes, so a decline leaves
the expected side identical to the source.

### Later `<divisions>`

After the rescale every `<divisions>` holds S. The first one in each part stays, matching what the
writer emits. Every later one restates the value in effect and is redundant, and the writer
never writes one, so the harness removes it, then removes an `<attributes>` that is left
without children or attributes. Without the removal, a file that changes divisions within a part
cannot pass. The corpus has 3 (`lysuite/ly03c_Rhythm_DivisionChange.xml` 1, 8, 38;
`logicpro/logic01a_homoSapiens.xml` 10, 20; `foundsuite/Schubert_der_Mueller.xml` 480, 16).

The removal runs only in a document that gets rescaled. A document with uniform divisions is left
alone, so a later `<divisions>` that restates the same value stays, and the comparison reports it
(`lysuite/ly46e_PickupMeasure_SecondVoiceStartsLater.xml` and `foundsuite/Yeah.xml`). That
difference is outside this design.

This removal applies only on the expected side. The comparison reports a stray `<divisions>` from
the writer as a difference.

### Why the list is checked, not generated

The XSD gives the type of each item, but not its meaning: the `divisions` attributes of `<sound>`
and `<barline>` are typed like lengths and are declarations. Each entry needs that human decision,
so the list lives in code with its kind. The test makes the list complete:

- It parses the XSD with `mxpugi`, found through `MX_REPO_ROOT_PATH` from
  `mxtest/file/PathRoot.h`, which CMake generates at configure time.
- It collects the simple types derived by restriction from `divisions`, and the complex types whose
  simple content extends or restricts one of them.
- It collects every element and attribute of those types and resolves each to its owner elements by
  following named complex types, groups and attribute groups to the elements that use them.
- It asserts that this set of (owner, item) pairs equals the list, in both directions.

A new schema version that adds a divisions-typed item fails the test until someone adds the entry
and decides its kind. Generating the list would need a new generator target for one small table and
would need the kinds supplied by hand either way.

### Order in the harness

In `runRoundtrip` (`src/private/mxtest/api/CorpusRoundtripMain.cpp`) the rescale runs right after
`normalizeForComparison` and `fixer.applyToExpected` on the expected side, before every other
expected-side step.

- After normalization, because whitespace is gone and text values parse cleanly. The decimal-zero
  and comma rules do not touch these fields, and the comparison compares numbers by value.
- After the fixups, because a fixup changes the source into what mx reads, and the rescale must
  start from that.
- Before the alignments that read time, such as `alignMovablePlacement`, which computes
  positions from durations and offsets, and `alignNotationsChildOrder`, which matches children by
  content. Both need the two sides on one scale.

`dumpDocuments` applies it at the same point, so `--dump` output and the failure classifier see what
the comparison sees.

## Tests

The tests live in `src/private/mxtest/api/DivisionsCompareTest.cpp` and run in `mxtest`. Most pair a
small hand-written source with a hand-written written side, run `normalizeDivisions` on the source,
and call `compareElements`. They do not use the product, so a product bug cannot change their
result.

- Unconverted offset (#590), direction: parts with D = 8 and D = 24 (S = 24), an `<offset>` of 4 in
  the first part. A written side that converts every duration but keeps `<offset>4</offset>` fails
  at that offset; one with `<offset>12</offset>` passes.
- The same pair for a `<harmony>` offset, a `<sound>` offset and a `<listening>` offset.
- Every other length in the table, rescaled once.
- A part where D equals S stays identical to the source.
- Mid-part change: D goes 1 then 8; durations before the change are multiplied by 8, those after
  are kept, the later `<divisions>` is removed with the `<attributes>` it leaves empty, and an
  `<attributes>` that also holds a `<key>` keeps the key.
- Declines leave the source identical: a decimal `<divisions>`, an S beyond `int`, a length before
  the first `<divisions>`, a declaration that differs from D.
- Timewise: two parts with different divisions across two measures.
- The XSD completeness test described above.

One test uses the product. It reads a two-part score with a harmony offset in the part whose
divisions differ, writes it through `mx::api`, normalizes the source, and asserts that the
comparison passes. That holds only when mx converts the offset to the score's ticks.

### Corpus

In the 22 affected files the rescale removes the `<divisions>` and `<duration>` differences. A file
passes when every length converts exactly and the api keeps everything else in it. Two kinds pass:

- Parts that differ only in divisions, such as `lysuite/ly71e_TabStaves.xml` (divisions 1 and 2).
- A part that changes divisions partway through, such as `lysuite/ly03c_Rhythm_DivisionChange.xml`,
  because every length converts to S and the later `<divisions>` are removed.

A file with a direction offset in a part whose D differs from S passes only when mx converts that
offset (#590). Seven files have such offsets:
`mjbsuite/FreezingSmall.xml` (35 offsets), `mjbsuite/freezing.xml` (216),
`mjbsuite/freezing.old.xml` (216), `mjbsuite/krz_v40.xml` (64), `recsuite/ActorPreludeSample.xml`
(201), `recsuite/DebuMandSample.xml` (12) and `recsuite/MozartTrio.xml` (3). No corpus file has a
harmony, sound or listening offset in such a part, so those cases are covered by the unit tests
only.

## Plan

1. One PR: this doc, `src/private/mxtest/apiroundtrip/Divisions.cpp` and its header, the unit
   tests, the two calls in `CorpusRoundtripMain.cpp`, CMake entries for `mxtest` and
   `mxtest-api-roundtrip`, and baseline entries for the corpus files that pass.
2. The #590 fix: mx converts direction and harmony offsets to the score's ticks on read, the
   product test asserts a pass, and the files that then pass join the baseline.

Recording per-part divisions in the api, and any other product change, is outside this design.
