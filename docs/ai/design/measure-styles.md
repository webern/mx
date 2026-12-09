# Measure repeats, beat repeats and slash notation in `mx::api`

Tracking issue: webern/mx#529.

## Background

MusicXML's `<measure-style>` element, inside `<attributes>`, changes how a passage of a part is
drawn without changing the music it holds. It holds exactly one of four children:

| Child              | What the reader sees                                             | Extent                         |
|--------------------|------------------------------------------------------------------|--------------------------------|
| `<multiple-rest>`  | One rest symbol standing for several empty measures              | A count of measures            |
| `<measure-repeat>` | A repeat sign (`%`) in place of the notes of a measure           | `type="start"` to `type="stop"` |
| `<beat-repeat>`    | A slash sign repeating the previous beat                         | `type="start"` to `type="stop"` |
| `<slash>`          | Slashes on the beats instead of noteheads, optionally with stems | `type="start"` to `type="stop"` |

The music itself is still written out in every measure. A measure drawn as `%` still contains the
notes it repeats; the measure style only says how to display them. An optional `number` attribute
limits the style to one staff of the part; without it, the style applies to every staff.

`mx::api` reads and writes `<multiple-rest>` through `MeasureData::multiMeasureRest` (the count)
and `MeasureData::multiMeasureRestUseSymbols` (#370). The reader skips the other three children,
and it drops the `number` attribute.

### Glossary

- Measure style: the `<measure-style>` element, and the display it requests.
- Measure repeat: a measure drawn as a repeat sign. The sign repeats a pattern of one or more
  preceding measures; the pattern length is the element's text (`1` for `%`, `2` for a two-bar
  repeat sign drawn across a barline).
- Beat repeat: a beat drawn as a slash sign meaning "repeat the previous beat".
- Slash notation: beats drawn as slashes. With `use-stems="no"` (the default) there is one
  stemless slash per beat and pitch and rhythm are left to the player. With `use-stems="yes"` the
  slashes carry stems and show the rhythm, which is called rhythmic notation.
- Slash beat: the note value one slash or beat repeat stands for (`<slash-type>` and
  `<slash-dot>`). Without it, the beat follows the time signature.
- Excepted voice: a voice (`<except-voice>`) that stays in normal notation while the other voices
  of the staff are drawn as slashes or beat repeats.
- Run: consecutive measures, or a stretch of ticks within and across measures, over which one
  measure style is in effect without interruption.

## Problem

Measure repeats and slash notation are everyday notation in lead sheets, rhythm-section parts and
drum parts, and `mx::api` cannot express them. A file that uses them loses them on read, and a
program that writes MusicXML through `mx::api` cannot request them.

The raw MusicXML shape is a poor fit for the api. A style is an event: a `start` in one measure
and a `stop` some measures later, with the meaning of every measure in between depending on an
element that came before it. That is the running state the api doctrine removes elsewhere (time
positions, chord flags, attribute state). A consumer asking "is staff 2 of measure 40 drawn as a
repeat sign?" should not have to scan back for a `start`.

The `number` attribute is a label field: it stamps a staff number on an element instead of putting
the element inside the staff it belongs to.

`multiMeasureRest` is a different kind of style. It is stated once, on the first measure, with a
count, because the measures after it are not drawn. It is part-wide in practice and works
well today; only its rare `number` attribute is missing.

## Solution

Store the measure style in effect on each staff of each measure, as `clefs` and `keys` already
are. Each measure states its own display; the writer recovers `start` and `stop` by comparing
neighboring measures.

```cpp
class StaffData
{
    // ...
    std::optional<MeasureRepeatData> measureRepeat;    // this measure is drawn as a repeat sign
    std::vector<SlashNotationChoice> slashNotation;    // stretches drawn as slashes or beat repeats
};
```

A two-measure `%` run on a one-staff part:

```xml
<measure number="208">
  <attributes><measure-style><measure-repeat type="start">1</measure-repeat></measure-style></attributes>
  ...
<measure number="209"> ...
<measure number="210">
  <attributes><measure-style><measure-repeat type="stop"/></measure-style></attributes>
```

```cpp
part.measures[207].staves[0].measureRepeat = MeasureRepeatData{};  // pattern of 1 measure
part.measures[208].staves[0].measureRepeat = MeasureRepeatData{};
// measures[209].staves[0].measureRepeat is absent: the run ended at its barline
```

