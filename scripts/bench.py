#!/usr/bin/env python3
# MusicXML Class Library
# Copyright (c) by Matthew James Briggs
# Distributed under the MIT License

"""Reads mxbench results files. See docs/ai/design/mxbench.md.

  bench.py compare BEFORE.json AFTER.json   print the change for each file and step
  bench.py flame IN.folded OUT.svg          draw a flame graph from folded stacks
  bench.py fold-perf [IN]                   fold `perf script` output into folded stacks

Uses only the Python standard library.
"""

from __future__ import annotations

import argparse
import fnmatch
import hashlib
import json
import os
import re
import sys
import xml.sax.saxutils
from dataclasses import dataclass
from typing import Callable, Optional, TextIO

# The metrics of a results record, in the order they are shown.
METRICS = [
    "allocations",
    "allocatedBytes",
    "peakLiveBytes",
    "retainedBytes",
    "wallNanoseconds",
    "instructions",
]

# Short names accepted by --metric and --sort.
METRIC_ALIASES = {
    "allocs": "allocations",
    "bytes": "allocatedBytes",
    "allocated": "allocatedBytes",
    "peak": "peakLiveBytes",
    "retained": "retainedBytes",
    "wall": "wallNanoseconds",
    "time": "wallNanoseconds",
    "instr": "instructions",
}

METRIC_TITLES = {
    "allocations": "allocs",
    "allocatedBytes": "allocated bytes",
    "peakLiveBytes": "peak live bytes",
    "retainedBytes": "retained bytes",
    "wallNanoseconds": "wall (noisy)",
    "instructions": "instructions",
}

DEFAULT_METRICS = ["allocations", "peakLiveBytes", "wallNanoseconds"]

# The order mxbench runs the steps in, used to order rows and totals.
STEP_ORDER = ["xml-parse", "core-read", "api-read", "api-write", "core-write", "xml-save", "read", "write"]


class BenchError(Exception):
    """A problem with the input that stops the command, with a message for the user."""


def load_results(path: str) -> dict:
    """Reads a results file and checks that each file and step has one record."""
    try:
        with open(path, encoding="utf-8") as f:
            results = json.load(f)
    except OSError as e:
        raise BenchError(f"could not read {path}: {e.strerror}") from e
    except UnicodeDecodeError as e:
        raise BenchError(f"{path} is not UTF-8 text: byte {e.start} cannot be read") from e
    except json.JSONDecodeError as e:
        raise BenchError(f"{path} is not JSON: {e}") from e
    if not isinstance(results, dict) or not isinstance(results.get("results"), list):
        raise BenchError(f"{path} is not an mxbench results file")
    seen = set()
    for number, record in enumerate(results["results"], start=1):
        if not (isinstance(record, dict) and isinstance(record.get("file"), str) and isinstance(record.get("step"), str)):
            raise BenchError(f"{path}: result {number} is not a record with a file and a step")
        key = (record["file"], record["step"])
        if key in seen:
            raise BenchError(
                f"{path} has more than one result for {record['file']} {record['step']}, "
                "so they cannot be matched with the other run"
            )
        seen.add(key)
    return results


def toolchain_label(results: dict) -> str:
    toolchain = results.get("toolchain", {})
    return (
        f"{toolchain.get('compiler', '?')} {toolchain.get('compilerVersion', '?')}, "
        f"{toolchain.get('standardLibrary', '?')} {toolchain.get('standardLibraryVersion', '?')}, "
        f"{results.get('buildType', '?')}, {results.get('xmlBackend', '?')} XML backend"
    )


def incompatibilities(before: dict, after: dict) -> list[str]:
    """What differs between two runs in a way that changes allocation counts."""
    problems = []
    if before.get("toolchain") != after.get("toolchain"):
        problems.append(f"toolchain: {before.get('toolchain')} vs {after.get('toolchain')}")
    for key in ("buildType", "xmlBackend", "xmlTreeCounted"):
        if before.get(key) != after.get(key):
            problems.append(f"{key}: {before.get(key)} vs {after.get(key)}")
    return problems


