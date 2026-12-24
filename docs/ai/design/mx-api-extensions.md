# mx::api extensions

## Background

`mx` has three layers. `mx::core` is generated from the MusicXML 4.0 XSD and mirrors the format
element for element. `mx::api` (`src/include/mx/api/`) is the public model: plain structs that hold
a score as parts, measures, staves, voices and notes, with every position given in ticks. `mx::impl`
translates between the two.

`mx::api` is a model of notated music. It is smaller than MusicXML on purpose. A MusicXML measure is
a stream: one cursor moves forward through `<note>` elements and is moved by `<backup>` and
`<forward>`, and where an element sits in that stream is part of what it means. `mx::api` replaces
the stream with containers and tick positions, so a user never writes a `<backup>`.

The api round trip (`make api-roundtrip`) is the correctness gate for this layer. It reads a corpus
file through `mx::api`, writes it back and compares the two documents. Three mechanisms let a file
pass even though the model is smaller than the format:

- The allow-list, `src/private/mxtest/api/roundtrip-baseline.txt`, names the 549 corpus files that
  pass. The other 313 eligible files are not checked.
- The harness normalizations in `src/private/mxtest/apiroundtrip/` and
  `src/private/mxtest/api/CorpusRoundtripMain.cpp` rewrite the source document, before the
  comparison, into the shape that mx writes wherever the difference does not change the music. See
  `docs/ai/design/divisions-normalization.md` and `docs/ai/design/notations-order.md`.
- Fidelity fields in the public headers record how a file spelled something so that the writer can
  spell it the same way: `ClefData::writeStaffNumber`, `OttavaStop::writeSize`,
  `PartData::writeSingleStaffCount`, `ScoreData::declaredMusicXmlVersion` and others.

MNX is the JSON notation format of the W3C Music Notation Community Group. LilyPond is a text
language for engraving. Neither is supported by mx; both appear in this document as examples of a
second backend.

### Glossary

- Backend: the code that reads or writes one file format. MusicXML is the only backend that mx has.
- Extension: everything one backend has to say about a score beyond what the model holds.
- Extension item, or item: one statement of an extension. It belongs to one backend and lives on
  one object of the score.
- Holder: an object of the score that carries extension items.
- Place: where an item goes relative to its holder: on it, before it, after it, or at a time
  inside it.
- Role: what an item is to the model, content or spelling.
- Content: an item that says something the model does not hold, such as the color of a clef.
- Spelling: an item that says how a backend writes something the model does hold, such as the
  number of divisions a part counts a quarter note in. Removing a spelling item never changes the
  music.
- Guard: the text that mx would write, stored in an item after the word `was`. The item applies
  only while mx still writes that text.
- Class: the kind of an item without the place it applies to, such as `set note/type@size`. Items
  of one class say the same sort of thing about different objects.
- Sidecar: a file next to a corpus file that lists the classes of the corpus file's extension, with
  a category for each.
- Policy: one corpus-wide file that holds the category decisions that sidecars inherit.
- Core write: the document `mx::core` writes for a file it parsed, without `mx::api` involved. It is
  the reference that an exact round trip is compared with.
- Exact: the api write of a score and its extension equals the core write of the same file,
  character for character.

## Problem

Users of `mx::api` keep needing things the model does not hold. Each need is legitimate: a
converter must write an attribute that a consuming program expects, an editor must give back the
file it was given, and a corpus file cannot join the allow-list until some element survives. The
model has answered each need the only way it could, by growing toward MusicXML. The public headers
grew from about 6,000 to about 12,000 lines in six months, and a large share of the growth is
fidelity fields and fields that mirror one MusicXML attribute.

This growth has four costs.

- The model drifts toward the format it was meant to abstract. Every field that exists because
  MusicXML has an attribute makes a second backend harder, because another format does not have
  that attribute.
- A user with an unmet need waits. A missing attribute is an issue, a design discussion, a change
  to three layers and a release. The user has no way to write the attribute in the meantime.
- The owner cannot decline. Saying no to a request leaves the user with no route, so every
  request is in effect accepted.
- The record of what the model does not support is scattered. Part of it is the list of files
  that are absent from the allow-list, and part is the code of the harness normalizations. A file
  outside the allow-list is unexamined: it may differ in one harmless attribute or it may lose
  music.

MusicXML itself is open-ended. Its schema has thirteen unbounded choices, valid documents can say
things that do not make musical sense, and programs disagree on how to write the same notation. A
model that tries to hold all of it becomes `mx::core` again. A model that holds less needs a place
for the rest.

## Solution

