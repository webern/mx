"""Tests for scripts/bench.py, the reader of mxbench results files.

Run with: make bench-test, or python3 -m unittest discover -s scripts/tests
"""

from __future__ import annotations

import copy
import importlib.util
import io
import json
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

_BENCH_PATH = Path(__file__).resolve().parent.parent / "bench.py"
_SPEC = importlib.util.spec_from_file_location("bench", _BENCH_PATH)
bench = importlib.util.module_from_spec(_SPEC)
# dataclasses looks the module up by name while it runs, on Python 3.12 and
# earlier, so it must be registered first.
sys.modules["bench"] = bench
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
        "xmlBackend": "text",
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

    def test_a_step_that_only_one_run_has_is_not_compared(self):
        # An older mxbench measures a step that this one does not know.
        before = self._write(
            "before.json", _results([_record("a.xml", "xml-parse"), _record("a.xml", "core-read", peak=1000)])
        )
        after = self._write("after.json", _results([_record("a.xml", "core-read", peak=500)]))
        code, out, err = self._run("compare", before, after)
        self.assertEqual(code, 0, err)
        compared, not_compared = out.split("not compared:")
        self.assertIn("core-read", compared)
        self.assertNotIn("xml-parse", compared)
        self.assertEqual(not_compared.split("\n")[1:-1], ["  a.xml  xml-parse: ok -> absent"])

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
        self.assertIn("instructions are not compared: the after run did not count them", out)
        self.assertNotIn("1,000", out)
        _, out, _ = self._run("compare", uncounted, uncounted)
        self.assertNotIn("instructions", out)
        _, out, _ = self._run("compare", uncounted, uncounted, "--metric", "instr")
        self.assertIn("instructions are not compared: neither run counted them", out)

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

    def test_duplicate_records_are_an_error(self):
        before, after = self._basic_pair()
        results = json.loads(Path(after).read_text(encoding="utf-8"))
        results["results"].append(_record("a.xml", "read", allocations=1))
        duplicated = self._write("duplicated.json", results)
        code, out, err = self._run("compare", before, duplicated)
        self.assertEqual(code, 2)
        self.assertEqual(out, "")
        self.assertEqual(err, f"bench.py: {duplicated} has more than one result for a.xml read, so they cannot be "
                         "matched with the other run\n")

    def test_a_record_without_a_file_or_step_is_an_error(self):
        results = _results([{"step": "read", "status": "ok"}])
        path = self._write("nofile.json", results)
        code, _, err = self._run("compare", path, path)
        self.assertEqual(code, 2)
        self.assertIn("result 1 is not a record with a file and a step", err)

    def test_a_file_that_is_not_utf8_is_one_line_error(self):
        path = self.dir / "latin1.json"
        path.write_bytes(b'{"results": [], "commit": "caf\xe9"}')
        code, _, err = self._run("compare", str(path), str(path))
        self.assertEqual(code, 2)
        self.assertEqual(len(err.splitlines()), 1, err)
        self.assertIn("is not UTF-8 text", err)

    def test_a_file_that_is_not_json_is_one_line_error(self):
        path = self.dir / "broken.json"
        path.write_text('{"results": [', encoding="utf-8")
        code, _, err = self._run("compare", str(path), str(path))
        self.assertEqual(code, 2)
        self.assertEqual(len(err.splitlines()), 1, err)
        self.assertIn("is not JSON", err)


