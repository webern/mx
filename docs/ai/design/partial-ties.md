# Partial ties in mx::api

Tracking issue: webern/mx#291.

## Background

A tie joins two notes of the same pitch so that they sound as one. Usually the two notes sit side by
side in the written music. Repeats and jumps break that. In the example below, the half note E in
bar 1 is tied into the first ending, and the same tie is played again when the music skips from bar
1 to the second ending. The engraver draws a short tie into the first note of the second ending,
with nothing on its left. The tie at the end of a first ending that goes back to the start of the
repeat is the mirror image: a short tie leaving the note, with nothing on its right.

```
 bar 1         | 1st ending      :| 2nd ending
 E ~~~~~~~~~~~~|~~~ E            :| ~~ E
                                      ^ a tie drawn into the note from the left
```

MusicXML states a tie twice. `<tie>` is the sound: `stop` means the note is not struck again.
`<tied>` is the drawing. mx::api already follows that split: `NoteData::isTieStart` and
`isTieStop` write both, the curve vectors in `NoteAttachmentData` (with `CurveType::tie`) carry
`<tied>` elements that have formatting, and `NoteData::tieLetRing` carries a let-ring tie (#286).

### Glossary

- tie / tied: the MusicXML sound element and notation element.
- partial tie: a tie drawn on one side of a note only, because the note it joins is not next to
  it in the written music. This is MuseScore's name for it (`PartialTie`, with an incoming or
  outgoing direction). LilyPond calls the incoming kind `\repeatTie`; Finale calls it a tie end.
- incoming partial tie: drawn into the note from the left; the note is held, not struck.
- outgoing partial tie: drawn out of the note to the right; the note is held into a note
  somewhere else.
- let-ring tie: a short tie meaning "let the instrument ring". It does not join two notes and is drawn to
  the right. It is not a partial tie.

## Problem

