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
import json
import sys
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
    try:
        with open(path, encoding="utf-8") as f:
            results = json.load(f)
    except OSError as e:
        raise BenchError(f"could not read {path}: {e.strerror}") from e
    except json.JSONDecodeError as e:
        raise BenchError(f"{path} is not JSON: {e}") from e
    if not isinstance(results, dict) or not isinstance(results.get("results"), list):
        raise BenchError(f"{path} is not an mxbench results file")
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


def command_not_implemented(name: str, err: TextIO) -> int:
    err.write(f"bench.py {name}: not implemented yet\n")
    return 2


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

    p = commands.add_parser("fold-perf", help="fold `perf script` output into folded stacks")
    p.add_argument("input", nargs="?", help="the `perf script` output (default: standard input)")
    return parser


def main(argv: Optional[list[str]] = None, out: TextIO = sys.stdout, err: TextIO = sys.stderr) -> int:
    args = build_parser().parse_args(argv)
    try:
        if args.command == "compare":
            return command_compare(args, out, err)
        return command_not_implemented(args.command, err)
    except BenchError as e:
        err.write(f"bench.py: {e}\n")
        return 2


if __name__ == "__main__":
    sys.exit(main())