class FlameTest(unittest.TestCase):
    FOLDED = (
        "main;mx::core::parse(mx::core::Cursor&);std::vector<int, std::allocator<int>>::push_back(int&&) 6\n"
        "main;mx::core::parse(mx::core::Cursor&);mx::core::Note::fromXml(a & b) 3\n"
        "main;mx::api::getScore(\"x\") 1\n"
    )

    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.dir = Path(self._tmp.name)

    def tearDown(self):
        self._tmp.cleanup()

    def _flame(self, folded, *extra):
        folded_path = self.dir / "in.folded"
        folded_path.write_text(folded, encoding="utf-8")
        svg_path = self.dir / "out.svg"
        err = io.StringIO()
        code = bench.main(["flame", str(folded_path), str(svg_path), *extra], out=io.StringIO(), err=err)
        self.assertEqual(code, 0, err.getvalue())
        return svg_path.read_text(encoding="utf-8")

    def _boxes(self, svg):
        root = ET.fromstring(svg)
        ns = {"s": "http://www.w3.org/2000/svg"}
        boxes = []
        for g in root.iter("{http://www.w3.org/2000/svg}g"):
            if g.get("class") != "f":
                continue
            rect = g.find("s:rect", ns)
            boxes.append(
                {
                    "name": g.get("data-name"),
                    "value": int(g.get("data-v")),
                    "depth": int(g.get("data-d")),
                    "x": float(rect.get("x")),
                    "y": float(rect.get("y")),
                    "width": float(rect.get("width")),
                    "title": g.find("s:title", ns).text,
                    "text": g.find("s:text", ns).text or "",
                }
            )
        return root, boxes

    def test_svg_parses_and_has_one_box_per_frame(self):
        root, boxes = self._boxes(self._flame(self.FOLDED, "--title", "heap <count>", "--unit", "allocations"))
        self.assertEqual(root.tag, "{http://www.w3.org/2000/svg}svg")
        names = sorted(box["name"] for box in boxes)
        self.assertEqual(
            names,
            sorted(
                [
                    "all",
                    "main",
                    "mx::core::parse(mx::core::Cursor&)",
                    "std::vector<int, std::allocator<int>>::push_back(int&&)",
                    "mx::core::Note::fromXml(a & b)",
                    'mx::api::getScore("x")',
                ]
            ),
        )
        texts = [t.text or "" for t in root.iter("{http://www.w3.org/2000/svg}text")]
        self.assertIn("heap <count>", texts)
        self.assertIn("total: 10 allocations", texts)

    def test_names_are_escaped(self):
        svg = self._flame(self.FOLDED)
        self.assertIn("std::vector&lt;int, std::allocator&lt;int&gt;&gt;", svg)
        self.assertIn("fromXml(a &amp; b)", svg)
        self.assertIn('data-name="mx::api::getScore(&quot;x&quot;)"', svg)
        self.assertNotIn("<int", svg)

    def test_widths_are_proportional_and_children_add_up(self):
        _, boxes = self._boxes(self._flame(self.FOLDED))
        by_name = {box["name"]: box for box in boxes}
        total = by_name["all"]["width"]
        self.assertAlmostEqual(total, bench.FLAME_WIDTH - 2 * bench.FLAME_PAD, places=2)
        for box in boxes:
            self.assertAlmostEqual(box["width"], total * box["value"] / 10, places=2)
        parse = by_name["mx::core::parse(mx::core::Cursor&)"]
        children = [b for b in boxes if b["depth"] == parse["depth"] + 1 and parse["x"] - 1e-3 <= b["x"] < parse["x"] + parse["width"]]
        self.assertEqual(len(children), 2)
        self.assertAlmostEqual(sum(b["width"] for b in children), parse["width"], places=2)
        # Side by side, from the parent's left edge.
        children.sort(key=lambda b: b["x"])
        self.assertAlmostEqual(children[0]["x"], parse["x"], places=2)
        self.assertAlmostEqual(children[1]["x"], children[0]["x"] + children[0]["width"], places=2)
        main = by_name["main"]
        self.assertAlmostEqual(parse["width"] + by_name['mx::api::getScore("x")']["width"], main["width"], places=2)

    def test_root_is_at_the_bottom(self):
        _, boxes = self._boxes(self._flame(self.FOLDED))
        for box in boxes:
            for other in boxes:
                if other["depth"] == box["depth"] + 1:
                    self.assertLess(other["y"], box["y"])

    def test_tooltips_give_value_and_share(self):
        _, boxes = self._boxes(self._flame(self.FOLDED, "--unit", "bytes"))
        by_name = {box["name"]: box for box in boxes}
        self.assertEqual(by_name['mx::api::getScore("x")']["title"], 'mx::api::getScore("x") (1 bytes, 10.00%)')

    def test_long_names_are_cut_to_fit(self):
        long_name = "x" * 500
        _, boxes = self._boxes(self._flame(f"main;{long_name} 1\nmain;short 99\n"))
        box = next(b for b in boxes if b["name"] == long_name)
        self.assertTrue(len(box["text"]) * bench.FLAME_FONT_SIZE * bench.FLAME_CHAR_WIDTH <= box["width"])
        wide = next(b for b in boxes if b["name"] == "short")
        self.assertEqual(wide["text"], "short")

    def test_same_input_gives_the_same_svg(self):
        first = self._flame(self.FOLDED)
        reordered = "".join(reversed(self.FOLDED.splitlines(keepends=True)))
        self.assertEqual(first, self._flame(reordered))
        self.assertEqual(bench.flame_colour("mx::core::parse"), bench.flame_colour("mx::core::parse"))

    def test_repeated_stacks_are_added(self):
        _, boxes = self._boxes(self._flame("main;a 2\nmain;a 3\n"))
        self.assertEqual({b["name"]: b["value"] for b in boxes}["a"], 5)

    def test_bad_input_is_an_error(self):
        path = self.dir / "bad.folded"
        path.write_text("main;a notanumber\n", encoding="utf-8")
        err = io.StringIO()
        self.assertEqual(bench.main(["flame", str(path), str(self.dir / "o.svg")], out=io.StringIO(), err=err), 2)
        self.assertIn("line 1", err.getvalue())

    def test_script_is_embedded_and_self_contained(self):
        svg = self._flame(self.FOLDED)
        self.assertIn("<![CDATA[", svg)
        self.assertNotIn("http://", svg.replace("http://www.w3.org/2000/svg", ""))
        self.assertNotIn("https://", svg)


