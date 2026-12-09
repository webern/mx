# Systems in `mx::api`

## Background

A system is one line of music across the page: the staves read at the same time, top to bottom.
MusicXML does not have a system element. Layout lives in `<print>`, an element inside a measure of
a part, and a system exists only through it: `new-system="yes"` says a new system starts at this
measure, and `<system-layout>` or `<staff-layout>` changes the system that this measure is on, for
that system only. The schema (`docs/musicxml-4.0-ed15c23.xsd`) adds rules of thumb: a break should
be in the same measure of every part, `<system-layout>` need only be in the first part, and each
`<staff-layout>` sits in the part that owns the staff.

`mx::api` models this today with `ScoreData::layout`, a `std::map<MeasureIndex, LayoutData>`. Each
`LayoutData` mirrors one `<print>`: a `SystemData` (a `Bool newSystem`, margins and distances) and
a `PageData` (a `Bool newPage`, page layout, page number). The space between staves for one
system is `StaffData::staffDistance` on each part's staves. `DefaultsData` holds the values for
every system. The overview "How page layout works" in `src/include/mx/api/LayoutData.h` explains
the whole picture.

### Glossary

- System: one line of music across the page.
- Forced break: a `new-system="yes"` or `new-page="yes"` in a file. Without forced breaks, the
  program that renders the file decides where lines end.
- System start: the measure where a system begins. The first measure of the score is always one.
- System index: a position in the proposed `ScoreData::systems`. When the vector starts at measure
  0, as the reader makes it, `systems[2]` is the third system.
- Staff distance: the space above a staff, from the bottom line of the staff above.
- Keep together: `new-system="no"`, which asks the renderer not to start a new system at a measure.
- Top part: the first part in the score, `ScoreData::parts[0]`.

## Problem

The settings for one system are split in two places. Its margins are in `ScoreData::layout`, and
the space between its staves is on `StaffData` in every part, in whichever measure starts the
system. A user who wants "more room above the cello in the third system" has to find the third
system's first measure, then the cello part, then its staff in that measure. A reader asking
"what does system 3 look like?" has to gather the answer from both places.

`StaffData::staffDistance` also gives a measure-level field a system-wide meaning. Its value covers
the whole system, so it means something different in a system's first measure than in its fifth,
and the doctrine's test for neighbor-dependent meaning fails.

The map does not say which measures start systems. Its key is any measure, and an entry means a
system only when `newSystem` is `yes`. A default-constructed `LayoutData` at measure 8 does not
write anything, though an author who adds an entry for a system expects one there. A reader
listing the systems filters the map by a flag.

