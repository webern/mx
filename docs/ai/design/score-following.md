# Score following in `mx::api` (`listen`, `listening`, `player`)

Tracking issue: webern/mx#528.

## Background

MusicXML 4.0 added a small vocabulary for score-following software: an application that listens to
a live performer, works out where the performer is in the score, and drives an accompaniment (or
grades the performance) to match. The vocabulary has three parts.

- `<player>`, declared in a `<score-part>`, names one of the people who play the part. A part can
  have several players (divisi strings, a shared wind line), and one player can play several
  instruments.
- `<listen>`, the last child of a `<note>`, holds instructions about that one note: whether to
  assess it (`<assess>`), whether the accompaniment waits for it (`<wait>`), and an open-ended
  `<other-listen>`.
- `<listening>` holds changes that hold from a point in the music onward: the synchronization
  style (`<sync>`) and an open-ended `<other-listening>`. It appears inside a `<direction>` or on
  its own in a measure, between the notes, and it can carry its own `<offset>`.

Every item inside `<listen>` and `<listening>` takes two optional attributes that narrow who and
when it applies to. `player` is an IDREF naming a `<player>` of the same part; leaving it out means
every player. `time-only` lists the times through a repeated section, such as `1, 3`; leaving it
out means every time.

```xml
<score-part id="P1">
  <part-name>Violin</part-name>
  <player id="P1-solo"><player-name>Soloist</player-name></player>
</score-part>
...
<direction>
  <direction-type><words>a tempo</words></direction-type>
  <listening><sync type="mostly-tempo" player="P1-solo"/></listening>
</direction>
<note>
  ...
  <listen><wait player="P1-solo" time-only="2"/></listen>
</note>
```

### Glossary

- Score following: software tracking a live performer's position in the score.
- Accompaniment: the parts the score-following application plays back in time with the performer.
- Assessment: an application grading the performer note by note. By default it assesses every note
  except cue notes; `<assess>` overrides that for one note.
- Player: one performer of a part, MusicXML's `<player>`.
- Pass: one time through a repeated section, counted from 1. MusicXML's `time-only` attribute is a
  list of passes. The api calls the list `passes`.
- Sync: the synchronization style, from strict event matching to loose tempo following, MusicXML's
  `<sync>`. Latency is the delay in milliseconds the application should expect from the performer.

## Problem

`mx::api` does not read any of this vocabulary. `MeasureReader.cpp` skips the measure-level
`<listening>` on purpose, `<listen>` is ignored on notes, and `<player>` is ignored on the score
part. A program
that builds a practice or accompaniment score with mx cannot write it, and one that reads such a
score loses it on the way in. The corpus exercises every element in `data/synthetic/`, and those
fixtures cannot pass the api round-trip today.

Skipping was the right call while the api had larger gaps: the elements are new in 4.0, rare in
real files, and they bring two shapes the api works to avoid. The `player` attribute is an id
reference that can dangle, and `<listening>` is a change that holds from here onward, which reads
like running state. Those two shapes are why this needs a design rather than a mirror of the
schema.

## Solution

Players become a list on the part. Note-level instructions become a `listen` field on `NoteData`,
and from-here-onward changes become a `listening` field on `DirectionData`. Each instruction is a
small struct that carries its own `player` and `passes`, so it reads correctly when copied out on
its own.

```
PartData
  players: vector<PlayerData>              <player>
    id: optional<Id>, name: string
  measures / staves / voices / notes
    NoteData::listen: ListenData           <listen>
      assessments: vector<AssessData>        <assess>
      waits:       vector<WaitData>          <wait>
      others:      vector<OtherListeningData> <other-listen>
  measures / staves / directions
    DirectionData::listening: ListeningData <listening>
      syncs:  vector<SyncData>               <sync>
      others: vector<OtherListeningData>     <other-listening>
      offset: optional<int>                  <offset>

every instruction struct:
  player: optional<Id>   absent = every player of the part
  passes: vector<int>    empty  = every pass
```

Authoring the example from the Background:

```cpp
using namespace mx::api;

auto soloist = PlayerData{};
soloist.id = Id{"P1-solo"};
soloist.name = "Soloist";
part.players.push_back(soloist);

auto sync = SyncData{};
sync.type = SyncType::mostlyTempo;
sync.player = Id{"P1-solo"};
direction.listening.syncs.push_back(sync);

auto wait = WaitData{};
wait.player = Id{"P1-solo"};
wait.passes = {2};
note.listen.waits.push_back(wait);
```

