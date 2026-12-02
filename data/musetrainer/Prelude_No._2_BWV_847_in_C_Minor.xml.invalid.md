# Prelude_No._2_BWV_847_in_C_Minor.xml: invalid, but supported by mx

This file is not valid against the MusicXML XSD, and it stays in the corpus on purpose: `mx`
decided to support this malformed file, so the corpus runs it.

Violation: five `<note>` elements in measure 34 are cue notes (`<cue/>` first child) that also
contain a `<tie>` child. The schema disallows `<tie>` inside cue notes; the `cue` branch of the
note content model is:

    cue, full-note, duration   (no tie element)

The note-type documentation in musicxml.xsd confirms this: "Cue notes have a duration element, as
do forward elements, but no tie elements." MuseScore 2 and 3 write this pattern.

## How mx handles it

The C++ `mx::core` parser skips the `<tie>` on a cue note and records a diagnostic (see
`[import.skip-elements]` in `gen/cpp/config.toml`). The file therefore loads, and the `<tie>`
elements are absent from the re-serialized output. `Prelude_No._2_BWV_847_in_C_Minor.fixup.xml`
removes them from the expected side of the corert comparison.

## Why this is not a `.invalid` marker

A `.xml.invalid` marker makes every corpus-walking suite skip the file, which is the right thing
for a file `mx` refuses. This file is the opposite case, so the marker is a `.invalid.md` note
instead. The C++ suites and the audit run the file. The toy Go and C targets have no
`skip-elements` support and reject it, so they skip any file with a `.invalid.md` note.

See `data/README.md`.