# `perf script` output for three samples, in its default format: a header line, then the call
# chain leaf first, then a blank line. The first two have the same stack.
PERF_SCRIPT = """\
mxbench 41213 12345.678901:     250000 cycles:u: 
\t    55d4c3a2b1c0 mx::core::parseNote(mx::core::Cursor&, mx::core::ParseContext const&)+0x20 (/work/build/bench/profile-build/mxbench)
\t    55d4c3a2a000 mx::core::parse(mx::core::Cursor&)+0x1a4 (/work/build/bench/profile-build/mxbench)
\t    55d4c3a29000 main+0x50 (/work/build/bench/profile-build/mxbench)
\t    7f1d2c029d90 __libc_start_call_main+0x80 (/usr/lib/x86_64-linux-gnu/libc.so.6)
\t    55d4c3a28000 _start+0x25 (/work/build/bench/profile-build/mxbench)

mxbench 41213 12345.679901:     250000 cycles:u: 
\t    55d4c3a2b1d4 mx::core::parseNote(mx::core::Cursor&, mx::core::ParseContext const&)+0x34 (/work/build/bench/profile-build/mxbench)
\t    55d4c3a2a010 mx::core::parse(mx::core::Cursor&)+0x1b4 (/work/build/bench/profile-build/mxbench)
\t    55d4c3a29000 main+0x50 (/work/build/bench/profile-build/mxbench)
\t    7f1d2c029d90 __libc_start_call_main+0x80 (/usr/lib/x86_64-linux-gnu/libc.so.6)

mxbench 41213 12345.680901:     250000 cycles:u: 
\t    7f1d2c0a5b00 [unknown] (/usr/lib/x86_64-linux-gnu/libc.so.6)
\t    7f1d2c0a5000 malloc+0x10 (/usr/lib/x86_64-linux-gnu/libc.so.6)
\t    55d4c3a2c000 std::vector<int, std::allocator<int> >::push_back(int const&)+0x44 (/work/build/bench/profile-build/mxbench)
\t    55d4c3a29000 main+0x50 (/work/build/bench/profile-build/mxbench)

"""