A direction whose only content is `listening` is written as a standalone `<listening>` in the
measure, the way a direction holding only a `SoundData` is written as a standalone `<sound>`. The
reader does the reverse, so both MusicXML homes of `<listening>` share one api home.

The player reference stays an id. A player is declared once and named by many notes and
directions, so containment does not fit, and an index into `players` would change meaning when a
player is inserted or removed. This is the same trade `NoteData::instruments` makes with
`InstrumentData::uniqueId`, and it fails the same way: a reference to a player the part does not
declare is not written, and the write reports an error diagnostic.

A sync change is stored as an event at its position, not denormalized onto each measure. Sync state
is held per player and per pass, changes mid-measure, and has an application-defined starting
state, so a per-measure field would have to be a positioned map of maps. `SoundData::tempo` and
`SoundData::pizzicato` are also from-here-onward changes, and the api already stores them as
events at their position.

## Design

### Types

A new header, `src/include/mx/api/ListeningData.h`, holds the instruction types, and
`src/include/mx/api/PlayerData.h` holds `PlayerData`. Every field has a default and an equality
line. Each struct is listed with the MusicXML it maps to.

| api                                      | MusicXML                                | default            |
|------------------------------------------|-----------------------------------------|--------------------|
| `PlayerData::id` (`std::optional<Id>`)   | `player@id`                             | empty              |
| `PlayerData::name` (`std::string`)       | `<player-name>`                         | empty              |
| `AssessData::isAssessed` (`bool`)        | `assess@type`                           | `true`             |
| `WaitData`                               | `<wait>`                                | (targeting only)   |
| `OtherListeningData::type`, `::value`    | `@type`, text of `<other-listen(ing)>`  | empty              |
| `SyncData::type` (`SyncType`)            | `sync@type`                             | `SyncType::event`  |
| `SyncData::latencyMilliseconds`          | `sync@latency` (`std::optional<int>`)   | empty              |
| `ListeningData::offset`                  | `<listening><offset>`, in ticks         | empty              |
| `player` on every instruction            | `@player`                               | empty              |
| `passes` on every instruction            | `@time-only`                            | empty              |

`SyncType` is `none, tempo, mostlyTempo, mostlyEvent, event, alwaysEvent`. The schema requires
`sync@type`, so the enum has no `unspecified` enumerator. It defaults to `event`, plain score
following, because `none` would turn following off for a user who forgot to set it.

`OtherListeningData` serves both `<other-listen>` and `<other-listening>`, which share one schema
type. `passes` is the api's name for `time-only`; the other elements that carry `time-only`
(`<lyric>`, `<notations>`, `<sound>`) use the same name when they are modeled.

`NoteData::listen` and `DirectionData::listening` are plain structs, not `std::optional`. MusicXML
requires at least one child in `<listen>` and `<listening>`, so an optional holding empty vectors
would be a state the writer cannot write; empty vectors mean the element is absent.
`isDirectionDataEmpty` counts a non-empty `listening` as content.

### Positions and offsets

`DirectionData::tickTimePosition` is where the listening change belongs. `ListeningData::offset`
is a fidelity field in the style of `DirectionData::offset` (doctrine principle 7): leave it empty
when authoring. When set, the change takes effect `offset` ticks after the point where the
direction takes effect. MusicXML gives the `<listening>` offset precedence over the `<direction>`
offset, and the api inherits that rule.

The reader places a standalone `<listening>` on staff 0 with `isStaffValueSpecified = false` at the
cursor tick, as `MeasureReader::parseSound` does for `<sound>`, and copies its `<offset>` into
`ListeningData::offset`. The writer handles a standalone `<listening>` the way `DirectionWriter`
handles a standalone `<sound>`: when the anchor is off the cursor tick and `offset` is empty, it
synthesizes the `<offset>`. A direction with a `SoundData` and a `listening` but without direction
types is written as a standalone `<sound>` followed by a standalone `<listening>`. The writer never
writes the `sound` attribute of the listening `<offset>`.

### Ordering

`<listen>` and `<listening>` allow their children in any order. The writer emits assessments, then
waits, then others; and syncs, then others. Order inside each vector is kept. The instructions are
independent of one another, so the order does not carry meaning, and the normalization is documented.

