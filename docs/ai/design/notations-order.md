# The order of `<notations>` children

Tracking issue: webern/mx#507.

## Background

A MusicXML `<note>` carries its slurs, ties, tuplets, articulations, ornaments and other marks in a
`<notations>` element. The schema puts the editorial elements (`<footnote>`, `<level>`) first and
then an unbounded choice of everything else, so after the editorial elements any order is valid. `mx::api` does not record the order it read; `NotationsWriter` writes every note in
one fixed order (`src/private/mx/impl/NotationsWriter.cpp`, `getNotations`). That order was set in
#490:

1. ties: stops, continues, starts, then the let-ring tie
2. glissandos and slides
3. tuplets
4. slurs: stops, continues, starts
5. single marks, such as fermata, arpeggiate, dynamics and accidental mark, in the order the note
   lists them
6. `<articulations>`, then `<ornaments>`, then `<technical>`

Within one kind, a stop that closes a spanner from an earlier note comes before a start (#139), and
a spanner that starts and stops on the same note is written start first (#429, #431).

The api round trip (`make api-roundtrip`) reads each baseline corpus file through `mx::api`, writes
it back out, and compares the two documents element by element in order. Before comparing, the
harness brings the source (the expected side) into the shape the api writes wherever the difference
does not change the meaning: `<encoding>` children (#220), odd/even page margins (#277), a leading
`<print>` (#476, #477), and others in `src/private/mxtest/api/CorpusRoundtripMain.cpp`.

### Glossary

- Spanner: a mark drawn from one note to another, encoded as a `start` on the first note and a
  `stop` on the last, sometimes with `continue` in between. Ties (`<tied>`), slurs, tuplets,
  glissandos and slides are the spanners that sit directly in `<notations>`.
- Number: the `number` attribute that tells overlapping spanners of one kind apart. A missing number
  means number 1.
- Spanner group: all the ends of one spanner kind with one number, such as every `<slur number="2">`
  on a note.
- Chain: a note where one spanner ends and the next of the same kind and number begins, written
  stop, then start.
- Single-note spanner: a spanner that begins and ends on one note, written start, then stop.
- Expected side, actual side: the source document and the document `mx::api` wrote, as the
  round-trip comparison sees them.

## Problem

The round-trip comparison is strict about the order of `<notations>` children. A source that orders
`<notations>` children differently from the writer fails the round trip even when it means the same
music, so a file can never join the baseline because of a harmless export habit. The comparison
cannot simply ignore order, though, because within a spanner group the order is the music: a chain
and a single-note spanner hold the same two elements in opposite orders.

The writer's order itself also needs checking. #490 chose it from the corpus, but counted only the
ties, tuplets and slurs; where the marks and containers after them belong was not examined.

## Solution

The writer's order stays as it is; the corpus agrees with it wherever the corpus has evidence. The
comparison learns which reorders are harmless and absorbs them on the expected side.

### What the corpus says

The survey covered the 859 corpus files the round trip walks, of which 340 hold a `<notations>`:
46,348 `<notations>` elements, 5,416 of them with two or more children. Each count below is the
number of `<notations>` in which one kind comes before the other.

| Pair                       | Writer order | Reverse | Who writes the writer order    |
|----------------------------|-------------:|--------:|--------------------------------|
| tied, tuplet               |          211 |       0 | Finale 188, MuseScore 15, Sibelius 5 |
| tied, slur                 |          354 |       0 | Finale 157, Sibelius 88, MuseScore 87, NoteWorthy 22 |
| tuplet, slur               |          994 |     301 | MuseScore 611, Sibelius 278, Finale 105 |
| slur, articulations        |          356 |       2 | MuseScore 245, Sibelius 56, Finale 55 |
| tied, articulations        |          235 |       0 | Finale 159, Sibelius 54, MuseScore 22 |
| tuplet, ornaments          |          229 |       0 | Sibelius 208, Finale 12        |
| tied, ornaments            |          191 |       0 | Finale 153, MuseScore 36       |
| articulations, technical   |          123 |       7 | Finale 108, MuseScore 15       |
| slur, technical            |           80 |       0 | Finale 41, MuseScore 39        |
| tied, fermata              |           38 |       0 | Finale 28, MuseScore 10        |
| slur, ornaments            |           28 |       0 | MuseScore 23, Finale 3         |
| tied, arpeggiate           |           28 |       0 | Finale 14, MuseScore 14        |
| slur, fermata              |           18 |       0 | Finale 10, MuseScore 8         |
| articulations, ornaments   |           14 |      17 | MuseScore, Finale both ways    |
| fermata, articulations     |            6 |       6 | MuseScore; reverse by Finale and others |
| ornaments, technical       |            6 |       0 | MuseScore 4                    |
| arpeggiate, articulations  |            0 |       5 | MuseScore writes it after      |

The 301 slurs ahead of tuplets all come from two NoteWorthy Composer files
(`foundsuite/O_Holy_Night.xml` and `O_Holy_Night-Adam-1871.xml`). The exporter is identified from
`<encoding>/<software>`; Dolet is counted under the program it runs in. The corpus does not hold a
Dorico export. Glissando, slide and the let-ring tie never share a `<notations>` with another spanner, so
there is not any evidence for their place.

Within one spanner group the corpus agrees with the writer too. A tie chain is written stop, start
in 1,809 `<notations>` across 68 files, and a slur chain in 36 across 13 files. The start, stop
order appears for single-note spans: tuplets (227 in 4 files), ties (142 in 5 Finale files),
slurs (87 in 3 files), and one glissando and one slide.

The spanners come first, in the order ties, tuplets, slurs. The only exceptions are NoteWorthy's
slurs ahead of tuplets and two articulations ahead of a slur in `mjbsuite/freezing.xml` and its older
copy. Among the marks after them the corpus is split or thin. Articulations and ornaments go
either way, and so do fermata and articulations. Arpeggiate is the one mark where the only evidence
(MuseScore, 6 `<notations>` in 3 files) puts it after the containers while the writer puts it
before. Moving it would serve one exporter on six notes, and with the comparison below the order
no longer decides whether a file passes, so the writer keeps its order.

### What the comparison accepts

The harness compares each `<notations>` on the expected side with its counterpart on the actual
side. When both hold the same children and only the order differs, the expected children take the
actual order, provided that every spanner group keeps its relative order. Otherwise the expected
side is left alone and the comparison reports the difference as before.

```xml
<!-- source -->                       <!-- written -->
<slur type="stop"/>                   <tied type="stop"/>
<tied type="stop"/>                   <tuplet type="start"/>
<tuplet type="start"/>                <slur type="stop"/>
<!-- accepted: three kinds, each group in its own order -->

<slur number="2" type="stop"/>        <slur number="1" type="start"/>
<slur number="1" type="start"/>       <slur number="2" type="stop"/>
<!-- accepted: two numbers, two different slurs -->

<slur type="stop"/>                   <slur type="start"/>
<slur type="start"/>                  <slur type="stop"/>
<!-- rejected: a chain on one side, a single-note slur on the other -->
```

## Design

`alignNotationsChildOrder(expected, actual)` lives in
`src/private/mxtest/apiroundtrip/NotationsOrder.cpp`, with the other normalizations that only the
api round-trip uses. It matches children with `compareElements` from
`src/private/mxtest/corert/Compare.cpp`, and the unit tests call it directly.

- It walks both documents together, pairing element children by position the way `compareElements`
  does. It descends only into pairs with equal names, so it skips the parts where the documents
  have already diverged.
- At each `<notations>` pair with the same number of element children (two or more), it matches
  every actual child to the first unused expected child that `compareElements` finds equal. If any
  actual child does not have a match, it stops.
- Leading `<footnote>` and `<level>` children stay where they are. Only the choice after them is
  rearranged.
- A child's group is its element name and its `number` attribute, with a missing number read as 1.
  The rearrangement is applied only if, for every group, the matched expected children appear in
  increasing source order.
- Children without a `number` attribute, such as `<articulations>` or `<fermata>`, are grouped by
  name. Two of them keep their order, which is stricter than needed and never seen in the corpus.
- `<ornaments>` and `<technical>` are compared as whole elements. The order inside them, where wavy
  lines and hammer-ons live, is compared strictly as before.

`runRoundtrip` calls it after every other normalization and just before `compareElements`, because
matching children by content needs both sides in their final form. The `--dump` mode applies it too,
so the failure classifier sees what the comparison sees.

Unit tests in `src/private/mxtest/api/NotationsOrderCompareTest.cpp` run the comparison on small
hand-written scores: a cross-kind reorder, a different-number reorder and a reorder around two
identical children pass; a stop, start against start, stop on one slur or tie fails, as does a
reversed continue and stop, and a reorder inside `<ornaments>`. The `mxtest` binary also builds
`Compare.cpp` and `NotationsOrder.cpp` for these tests.

## Plan

One PR: the design doc, the harness change, the unit tests, and any corpus files that newly pass
listed in `roundtrip-baseline.txt`. The writer is unchanged.