`mx::api` gains one format-neutral mechanism, the extension. The objects of the score that a
musician can point at each carry a list of extension items. An item names the backend it belongs
to, says where it goes relative to the object that holds it, and carries a statement in that
backend's small language. The model stores items and does not interpret them. The MusicXML backend
defines a statement language for MusicXML elements and attributes. Another backend defines another
language for the same slots.

```
               ScoreData
                 extensions: [ musicxml: document version 3.1 ]
                 parts[0]
                   extensions: [ musicxml: divisions 480 ]
                   measures[3]
                     extensions: [ musicxml: add <sound tempo="96"/>  (at tick 0) ]
                     staves[0].voices[1].notes[2]
                       pitch, duration, ...            the model
                       extensions: [ musicxml: set type@size "cue"
                                     lilypond: \once \override NoteHead.color = #red ]
```

Reading a file with extensions turned on fills the items with exactly what the model did not hold,
so that writing the score back gives the file again:

```cpp
ReadOptions options;
options.keepExtensions = true;
ScoreData score = getScore(document, options).value();

const NoteData &note = score.parts[1].measures[2].staves[0].voices[2].notes[0];
if (auto size = musicxml::attribute(note.extensions, "type", "size")) { /* "cue" */ }

std::cout << musicxml::describe(score);
```

```
score
  spelling  respell defaults/music-font@font-family "Maestro,engraved" was "Maestro, engraved"
part P2
  spelling  divisions 8
  spelling  voice-order s1v2 s1v1
  measure 3
    note s1 v2 @0 A4    content   set type@size "cue"
  measure 9
    spelling  seek @1 after note s1 v5 @1 D4
```

Authoring uses the same items. A program that builds a score attaches what the model does
not have a field for to the object it is building:

```cpp
note.extensions.add(musicxml::attribute("type", "size", "cue"));
note.extensions.add(musicxml::element("<play><mute>straight</mute></play>"));
measure.extensions.add(musicxml::at(0, "<sound tempo=\"96\"/>"));
part.extensions.add(musicxml::divisions(480));
```

The author does not say where `<play>` goes among the children of `<note>`. mx puts it where the
schema allows, and `mx::core` validates the result. A statement that MusicXML does not allow is
left out and reported as a diagnostic, so the written file is always valid.

Four properties make this work.

- Identity is containment. An item belongs to the object whose `extensions` member holds it. Copying
  a note copies its items, deleting a note removes them, and moving a note moves them. The score
  does not hold addresses that an edit can break.
- Items have one of two roles. Content is something the model lacks. Spelling is the way a backend
  writes something the model has. Spelling is a small closed vocabulary that the writer
  understands, so one item on a part can govern every duration in the part and keep doing so after
  the notes change.
- The model wins. An item never overrides a value the model holds. When an item and the model
  disagree, the model's value is written and a diagnostic names the item.
- The mechanism is open. Any MusicXML attribute or element can be written through a content item
  without a change to mx.

With the extension in place the test suite changes shape. Every corpus file is read with
extensions, written back, and required to be exact. Each corpus file has a sidecar that lists the
classes of items its extension holds, and every class has a category:

| Category        | Meaning                                                                        |
|-----------------|--------------------------------------------------------------------------------|
| `gap`           | The model should hold this one day.                                            |
| `non-semantic`  | The difference does not change notation, music or engraving.                   |
| `nonsense`      | The file is valid XML that is musically wrong, and the model refuses it.       |
| `non-idiomatic` | mx writes the same meaning in a different, correct way.                        |
| `extension-only`| The file's content is meaningful and the model declines to hold it.            |

The sidecars replace the allow-list and the harness normalizations. They are also the exact record
of what `mx::api` does not model: every `gap` is a line with a count and, when one exists, an
issue number.

## Design

### The seam in mx::api

`src/include/mx/api/ExtensionData.h` holds the whole of the mechanism that `mx::api` knows about.
No MusicXML word appears in it.

```cpp
enum class ExtensionRole { content, spelling };

// A choice type: on(), before(), after(), at(tick), at(tick, staffIndex).
class ExtensionPlace;

struct ExtensionItem
{
    std::string backend;   // "musicxml", "mnx", "lilypond"
    ExtensionRole role;
    ExtensionPlace place;
    std::string kind;      // the class, in the backend's words
    std::string body;      // the statement, in the backend's language
};

struct ExtensionData
{
    std::vector<ExtensionItem> items;
    ExtensionData &add(ExtensionItem item);
    std::vector<ExtensionItem> of(std::string_view backend) const;
    int remove(std::string_view backend);
};

void visitExtensions(const ScoreData &score,
                     const std::function<void(const ExtensionHolder &, const ExtensionData &)> &function);
```