The event model was the safe choice: it is MusicXML's shape, it represents any legal file, and the
recent fixes (#599, #600) put each piece of a `<print>` in the right part. What it hides is how
real files lay out systems. Across the 851 partwise files in `data/`, counting `<print>` elements
in every part:

| Content           | First measure | Measure with a forced break | Any other measure |
|-------------------|--------------:|----------------------------:|------------------:|
| `<system-layout>` |           207 |                        3656 |                 0 |
| `<staff-layout>`  |           178 |                        2937 |                 0 |
| `<page-layout>`   |             2 |                           5 |                 0 |
| `page-number`     |            69 |                         644 |                 0 |

Every system setting in the corpus is at a system start. Three other facts shape the design:

- 14 files carry 12,891 `new-system="no"` elements. They come in whole systems: in each of the 493
  systems of those files, either every measure after the first has one or none does.
- 66 files number the first page on the first measure, which does not carry `new-page`.
- One file (`logicpro/logic01a_homoSapiens.xml`) puts different breaks in different parts.

## Solution

Replace the event map with two flat vectors. `ScoreData::systems` lists the systems in measure
order, and a `SystemData` holds everything that applies to one system: its first measure, margins
and distances, and the staff distances of every part. `ScoreData::pages` lists the pages, and a
`PageData` names its first measure, which should be the first measure of a system. A user who only
cares about systems never touches `pages`.

```cpp
ScoreData score;
// ... parts and measures ...
score.systems.resize(4);
score.systems[0].layout.margins = LeftRight{70.0, 0.0}; // indent the first system
score.systems[1].firstMeasureIndex = 4;
score.systems[2].firstMeasureIndex = 8;
score.systems[2].staffDistances["cello"][0] = 90.0; // more space above the cello's top staff
score.systems[2].keepTogether = true;               // measures 8 to 11 stay on this line
score.systems[3].firstMeasureIndex = 12;

score.pages.resize(2);
score.pages[0].pageNumber = "1";      // firstMeasureIndex 0: the first page
score.pages[1].firstMeasureIndex = 8; // a new page with the third system
score.pages[1].pageNumber = "2";
```

To find the system a measure is on, a reader takes the last system that starts at or before it.
The reader keeps `systems` in measure order, so a binary search works:

```cpp
const auto startsAfter = [](MeasureIndex m, const SystemData &system) {
    return m < system.firstMeasureIndex;
};
auto it = std::upper_bound(score.systems.cbegin(), score.systems.cend(), 17, startsAfter);
if (it != score.systems.cbegin())
{
    const SystemData &system = *std::prev(it);
}
```

The cello's spacing in that system is `system.staffDistances.find("cello")`, falling back to
`DefaultsData::staffDistances`.

A system without a value uses `DefaultsData`, as today. A score without forced breaks leaves line
breaking to the renderer: `systems` is empty or holds one system at measure 0.

| Field                             | MusicXML                                                          |
|-----------------------------------|-------------------------------------------------------------------|
| `SystemData::firstMeasureIndex`   | `new-system="yes"` in every part (not on the first measure)       |
| `SystemData::layout`              | `<system-layout>` in the top part                                 |
| `SystemData::staffDistances`      | `<staff-layout>` in the `<print>` of the part with that ID        |
| `SystemData::keepTogether`        | `new-system="no"` on the system's other measures, in every part   |
| `PageData::firstMeasureIndex`     | `new-page="yes"` in every part (not on the first measure)         |
| `PageData::layout`, `pageNumber`  | `<page-layout>`, `page-number` in the top part                    |

### One shape for easy use and for fidelity

A switch between an easy mode and a fidelity mode would need two layout shapes in `ScoreData`
(a choice type), or a read option under which one file reads two ways. Either way the writer and
every consumer handle both. The corpus says what the switch would buy: a fidelity mode could add
settings at measures that do not start a system, which the corpus does not contain, and the
keep-together marks of 14 files. This design has one shape, and keep-together is one field whose
default is the easy behavior (doctrine principle 7). An author who never touches it writes correct
MusicXML.

## Design

### Types

```cpp
// SystemData.h, which also takes over the overview "How page layout works".
class SystemData
{
  public:
    MeasureIndex firstMeasureIndex = 0;
    SystemLayoutData layout; // overrides DefaultsData::systemLayout

    // The part's ID (PartData::uniqueId), then the staff index, to the space above it in tenths.
    std::map<std::string, std::map<int, double>> staffDistances;

    bool keepTogether = false;
};

class PageData
{
  public:
    MeasureIndex firstMeasureIndex = 0;    // should be a system's first measure
    PageLayoutData layout;                 // overrides DefaultsData::pageLayout
    std::optional<std::string> pageNumber; // also allowed on the first page
};

// ScoreData, replacing `layout`
std::vector<SystemData> systems; // in measure order, at most one per measure
std::vector<PageData> pages;     // in measure order, at most one per measure
```

`LayoutData`, `LayoutData.h`, `SystemData::newSystem`, `PageData::newPage` and
`StaffData::staffDistance` are removed. Each inner map of `staffDistances` has the shape of
`DefaultsData::staffDistances`, for one part. The outer key is `PartData::uniqueId`, the `id` of the
`<score-part>` and `<part>`, so adding or removing a part does not move spacing to another
instrument.

A system's measures run from its first measure up to the next system's, or to the end of the
score. Every element of `systems` is a system start, so an index counts systems.

The vectors follow `StaffData::staffDetails` (#598): order and uniqueness are documented rules,
and the writer repairs misuse with a diagnostic.

A page is aligned when its first measure is 0 or the first measure of a listed system. The header
comments recommend always aligning pages, and the reader only produces aligned pages. An unaligned
page at measure `m` is written as asked: `new-page="yes"` at `m`, which also starts a system at
`m` that `systems` does not list. That system uses the defaults, and the listed system before it
ends at `m`, so its `keepTogether` stops there. The writer reports a warning that names `m`. Read
back, the file lists a system at `m`.

### Reading

`ScoreReader` replaces `scanForSystemInfo` and `scanForPageInfo` with one scan, after the parts
are read. The system starts are measure 0 and each forced break of the top part. When the file has
a forced break or any of the settings below, the reader creates one `SystemData` per system start,
in order, so `systems[0]` is at measure 0. Otherwise both vectors stay empty.

1. `<system-layout>` at a system start fills that system's `layout`.
2. In every part, each `<staff-layout>` with a `<staff-distance>` at a system start sets
   `staffDistances[id][number - 1]`, where `id` is the part's ID as read, the value the reader puts
   in `PartData::uniqueId`. `MeasureReader::parsePrint` stops reading staff layout.
3. A system with more than one measure, whose every measure after the first has
   `new-system="no"`, gets `keepTogether`.
4. A page begins at measure 0 when it has `<page-layout>` or `page-number` there, and at each
   `new-page="yes"`, which is also a system start, so every page read is aligned.

### The rest of `<print>`

The other children and attributes of `<print>` stay where they are, and `MeasureWriter` writes them
into the same single `<print>` per measure as the system and page fields:

- `measure-numbering`, `part-name-display` and `part-abbreviation-display` stay on `MeasureData`.
  They belong to one part and remain in effect until changed, rather than covering one system.
- `measure-layout`, `blank-page` and `system-dividers` are not modeled in `mx::api` today, and this
  design does not model them. `blank-page` and `system-dividers` would fit on `PageData` and
  `SystemData` later.

### Writing

`ScoreWriter` sorts the systems and the pages by measure, merging duplicates, and precomputes the
measures that receive `new-system="no"`. `MeasureWriter` builds at most one `<print>` per measure of
each part:

- Every part: `new-page="yes"` at a page's measure above 0, otherwise `new-system="yes"` at a
  system's first measure above 0; `new-system="no"` on the keep-together measures, which end at
  the next system or page.
- Top part only: `<system-layout>`, `<page-layout>`, `page-number`.
- Each part: one `<staff-layout number="s + 1">` for each entry of `staffDistances[uniqueId]`.

`ScoreWriter::getPartLayout` becomes a lookup by measure and part; the existing find-or-create
`<print>` merging stays.

A key matches the part whose `uniqueId` equals it as the author set it. `PartWriter::writtenToken`
repairs an empty or invalid ID for the file (an empty one becomes `X`) and reports
`invalidValue`, but the key still finds its part. When two parts share a key, its values go to the
first of them; `writeToFile` then renames the second part's ID and reports `duplicateId`.

### Fallbacks

Each case records a diagnostic (`Diagnostics.h`) and continues:

| Case                                                          | Result                               |
|---------------------------------------------------------------|--------------------------------------|
| Write: systems or pages out of measure order                  | sorted                               |
| Write: two systems, or two pages, at one measure              | merged; a field set by both takes the later value |
| Write: `firstMeasureIndex` below 0 or past the last measure   | the system or page is ignored        |
| Write: a page that is not aligned with a system               | written; it starts an unlisted system |
| Write: a part ID no part has, or a staff index the part lacks | that value is ignored                |
| Write: a part ID that two parts share                         | applied to the first of them         |
| Read: two parts with one ID                                   | the later value wins for a staff     |
| Read: only some measures of a system have `new-system="no"`   | `keepTogether` stays `false`         |
| Read: `new-page="no"`                                         | dropped                              |
| Read: layout at a measure that does not start a system        | dropped                              |

The read cases do not occur in the corpus. The last row drops valid MusicXML: the schema applies
`<system-layout>`, `<staff-layout>` and `<page-layout>` to the current system or page wherever they
are. The corpus has 3863, 3115 and 7 of them, all at a system start of the top part. Keeping the
rest would need entries that are not systems, and then an index would not count systems. A
`page-number` there is ignored by the schema, so dropping it does not lose anything.

### Normalization

Two differences are accepted, documented in the header comments, and normalized on the expected
side in `src/private/mxtest/apiroundtrip/`, removing any `<print>` left empty:

- A forced break on the first measure is meaningless and is not written (7 `<print>` elements in
  5 files).
- `new-page="yes"` is written without `new-system="yes"` (985 corpus pages do this; 2 synthetic
  files write both).

Breaks that differ between parts are read from the top part, as today.

### Alternatives

- Pages that name the system that begins them (`PageData::systemIndex`). An unaligned page cannot
  be expressed, but inserting or removing an earlier system shifts the index and moves the page to
  another system, which the writer cannot detect. The first page would also need a system at
  measure 0.
- A `std::optional<PageData> page` on `SystemData`, which cannot go stale but puts pages inside
  systems.
- A map keyed by first measure. Ordered and unique by construction, but `operator[]` on a missing
  key inserts a system break, and there is no "third system" index.
- Keep the event map and move staff distances into `LayoutData`, keyed by part ID. This joins the
  split settings, but a key is still any measure, a default entry still does not write anything,
  and keep-together stays thousands of entries.
- Part indices as the key of `staffDistances`, the weaker pattern of
  `PartGroupData::firstPartIndex`. Adding or removing a part would move every later part's spacing
  to another instrument, which the writer cannot detect.
- A staff index counted down the whole system for `staffDistances`. It does not match
  `DefaultsData::staffDistances` and shifts whenever a part above gains a staff.

### Testing

- Unit tests for each row of the field table, both directions, including keep-together systems
  whose run ends at the last measure, a first page without a forced break, and an unaligned page.
- A test per fallback row asserting the diagnostic, and staff distances for parts with an empty
  or invalid ID.
- The api round trip baseline must stay green. It holds 107 files with forced breaks, 42 with
  `<staff-layout>`, and two keep-together files (`mjbsuite/ezinar.xml`, `recsuite/Saltarello.xml`).
- A new `data/custom/` fixture with partial keep-together systems, staff distances in lower parts
  and a numbered first page, pinned in the baseline.

## Plan

1. One PR makes the breaking change: the types, reader, writer, normalization, tests, and the
   moved overview comment. It updates `NewSystemTest`, `PageDataTest`, `PrintLayoutRoundTripTest`,
   `ApiK015aLayoutScoreData.h`, `MeasureDataTest` and `InstrumentChangeApiTest`.

   The pieces cannot ship apart: removing `newSystem` without adding `keepTogether` would regress
   two baseline files.

   `StaffData::staffDistance` came after v0.7.5 and has not been released. Only `layout`,
   `LayoutData`, `SystemData` and `PageData` break for v0.7.5 users, and the PR description gives
   the migration.
2. A follow-up PR adds the `data/custom/` fixture (bumping the expected file count in
   `CoreRoundtripTest.cpp` and running `make audit`), then runs api round trip discovery and adds
   the layout files that newly pass to the baseline.