def canonical_metric(name: str) -> str:
    name = METRIC_ALIASES.get(name, name)
    if name not in METRICS:
        raise BenchError(f"unknown metric '{name}'; choose from {', '.join(METRICS)}")
    return name


@dataclass
class Pair:
    """One file and step in both runs."""

    file: str
    step: str
    before: Optional[dict]
    after: Optional[dict]

    def both_ok(self) -> bool:
        return (
            self.before is not None
            and self.after is not None
            and self.before.get("status") == "ok"
            and self.after.get("status") == "ok"
        )


def step_rank(step: str) -> int:
    return STEP_ORDER.index(step) if step in STEP_ORDER else len(STEP_ORDER)


def pair_records(before: dict, after: dict, files: list[str], steps: list[str]) -> list[Pair]:
    def selected(record: dict) -> bool:
        if files and not any(fnmatch.fnmatchcase(record["file"], pattern) for pattern in files):
            return False
        return not steps or record["step"] in steps

    keyed: dict[tuple[str, str], Pair] = {}
    for record in before["results"]:
        if selected(record):
            keyed[(record["file"], record["step"])] = Pair(record["file"], record["step"], record, None)
    for record in after["results"]:
        if selected(record):
            key = (record["file"], record["step"])
            if key in keyed:
                keyed[key].after = record
            else:
                keyed[key] = Pair(record["file"], record["step"], None, record)
    return list(keyed.values())


def change_ratio(before: Optional[float], after: Optional[float]) -> Optional[float]:
    """The relative change, or None when there is no base to divide by."""
    if before is None or after is None:
        return None
    if before == 0:
        return 0.0 if after == 0 else None
    return (after - before) / abs(before)


def format_count(value: float) -> str:
    return f"{int(value):,}"


def format_bytes(value: float) -> str:
    size = abs(value)
    sign = "-" if value < 0 else ""
    for unit in ("B", "kB", "MB", "GB"):
        if size < 1000 or unit == "GB":
            return f"{sign}{size:.0f} {unit}" if unit == "B" else f"{sign}{size:.2f} {unit}"
        size /= 1000
    return f"{sign}{size:.2f} TB"


def format_time(nanoseconds: float) -> str:
    return f"{nanoseconds / 1e6:.3f} ms"


def formatter(metric: str) -> Callable[[float], str]:
    if metric in ("allocatedBytes", "peakLiveBytes", "retainedBytes"):
        return format_bytes
    if metric == "wallNanoseconds":
        return format_time
    return format_count


def format_change(metric: str, before: Optional[float], after: Optional[float]) -> str:
    if before is None or after is None:
        return "-"
    fmt = formatter(metric)
    ratio = change_ratio(before, after)
    percent = "n/a" if ratio is None else f"{ratio * 100:+.1f}%"
    return f"{fmt(before)} -> {fmt(after)} ({percent})"


def table(rows: list[list[str]], right_from: int) -> list[str]:
    widths = [max(len(row[i]) for row in rows) for i in range(len(rows[0]))]
    lines = []
    for row in rows:
        cells = [
            cell.rjust(widths[i]) if i >= right_from else cell.ljust(widths[i]) for i, cell in enumerate(row)
        ]
        lines.append("   ".join(cells).rstrip())
    return lines


