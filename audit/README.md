# audit/ -- MusicXML feature audit

A small Python tool (`python3 -m audit`) that inventories which MusicXML features
the test corpus uses, so we can make informed decisions about what the `mx::api`
public layer should expose.

A *feature* is an element plus the set of attribute names that appear on it.

## What it produces

1. `data/**/<name>.features.xml` -- one sidecar per corpus file, listing every
   element and attribute that file uses. Checked in. The round-trip test suites
   (corert, the Go/C ports, the api corpus walker) skip these.
2. `data/corpus.xml` -- a single aggregate: every element across the corpus,
   ordered by how many real-world ("wild") files use it, with per-attribute
   usage counts and pointers to example files. Distinguishes wild files from
   `data/synthetic/` files (which are built to cover the spec symbol by symbol,
   so they approximate "what is in the specification").

## Usage

```
make audit                       # files + corpus (skips existing sidecars)
make audit-force                 # rewrite every sidecar (use after a format change)

python3 -m audit files           # write missing *.features.xml sidecars
python3 -m audit files --force   # overwrite existing sidecars
python3 -m audit corpus          # (re)build data/corpus.xml
python3 -m audit all [--force]   # both
```

`files` skips sidecars that already exist unless `--force` is given, so the
common case (a new corpus file was added) only writes the new sidecar. Use
`--force` when the output format itself changes.

## Classifying api round-trip failures

```
make api-roundtrip-dump          # C++: write normalized expected/actual XML pairs
make api-roundtrip-classify      # Python: diff each pair, rank a worklist

python3 -m audit classify <dump_dir> [--data DIR] [--out FILE]
```

`classify` reads the dump directory produced by `make api-roundtrip-dump`
(`build/api/roundtrip-dump/`) and diffs each expected/actual pair structurally.
Drops/adds come from an order-free element **multiset**
(`Counter(expected) - Counter(actual)`); value/attribute/reorder differences come
from an alignment walk over the surviving structure. Each difference becomes a
**signature** (`drop:<tag>`, `add:<tag>`, `value:<tag>`, `attr:<tag>@<name>`,
`reorder:<parent>`), and a file's **distance** to passing is its count of unique
signatures. It writes `build/api/classified.json` and prints a worklist ranking
each signature by how many candidate files it is the sole blocker of.

Classification is purely **measured**: it does not consult any record of what
`mx::api` was believed to "support" -- whether a drop is
intended is a present-day human call (#214), not something the classifier
asserts. `--data` is accepted for compatibility but unused. The two steps are
kept separate: dumping is slow (runs the C++ pipeline over the whole corpus),
classifying is fast (pure Python), so classification can be iterated without
re-dumping. See `docs/ai/design/api-roundtrip-classifier.md`.

## Choosing mxbench's bench set

```
make bench-set                   # python3 -m audit bench-set [--out FILE]
```

`bench-set` writes `src/private/mxbench/bench-set.txt`, the files `mxbench run`
measures (see `docs/ai/design/mxbench.md`). It reads the wild sidecars and takes
each score's path from where its sidecar sits. A greedy set cover then picks the
file that adds the most uncovered elements and `element@attribute` pairs, until
every one used in a wild file is covered. Ties go to the smaller file, then to
the earlier path. The two largest wild files are added for size.

Files with an `.invalid` marker are not candidates. A file on which `mxbench`
fails a step goes in `EXCLUDED` in `bench_set.py`, with the reason; then rerun
`make bench-set`. `make audit` does not touch the bench set.

## Tests

```
make audit-test                  # python3 -m unittest discover -s audit/tests -t .
```

## Audited set

The audited files are exactly those the `corert` round-trip suite processes (see
`discover.py`): `*.xml`/`*.musicxml` under `data/`, excluding the
`expected`/`testOutput`/`generalxml`/`smufl` directories, `*.fixup.xml` sidecars,
and files with an `*.invalid` marker -- plus the tool's own outputs.

## Layout

| File | Responsibility |
|------|----------------|
| `discover.py`    | find the corpus files to audit (mirrors corert) |
| `extract.py`     | parse one file -> element/attribute surface |
| `featuresfile.py`| read/write the per-file `<feature-audit>` format |
| `summary.py`     | aggregate into `data/corpus.xml` |
| `classify.py`    | diff expected/actual round-trip dump pairs, rank the worklist |
| `bench_set.py`   | select mxbench's bench set from the sidecars |
| `__main__.py`    | CLI |
