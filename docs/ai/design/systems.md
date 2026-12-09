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
- System entry: an entry in the proposed `ScoreData::systems`, keyed by a system start.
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
real files lay out systems. Across the 851 partwise files in `data/`, counting `<print>` elements in
every part:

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

Replace the event map with a map of systems. `ScoreData::systems` is keyed by the first measure of
each system, and a `SystemData` holds everything that applies to that system: margins and
distances, the staff distances of every part, and the page it begins, if any. An entry is a
system start by default, so adding one adds a line break.

```cpp
ScoreData score;
// ... parts and measures ...
score.systems[0].layout.margins = LeftRight{70.0, 0.0}; // indent the first system
score.systems[4];                                        // a new system at measure index 4
auto &third = score.systems[8];                          // a new system and a new page
third.page.emplace();
third.page->pageNumber = "2";
third.staffDistances[2][0] = 90.0; // more space above the cello (part 2, staff 0)
third.keepTogether = true;         // measures 8 to 11 stay on this line
score.systems[12];
```

To find the system a measure is on, a reader looks up the nearest key at or before it:

```cpp
auto it = score.systems.upper_bound(17);
if (it != score.systems.begin())
{
    const SystemData &system = std::prev(it)->second;
}
```

A system without a value uses `DefaultsData`, as today. A score without forced breaks leaves line
breaking to the renderer: its map is empty or holds one entry at measure 0.

| `SystemData` field | MusicXML                                                              |
|--------------------|-----------------------------------------------------------------------|
| key                | `new-system="yes"` in every part (not on the first measure)           |
| `page`             | `new-page="yes"` in every part, `<page-layout>` and `page-number` in the top part |
| `layout`           | `<system-layout>` in the top part                                     |
| `staffDistances`   | `<staff-layout>` in the `<print>` of the part that owns each staff    |
| `keepTogether`     | `new-system="no"` on the system's other measures, in every part       |
| `startsSystem`     | `false` only for settings without a break                             |

### One shape for easy use and for fidelity

A switch between an easy mode and a fidelity mode would need two layout shapes in `ScoreData`
(a choice type), or a read option under which one file reads two ways. Either way the writer and
every consumer handle both. The corpus says what the switch would buy: the two shapes differ in
the 14 keep-together files and in files that set a system's layout without a break, which the
corpus does not contain. So this design has one shape. The fidelity cases are two fields whose
defaults are the easy behavior (doctrine principle 7). An author who never touches them writes
correct MusicXML, and the reader sets them only when a file needs them.

## Design

### Types

```cpp
// SystemData.h, which also takes over the overview "How page layout works".
class SystemData
{
  public:
    SystemLayoutData layout;                             // overrides DefaultsData::systemLayout
    std::map<int, std::map<int, double>> staffDistances; // part index, then staff index, in tenths
    std::optional<PageData> page;                        // present when this system begins a page
    bool keepTogether = false;
    bool startsSystem = true;
};

class PageData
{
  public:
    PageLayoutData layout;                 // overrides DefaultsData::pageLayout
    std::optional<std::string> pageNumber; // also allowed on the first page
};

// ScoreData
std::map<MeasureIndex, SystemData> systems; // replaces `layout`
```

`LayoutData` and `LayoutData.h` are removed, as are `SystemData::newSystem`, `PageData::newPage`
and `StaffData::staffDistance`. `DefaultsData::staffDistances` keeps its shape; each inner map of
`SystemData::staffDistances` has the same shape for one part.

A system's measures run from its key up to the next entry that starts a system, or to the end of
the score. `keepTogether` asks the renderer to keep all of them on one line.

`startsSystem` is quarantined. `false` means the entry's settings apply to whichever system its
measure is on, without forcing a break, which MusicXML allows. It is ignored at measure 0 and when
`page` is present, because a page always starts a system. A reader walking the systems skips
entries where it is `false`.

`staffDistances` is keyed by part index and staff index, like `PartGroupData` uses part indices. A
value on the top staff of the system is kept and written, though renderers ignore it (two corpus
files have 16 such values).

The header comments must warn that `operator[]` on a missing key inserts an entry, and that entry
is a system break; readers look up with `find` or `upper_bound`.

### Reading

`ScoreReader` replaces `scanForSystemInfo` and `scanForPageInfo` with one scan, after the parts are
read:

1. Top part, every `<print>` of measure `m`. A forced break at `m > 0` creates an entry; `new-page`
   also sets `page`. `<system-layout>` fills `layout`; `<page-layout>` and `page-number` fill
   `page` at measure 0 or with `new-page`. Settings at `m > 0` without a break create an entry with
   `startsSystem = false`. `new-system="no"` is recorded for step 3.
