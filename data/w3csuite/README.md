# w3csuite

A selection of test files from the MusicXML specification repository (issue #240).

- Source: https://github.com/w3c/musicxml (`tests/files/`)
- Commit: `47eafbadb3059530b18b3a9914c239ff7325a415`
- Specification: MusicXML 4.1 (in development), by the W3C Music Notation Community Group
- License: the repository has no separate license file. Its schema header reads "Copyright (c)
  2004-2026 the Contributors to the MusicXML Specification, published by the W3C Music Notation
  Community Group under the W3C Community Contributor License Agreement (CLA)"
  (https://www.w3.org/community/about/agreements/cla/). The CLA grants anyone a copyright license
  to reproduce, modify and distribute the material, on condition that a derivative work credits
  the specification by name and version. This file is that credit.

## What was examined

The repository holds 21 complete MusicXML files: 8 Schematron test inputs under `tests/files/` and
13 documentation examples under `docs/src/data/examples/musicxml/`. Its `tests/files/musicxml-tests`
is a submodule pointing at the Cuthbert suite, which is covered by `data/cuthbertsuite`. The
roughly 300 element examples in the documentation are fragments, not documents, and were not
considered.

Every file declares MusicXML 4.1 (or no version), and 9 of the 21 use 4.1 constructs that fail the
4.0 schema `mx` targets. Of the 12 that validate against 4.0, only one adds MusicXML structure the
corpus does not already exercise; the others add at most a single enumeration value
(`beam@fan="rit"`, `glyph@type="percussion-clef"`) or nothing.

## Files

| File                                       | Upstream name                    | New coverage                             |
|--------------------------------------------|----------------------------------|------------------------------------------|
| `repeats-jumps-schematron-invalid.musicxml` | `repeats-jumps.invalid.musicxml` | `segno` and `coda` as children of `barline` |

The "invalid" variant was chosen because it is the only file with both `segno` and `coda` in a
`barline`; its valid sibling, `repeats-jumps.musicxml`, has only the `coda`.

The file was renamed because a `.invalid` infix reads like `mx`'s own invalid-file marker (see
`data/README.md`). Upstream, "invalid" means that it fails the repository's Schematron rules for
repeats and jumps (a `dalsegno` with no matching `segno`), not the schema; it is schema-valid
MusicXML 4.0.

Two edits were made, both on the root element:

- `version="4.1"` became `version="4.0"`. The file uses no 4.1 construct, and `corert` skips a
  document that declares a version newer than the one `mx` supports.
- The `xsi:noNamespaceSchemaLocation` attribute was removed. XML Schema allows it on any element,
  but `mx::core` rejects it as an unknown attribute (#580). The `xmlns:xsi` declaration stays.
  Restoring the attribute is the regression test for that fix.