def compare(before: dict, after: dict, metrics: list[str], sort_metric: str, files: list[str], steps: list[str]) -> str:
    """The comparison report as text."""
    shown = list(metrics)
    if "instructions" in shown and not (before.get("instructionsCounted") and after.get("instructionsCounted")):
        shown.remove("instructions")
    elif (
        "instructions" not in shown
        and before.get("instructionsCounted")
        and after.get("instructionsCounted")
    ):
        shown.append("instructions")

    pairs = pair_records(before, after, files, steps)
    matched = [pair for pair in pairs if pair.both_ok()]
    unmatched = [pair for pair in pairs if not pair.both_ok()]

    def sort_key(pair: Pair):
        ratio = change_ratio(pair.before.get(sort_metric), pair.after.get(sort_metric))
        return (ratio if ratio is not None else float("inf"), pair.file, step_rank(pair.step))

    matched.sort(key=sort_key)

    out = []
    before_label, after_label = toolchain_label(before), toolchain_label(after)
    if before_label == after_label:
        out.append(f"toolchain: {before_label} (both runs)")
    else:
        out.append(f"toolchain before: {before_label}")
        out.append(f"toolchain after:  {after_label}")
    out.append(f"commits: {before.get('commit', '?')} -> {after.get('commit', '?')}")
    if not (before.get("xmlTreeCounted") and after.get("xmlTreeCounted")):
        out.append("the XML tree's allocations are not counted in at least one run")
    runs = (("before", before), ("after", after))
    uncounted = [label for label, results in runs if not results.get("instructionsCounted")]
    if len(uncounted) == 1 or (uncounted and "instructions" in metrics):
        why = "neither run counted them" if len(uncounted) == 2 else f"the {uncounted[0]} run did not count them"
        out.append(f"instructions are not compared: {why}")
    out.append(f"sorted by the change in {METRIC_TITLES[sort_metric]}")
    out.append("")

    header = ["file", "step"] + [METRIC_TITLES[m] for m in shown]
    rows = [header]
    for pair in matched:
        rows.append(
            [pair.file, pair.step]
            + [format_change(m, pair.before.get(m), pair.after.get(m)) for m in shown]
        )

    # One total per step, over the files that ran in both.
    totals = []
    for step in sorted({pair.step for pair in matched}, key=step_rank):
        in_step = [pair for pair in matched if pair.step == step]
        cells = []
        for m in shown:
            before_values = [pair.before.get(m) for pair in in_step]
            after_values = [pair.after.get(m) for pair in in_step]
            if any(v is None for v in before_values + after_values):
                cells.append("-")
            else:
                cells.append(format_change(m, sum(before_values), sum(after_values)))
        count = len({pair.file for pair in in_step})
        totals.append([f"total ({count} file{'s' if count != 1 else ''})", step] + cells)

    if matched:
        lines = table(rows + totals, right_from=2)
        out.extend(lines[: len(rows)])
        out.append("")
        out.extend(lines[len(rows) :])
    else:
        out.append("no file and step ran in both runs")

    if unmatched:
        out.append("")
        out.append("not compared:")
        unmatched.sort(key=lambda pair: (pair.file, step_rank(pair.step)))
        for pair in unmatched:
            out.append(f"  {pair.file}  {pair.step}: {describe_status(pair.before)} -> {describe_status(pair.after)}")
    return "\n".join(out) + "\n"


def describe_status(record: Optional[dict]) -> str:
    if record is None:
        return "absent"
    if record.get("status") == "ok":
        return "ok"
    error = record.get("error")
    return f"{record.get('status')} ({error})" if error else str(record.get("status"))


def command_compare(args: argparse.Namespace, out: TextIO, err: TextIO) -> int:
    before = load_results(args.before)
    after = load_results(args.after)
    problems = incompatibilities(before, after)
    if problems and not args.force:
        err.write("bench.py: the runs were made differently, so their counts cannot be compared:\n")
        for problem in problems:
            err.write(f"  {problem}\n")
        err.write("pass --force to compare them anyway\n")
        return 2
    metrics = [canonical_metric(m) for m in args.metric] if args.metric else list(DEFAULT_METRICS)
    sort_metric = canonical_metric(args.sort)
    steps = args.step or []
    unknown = [s for s in steps if s not in STEP_ORDER]
    if unknown:
        raise BenchError(f"unknown step '{unknown[0]}'; choose from {', '.join(STEP_ORDER)}")
    out.write(compare(before, after, metrics, sort_metric, args.file or [], steps))
    return 0