A holder has a member `ExtensionData extensions`, which takes part in equality like any other
field. A score read without `ReadOptions::keepExtensions` has empty item lists, so code that does not use
extensions sees the same scores as before.

`kind` and `role` are derived from `body`. A backend's helper functions set them, and a backend
recomputes them when it reads an item, so a hand-built item with a wrong `kind` is corrected and
reported.

### Holders

The holders are `ScoreData`, `PartData`, `MeasureData`, `StaffData`, `VoiceData`, `NoteData`,
`DirectionData`, `BarlineData`, `ClefData`, `KeyData`, `TimeChoice` and `StaffDetailsData`. The
vectors that a user moves between notes (lyrics, marks, curve starts and stops) become holders as
the need for them shows in the sidecars.

Every piece of a document has exactly one home, found by the first rule that applies:

1. The holder that is written as that element. A `<clef>` belongs to its `ClefData`.
2. A path inside the element of the nearest enclosing holder. A `<slur>` belongs to its note at
   `notations/slur`.
3. A time inside a measure, when the element is a child of the measure that MusicXML ties to a
   time. An unmodelled `<sound>`, `<grouping>` or `<bookmark>` is `at` a tick of the measure, so
   deleting a nearby note leaves it in place.
4. A position beside a sibling holder, when the element is tied to the object that follows or
   precedes it. Elements between parts, part-list entries or credits are `before` or `after` one of
   them.
5. The spelling of the measure, when the piece is stream order or a cursor move.

The score encloses everything, so the rules cover the whole document.

Three cases have no single object in the model, and each has a fixed convention. Material about a
chord as a whole lives on the first note of the chord. Material that a format keeps once per
measure for all parts lives on the measure of the first part. Material about a spanner lives on the
object that holds the end it describes.

### Places

| Place    | Meaning                                                                             |
|----------|-------------------------------------------------------------------------------------|
| `on`     | The item says more about the holder itself.                                         |
| `before` | The item is a thing of its own, written next to the holder and ahead of it.         |
| `after`  | The item is a thing of its own, written next to the holder and behind it.           |
| `at`     | The item is a thing of its own at a tick inside a measure, optionally on one staff. |

`before` and `after` mean "next to the holder in the order the backend writes". A backend whose
format is unordered treats them as `on`. The tick of `at` is in the score's ticks, like every other
position in the model.

### Roles

The role is the one thing about an item that every backend can read. A `spelling` item is a
backend's promise that removing the item changes how the file is written and leaves the music as it
was. Every other item is `content`.

A backend may mark an item as spelling only when it can prove the promise: the statement belongs to
the closed spelling vocabulary, or the statement replaces a value with another that the backend has
checked to be equal. A statement that replaces a value with a different value is content, even
though it looks like a respelling. A file that says `dynamics="-1.11"`, which mx clamps to `0`, is
content.

### Rules for every backend

- The model wins. A content item applies only where the backend does not write anything from the model. A
  guarded item applies only while the backend writes the guard. When the model has a value in that
  place, the backend writes the model's value and reports the item.
- No item changes a position or a length that the model holds. A writer checks its cursor before
  every timed object and corrects it when an item left it elsewhere.
- No running state. An item governs the holder it is on and what the holder contains. It never
  governs "everything from here on".
- The nearest holder wins. A spelling item on a measure overrides the same kind on the part, which
  overrides the score.
- Only spelling covers many objects. A content item says one thing about one holder. This keeps a
  rule that was read from one file from changing objects that the user adds later.
- A stale item is skipped and reported. The diagnostic names the holder, the item and the reason.
- A writer carries the items of other backends wherever its format has a sanctioned slot for
  foreign data. Where the format does not have one, the writer drops spelling items and reports each
  content item as lost.

### The MusicXML statement language

The MusicXML backend's public header is `src/include/mx/musicxml/Extension.h`, namespace
`mx::musicxml`. It defines the statement language and helper functions that build and query items.
A statement is one line of text. `PATH` walks down from the element of the holder by element names,
and an empty path is the element itself. Siblings with one name are told apart by their `type` and
`number` attributes, then by order: `notations/tied:start`, `beam:2`, `notations/slur:start:1`,
`dot[2]`. A path never depends on the position of an element among differently named siblings.

Content statements are open. They cover any element and any attribute in the schema.

| Statement                         | Meaning                                                      |
|-----------------------------------|--------------------------------------------------------------|
| `set PATH@ATTR "value"`           | Give an element an attribute that mx does not write.         |
| `text PATH "value"`               | Give an element text that mx does not write.                 |
| `add [PATH] <xml/>`               | Add a child element where the schema allows it.              |
| `add [PATH] <xml/> first`         | Add it before every child mx writes.                         |
| `add [PATH] <xml/> after KEY`     | Add it behind the named sibling.                             |
| `replace PATH[@ATTR] "v" was "w"` | Write another value than the model's. Guarded.               |
| `omit PATH[@ATTR] was "w"`        | Leave out something mx writes. Guarded.                      |