### Players and references

The reader fills `PartData::players` from `<score-part>/<player>` in order. The writer writes each
player in order. A player with an empty `id` is given one the way `PartWriter::partInstrumentId`
synthesizes instrument ids; such a player cannot be the target of a reference.

The writer resolves each `player` against the ids of the same part's `players`, as
`NoteWriter::setInstruments` does with `cursor.partInstrumentIds`. The reader keeps a reference as
read even when it dangles; `IdIntegrity.cpp` already reports `danglingIdReference` on load, and the
writer then drops the instruction with its own diagnostic.

### Diagnostics on write

| condition                                      | result                        | diagnostic               |
|------------------------------------------------|-------------------------------|--------------------------|
| `player` is not a player of the part           | the instruction is dropped    | error, `droppedData`     |
| a pass below 1                                 | written as 1 (`TimeOnly`)     | warning, `valueAdjusted` |
| `latencyMilliseconds` below 0                  | written as 0                  | warning, `valueAdjusted` |
| `OtherListeningData::type` is empty            | the instruction is dropped    | error, `droppedData`     |
| `listening.offset` set with empty vectors      | the `<listening>` is dropped  | error, `droppedData`     |

Dropping an instruction aimed at an undeclared player keeps its meaning: it was aimed at a player
who does not exist, so it applies to nobody. Writing it without the `player` attribute would widen
it to every player. Two instructions of the same kind with the same player and passes are written
as given; the schema says they should differ but does not require it.

### Code touched

- `MeasureReader.cpp`: replace the two `isListening()` skip sites with a `parseListening` that
  mirrors `parseSound`. The `PartReader.cpp` staff-count switch keeps `listening` as a no-op.
- `DirectionReader.cpp` / `DirectionWriter.cpp`: the `<listening>` child of `<direction>`, and the
  standalone branch.
- `NoteReader.cpp` / `NoteWriter.cpp`: `<listen>`.
- `PartReader.cpp` / `PartWriter.cpp`: `<player>`, and the part's player ids on the write cursor.
- Shared read and write helpers for `player` and `passes`, named per the no-anonymous-namespace
  rule in AGENTS.md.

Header comments follow the `mx-api-doctrine` and `mx-comments` skills: they explain score following
to a musician, say that a note is assessed by default unless it is a cue note, and describe `wait`
as the place an accompaniment holds for the performer.

### Fixtures

The synthetic fixtures `assess`, `wait`, `other-listen`, `sync` and `other-listening` reference
`player="id3"` without declaring it, which is not valid MusicXML. Each gets a
`<player id="id3"><player-name>x</player-name></player>` in its `<score-part>`, so the reference
resolves and the file can pass the api round-trip. `make audit` refreshes the sidecars. A new
fixture, `data/custom/score-following.musicxml`, covers what the synthetic files miss: several
players, a standalone `<listening>` with an `<offset>`, a `<listening>` inside a `<direction>` with
words, and `time-only` lists with more than one pass.

## Plan

Three PRs, each passing `make test-all` and `make fmt-check`, each adding what it unblocks to
`roundtrip-baseline.txt`.

1. Players: `PlayerData.h`, `PartData::players`, read and write `<player>`, and the write cursor's
   player ids. Adds `synthetic/player.4.0.xml` and `synthetic/player-name.4.0.xml` to the baseline.
2. Note instructions: `ListeningData.h` with `AssessData`, `WaitData`, `OtherListeningData` and
   `ListenData`, the `passes` and `player` helpers, and `NoteData::listen`. Repairs the `assess`,
   `wait` and `other-listen` fixtures and adds them to the baseline with `synthetic/listen.4.0.xml`.
3. Listening changes: `SyncType`, `SyncData`, `ListeningData`, `DirectionData::listening`, the
   standalone `<listening>` read and write, and the `isListening()` skip sites. Repairs the `sync`
   and `other-listening` fixtures, adds `data/custom/score-following.musicxml` (bumping the pinned
   count in `CoreRoundtripTest.cpp`); baseline: these and `synthetic/listening.4.0.xml`.

Each PR adds api tests in `src/private/mxtest/api/ScoreFollowingApiTest.cpp` for authoring, the
diagnostics above, and the read of each fixture.