# --- flame graphs ------------------------------------------------------------


def read_folded(lines) -> dict[tuple[str, ...], int]:
    """Reads folded stacks: frames root first, joined by ';', then a space and a value.

    Lines that repeat a stack are added together. Blank lines and lines that start with '#' are
    skipped.
    """
    stacks: dict[tuple[str, ...], int] = {}
    for number, line in enumerate(lines, start=1):
        line = line.rstrip("\r\n")
        if not line.strip() or line.startswith("#"):
            continue
        stack, _, value = line.rpartition(" ")
        try:
            count = int(value)
        except ValueError:
            raise BenchError(f"line {number} does not end with a whole number: {line[:80]}") from None
        if not stack or count < 0:
            raise BenchError(f"line {number} is not a folded stack: {line[:80]}")
        frames = tuple(stack.split(";"))
        stacks[frames] = stacks.get(frames, 0) + count
    return stacks


@dataclass
class FlameNode:
    """One box of a flame graph: a function, reached by one path from the root."""

    name: str
    value: int = 0
    children: Optional[dict[str, "FlameNode"]] = None

    def child(self, name: str) -> "FlameNode":
        if self.children is None:
            self.children = {}
        node = self.children.get(name)
        if node is None:
            node = self.children[name] = FlameNode(name)
        return node

    def sorted_children(self) -> list["FlameNode"]:
        return [self.children[name] for name in sorted(self.children)] if self.children else []


def flame_tree(stacks: dict[tuple[str, ...], int]) -> FlameNode:
    root = FlameNode("all")
    for frames, value in stacks.items():
        root.value += value
        node = root
        for frame in frames:
            node = node.child(frame)
            node.value += value
    return root


@dataclass
class FlameBox:
    name: str
    value: int
    depth: int
    x: float
    width: float


# The picture's geometry, in pixels.
FLAME_WIDTH = 1200
FLAME_PAD = 10
FLAME_FRAME_HEIGHT = 16
FLAME_TOP = 60
FLAME_BOTTOM = 30
FLAME_FONT_SIZE = 12
# Roughly how wide one character of the font is, as a share of its size.
FLAME_CHAR_WIDTH = 0.59
# Boxes narrower than this are left out, with everything above them.
FLAME_MIN_WIDTH = 0.1


def flame_layout(root: FlameNode) -> list[FlameBox]:
    """Places each box. Widths are proportional to value; a parent's children sit side by side
    from its left edge, in name order, so their widths add up to the parent's minus its own value.
    """
    boxes: list[FlameBox] = []
    if root.value == 0:
        return boxes
    scale = (FLAME_WIDTH - 2 * FLAME_PAD) / root.value
    pending = [(root, 0, 0)]
    while pending:
        node, depth, offset = pending.pop()
        width = node.value * scale
        if width < FLAME_MIN_WIDTH:
            continue
        boxes.append(FlameBox(node.name, node.value, depth, FLAME_PAD + offset * scale, width))
        child_offset = offset
        for child in node.sorted_children():
            pending.append((child, depth + 1, child_offset))
            child_offset += child.value
    boxes.sort(key=lambda box: (box.depth, box.x))
    return boxes


def flame_colour(name: str) -> str:
    """A warm colour that depends only on the name, so a function keeps its colour across graphs."""
    digest = hashlib.md5(name.encode("utf-8")).digest()
    red = 205 + digest[0] % 50
    green = digest[1] % 230
    blue = digest[2] % 55
    return f"rgb({red},{green},{blue})"


def flame_fit(name: str, width: float) -> str:
    """The part of name that fits in a box this wide, with '..' when it is cut."""
    fits = int((width - 6) / (FLAME_FONT_SIZE * FLAME_CHAR_WIDTH))
    if fits < 3:
        return ""
    if len(name) <= fits:
        return name
    return name[: fits - 2] + ".."