2. Every part, every `<staff-layout>` with a `<staff-distance>`: `staffDistances[p][number - 1]`,
   creating an entry as in step 1 when there is none. `MeasureReader::parsePrint` stops reading
   staff layout.
3. For each system, if it has more than one measure and every measure after its first has
   `new-system="no"`, set `keepTogether`. A one-measure system keeps `false`.

The reader creates the entry at measure 0 only when the first system has something to hold: a
first-measure `<system-layout>`, `<page-layout>` or `page-number`, a `<staff-layout>` in any part,
or keep-together on the first system (step 3). The first-page `page-number` and `<page-layout>`
create `page`. A file without any of these leaves the key absent, with or without breaks.

### The rest of `<print>`

The other children and attributes of `<print>` stay where they are, and `MeasureWriter` writes them
into the same single `<print>` per measure as the system fields:

- `measure-numbering`, `part-name-display` and `part-abbreviation-display` stay on `MeasureData`.
  They belong to one part and remain in effect until changed, rather than covering one system.
- `measure-layout`, `blank-page` and `system-dividers` are not modeled in `mx::api` today, and this
  design does not model them. `blank-page` and `system-dividers` would fit on `PageData` and
  `SystemData` later.

### Writing

`ScoreWriter` precomputes the set of measures that receive `new-system="no"` from the
`keepTogether` systems. `MeasureWriter` builds at most one `<print>` per measure of each part:

- Every part: `new-page="yes"` when the entry has `page` and its key is above 0, otherwise
  `new-system="yes"` when it starts a system and its key is above 0; `new-system="no"` on
  measures in the keep-together set.
- Top part only: `<system-layout>`, `<page-layout>`, `page-number`.
- Part `p`: one `<staff-layout number="s + 1">` for each entry of `staffDistances[p]`.

`ScoreWriter::getPartLayout` becomes a lookup of the entry plus the part index; the existing
find-or-create `<print>` merging stays.

### Fallbacks

Each case records a diagnostic (`Diagnostics.h`) and continues:

| Case                                                            | Result                       |
|-----------------------------------------------------------------|------------------------------|
| Write: a key below 0 or past the last measure                   | the entry is ignored         |
| Write: a part index or staff index the score does not have      | that value is ignored        |
| Write: `startsSystem = false` with `page` present               | the page break is written    |
| Read: only some measures of a system have `new-system="no"`     | `keepTogether` stays `false` |
| Read: `new-page="no"`                                           | dropped                      |
| Read: `<page-layout>` at `m > 0` without `new-page`             | dropped                      |

The read cases do not occur in the corpus. The last row is a loss of valid MusicXML: the schema
applies a `<page-layout>` to the current page even without `new-page`. It is accepted because
changing a page's layout after the page has begun is rare (the corpus does not do it). Modeling
it would need a second quarantined flag, a `startsPage` beside `startsSystem`, because `page` on
an entry means that the entry begins a page. A `page-number` there is ignored by the schema, so
dropping it does not lose anything.

### Normalization

Two differences are accepted, documented in the header comments, and normalized on the expected
side in `src/private/mxtest/apiroundtrip/`, removing any `<print>` left empty:

- A forced break on the first measure is meaningless and is not written (7 `<print>` elements in
  5 files).
- `new-page="yes"` is written without `new-system="yes"` (985 corpus pages do this; 2 synthetic
  files write both).

Breaks that differ between parts are read from the top part, as today.

### Alternatives

- Keep the event map and move staff distances into `LayoutData`. This joins the split settings,
  but a key is still any measure, a default entry still does not write anything, and keep-together
  stays thousands of entries.
- A `std::vector` of systems. With a start measure per system, the vector can be unsorted or hold
  duplicates; with a measure count per system, the counts must add up to the score and cannot leave
  the rest of the score to the renderer. A map is ordered and unique by construction.
- A staff index counted down the whole system for `staffDistances`. It is shorter to type, but it
  does not match `DefaultsData::staffDistances` and shifts whenever a part above gains a staff.

### Testing

- Unit tests for each row of the field table, both directions, including keep-together systems
  whose run ends at the last measure and a `startsSystem = false` entry.
- A test per fallback row asserting the diagnostic.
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
   `LayoutData` and `PageData::newPage` break for v0.7.5 users, and the PR description gives the
   migration.
2. A follow-up PR adds the `data/custom/` fixture (bumping the pinned count in
   `CoreRoundtripTest.cpp` and running `make audit`), then runs api round trip discovery and pins
   the layout files that newly pass.