Issue #291 asks for the tie into a second ending, which rpatters1 called a continuation tie. The
XML for it was unclear, so rpatters1 asked the MusicXML community in
[w3c-cg/musicxml discussion #666](https://github.com/w3c-cg/musicxml/discussions/666). The answer
took several rounds. Michael Good, who created MusicXML, settled it:

- The first note of the second ending has `<tie type="stop"/>`, so it is not struck again, and two
  `<tied>` elements, `start` then `stop`.
- If a new tie also leaves that note, add `<tie type="start"/>` and a third `<tied type="start"/>`:

```xml
<tie type="stop"/>
<tie type="start"/>
<notations>
  <tied type="start"/>  <!-- with the next tied: the incoming partial tie -->
  <tied type="stop"/>
  <tied type="start"/>  <!-- the ordinary tie to the next note -->
</notations>
```

- The last note of a first ending, tied back to the repeat, has `<tie type="start"/>` and the same
  `start`, `stop` pair of `<tied>` elements.
- `<tied type="continue">` is only for formatting a tie that crosses a system break. It is not used
  here.

The schema text agrees: "Ties that are visually attached to only one note, other than undamped
ties, should be specified with two tied elements on the same note, first type="start" then
type="stop". This can be used to represent ties into or out of repeated sections or codas."

So the `<tied>` pair does not say which side it is drawn on. The `<tie>` element says it: `stop`
means incoming, `start` means outgoing. Two weaknesses follow, and both were raised in the
discussion and in [w3c-cg/musicxml#683](https://github.com/w3c-cg/musicxml/issues/683), which
proposes new `tied` types for MusicXML 4.1:

- A note with no `<tie>`, such as a cue note, cannot say which side.
- Few importers read this today. Participants in #666 report that Dorico, MuseScore, Sibelius,
  Finale and Verovio draw the pair as a let-ring tie or ignore it.

mx::api can already hold the encoding, but only as raw MusicXML: the author sets `isTieStop`, adds
a `CurveStart` and a `CurveStop` of type tie to the same note, and relies on the writer to put the
start first. That is exactly the kind of shape the api is meant to hide. An earlier attempt (#328)
claimed that `isTieStart` plus `isTieStop` already did the job, but that writes `<tied stop/><tied
start/>`, which is an ordinary tie arriving and another leaving. It was closed.

The corpus under `data/` does not have a partial tie into or out of an ending. The only `start`, `stop` pairs
on one note are let-ring ties written the way Finale wrote them before MusicXML had `let-ring`
(`ksuite/k010a_Ties.xml`, `mjbsuite/freezing.xml` and copies). They are not partial ties, and they
must keep reading and writing as they do now.

## Solution

Two optional fields on `NoteData`, one per side, each holding a small `PartialTie` struct with the
drawing details. Setting a field says both things MusicXML needs: the sound (`<tie>`) and the
drawing (the `<tied>` pair). This is the same pattern as `tieLetRing`.

```cpp
struct PartialTie
{
    CurveOrientation curveOrientation; // over or under the notes
    std::optional<ColorData> color;
};

class NoteData
{
    // ...
    bool isTieStart;
    bool isTieStop;
    std::optional<TieLetRing> tieLetRing;
    std::optional<PartialTie> incomingPartialTie; // e.g. the first note of a second ending
    std::optional<PartialTie> outgoingPartialTie; // e.g. the last note of a first ending
};
```

Authoring the second-ending note from the example, with an ordinary tie on to the next note:

```cpp
note.incomingPartialTie = PartialTie{};
note.isTieStart = true;
```

| api                                   | `<tie>`        | `<tied>` in order        |
|---------------------------------------|----------------|--------------------------|
| `incomingPartialTie`                  | stop           | start, stop              |
| `incomingPartialTie` + `isTieStart`   | stop, start    | start, stop, start       |
| `outgoingPartialTie`                  | start          | start, stop              |
| `isTieStop` + `outgoingPartialTie`    | stop, start    | stop, start, stop        |
| `incomingPartialTie` + `outgoingPartialTie` | stop, start | start, stop, start, stop |

The reader recognizes a partial tie only where the sound element makes the side certain. Anything
else stays in the curve vectors, as it does today.

## Design

### Writer

`NoteWriter` writes only `<tie>` elements. It writes one `stop` when `isTieStop` or
`incomingPartialTie` is set, and one `start` when `isTieStart` or `outgoingPartialTie` is set. A cue
or grace-cue note has no `<tie>`, as before.

`NotationsWriter` writes every `<tied>` element of the note, in score order, inside the note's one
`<notations>`:

1. tie curve stops, or a bare `stop` for `isTieStop` when there is not a tie curve stop;
2. the incoming partial tie, `start` then `stop`;
3. tie curve continues;
4. tie curve starts with their same-note partners, or a bare `start` for `isTieStart` when there is
   not a tie curve start;
5. the outgoing partial tie, `start` then `stop`;
6. the let-ring tie.

Before this change the bare `<tied>` elements for `isTieStart` and `isTieStop` were written by
`NoteWriter` into a separate, earlier `<notations>` element. Moving them is what lets the incoming
partial tie come before an ordinary start. A note that has ties and other notations now gets one
`<notations>` element instead of two, which is also what notation programs write.

The partial tie `<tied>` elements carry `orientation` and `color` and do not carry `number`. They
are not curve vectors, so the `SpannerResolver` does not see them.

### Reader

`NoteFunctions` looks at the note's `<tied>` elements in document order before it parses them, and
only when the note can carry `<tie>` (it is not a cue note):

1. Find each `start` directly followed by `stop` where both elements carry only `type`,
   `orientation` and `color`, and agree on those. Each such pair is a candidate.
2. Count the remaining `start` and `stop` elements: these are ordinary ties.
3. A `<tie type="stop">` that is not accounted for by an ordinary `stop` belongs to an incoming
   partial tie; a `<tie type="start">` with no ordinary `start` belongs to an outgoing one.
4. One candidate and exactly one unaccounted `<tie>`: the candidate becomes that partial tie. Two
   candidates and both unaccounted: the first is incoming, the second outgoing, which is score
   order. Any other combination is not changed.
5. A recognized pair is not added to the curve vectors, and the `<tie>` it accounts for does not set
   `isTieStart` or `isTieStop`.

The let-ring style pairs in the corpus fail step 3 or 4, so they keep their current reading.

### Defined fallbacks

- A partial tie on a note that also holds a start, stop pair in the curve vectors (an old-style
  let-ring tie) does not read back as a partial tie, because the reader cannot tell the pairs apart.

- `isTieStop` and `incomingPartialTie` together (or `isTieStart` and `outgoingPartialTie`) mean the
  same sound, so one `<tie>` is written. Both ties are drawn. Reading that back gives `isTieStop`
  and the pair in the curve vectors, because step 3 finds an ordinary `stop`.
- On a cue note only the `<tied>` pair is written, since a cue note has no `<tie>`. Reading it back
  gives the pair in the curve vectors, with `isTieStart` and `isTieStop` set from them, as for any
  cue-note tie.
- `<tie time-only="...">`, which would limit the sound to some passes through a repeat, is not part
  of mx::api and is not written.

## Plan

One PR, closing #291: the design doc, the `PartialTie` struct and two `NoteData` fields with
equality lines, the writer and reader changes above, and api tests covering every row of the table
in both directions, the let-ring style pairs that must not change, and a cue note. No corpus file
holds a partial tie, so the round-trip baseline does not change.