def flame_value_text(value: int, unit: str) -> str:
    text = f"{value:,}"
    if unit == "bytes":
        return f"{text} bytes ({format_bytes(value)})" if value >= 1000 else f"{text} bytes"
    return f"{text} {unit}" if unit else text


def xml_text(text: str) -> str:
    return xml.sax.saxutils.escape(text)


def xml_attr(text: str) -> str:
    return xml.sax.saxutils.escape(text, {'"': "&quot;", "\n": "&#10;", "\r": "&#13;", "\t": "&#9;"})


# Click a box to zoom to it, click the bottom box or "Reset zoom" to go back,
# and "Search" to highlight the boxes whose name matches a pattern.
FLAME_SCRIPT = r"""
var W = %(width)d, PAD = %(pad)d, CW = %(cw)f;
var boxes = Array.prototype.slice.call(document.querySelectorAll("g.f"));
function fit(name, w) {
  var n = Math.floor((w - 6) / CW);
  if (n < 3) return "";
  return name.length <= n ? name : name.substring(0, n - 2) + "..";
}
function place(g, x, w) {
  var r = g.querySelector("rect"), t = g.querySelector("text");
  r.setAttribute("x", x); r.setAttribute("width", w);
  t.setAttribute("x", x + 3); t.textContent = fit(g.getAttribute("data-name"), w);
}
function zoom(target) {
  var a = +target.getAttribute("data-x"), w = +target.getAttribute("data-w"), d = +target.getAttribute("data-d");
  var scale = (W - 2 * PAD) / w;
  boxes.forEach(function (g) {
    var x = +g.getAttribute("data-x"), gw = +g.getAttribute("data-w"), gd = +g.getAttribute("data-d");
    var inside = x >= a - 1e-6 && x + gw <= a + w + 1e-6;
    if (gd < d && x <= a + 1e-6 && x + gw >= a + w - 1e-6) {
      place(g, PAD, W - 2 * PAD); g.style.display = ""; g.style.opacity = 0.6;
    } else if (gd >= d && inside) {
      var nw = gw * scale;
      g.style.display = nw < 0.1 ? "none" : ""; g.style.opacity = "";
      place(g, PAD + (x - a) * scale, nw);
    } else {
      g.style.display = "none";
    }
  });
  document.getElementById("reset").style.display = d > 0 ? "" : "none";
}
function search() {
  var pattern = prompt("Search for a function (a regular expression):", "");
  if (pattern === null) return;
  var re, matched = 0, total = 0;
  try { re = new RegExp(pattern); } catch (e) { alert(e); return; }
  var spans = [];
  boxes.forEach(function (g) {
    var r = g.querySelector("rect");
    if (+g.getAttribute("data-d") === 0) total = +g.getAttribute("data-v");
    if (pattern !== "" && re.test(g.getAttribute("data-name"))) {
      r.setAttribute("fill", "rgb(230,0,230)");
      var x = +g.getAttribute("data-x"), w = +g.getAttribute("data-w");
      if (!spans.some(function (s) { return x >= s[0] - 1e-6 && x + w <= s[1] + 1e-6; })) {
        spans.push([x, x + w]); matched += +g.getAttribute("data-v");
      }
    } else {
      r.setAttribute("fill", g.getAttribute("data-c"));
    }
  });
  document.getElementById("matched").textContent =
    pattern === "" ? "" : "matched: " + (total ? (100 * matched / total).toFixed(2) : "0") + "%%";
}
boxes.forEach(function (g) { g.addEventListener("click", function () { zoom(g); }); });
document.getElementById("reset").addEventListener("click", function () { zoom(boxes[0]); });
document.getElementById("search").addEventListener("click", search);
"""