Slash notation and beat repeats can start and stop inside a measure, so each entry covers a span
of ticks. An entry with no stop tick runs to the barline, and it continues into the next measure
when that measure begins with an equal entry at tick 0:

```text
measure 1:  | notes | slashes (no stems) | rhythm slashes ...|
            0       t1                   t2                  end
measure 2:  |... rhythm slashes | notes                      |
            0                   t3                           end

measure 1 slashNotation: { slash, useStems=no,  tick t1, stop t2 }
                         { slash, useStems=yes, tick t2 }           (runs to the barline)
measure 2 slashNotation: { slash, useStems=yes, tick 0,  stop t3 }  (continues the run)
```

Staff scoping is containment: the style sits in the `StaffData` it governs. The reader copies a
numberless `<measure-style>` onto every staff. The writer writes one numberless element when every
staff of the part has the same style changes at the same ticks, and one numbered element per staff
otherwise.

`multiMeasureRest` and `multiMeasureRestUseSymbols` stay as they are. A new
`MeasureData::multiMeasureRestStaffIndex` carries the `number` attribute, following the precedent
of `measureNumberingStaffIndex`.

## Design

### Types

`MeasureRepeatData.h`:

```cpp
class MeasureRepeatData
{
  public:
    // How many measures the repeated pattern is: 1 for the one-bar sign, 2 for the two-bar sign.
    int measures = 1;
    // The number of slashes in the repeat sign; absent draws the usual one.
    std::optional<int> slashes;
};
```

`SlashNotation.h` follows the `TimeChoice` and `MarkDataChoice` choice-type pattern: a private
`std::variant<SlashData, BeatRepeatData>`, `enum class Kind { slash, beatRepeat }`, `kind()`,
`isSlash()`, `isBeatRepeat()`, accessors that return copies (a default value for the wrong kind),
and one constructor per alternative. The default is a `SlashData`, the common case.

```cpp
class SlashData
{
  public:
    // yes draws stemmed slashes that show the rhythm; no or unspecified draws one slash per beat.
    Bool useStems = Bool::unspecified;
};

class BeatRepeatData
{
  public:
    // The number of slashes in the beat-repeat sign; absent draws the usual one.
    std::optional<int> slashes;
};

class SlashNotationChoice
{
  public:
    int tickTimePosition = 0;                 // where the stretch begins in this measure
    std::optional<int> stopTickTimePosition;  // absent: through the barline
    DurationName beatDurationName = DurationName::unspecified; // the slash beat
    int beatDots = 0;
    Bool useDots = Bool::unspecified;
    std::vector<int> exceptVoices;            // keys of StaffData::voices drawn normally
    // kind(), isSlash(), slash(), beatRepeat(), constructors ...
};
```

The fields that apply to both kinds live on the choice class; only `useStems` and `slashes` are
per kind. `exceptVoices` refers to voices by their key in this staff's `voices` map, so it shares
the vocabulary the rest of the staff uses instead of MusicXML's voice strings.

Each new field gets a default and an `MXAPI_EQUALS_MEMBER` line. Two styles continue a run when
they are equal ignoring `tickTimePosition` and `stopTickTimePosition`; `mx::impl` holds that
comparison, not the public headers.

### Reading

The measure cursor carries, per staff, the measure repeat and the slash-notation entry that are
open at the end of the previous measure (`MeasureCursor::openMeasureStyles`). `MeasureReader`
collects the measure's `<measure-style>` events with their ticks and applies them once its voices
are consolidated (`impl/MeasureStyleFunctions.cpp`).

1. At tick 0 the open styles carry in: the staff's `measureRepeat` is set, and a slash-notation
   entry opens at tick 0. A `stop` at tick 0 ends the run at the barline, so nothing carries in.
2. `<measure-style>` elements are processed in tick order. A `start` opens a style and replaces an
   open style of the same family, stopping it at the same tick. Slash notation and beat repeats are
   one family. A `stop` closes the open style: for slash notation it sets `stopTickTimePosition`,
   and a stop at or before the tick where the entry starts removes it.
3. A measure repeat covers whole measures: a `start` covers the measure that holds it, and a `stop`
   at any tick ends the run before that measure.
4. `number="n"` targets staff `n - 1`; no `number` targets every staff. An out-of-range number is
   dropped with a diagnostic.
