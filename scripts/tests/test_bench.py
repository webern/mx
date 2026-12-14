"""Tests for scripts/bench.py, the reader of mxbench results files.

Run with: make bench-test, or python3 -m unittest discover -s scripts/tests
"""

from __future__ import annotations

import copy
import importlib.util
import io
import json
import tempfile
import unittest
from pathlib import Path

_BENCH_PATH = Path(__file__).resolve().parent.parent / "bench.py"
_SPEC = importlib.util.spec_from_file_location("bench", _BENCH_PATH)
bench = importlib.util.module_from_spec(_SPEC)
_SPEC.loader.exec_module(bench)


def _record(file, step, allocations=100, peak=1000, wall=5_000_000, instructions=None, status="ok", error=None):
    ok = status == "ok"
    return {
        "file": file,
        "bytes": 10,
        "step": step,
        "status": status,
        "error": error,
        "allocations": allocations if ok else None,
        "allocatedBytes": peak * 2 if ok else None,
        "peakLiveBytes": peak if ok else None,
        "retainedBytes": peak // 2 if ok else None,
        "wallNanoseconds": wall if ok else None,
        "instructions": instructions if ok else None,
    }


def _results(records, instructions_counted=False, compiler_version="17.0.0"):
    return {
        "format": 1,
        "commit": "abc",
        "toolchain": {
            "compiler": "clang",
            "compilerVersion": compiler_version,
            "standardLibrary": "libc++",
            "standardLibraryVersion": "190102",
        },
        "buildType": "Release",
        "xmlBackend": "vendored",
        "xmlTreeCounted": True,
        "instructionsCounted": instructions_counted,
        "repeat": 5,
        "results": records,
    }