def flame_svg(stacks: dict[tuple[str, ...], int], title: str, unit: str) -> str:
    """The flame graph as a standalone SVG. The root is at the bottom and callees sit above
    their callers. It reads as a static picture; in a browser its script adds zoom and search.
    """
    root = flame_tree(stacks)
    boxes = flame_layout(root)
    depth = max((box.depth for box in boxes), default=0) + 1
    height = FLAME_TOP + depth * FLAME_FRAME_HEIGHT + FLAME_BOTTOM
    base = height - FLAME_BOTTOM

    out = [
        '<?xml version="1.0" encoding="UTF-8" standalone="no"?>',
        f'<svg version="1.1" xmlns="http://www.w3.org/2000/svg" width="{FLAME_WIDTH}" height="{height}" '
        f'viewBox="0 0 {FLAME_WIDTH} {height}">',
        "<style>",
        f"text {{ font-family: Verdana, sans-serif; font-size: {FLAME_FONT_SIZE}px; fill: rgb(0,0,0); }}",
        "g.f { cursor: pointer; } g.f:hover rect { stroke: rgb(0,0,0); stroke-width: 0.5; }",
        "#reset, #search { cursor: pointer; }",
        "</style>",
        f'<rect x="0" y="0" width="{FLAME_WIDTH}" height="{height}" fill="rgb(250,250,245)"/>',
        f'<text x="{FLAME_WIDTH / 2:.1f}" y="24" text-anchor="middle" style="font-size: 17px">{xml_text(title)}</text>',
        f'<text x="{FLAME_WIDTH / 2:.1f}" y="44" text-anchor="middle">total: {xml_text(flame_value_text(root.value, unit))}'
        "</text>",
        f'<text id="reset" x="{FLAME_PAD}" y="24" style="display: none">Reset zoom</text>',
        f'<text id="search" x="{FLAME_WIDTH - FLAME_PAD}" y="24" text-anchor="end">Search</text>',
        f'<text id="matched" x="{FLAME_WIDTH - FLAME_PAD}" y="{height - 10}" text-anchor="end"></text>',
    ]
    for box in boxes:
        y = base - (box.depth + 1) * FLAME_FRAME_HEIGHT
        colour = "rgb(200,200,200)" if box.depth == 0 else flame_colour(box.name)
        share = 100.0 * box.value / root.value
        tooltip = f"{box.name} ({flame_value_text(box.value, unit)}, {share:.2f}%)"
        out.append(
            f'<g class="f" data-name="{xml_attr(box.name)}" data-v="{box.value}" data-d="{box.depth}" '
            f'data-x="{box.x:.3f}" data-w="{box.width:.3f}" data-c="{colour}">'
            f"<title>{xml_text(tooltip)}</title>"
            f'<rect x="{box.x:.3f}" y="{y}" width="{box.width:.3f}" height="{FLAME_FRAME_HEIGHT - 1}" '
            f'fill="{colour}" rx="2" ry="2"/>'
            f'<text x="{box.x + 3:.3f}" y="{y + FLAME_FRAME_HEIGHT - 4}">{xml_text(flame_fit(box.name, box.width))}</text>'
            "</g>"
        )
    script = FLAME_SCRIPT % {"width": FLAME_WIDTH, "pad": FLAME_PAD, "cw": FLAME_FONT_SIZE * FLAME_CHAR_WIDTH}
    out.append(f'<script type="text/ecmascript"><![CDATA[{script}]]></script>')
    out.append("</svg>")
    return "\n".join(out) + "\n"


def command_flame(args: argparse.Namespace, out: TextIO, err: TextIO) -> int:
    try:
        with open(args.folded, encoding="utf-8", errors="replace") as f:
            stacks = read_folded(f)
    except OSError as e:
        raise BenchError(f"could not read {args.folded}: {e.strerror}") from e
    if not stacks:
        raise BenchError(f"{args.folded} has no stacks")
    title = args.title if args.title is not None else os.path.splitext(os.path.basename(args.folded))[0]
    svg = flame_svg(stacks, title, args.unit)
    try:
        with open(args.svg, "w", encoding="utf-8") as f:
            f.write(svg)
    except OSError as e:
        raise BenchError(f"could not write {args.svg}: {e.strerror}") from e
    return 0