# Five samples of real `perf script` output (perf 7.0, Ubuntu, GCC 14) from
# `perf record -e cpu-clock -g` on `mxbench profile --step api-read`, with the binary's path
# shortened. The first four were printed with --no-inline: an allocation through a GCC clone, a
# system call that ends in kernel frames perf could not name, a function template whose name starts
# with its return type, and a sample from program startup, before main. The last was printed
# without --no-inline, so it has inlined frames, whose module is "inlined".
PERF_SCRIPT_REAL = """\
mxbench   74085  8170.553904:     250000 cpu-clock: 
\t    559889216baf mxbench::countedAllocate(unsigned long, unsigned long)+0xf (/work/build/bench/profile-build/mxbench)
\t    55988937e6f4 mx::impl::MeasureCursor::operator=(mx::impl::MeasureCursor const&) [clone .isra.0]+0xa84 (/work/build/bench/profile-build/mxbench)
\t    55988937ee67 mx::impl::MeasureReader::MeasureReader(mx::core::PartwiseMeasure const&, mx::impl::MeasureCursor const&, mx::impl::MeasureCursor const&, mx::impl::DiagnosticsContext)+0x3d7 (/work/build/bench/profile-build/mxbench)
\t    55988935ead2 mx::impl::PartReader::getPartData()+0x5f2 (/work/build/bench/profile-build/mxbench)
\t    5598892f2f19 mx::impl::ScoreReader::getScoreData() const+0xe39 (/work/build/bench/profile-build/mxbench)
\t    5598892b85ff mx::api::getScore(mx::api::MusicXml const&, mx::api::Diagnostics&)+0xcf (/work/build/bench/profile-build/mxbench)
\t    5598892b88d8 mx::api::getScore(mx::api::MusicXml const&)+0x58 (/work/build/bench/profile-build/mxbench)
\t    55988925e8ec mxbench::PreparedStep::run(mxbench::StepInput&, mxbench::StepProbe&, std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> >&) const+0x2ec (/work/build/bench/profile-build/mxbench)
\t    55988923e352 mxbench::runProfile(mxbench::ProfileOptions const&)+0x1e2 (/work/build/bench/profile-build/mxbench)
\t    559889293800 mxbench::mainDispatch(int, char**)+0x5e0 (/work/build/bench/profile-build/mxbench)
\t    55988920d0d0 main+0x10 (/work/build/bench/profile-build/mxbench)
\t    76738e62a601 [unknown] (/usr/lib/x86_64-linux-gnu/libc.so.6)
\t    76738e62a718 __libc_start_main+0x88 (/usr/lib/x86_64-linux-gnu/libc.so.6)
\t    559889216a55 _start+0x25 (/work/build/bench/profile-build/mxbench)

mxbench   74085  8170.233636:     250000 cpu-clock: 
\tffffffffaca16297 [unknown] ([kernel.kallsyms])
\tffffffffadd1b2f3 [unknown] ([kernel.kallsyms])
\tffffffffac600bb7 [unknown] ([kernel.kallsyms])
\t    76738e797e64 [unknown] (/usr/lib/x86_64-linux-gnu/libc.so.6)
\t    55988923e2bd mxbench::runProfile(mxbench::ProfileOptions const&)+0x14d (/work/build/bench/profile-build/mxbench)
\t    559889293800 mxbench::mainDispatch(int, char**)+0x5e0 (/work/build/bench/profile-build/mxbench)
\t    55988920d0d0 main+0x10 (/work/build/bench/profile-build/mxbench)
\t    76738e62a601 [unknown] (/usr/lib/x86_64-linux-gnu/libc.so.6)
\t    76738e62a718 __libc_start_main+0x88 (/usr/lib/x86_64-linux-gnu/libc.so.6)
\t    559889216a55 _start+0x25 (/work/build/bench/profile-build/mxbench)

mxbench   74085  8171.367772:     250000 cpu-clock: 
\t    55988945f7e0 void std::vector<mx::api::WordsChoice, std::allocator<mx::api::WordsChoice> >::_M_realloc_append<mx::api::WordsData>(mx::api::WordsData&&)+0x0 (/work/build/bench/profile-build/mxbench)
\t    55988945d2f2 mx::impl::DirectionReader::parseValues()+0x62 (/work/build/bench/profile-build/mxbench)
\t    55988945e105 mx::impl::DirectionReader::getDirectionData()+0x75 (/work/build/bench/profile-build/mxbench)
\t    55988937f18b mx::impl::MeasureReader::parseDirection(mx::core::Direction const&) const+0xab (/work/build/bench/profile-build/mxbench)
\t    559889386526 mx::impl::MeasureReader::parseMusicDataChoice(mx::core::MusicDataChoice const&, mx::core::Note const*, unsigned long) const+0x146 (/work/build/bench/profile-build/mxbench)
\t    55988938d526 mx::impl::MeasureReader::getMeasureData() const+0x516 (/work/build/bench/profile-build/mxbench)
\t    55988935eaf9 mx::impl::PartReader::getPartData()+0x619 (/work/build/bench/profile-build/mxbench)
\t    5598892f2f19 mx::impl::ScoreReader::getScoreData() const+0xe39 (/work/build/bench/profile-build/mxbench)
\t    5598892b85ff mx::api::getScore(mx::api::MusicXml const&, mx::api::Diagnostics&)+0xcf (/work/build/bench/profile-build/mxbench)
\t    5598892b88d8 mx::api::getScore(mx::api::MusicXml const&)+0x58 (/work/build/bench/profile-build/mxbench)
\t    55988925e8ec mxbench::PreparedStep::run(mxbench::StepInput&, mxbench::StepProbe&, std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> >&) const+0x2ec (/work/build/bench/profile-build/mxbench)
\t    55988923e429 mxbench::runProfile(mxbench::ProfileOptions const&)+0x2b9 (/work/build/bench/profile-build/mxbench)
\t    559889293800 mxbench::mainDispatch(int, char**)+0x5e0 (/work/build/bench/profile-build/mxbench)
\t    55988920d0d0 main+0x10 (/work/build/bench/profile-build/mxbench)
\t    76738e62a601 [unknown] (/usr/lib/x86_64-linux-gnu/libc.so.6)
\t    76738e62a718 __libc_start_main+0x88 (/usr/lib/x86_64-linux-gnu/libc.so.6)
\t    559889216a55 _start+0x25 (/work/build/bench/profile-build/mxbench)

mxbench   74085  8170.222101:     250000 cpu-clock: 
\t    76738ee22f12 [unknown] (/usr/lib/x86_64-linux-gnu/ld-linux-x86-64.so.2)
\t    76738ee26501 [unknown] (/usr/lib/x86_64-linux-gnu/ld-linux-x86-64.so.2)
\t    76738ee38543 [unknown] (/usr/lib/x86_64-linux-gnu/ld-linux-x86-64.so.2)
\t    76738ee34d46 [unknown] (/usr/lib/x86_64-linux-gnu/ld-linux-x86-64.so.2)
\t    76738ee36461 [unknown] (/usr/lib/x86_64-linux-gnu/ld-linux-x86-64.so.2)
\t    76738ee352c8 [unknown] (/usr/lib/x86_64-linux-gnu/ld-linux-x86-64.so.2)

mxbench   74085  8170.286250:     250000 cpu-clock: 
\t    76738e797fe7 [unknown] (/usr/lib/x86_64-linux-gnu/libc.so.6)
\t    76738eb43f41 std::istream::read(char*, long)+0x61 (/usr/lib/x86_64-linux-gnu/libstdc++.so.6.0.35)
\t    5598899b69d4 load_stream_data_seek<char>+0x1b4 (inlined)
\t    5598899b69d4 load_stream_impl<char>+0x1b4 (inlined)
\t    5598899b69d4 mxpugi::xml_document::load(std::istream&, unsigned int, mxpugi::xml_encoding)+0x1b4 (/work/build/bench/profile-build/mxbench)
\t    55988952e403 mx::xml::Backend::load(mxpugi::xml_document&, std::istream&)+0x33 (/work/build/bench/profile-build/mxbench)
\t    5598892a9d0b mx::api::MusicXml::fromStream(std::istream&, mx::api::Diagnostics&)+0x5b (/work/build/bench/profile-build/mxbench)
\t    5598892aa198 std::function<void (mx::api::Diagnostic const&)>::~function()+0x58 (inlined)
\t    5598892aa198 mx::api::Diagnostics::~Diagnostics()+0x58 (inlined)
\t    5598892aa198 mx::api::MusicXml::fromStream(std::istream&)+0x58 (/work/build/bench/profile-build/mxbench)
\t    55988925a194 std::variant<mx::api::MusicXml, mx::api::ApiError>::index() const+0x1f4 (inlined)
\t    55988925a194 mx::api::Result<mx::api::MusicXml>::ok() const+0x1f4 (inlined)
\t    55988925a194 mx::api::Result<mx::api::MusicXml>::operator bool() const+0x1f4 (inlined)
\t    55988925a194 mxbench::PreparedStep::prepare(mxbench::StepId, mxbench::Subject const&)::{lambda()#3}::operator()() const+0x1f4 (/work/build/bench/profile-build/mxbench)
\t    5598892692f4 mxbench::PreparedStep::prepare(mxbench::StepId, mxbench::Subject const&)+0x234 (/work/build/bench/profile-build/mxbench)
\t    55988923e2d9 mxbench::runProfile(mxbench::ProfileOptions const&)+0x169 (/work/build/bench/profile-build/mxbench)
\t    559889293800 mxbench::mainDispatch(int, char**)+0x5e0 (/work/build/bench/profile-build/mxbench)
\t    55988920d0d0 main+0x10 (/work/build/bench/profile-build/mxbench)
\t    76738e62a601 [unknown] (/usr/lib/x86_64-linux-gnu/libc.so.6)
\t    76738e62a718 __libc_start_main+0x88 (/usr/lib/x86_64-linux-gnu/libc.so.6)
\t    559889216a55 _start+0x25 (/work/build/bench/profile-build/mxbench)

"""


