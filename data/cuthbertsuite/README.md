# cuthbertsuite

A selection of files from Michael Scott Asato Cuthbert's MusicXML test suite (issue #240).

- Source: https://github.com/cuthbertLab/musicxmlTestSuite (now stewarded by the W3C Music
  Notation Community Group)
- Commit: `0618bdee1bfcb965ffdd9f4e52271c909d744fd1`
- License: MIT, see `LICENSE` in this directory (copied verbatim from the source repo)
- Copyright: originally (c) 2010-2016 Reinhold Kainhofer and the GNU Lilypond project; (c)
  2016-2026 Michael Scott Asato Cuthbert

The files are unmodified copies, kept under their upstream names.

## Why only these files

The Cuthbert suite is a fork of the Lilypond unofficial test suite, which `mx` already carries in
`data/lysuite`. Most of its files are the same tests, updated in place. Adding a file slows the
corpus run and grows the repository, so a file was added only if it brings MusicXML structure that
the existing corpus does not exercise.

Each of the 184 `.musicxml` files was scanned for its element names, parent/child element pairs,
`element@attribute` names, and enumeration-like attribute and text values. That set was compared
with the same set taken from every file the `corert` suite reads under `data/`. Seven files are
byte-identical to an `lysuite` file and another 144 bring nothing new. Of the 33 that bring
something, 24 were rejected because they add only one or two values of an enumeration the corpus
already exercises (`placement="below"`, `print-object="no"`, `type="maxima"`) or free text
(`voice` X). The 9 below were kept.

## What each file adds

| File                                     | New coverage                                                                                                                      |
|------------------------------------------|-----------------------------------------------------------------------------------------------------------------------------------|
| `01g-Pitches-AllArrowAccidentals.musicxml` | 12 `accidental` values: the arrow accidentals (`arrow-up`, `sharp-down`, `flat-flat-up`, ...)                                      |
| `01h-Pitches-TurkishPersian.musicxml`      | 14 `accidental` values: Turkish and Persian accidentals (`koron`, `slash-flat`, `sharp-1` to `sharp-5`, `flat-1` to `flat-4`, ...) |
| `11i-TimeSignatures-Alternate.musicxml`    | all five `time-relation` values (`bracket`, `equals`, `hyphen`, `slash`, `space`)                                                  |
| `13e-KeySignatures-Cancel.musicxml`        | `cancel@location` values `right` and `before-barline`                                                                             |
| `31a-Directions.musicxml`                  | `principal-voice@symbol="plain"`, `principal-voice@type="stop"`, `staff-divide@type="up-down"`, `string-mute@type="off"`, `words@enclosure="oval"` |
| `32e-Fermatas.musicxml`                    | `fermata` shapes `double-angled`, `double-dot`, `double-square`, `half-curve`                                                     |
| `33k-Tie-Types.musicxml`                   | `tied@type="let-ring"`, which `mx::api` models as `NoteData::tieLetRing`                                                          |
| `43g-MultiStaff-PartSymbol.musicxml`       | a visible `part-symbol` (`square`, spanning staves 2-3); the corpus only had `none`                                                |
| `46h-Barline-Fermata.musicxml`             | `fermata` as a child of `barline`                                                                                                 |