# --- perf script ---------------------------------------------------------------

# One frame of a sample's call chain in `perf script` output: an address, the symbol with its
# offset, and the module in parentheses, such as
#     55d4c3a2b1c0 mx::core::parse(mx::xml::Document const&)+0x20 (/build/mxbench)
# The symbol can hold parentheses and spaces, and so can the module: "(/build/mxbench (deleted))"
# when the binary was rebuilt after recording. The module is the balanced group at the end.
PERF_ADDRESS = re.compile(r"^\s+([0-9a-fA-F]+)\s+(.*)$")
PERF_OFFSET = re.compile(r"\+0x[0-9a-fA-F]+$")
# perf's demangler marks a copy GCC made of a function, such as " [clone .isra.0]".
PERF_CLONE = re.compile(r" \[clone [^\]]*\]")
# The same copies under their symbol names, such as "foo.constprop.0" or "foo.part.0.cold".
CLONE_SUFFIX = re.compile(r"(?:\.(?:constprop|isra|part|lto_priv|cold)\.[0-9]+|\.cold)+$")
# Operators whose names hold '<', '>' or a space, and decltype, make a name's shape unclear.
RETURN_TYPE_UNCLEAR = ("operator<", "operator>", "operator-", "decltype")
ANONYMOUS_NAMESPACE = "(anonymous namespace)"


def without_return_type(name: str) -> str:
    """Drops the return type from a demangled name.

    The demangled name of a function template's instance starts with its return type, as in
    "void std::vector<int>::push_back<int>(int&&)", and a flame graph box too narrow for the whole
    name would show only "void". Names whose shape is not the plain one are returned as they are.
    mxbench does the same for allocation stacks (AllocationStacks.cpp).
    """
    if any(text in name for text in RETURN_TYPE_UNCLEAR):
        return name
    depth = 0
    last_space = -1
    i = 0
    while i < len(name):
        c = name[i]
        if c == "(" and depth == 0:
            if name.startswith(ANONYMOUS_NAMESPACE, i):
                i += len(ANONYMOUS_NAMESPACE)
                continue
            # The parameter list. A space right before it means the name is nested in a function
            # pointer's declarator.
            if last_space < 0 or name[i - 1] == " " or "operator" in name[:last_space]:
                return name
            return name[last_space + 1 :]
        if c in "<([{":
            depth += 1
        elif c in ">)]}":
            if depth == 0:
                return name
            depth -= 1
        elif c == " " and depth == 0:
            last_space = i
        i += 1
    return name


def perf_frame(line: str) -> Optional[tuple[str, str]]:
    """The symbol and the module of one frame line, or None when the line is not a frame."""
    match = PERF_ADDRESS.match(line)
    if not match:
        return None
    rest = match.group(2).rstrip()
    if not rest.endswith(")"):
        return None
    depth = 0
    for i in range(len(rest) - 1, -1, -1):
        if rest[i] == ")":
            depth += 1
        elif rest[i] == "(":
            depth -= 1
            if depth == 0:
                return rest[:i].rstrip(), rest[i + 1 : -1]
    return None


def perf_frame_name(symbol: str, module: str) -> str:
    symbol = PERF_OFFSET.sub("", symbol.strip())
    if not symbol or symbol == "[unknown]":
        # The module stays the same from run to run; the address does not.
        module = os.path.basename(module) or "unknown"
        return module if module.startswith("[") and module.endswith("]") else f"[{module}]"
    symbol = CLONE_SUFFIX.sub("", PERF_CLONE.sub("", symbol))
    return without_return_type(symbol).replace(";", ",")


