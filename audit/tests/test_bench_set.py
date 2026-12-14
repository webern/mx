"""Tests for the bench-set selector (audit/bench_set.py).

Builds a small data/ tree of score files and sidecars and checks the
candidate rules, the greedy cover and its tie-breaking, the large files, and
that the output does not depend on the order files are found in.

Run with: python3 -m unittest audit.tests.test_bench_set
"""

from __future__ import annotations

import io
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from audit import bench_set, featuresfile
from audit.extract import FileFeatures

_LARGE_A, _LARGE_B = bench_set.LARGE_FILES


class BenchSetTest(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        self.data = Path(self._tmp.name) / "data"
        self.data.mkdir()
        self._add(_LARGE_A, {"score-partwise": set()}, size=900)
        self._add(_LARGE_B, {"score-partwise": set()}, size=800)

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def _add(
        self,
        rel: str,
        elements: dict[str, set[str]],
        size: int = 10,
        recorded: str | None = None,
    ) -> Path:
        score = self.data / rel
        score.parent.mkdir(parents=True, exist_ok=True)
        score.write_text("x" * size, encoding="utf-8")
        ff = FileFeatures(audited=recorded or rel, version="4.0", root="")
        ff.elements.update(elements)
        sidecar = score.with_name(Path(rel).stem + ".features.xml")
        featuresfile.write(ff, sidecar)
        return score

    def _rels(self) -> list[str]:
        return [c.rel for c in bench_set.candidates(self.data)]

    def _select(self) -> tuple[list[str], list[str]]:
        picks, large = bench_set.select(bench_set.candidates(self.data))
        return [p.rel for p in picks], large

    # --- candidates ------------------------------------------------------- #

    def test_synthetic_invalid_and_excluded_are_not_candidates(self) -> None:
        self._add("synthetic/note.3.0.xml", {"note": set()})
        bad = self._add("lysuite/bad.xml", {"note": set()})
        bad.with_name(bad.name + ".invalid").write_text("broken", encoding="utf-8")
        self._add("lysuite/excluded.xml", {"note": set()})
        self._add("lysuite/ok.musicxml", {"note": set()})
        with mock.patch.dict(bench_set.EXCLUDED, {"lysuite/excluded.xml": "test"}):
            rels = self._rels()
        self.assertEqual(rels, sorted([_LARGE_A, _LARGE_B, "lysuite/ok.musicxml"]))

    def test_path_comes_from_the_sidecar_location(self) -> None:
        self._add("moved/here.xml", {"note": set()}, recorded="elsewhere/there.xml")
        self.assertIn("moved/here.xml", self._rels())
        self.assertNotIn("elsewhere/there.xml", self._rels())

    def test_sidecar_without_score_is_skipped_with_a_warning(self) -> None:
        score = self._add("lysuite/gone.xml", {"note": set()})
        score.unlink()
        warnings: list[str] = []
        rels = [c.rel for c in bench_set.candidates(self.data, warnings.append)]
        self.assertNotIn("lysuite/gone.xml", rels)
        self.assertEqual(len(warnings), 1)

    def test_attributes_are_features(self) -> None:
        keys = bench_set.feature_keys({"note": {"print-object"}, "rest": set()})
        self.assertEqual(keys, frozenset({"note", "note@print-object", "rest"}))

    # --- greedy cover ----------------------------------------------------- #

    def test_greedy_covers_every_feature_with_few_files(self) -> None:
        self._add("a/big.xml", {"note": {"x"}, "rest": set(), "chord": set()})
        self._add("a/sub.xml", {"note": set(), "rest": set()})
        self._add("a/other.xml", {"beam": set()})
        picks, _ = self._select()
        self.assertEqual(picks[:2], ["a/big.xml", "a/other.xml"])
        self.assertNotIn("a/sub.xml", picks)

    def test_ties_go_to_the_smaller_file_then_the_path(self) -> None:
        self._add("a/large.xml", {"beam": set()}, size=50)
        self._add("a/small.xml", {"beam": set()}, size=5)
        self._add("b/one.xml", {"slur": set()}, size=7)
        self._add("a/two.xml", {"slur": set()}, size=7)
        picks, _ = self._select()
        self.assertIn("a/small.xml", picks)
        self.assertNotIn("a/large.xml", picks)
        self.assertIn("a/two.xml", picks)
        self.assertNotIn("b/one.xml", picks)

    def test_large_files_are_added_once(self) -> None:
        self._add("a/one.xml", {"score-partwise": set(), "note": set()})
        picks, large = self._select()
        self.assertEqual(large, [_LARGE_A, _LARGE_B])
        self.assertNotIn(_LARGE_A, picks)

    def test_missing_large_file_is_an_error(self) -> None:
        (self.data / _LARGE_B).unlink()
        with self.assertRaises(ValueError):
            self._select()

    def test_run_reports_a_missing_large_file_in_one_line(self) -> None:
        (self.data / _LARGE_B).unlink()
        out = Path(self._tmp.name) / "bench-set.txt"
        err = io.StringIO()
        with mock.patch("sys.stdout"), mock.patch("sys.stderr", err):
            code = bench_set.run(self.data, out)
        self.assertEqual(code, 1)
        # The sidecar left behind is warned about first.
        self.assertEqual(err.getvalue().splitlines()[-1], f"bench-set: large file {_LARGE_B} is not a candidate")
        self.assertFalse(out.exists())

    # --- output ----------------------------------------------------------- #

    def test_output_is_independent_of_discovery_order(self) -> None:
        for i in range(6):
            self._add(f"d{i % 3}/f{i}.xml", {f"e{i % 4}": {f"a{i}"}}, size=10 + i % 2)
        cands = bench_set.candidates(self.data)
        first = bench_set.render(*bench_set.select(cands), cands)
        shuffled = list(reversed(cands))
        second = bench_set.render(*bench_set.select(shuffled), shuffled)
        self.assertEqual(first, second)

    def test_run_writes_paths_mxbench_can_read(self) -> None:
        self._add("a/one.xml", {"score-partwise": set(), "note": set()})
        out = Path(self._tmp.name) / "bench-set.txt"
        with mock.patch("sys.stdout"):
            bench_set.run(self.data, out)
        text = out.read_text(encoding="utf-8")
        self.assertIn("Generated by `make bench-set`", text)
        paths = [ln for ln in text.splitlines() if ln.strip() and not ln.startswith("#")]
        self.assertEqual(paths, ["a/one.xml", _LARGE_A, _LARGE_B])


if __name__ == "__main__":
    unittest.main()