class FoldPerfTest(unittest.TestCase):
    def _fold(self, text):
        path = Path(tempfile.mkdtemp()) / "perf.txt"
        path.write_text(text, encoding="utf-8")
        out, err = io.StringIO(), io.StringIO()
        code = bench.main(["fold-perf", str(path)], out=out, err=err)
        return code, out.getvalue(), err.getvalue()

    def test_folds_samples_root_first_without_offsets(self):
        code, out, err = self._fold(PERF_SCRIPT)
        self.assertEqual(code, 0, err)
        self.assertEqual(
            out.splitlines(),
            [
                "main;mx::core::parse(mx::core::Cursor&);"
                "mx::core::parseNote(mx::core::Cursor&, mx::core::ParseContext const&) 2",
                "main;std::vector<int, std::allocator<int> >::push_back(int const&);malloc;[libc.so.6] 1",
            ],
        )

    def test_output_is_a_valid_flame_input(self):
        _, out, _ = self._fold(PERF_SCRIPT)
        stacks = bench.read_folded(out.splitlines())
        self.assertEqual(sum(stacks.values()), 3)

    def test_stacks_without_main_are_kept_whole(self):
        text = "mxbench 1 1.0: 1 cycles:u: \n\t 1000 foo+0x1 (/bin/x)\n\t 2000 _start+0x2 (/bin/x)\n\n"
        _, out, _ = self._fold(text)
        self.assertEqual(out, "_start;foo 1\n")

    def test_reads_standard_input_and_a_missing_final_blank_line(self):
        text = PERF_SCRIPT.rstrip("\n") + "\n"
        stacks = bench.fold_perf(io.StringIO(text).readlines())
        self.assertEqual(sum(stacks.values()), 3)

    def test_command_names_with_spaces_and_header_comments(self):
        text = "# ========\n# captured on: x\n# ========\n#\nWeb Content 77/78 [001] 9.5: 1 cycles: \n\t 1000 foo+0x1 (/bin/x)\n\t 2000 main+0x2 (/bin/x)\n\n"
        _, out, _ = self._fold(text)
        self.assertEqual(out, "main;foo 1\n")

    def test_no_call_chains_is_an_error(self):
        code, _, err = self._fold("mxbench 1 1.0: 1 cycles:u:  1000 foo+0x1 (/bin/x)\n")
        self.assertEqual(code, 2)
        self.assertIn("perf record -g", err)

    def test_output_is_sorted(self):
        _, out, _ = self._fold(PERF_SCRIPT)
        lines = out.splitlines()
        self.assertEqual(lines, sorted(lines))

    def test_real_perf_script_output(self):
        code, out, err = self._fold(PERF_SCRIPT_REAL)
        self.assertEqual(code, 0, err)
        lines = out.splitlines()
        self.assertEqual(sum(int(line.rpartition(" ")[2]) for line in lines), 5)
        stacks = [line.rpartition(" ")[0].split(";") for line in lines]
        self.assertIn(["[ld-linux-x86-64.so.2]"], stacks)
        by_leaf = {frames[-1]: frames for frames in stacks}
        allocation = by_leaf["mxbench::countedAllocate(unsigned long, unsigned long)"]
        self.assertEqual(allocation[0], "main")
        self.assertEqual(allocation[-2], "mx::impl::MeasureCursor::operator=(mx::impl::MeasureCursor const&)")
        self.assertEqual(by_leaf["[kernel.kallsyms]"][-2:], ["[libc.so.6]", "[kernel.kallsyms]"])
        self.assertIn(
            "std::vector<mx::api::WordsChoice, std::allocator<mx::api::WordsChoice> >"
            "::_M_realloc_append<mx::api::WordsData>(mx::api::WordsData&&)",
            by_leaf,
        )
        inlined = by_leaf["[libc.so.6]"]
        self.assertIn("std::function<void (mx::api::Diagnostic const&)>::~function()", inlined)
        self.assertEqual(inlined[-3:-1], ["load_stream_data_seek<char>", "std::istream::read(char*, long)"])
        self.assertNotIn("[clone", out)
        self.assertNotIn("+0x", out)

    def test_module_with_parentheses(self):
        text = "mxbench 1 1.0: 1 cpu-clock: \n\t 1000 foo()+0x1 (/bin/x (deleted))\n\t 2000 main+0x2 (/bin/x (deleted))\n\n"
        _, out, _ = self._fold(text)
        self.assertEqual(out, "main;foo() 1\n")

    def test_clone_suffixes_are_dropped(self):
        self.assertEqual(bench.perf_frame_name("foo.constprop.0.isra.0+0x4", "/bin/x"), "foo")
        self.assertEqual(bench.perf_frame_name("bar.part.1.cold+0x4", "/bin/x"), "bar")
        self.assertEqual(bench.perf_frame_name("mx::f(int) [clone .isra.0] [clone .cold]+0x4", "/bin/x"), "mx::f(int)")