An `add` statement on an item whose place is `before`, `after` or `at` adds a child of the measure
(or of the holder's parent) at that place.

Spelling statements are a closed vocabulary. The writer understands each one, so each keeps holding
after the score is edited. A spelling statement on a part or on the score covers everything inside.

| Statement                    | Holder                 | Meaning                                          |
|------------------------------|------------------------|--------------------------------------------------|
| `divisions N`                | part, measure          | Count a quarter note in N divisions.             |
| `voice-order s1v2 s1v1`      | part, measure          | Write the voices of a measure in this order.     |
| `seek @POS after KEY`        | measure                | A cursor move that mx would not write.           |
| `child-order PATH: a b c`    | any                    | The order of children where the schema is free.  |
| `decimals N SELECTOR...`     | score, part            | Write these numbers with N decimal places.       |
| `implicit SELECTOR`          | any                    | Leave out an attribute at its documented default.|
| `explicit SELECTOR`          | any                    | Write an attribute at its documented default.    |
| `split @POS`                 | measure                | Write `<attributes>` as two elements here.       |
| `respell PATH[@ATTR] "v" was "w"` | any               | Same value, other text. Guarded and checked.     |
| `document ...`               | score                  | Version, doctype, partwise or timewise.          |

`divisions` on a measure with place `at` covers the rest of that measure from the tick. That is the
one form for a `<divisions>` that changes inside a measure. A change of divisions partway through a
part is a `divisions` item on each measure it covers. `describe` prints such a run as one range.

`implicit` and `explicit` apply only to attributes whose default the MusicXML schema or
documentation defines, such as `barline@location="right"`. mx keeps the table. An omitted attribute
with no defined default is an `omit` statement, which is content, because its absence may mean
something.

`respell` is the open form of spelling. It records the file's text for a value the model holds,
such as `-15.00` for `-15`, and mx checks that both texts are the same number or the same list
before it marks the item as spelling.

A new spelling statement is a change to mx. Until mx has it, the same file is still written
exactly through guarded statements on each holder. The result is correct and verbose.

Two fallback statements exist for documents that the statements above cannot describe. `sequence`
on a measure holds the measure's children as the file has them, for a measure whose cursor moves do
not add up. `literal` on the score holds a whole element that the model cannot read, such as a
`<part>` that the part-list does not name. Both are guarded by what mx writes for the holder, and
any edit under the holder retires them. Their classes are marked as fallbacks.

Lengths inside a statement (`<duration>`, `<offset>`, a `seek` position) are written in quarter
notes as fractions, such as `1/2`. They are independent of both the file's divisions and the
score's `ticksPerQuarter`.

### Reading and writing MusicXML with extensions

Reading with `keepExtensions` produces items for exactly the difference between the file and what
mx writes for the score it read. For each holder, mx builds the core element it would write from
the freshly read api object and compares it with the core element that was parsed. Each difference
becomes the most specific statement that describes it: a spelling statement when one fits, then
`respell`, then a content statement. Spelling that every child of a part or of the score agrees on
is stored once on the container. The comparison works on core elements per holder, so partwise and
timewise documents are handled alike.

Writing applies items in a fixed order. The writer reads the spelling items of the score, the part
and the measure before it builds a measure, and they shape what it builds: the divisions, the voice
order, the cursor moves. It then builds each holder's core element from the model, applies the
holder's content and guarded statements, and parses the result with `mx::core`. A statement that
the schema rejects is left out and reported.

Reading with extensions costs about three times a plain read, because of the second build and the
comparison. A plain read and a plain write run the same code as without the mechanism.

### What an edit does

| Edit                                   | Result                                                        |
|----------------------------------------|---------------------------------------------------------------|
| Change a pitch or a mark               | Only that element changes. The note's items still apply.      |
| Change a length                        | The note's `<duration>` and the cursor moves after it change. |
| Delete, copy or move a note            | Its items go with it.                                         |
| Delete or insert a measure             | Other measures keep their items. The part's spelling applies. |
| Copy a measure to another part         | Content goes along. The new part's spelling applies.          |
| Set a model field that an item also sets | The model's value is written. The item is reported.         |
| Change a value under a guarded item    | The model's value is written. The item is reported.           |
| A length that the divisions cannot hold | That measure is written in a multiple of the divisions.      |

### Classes and the report

The class of an item is its verb, the element name of its holder, the path without sibling keys,
and the attribute: `set note/type@size`, `add direction/sound`, `divisions`, `voice-order`,
`respell note@default-y`. `ExtensionItem::kind` holds it. The set of class names is versioned, and
the version is part of every sidecar, because decisions are keyed on class names.

`musicxml::describe(score)` prints every item of a score as text, one line per item, with the
address of each holder in the score's terms: the part id, the measure number, and for a note the
staff, voice, position and pitch. Spelling on a container is printed once, where it is stored. The
report is for people, diffs and tools to read. It is output only: items are authored on holders,
where no address is needed.

### Fidelity fields leave the model

A field whose only job is to write back what was read is a spelling item. These fields move out of
the public headers into the MusicXML extension, one at a time: `ClefData::writeStaffNumber`,
`NoteData::writeStaffNumber`, `OttavaStart::writeDefaultSize`, `OttavaStop::writeSize`,
`PartData::writeEmptyVirtualInstrument`, `PartData::writeDeviceId`,
`PartData::writeSingleStaffCount`, `DirectionData::isStaffValueSpecified`,
`ScoreData::declaredMusicXmlVersion` and `ScoreData::musicXmlType`. Fields that control engraving,
such as `TupletData::writeActual` and `TimeChoice::isImplicit`, stay.

The doctrine gains a rule: a fact that only one format can express is an extension item, and a
field in `mx::api` is for a fact about the music.

### Other backends

The seam fixes four things for every backend: the holders, the places, the roles and the rules
above. A backend brings a name, a statement language, and helper functions in a namespace of its
own. The two sketches below test that the seam is free of MusicXML.

#### MNX

MNX has the same idea built in. Every MNX object accepts an `_x` member, a map from a vendor
namespace to an object, and the specification lets consuming software keep or discard it. The MNX
statement language addresses members with JSON Pointers relative to the object the holder is
written as, and its values are JSON.

```cpp
// content: another program's data on a chord, held by the chord's first note
chord.front().extensions.add(mnx::set("event/_x/forteNumbers", R"({"setClass": "3-11"})"));

// content: a comment on a measure
measure.extensions.add(mnx::set("measure/_c", R"("the autograph has a tie here")"));

// content: a hint on a voice
voice.extensions.add(mnx::set("sequence/directionHint", R"("lower")"));

// spelling: the file's id for an event, where mx would write another
note.extensions.add(mnx::respell("event/id", R"("ev4")", /*was*/ R"("e4")"));

// spelling: a hint the file left out
note.extensions.add(mnx::implicit("note/ties/0/targetType"));
```

```json
{"id": "ev4", "duration": {"base": "half"},
 "notes": [{"pitch": {"step": "C", "octave": 4}}, {"pitch": {"step": "E", "alter": -1, "octave": 4}}],
 "_x": {"forteNumbers": {"setClass": "3-11"}}}
```

How the seam maps onto MNX:

- `on` is a member of the object, or an entry under `_x`.
- `before` and `after` have no meaning in JSON, where members have no order and arrays are typed.
  The MNX backend treats them as `on`.
- `at` is native. MNX positions are fractions of a whole note, and the backend converts ticks.
- The voice holder is a `sequence`. The chord convention gives an event's data to its first note,
  and the measure convention gives a global measure's data to the first part's measure.
- An id statement is applied before any reference is written, because MNX spanners name their
  targets by id.

The MNX backend carries MusicXML items. Each `musicxml` item is written into `_x` of the MNX object
its holder becomes, under one mx namespace, with its role, place, class and body, and is read back
onto the same holder:

```json
{"duration": {"base": "quarter"}, "notes": [{"pitch": {"step": "A", "octave": 4}}],
 "_x": {"mx": {"items": [{"backend": "musicxml", "role": "content", "place": "on",
                         "kind": "set note/type@size", "body": "set type@size \"cue\""}]}}}
```

A score read from MusicXML, written to MNX, read from that file and written to MusicXML is exact
when two things hold: the items came back, and the model came back equal, so that every guard still
matches. The second condition is about the model and the MNX writer. The extension does not help
with it. Every model field that MNX cannot hold (positions, fonts, page layout, credits, pedal
marks) must travel in `_x` as well, or the model that comes back differs and guarded items retire.
The smaller and more neutral the model, the less there is to carry.

Three things do not survive, and the design does not try to save them:

- Music that MNX cannot hold, such as a measure longer than its time signature or different meters
  in different parts. The MNX writer reports it.
- Anything that a third program drops from `_x`, which the specification allows.
- States the model lacks. An MNX file can leave beaming to the reader. The model does not have
  that state, so the MusicXML written from it is unbeamed. Only a model field for "computed by the reader"
  fixes this. An extension item cannot.

MusicXML does not have a per-object slot for foreign data. The MusicXML writer drops MNX spelling items and
reports MNX content items as lost.

#### LilyPond

LilyPond is a write-only backend: its input is a programming language, and reading it in general
needs LilyPond. Its items are for authors, and the statement is LilyPond text.

```cpp
// content: a block setting on the score
score.extensions.add(lily::on("\\paper", "ragged-last-bottom = ##f"));

// content: an engraver on a part's staff
part.extensions.add(lily::on("\\with", "\\consists \"Ambitus_engraver\""));

// content: an override before the first note of a beam
note.extensions.add(lily::before("\\once \\override Beam.positions = #'(3 . 4)"));

// content: a break allowed in the middle of a long measure
measure.extensions.add(lily::at(6 * ticksPerQuarter / 4, "\\allowBreak"));

// spelling: write the part's pitches relative to the previous note
part.extensions.add(lily::spelling("\\relative c''"));
```

```lilypond
\paper { ragged-last-bottom = ##f }
\new Staff \with { instrumentName = "Flute" \consists "Ambitus_engraver" } \relative c'' {
  \once \override Beam.positions = #'(3 . 4) c8[ d e f] g4 a |
}
```

How the seam maps onto LilyPond:

- `on` needs a sub-address for score blocks (`\header`, `\paper`, `\layout`) and for `\with`, which
  the statement supplies.
- `before` and `after` are text ahead of and behind the note, which is the natural LilyPond form.
- `at` a tick where no note starts is written as a parallel voice of spacer rests,
  `<< { c''2. d''4 } { s4 \allowBreak } >>`.
- Spelling is a writing mode of a part or of the file, which is why spelling items sit on
  containers.

Both sketches use the same holders, places, roles and rules as MusicXML, and neither needs a field
in `mx::api`. When the items of two backends keep describing one concept, such as several
renderings of one source (MNX `scores` and LilyPond `\tag`), that concept is a candidate for the
model.

### Corpus sidecars

Two kinds of file describe the corpus.

`data/extension-policy.xml` is written by hand. It holds the category decisions, one `<rule>` per
fact. A rule matches classes by pattern, so one rule covers a whole class or a family of classes.

Each eligible corpus file has a sidecar next to it, `<name>.extension.xml`, written by a tool. It
is the measured inventory of the file's extension: one `<class>` line for each class, with the
number of items. A line takes its category from the policy rule that matches it, or carries a local
decision when this file differs from the rule. A file whose extension is empty has an empty
sidecar.

The corpus discoverers of the core round trip, the api round trip, the audit tool and the
generator tests skip `*.extension.xml` and `data/extension-policy.xml`, as they skip the audit
sidecars.

#### Policy file

| Element              | Attributes                                    | Meaning                         |
|----------------------|-----------------------------------------------|---------------------------------|
| `<extension-policy>` | `vocabulary`                                  | The root. Holds rules.          |
| `<rule>`             | `id`, `category`, `decided-by`, `issue`       | One decision.                   |
| `<match>`            | `class`, `value`, `was`, `when`, `files`      | What the rule covers.           |
| `<note>`             |                                               | Why. Required for `llm`.        |

- `category` is one of `gap`, `non-semantic`, `nonsense`, `non-idiomatic`, `extension-only`.
- `decided-by` is `human` or `llm`.
- `issue` is optional and holds an issue number of the mx repository.
- `class` is a pattern. `*` matches one path step or one attribute name. `**` matches any number of
  steps. `@%group` matches every attribute of an XSD attribute group, such as `@%print-style`.
- `value` and `was` narrow the match to items with that file value or that guard.
- `when` names one of a small set of checks that the test implements, such as `first-measure`.
- `files` is a path glob that limits the rule to part of the corpus.
- A rule has several `<match>` children when one fact appears as several classes.

The most specific match wins: a match with `value`, `was` or `when`, then a match without
wildcards, then `*`, then `**` or a group. At equal rank a match with `files` wins. Two winners is
an error that names both rules.

```xml
<extension-policy vocabulary="musicxml 1">
  <rule id="divisions" category="non-semantic" decided-by="human" issue="586">
    <match class="divisions"/>
    <note>The unit a part counts its lengths in. The music is the same in any unit.</note>
  </rule>
  <rule id="respell" category="non-semantic" decided-by="human">
    <match class="respell **"/>
    <note>The file spells a value the model holds another way: -15.00 for -15.</note>
  </rule>
  <rule id="octave-shift-size" category="nonsense" decided-by="human">
    <match class="replace direction/direction-type/octave-shift@size"/>
    <note>A size no ottava line means (27, 11, 1). The model narrows it to 8, 15 or 22.</note>
  </rule>
  <rule id="black" category="non-semantic" decided-by="llm">
    <match class="set note@color" value="#000000"/>
    <match class="set attributes/*@color" value="#000000"/>
    <note>Sibelius colors every object black, which is what a program draws with no color.</note>
  </rule>
  <rule id="voice-forward" category="gap" decided-by="llm">
    <match class="add measure/forward"/>
    <note>A forward that names a voice, which programs use for an invisible rest.</note>
  </rule>
  <rule id="trill-sound" category="gap" decided-by="llm">
    <match class="set **@%trill-sound"/>
    <note>How an ornament is played. Only wavy lines and glissandos carry these.</note>
  </rule>
</extension-policy>
```

#### Sidecar file

| Element               | Attributes                                              | Meaning                |
|-----------------------|---------------------------------------------------------|------------------------|
| `<extension-sidecar>` | `file`, `vocabulary`                                    | The root.              |
| `<not-exact>`         | `decided-by`, `issue`                                   | A known inexact file.  |
| `<class>`             | `name`, `value`, `was`, `when`, `count`, `category`     | One measured class.    |
|                       | then `rule`, or `decided-by` and `issue`                | Where the decision is. |
| `<note>`              |                                                         | Why. Required locally. |

- `name` is a concrete class without wildcards, because the line is measured.
- `count` is the number of items of the class in this file.
- `category` is always present. With `rule`, it repeats the rule's category, so a person reading
  one sidecar sees every decision and a search for `category="gap"` finds every file.
- A line with `decided-by` is a local decision that differs from the rule and says why.
- Lines are sorted by name, so the tool's output is stable.

```xml
<extension-sidecar file="recsuite/Dichterliebe01.xml" vocabulary="musicxml 1">
  <class name="add direction/sound" count="2" category="gap" decided-by="llm">
    <note>damper-pedal on a sound element next to the pedal marks of measure 26.</note>
  </class>
  <class name="add measure/forward" count="30" category="gap" rule="voice-forward"/>
  <class name="divisions" count="2" category="non-semantic" rule="divisions"/>
  <class name="implicit direction/direction-type/pedal@sign" count="2" category="non-semantic"
         rule="pedal-defaults"/>
  <class name="respell score/defaults/music-font@font-family" count="1" category="non-semantic"
         rule="respell"/>
  <class name="seek" count="22" category="non-idiomatic" rule="cursor-order"/>
  <class name="set direction/direction-type/words@xml:lang" count="1" category="gap" rule="xml-lang"/>
  <class name="set note/notations/tied@orientation" count="1" category="gap" rule="orientation"/>
</extension-sidecar>
```

```xml
<extension-sidecar file="ksuite/k013b_OrchestralScoreSibelius.xml" vocabulary="musicxml 1">
  <class name="add print/system-layout" count="30" category="non-semantic" decided-by="llm">
    <note>Parts P2 to P31 repeat the system margins of P1 with the same values. The corpus rule
      calls system layout on other parts nonsense. Here every copy agrees with P1.</note>
  </class>
  <class name="divisions" count="31" category="non-semantic" rule="divisions"/>
  <class name="implicit barline@location" count="31" category="non-semantic" rule="defaults"/>
  <class name="set attributes/clef@color" value="#000000" count="33" category="non-semantic"
         rule="black"/>
  <class name="set note@color" value="#000000" count="32" category="non-semantic" rule="black"/>
</extension-sidecar>
```

```xml
<extension-sidecar file="lysuite/ly41h_TooManyParts.xml" vocabulary="musicxml 1">
  <class name="literal score/part" count="1" category="nonsense" decided-by="human">
    <note>A part that the part-list does not name.</note>
  </class>
</extension-sidecar>
```

#### What the gate asserts

`make api-extension` runs every eligible corpus file and fails when any of these holds:

- A corpus file is missing its sidecar, or a sidecar is missing its corpus file.
- The vocabulary of a sidecar or of the policy differs from the vocabulary of the build.
- The api write of the score and its extension differs from the core write. A file marked
  `<not-exact>` fails when it becomes exact, so the mark is removed.
- An item of the extension is not matched by a line of the sidecar, a line does not match an
  item, or a count differs.
- A line is undecided, names a rule that is not the winning rule, or repeats a category that
  differs from its rule.
- A local decision gives the same category as the rule it overrides.
- A fallback class (`sequence`, `literal`) lacks a local decision.
- An item on a `respell` line fails the equal-value check.
- No sidecar uses a rule of the policy.

The comparison is against the core write, so the gate does not normalize either side. Both sides come from
the same build.

The inventory is what protects the model. When a change makes the model lose something, the round
trip stays exact, because the extension picks the loss up. The sidecar is what fails: a new class
appears or a count rises. A change that makes the model hold more removes lines or lowers counts,
and the sidecar diff in the PR is the evidence of what became supported.

#### Tools

- `make api-extension-sidecars` rewrites the sidecars from a fresh read. It keeps local decisions
  whose line still exists, leaves lines decided by a human untouched, and prints the change per
  class. A higher count or a new class needs a decision. A lower count or a vanished line is accepted.
- `make api-extension-undecided` prints the worklist for deciding: each undecided class with its
  files, counts, sample items and the schema documentation of the element.
- `make api-extension-report` writes the record of what `mx::api` does not model: the number of
  exact files, the number of files that do not have a `gap` line, and one table per category sorted by reach,
  with the issue of each rule.

In the report, the `gap` table is the model backlog and the `non-idiomatic` table is the writer
backlog. The `nonsense` and `extension-only` tables are the refusals, with reasons.

The `*.features.xml` sidecars of the audit tool stay as they are. They record what the corpus
uses, and the extension sidecars record what the model leaves to the extension.

### Alternatives

#### A separate document beside the score

A text document with one statement per line, addressed by part id, measure number and note
position, leaves `ScoreData` untouched and reads well. Its addresses are a second identity for
every object, and structural edits break them: inserting one measure misplaces every later
statement. The report keeps the readable form, and its addresses are never parsed.

#### The measure as a stored stream

Keeping each measure's MusicXML sequence with references to model objects answers placement by
list position. The references are positional, so they need realignment after an edit, and the
sequence is MusicXML-shaped data for every measure of every score. The `sequence` fallback keeps
the idea for the measures that need it.

#### Generic XML edits found by a whole-document diff

One undifferentiated kind of item is exact and simple. It produces thousands of items for one fact,
such as a `<duration>` for every note of a part whose divisions differ, and items that depend on
each other break when the user edits a length. The closed spelling vocabulary exists to state such
a fact once.

#### Typed symbols for MusicXML

A C++ type for every element and attribute repeats `mx::core` in the public surface. A statement
language in text keeps the surface small and still reaches everything in the schema, with
`mx::core` as the validator.

#### Accounting in the reader

The reader can record which core members it used and hand over the rest, without a second build.
It is cheaper, and it misses every value that the reader reads and the writer spells differently.
It remains a way to make discovery faster behind the same items.

## Plan

Each stage leaves the suite green. The allow-list and the harness normalizations stay until stage 5
removes the need for them.

1. The seam. Add `ExtensionData.h`, the `extensions` member on the holders, equality, and
   `visitExtensions`. No backend reads or writes items. Every existing gate is unchanged.
2. The MusicXML extension. Add `mx/musicxml/Extension.h`, `ReadOptions::keepExtensions`, discovery
   on read, application on write, and `describe`, with unit tests for each statement and each edit
   in the table above. Add `make api-extension-exact`, which compares every eligible corpus file
   with the core write and holds a short list of files that are not exact.
3. The inventory. Fix the class vocabulary as `musicxml 1` and generate an undecided sidecar for
   every eligible file. `make api-extension` checks exactness and the inventory, and it lists
   undecided lines as a report. A file on the allow-list may hold only classes that a harness
   normalization explains.
4. The decisions. Write `data/extension-policy.xml`: first one rule per harness normalization,
   each with the normalization's comment as its note, then the remaining classes by reach. An
   undecided line, a stale rule and a redundant local decision become failures. Add the report.
5. The switch. Run `make api-roundtrip` and `make api-extension` side by side until no case exists
   where the first fails and the second passes. Then `make api-extension` replaces
   `make api-roundtrip` in `make test-all` and in CI, and the allow-list is deleted.
6. The cleanup. Delete the harness normalizations in `src/private/mxtest/apiroundtrip/` and
   `CorpusRoundtripMain.cpp`, their comparison tests, the discovery and dump modes, and the
   failure classifier with its skill and design doc, one PR per normalization. The comparison code
   of the core round trip stays.
7. The model. Move the fidelity fields out of the public headers, one field per PR. Each PR
   removes the field, lets the extension carry the fact, and updates the sidecars under a rule
   decided in the same PR. The sidecar diff shows how many files relied on the field.

Stages 1 to 3 need no decisions about categories. Stage 4 is where the owner's judgement enters:
the rules with the widest reach, every `nonsense` and `extension-only` rule, and which gaps get
issues. An LLM can draft the rest with `decided-by="llm"` and an evidence note, and the report
shows what share of the decisions a human has made.