5. `<except-voice>` text resolves after voice consolidation, to the voice whose name (its `label`,
   or key + 1) matches. Numeric text with no match resolves to text - 1; other unmatched text is
   dropped with a diagnostic.
6. `<measure-repeat type="start">` with empty text reads as a pattern of 1.

A style still open at the end of the part stays in effect through the last measure, which is how
MusicXML encodes a style displayed through the end of the part.

### Writing

`MeasureWriter` computes, per staff, the style changes for its measure, comparing with the same
staff in the previous measure:

- Measure repeat: `stop` at tick 0 when the previous measure had a measure repeat and this
  measure does not have an equal one; `start` at tick 0 when this measure has one and the previous
  measure does not have an equal one. Stop precedes start.
- Slash notation: an entry `start`s at its `tickTimePosition` unless it sits at tick 0 and
  continues the previous measure's last entry. It `stop`s at `stopTickTimePosition` when present,
  and otherwise where the next entry of the measure begins.
- An open last entry: when the next measure does not continue it, it gets its `stop` at tick 0 of
  the next measure. The last measure of the part does not write a trailing `stop`.

The changes are then written as `<measure-style>` elements in `<attributes>`, at tick 0 with the
other measure-start attributes and mid-measure through the path that writes mid-measure clefs
(`impl/MeasureWriter.cpp`, the `clefIter` loop). On a part with more than one staff, when every
staff has the same list of changes, each change is written once without `number`, during the
first staff's pass. Otherwise every change gets `number`. A one-staff part never writes `number`.

`PartWriter` hands each `MeasureWriter` the previous measure, and
`impl/MeasureStyleFunctions.cpp` turns the pair into the list of `core::MeasureStyle` elements to
write. `PropertiesWriter` gains `writeMeasureStyle`, which the multiple rest also uses, and a
staff-number argument on `writeMultipleRest`.

Invalid values have defined results. `measures` or `slashes` below 1 is written as 1, the
positive-integer minimum, with a diagnostic. A negative `beatDots` is written as no dots. A
`stopTickTimePosition` at or before `tickTimePosition` writes the stop at the start tick.

### Normalization

Two adjacent runs of an equal style merge into one run, because each measure states only the
style in effect. Numbered styles that agree on every staff are written numberless. Both
normalizations leave the display unchanged.

### Font and color

`<measure-style>` has `font-family`, `font-style`, `font-size`, `font-weight` and `color`
attributes. They format what the style draws: the count of a multiple rest, the repeat sign, the
slashes. The formatting belongs to one style, so it lives next to it, as `FontData fontData` and
`std::optional<ColorData> color`, the shape `DampData` and `FootnoteData` use:

- `MeasureRepeatData::fontData` and `MeasureRepeatData::color`.
- `SlashNotationChoice::fontData` and `SlashNotationChoice::color`, shared by both kinds.
- `MeasureData::multiMeasureRestFontData` and `MeasureData::multiMeasureRestColor`, beside the
  other multiple-rest fields.

The formatting is part of the style, so it takes part in the run comparison: a measure repeat
whose color changes from one measure to the next is a stop and a new start. The reader takes the
formatting from the `start` element; the writer puts it only on the `start`, and writes `stop`
elements without it. Formatting on a `stop` element has nothing to apply to and is not read.

`FontData` also carries underline, overline and line-through counts, which `<measure-style>` does
not have; the writer does not use them.

The `id` attribute of `<measure-style>` stays unmodeled; #408 covers it.

### Testing

Unit tests in `src/private/mxtest/api/` cover each kind on its own: a run across measures, a run
open through the end of the part, a mid-measure stop and start at the same tick, two staves with
different styles, and identical styles collapsing to one numberless element. A reader test shows
a numberless style landing on every staff of a two-staff part.

In the corpus, `lysuite/ly22b_Staff_Notestyles.xml` (mid-measure slash and rhythm slashes),
`mjbsuite/ezinar.xml` (a `%` run) and the `synthetic/` files for `slash`, `beat-repeat`,
`measure-repeat`, `slash-type`, `slash-dot`, `except-voice` and `measure-style` exercise the
feature. Each one that passes `make api-roundtrip` is pinned in `roundtrip-baseline.txt`.

## Plan

One pull request adds `MeasureRepeatData`, `SlashNotation.h`, the two `StaffData` fields,
`MeasureData::multiMeasureRestStaffIndex`, the reader and writer, the unit tests and the round-trip
baseline entries.