def fold_perf(lines) -> dict[tuple[str, ...], int]:
    """Folds `perf script` output, one sample per block, into stacks counted by sample.

    A block is a header line (the command, thread, time and event) followed by its call chain,
    leaf first, one indented frame per line, and ends at a blank line. The frames below main are
    left out when main is in the chain. Frames perf could not name are named after their module,
    and a run of them in the same module, such as a call chain through the kernel, becomes one
    frame.
    """
    stacks: dict[tuple[str, ...], int] = {}
    frames: list[str] = []
    in_sample = False

    def finish():
        nonlocal frames, in_sample
        if in_sample and frames:
            chain = list(reversed(frames))
            if "main" in chain:
                chain = chain[chain.index("main") :]
            key = tuple(chain)
            stacks[key] = stacks.get(key, 0) + 1
        frames = []
        in_sample = False

    for line in lines:
        line = line.rstrip("\r\n")
        if not line.strip():
            finish()
            continue
        if line.startswith("#"):
            continue
        if not line[0].isspace():
            finish()
            in_sample = True
            continue
        frame = perf_frame(line)
        if frame and in_sample:
            name = perf_frame_name(*frame)
            if not (frames and name == frames[-1] and name.startswith("[")):
                frames.append(name)
    finish()
    return stacks


def write_folded(stacks: dict[tuple[str, ...], int], out: TextIO) -> None:
    for frames in sorted(stacks):
        out.write(f"{';'.join(frames)} {stacks[frames]}\n")


def command_fold_perf(args: argparse.Namespace, out: TextIO, err: TextIO) -> int:
    if args.input:
        try:
            with open(args.input, encoding="utf-8", errors="replace") as f:
                stacks = fold_perf(f)
        except OSError as e:
            raise BenchError(f"could not read {args.input}: {e.strerror}") from e
    else:
        stacks = fold_perf(sys.stdin)
    if not stacks:
        raise BenchError("no samples with call chains; record with `perf record -g`")
    write_folded(stacks, out)
    return 0


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(prog="bench.py", description="Read mxbench results files.")
    commands = parser.add_subparsers(dest="command", required=True)

    p = commands.add_parser("compare", help="print the change between two runs for each file and step")
    p.add_argument("before", help="the results file of the run before the change")
    p.add_argument("after", help="the results file of the run after the change")
    p.add_argument("--force", action="store_true", help="compare runs made with a different toolchain or XML backend")
    p.add_argument(
        "--metric",
        action="append",
        help="a metric to show; repeatable (default: allocations, peakLiveBytes, wallNanoseconds)",
    )
    p.add_argument("--sort", default="peakLiveBytes", help="the metric whose change orders the rows")
    p.add_argument("--file", action="append", help="only files that match this glob; repeatable")
    p.add_argument("--step", action="append", help="only this step; repeatable")

    p = commands.add_parser("flame", help="draw a flame graph from folded stacks")
    p.add_argument("folded", help="the folded stacks to read")
    p.add_argument("svg", help="the SVG file to write")
    p.add_argument("--title", help="the title at the top (default: the input's file name)")
    p.add_argument("--unit", default="", help="what the values count, such as bytes or samples")

    p = commands.add_parser("fold-perf", help="fold `perf script` output into folded stacks")
    p.add_argument("input", nargs="?", help="the `perf script` output (default: standard input)")
    return parser


def main(argv: Optional[list[str]] = None, out: TextIO = sys.stdout, err: TextIO = sys.stderr) -> int:
    args = build_parser().parse_args(argv)
    try:
        if args.command == "compare":
            return command_compare(args, out, err)
        if args.command == "flame":
            return command_flame(args, out, err)
        return command_fold_perf(args, out, err)
    except BenchError as e:
        err.write(f"bench.py: {e}\n")
        return 2


if __name__ == "__main__":
    sys.exit(main())