class WithoutReturnTypeTest(unittest.TestCase):
    def test_drops_a_function_templates_return_type(self):
        cases = {
            "void mx::foo<int>(int)": "mx::foo<int>(int)",
            "unsigned long mx::foo<int>(int)": "mx::foo<int>(int)",
            "std::__1::vector<int, std::__1::allocator<int>> mx::foo<int>(int)": "mx::foo<int>(int)",
            "void (anonymous namespace)::baz<int>(int)": "(anonymous namespace)::baz<int>(int)",
            "void mx::A::operator()<int>(int)": "mx::A::operator()<int>(int)",
            "void std::function<void (int)>::operator()<int>(int) const": "std::function<void (int)>::operator()<int>(int) const",
        }
        for name, expected in cases.items():
            self.assertEqual(bench.without_return_type(name), expected, name)

    def test_keeps_names_that_have_no_return_type_or_an_unclear_shape(self):
        for name in [
            "mx::bar(int)",
            "main",
            "[libc.so.6]",
            "operator new(unsigned long)",
            "mx::A::operator bool()",
            "void (*mx::qux<int>(int))()",
            "(anonymous namespace)::baz(int)",
            "mx::f()::{lambda(int)#1}::operator()(int) const",
            "bool mx::operator< <int>(mx::A<int> const&, mx::A<int> const&)",
            "long std::operator-<int*>(std::reverse_iterator<int*> const&)",
            "decltype (({parm#1}+{parm#2})) mx::add<int>(int, int)",
            "void mx::f<(1>2)>(int)",
        ]:
            self.assertEqual(bench.without_return_type(name), name, name)


if __name__ == "__main__":
    unittest.main()