class CompareTest(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.dir = Path(self._tmp.name)

    def tearDown(self):
        self._tmp.cleanup()

    def _write(self, name, results):
        path = self.dir / name
        path.write_text(json.dumps(results), encoding="utf-8")
        return str(path)

    def _run(self, *argv):
        out, err = io.StringIO(), io.StringIO()
        code = bench.main(list(argv), out=out, err=err)
        return code, out.getvalue(), err.getvalue()

    def _basic_pair(self):
        before = _results(
            [
                _record("a.xml", "read", allocations=100, peak=1000),
                _record("a.xml", "write", allocations=200, peak=4000),
                _record("b.xml", "read", allocations=50, peak=500),
                _record("b.xml", "write", allocations=60, peak=600),
            ]
        )
        after = _results(
            [
                _record("a.xml", "read", allocations=100, peak=1000),
                _record("a.xml", "write", allocations=100, peak=2000),
                _record("b.xml", "read", allocations=50, peak=750),
                _record("b.xml", "write", allocations=60, peak=600),
            ]
        )
        return self._write("before.json", before), self._write("after.json", after)

    def test_refuses_a_different_toolchain(self):
        before = self._write("before.json", _results([_record("a.xml", "read")]))
        after = self._write("after.json", _results([_record("a.xml", "read")], compiler_version="18.0.0"))
        code, out, err = self._run("compare", before, after)
        self.assertEqual(code, 2)
        self.assertEqual(out, "")
        self.assertIn("toolchain", err)
        self.assertIn("--force", err)

    def test_refuses_a_different_backend_unless_forced(self):
        other = _results([_record("a.xml", "read")])
        other["xmlBackend"] = "pugixml"
        before = self._write("before.json", _results([_record("a.xml", "read")]))
        after = self._write("after.json", other)
        code, _, err = self._run("compare", before, after)
        self.assertEqual(code, 2)
        self.assertIn("xmlBackend", err)
        code, out, _ = self._run("compare", before, after, "--force")
        self.assertEqual(code, 0)
        self.assertIn("a.xml", out)

    def test_rows_are_sorted_by_the_change_in_peak(self):
        before, after = self._basic_pair()
        code, out, _ = self._run("compare", before, after)
        self.assertEqual(code, 0)
        lines = [line for line in out.splitlines() if line.startswith(("a.xml", "b.xml"))]
        self.assertEqual(len(lines), 4)
        # a.xml write halves its peak, so it comes first; b.xml read grows,
        # so it comes last.
        self.assertTrue(lines[0].startswith("a.xml") and " write " in lines[0])
        self.assertIn("(-50.0%)", lines[0])
        self.assertTrue(lines[-1].startswith("b.xml") and " read " in lines[-1])
        self.assertIn("(+50.0%)", lines[-1])

    def test_totals_each_step(self):
        before, after = self._basic_pair()
        _, out, _ = self._run("compare", before, after)
        totals = {line.split()[3]: line for line in out.splitlines() if line.startswith("total")}
        self.assertEqual(set(totals), {"read", "write"})
        self.assertIn("total (2 files)", totals["write"])
        # write allocations: 260 -> 160.
        self.assertIn("260 -> 160 (-38.5%)", totals["write"])

    def test_wall_time_is_marked_noisy(self):
        before, after = self._basic_pair()
        _, out, _ = self._run("compare", before, after)
        self.assertIn("wall (noisy)", out)

    def test_metric_chooses_the_columns(self):
        before, after = self._basic_pair()
        _, out, _ = self._run("compare", before, after, "--metric", "retained", "--metric", "allocs")
        header = next(line for line in out.splitlines() if line.startswith("file"))
        self.assertIn("retained bytes", header)
        self.assertIn("allocs", header)
        self.assertNotIn("peak live bytes", header)
        self.assertNotIn("wall", header)

    def test_unknown_metric_is_an_error(self):
        before, after = self._basic_pair()
        code, _, err = self._run("compare", before, after, "--metric", "speed")
        self.assertEqual(code, 2)
        self.assertIn("unknown metric", err)

    def test_file_and_step_filters(self):
        before, after = self._basic_pair()
        _, out, _ = self._run("compare", before, after, "--file", "b.*", "--step", "write")
        rows = [line for line in out.splitlines() if line.startswith(("a.xml", "b.xml"))]
        self.assertEqual(len(rows), 1)
        self.assertTrue(rows[0].startswith("b.xml") and " write " in rows[0])

    def test_instructions_shown_only_when_both_runs_counted_them(self):
        records = [_record("a.xml", "read", instructions=1000)]
        counted = self._write("counted.json", _results(records, instructions_counted=True))
        counted_after = self._write("counted2.json", _results(records, instructions_counted=True))
        uncounted = self._write("uncounted.json", _results([_record("a.xml", "read")]))
        _, out, _ = self._run("compare", counted, counted_after)
        self.assertIn("instructions", out)
        self.assertIn("1,000 -> 1,000 (+0.0%)", out)
        _, out, _ = self._run("compare", counted, uncounted)
        self.assertNotIn("instructions", out)

    def test_failed_and_missing_records_are_listed_apart(self):
        before = self._write(
            "before.json",
            _results([_record("a.xml", "read"), _record("a.xml", "write"), _record("c.xml", "read")]),
        )
        after = self._write(
            "after.json",
            _results(
                [
                    _record("a.xml", "read"),
                    _record("a.xml", "write", status="failed", error="boom"),
                    _record("d.xml", "read"),
                ]
            ),
        )
        _, out, _ = self._run("compare", before, after)
        not_compared = out.split("not compared:")[1]
        self.assertIn("a.xml  write: ok -> failed (boom)", not_compared)
        self.assertIn("c.xml  read: ok -> absent", not_compared)
        self.assertIn("d.xml  read: absent -> ok", not_compared)

    def test_identical_runs_show_no_change(self):
        before, _ = self._basic_pair()
        results = json.loads(Path(before).read_text(encoding="utf-8"))
        after = self._write("same.json", copy.deepcopy(results))
        _, out, _ = self._run("compare", before, after, "--metric", "allocs", "--metric", "peak")
        rows = [line for line in out.splitlines() if line.startswith(("a.xml", "b.xml", "total"))]
        self.assertTrue(rows)
        for row in rows:
            self.assertEqual(row.count("(+0.0%)"), 2, row)

    def test_not_a_results_file(self):
        path = self._write("bad.json", {"something": 1})
        code, _, err = self._run("compare", path, path)
        self.assertEqual(code, 2)
        self.assertIn("not an mxbench results file", err)


class StubTest(unittest.TestCase):
    def test_flame_and_fold_perf_are_not_implemented(self):
        for argv in (["flame", "in.folded", "out.svg"], ["fold-perf"]):
            err = io.StringIO()
            self.assertEqual(bench.main(argv, out=io.StringIO(), err=err), 2)
            self.assertIn("not implemented", err.getvalue())


if __name__ == "__main__":
    unittest.main()
