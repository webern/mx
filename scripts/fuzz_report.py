#!/usr/bin/env python3
"""Reports the failing inputs that the fuzzer of mx's XML reader found (src/private/mxtest/fuzz).

    fuzz_report.py collect <found> <failures> -- <fuzzer> [<option>...]
    fuzz_report.py report <failures> --commit <sha> --job-url <url> --download-url <url> [--post]

`make fuzz` runs `collect`. The fuzzer goes on after a failure, so <found> can have many inputs that
fail for the same reason. `collect` runs the fuzzer on each again, and keeps the smallest input for
each kind of failure in a directory of its own under <failures>. It exits with 1 when there is one.

The fuzz workflow runs `report`. It prints a text about each failure. With --post it also opens a
GitHub issue, or adds comments to the one that is open, with the `gh` program.
"""

from __future__ import annotations

import argparse
import base64
import hashlib
import json
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

# When a mistake breaks nearly every document, there can be thousands of failing inputs. `collect` stops
# after this many kinds of failure, or after looking for this long. The next run finds the rest.
MAX_FAILURES = 10
COLLECT_SECONDS = 600

# How long libFuzzer tries to make an input smaller before it gives up. It starts over each time it
# succeeds, so there is a limit for all of that too.
SHRINK_SECONDS = 20
SHRINK_SECONDS_IN_ALL = 60

# In the hidden comment at the end of each text. It says which failure the text is about.
MARKER = "<!-- mx-fuzz {} -->"
ANY_MARKER = MARKER.split("{")[0]

ISSUE_TITLE = "the fuzzer found a document that the XML reader gets wrong"


def signature(log: str) -> str | None:
    """Says what kind of failure the fuzzer printed. None when it did not fail.

    Two failures with the same words are taken for the same one, and the second is not reported. The
    words are few on purpose. If two mistakes share them, the second is reported once the first is
    fixed. If they were more precise, one mistake would be reported many times, since it can fail in
    many ways.
    """
    difference = re.search(r"^DEDUP_TOKEN: mxfuzz: (.+)", log, re.M)
    if difference:
        return difference[1]
    summary = re.search(r"^SUMMARY: (\w+: (?:deadly signal|\S+))", log, re.M)
    if not summary:
        return None
    if summary[1] in ("libFuzzer: timeout", "libFuzzer: out-of-memory"):
        # The stack only shows where the program happened to be.
        return summary[1]
    # Where it failed: the innermost function of mx or pugixml in the first stack. The functions inside
    # it are of the C++ library or of the sanitizer.
    for function in re.findall(r"^ +#\d+ \S+ in (.+)", log, re.M):
        # Without its arguments, because their types can have mx:: in them too.
        name = re.split("[(<]", function.replace("(anonymous namespace)::", ""))[0]
        found = re.search(r"\bmx(?:pugi)?::[\w:~]+", name)
        if found:
            return f"{summary[1]} in {found[0]}"
    return summary[1]


def excerpt(log: str) -> str:
    """The part of the fuzzer's output that shows the failure."""
    difference = re.search(r"^DEDUP_TOKEN: mxfuzz: (.+?)(?=^==|\Z)", log, re.M | re.S)
    if difference:
        return difference[1].strip()
    start = re.search(r"^.*(Assertion|runtime error:|ERROR:)", log, re.M)
    return "\n".join(log[start.start() if start else 0 :].splitlines()[:25])[:5000]


def run(command: list[str], seconds: int | None = None) -> str:
    """Runs a program and returns what it printed. Bytes that are not text are replaced."""
    try:
        done = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=seconds, check=False)
        return done.stdout.decode(errors="replace")
    except subprocess.TimeoutExpired:
        return ""


def collect(found: Path, failures: Path, fuzzer: list[str]) -> int:
    kept: set[str] = set()
    end = time.monotonic() + COLLECT_SECONDS
    for original in sorted(found.iterdir(), key=lambda path: (path.stat().st_size, path.name)):
        if len(kept) == MAX_FAILURES or time.monotonic() > end:
            print("There are more failing inputs, which were not looked at.")
            break
        # libFuzzer begins the file name with what went wrong. All timeouts are one kind of failure, and
        # it takes long to run one again, so one is enough.
        if original.name.startswith("timeout-") and "libFuzzer: timeout" in kept:
            continue
        log = run([*fuzzer, str(original)])
        kind = signature(log)
        if kind is None:
            print(f"{original} did not give a report when it was run again.")
        if kind is None or kind in kept:
            continue
        kept.add(kind)

        directory = failures / hashlib.sha256(kind.encode()).hexdigest()[:12]
        directory.mkdir(parents=True)
        failing_input = directory / "failing-input"
        shrink = ["-minimize_crash=1", f"-max_total_time={SHRINK_SECONDS}", f"-exact_artifact_path={failing_input}"]
        run([*fuzzer, *shrink, str(original)], SHRINK_SECONDS_IN_ALL)
        smaller_log = run([*fuzzer, str(failing_input)]) if failing_input.exists() else ""
        if signature(smaller_log) == kind:
            log = smaller_log
        else:
            shutil.copy(original, failing_input)
        shutil.copy(original, directory / "before-shrinking")
        (directory / "log.txt").write_text(log)
        print(f"\nFAILURE: {excerpt(log)}\n\nTo see it again: make fuzz-replay FILE={failing_input}\n")
    return 1 if kept else 0


def describe(failure: Path, commit: str, job_url: str, download_url: str) -> str:
    """The text of an issue or a comment about one failure."""
    shown = excerpt((failure / "log.txt").read_text())
    # A code block ends at a line with as many backticks as it began with. The document can have some.
    fence = "`" * max(3, 1 + max(map(len, re.findall("`+", shown)), default=0))
    encoded = base64.encodebytes((failure / "failing-input").read_bytes()).decode()
    return f"""\
The fuzzer gives made-up documents to mx's own XML reader, `TextReader`, and to pugixml, and they have to agree. This one fails:

{fence}
{shown}
{fence}

Commit {commit}. [The job that failed]({job_url}). [Download]({download_url}) the input, also as it was before it was made smaller, and the log. GitHub keeps the download for 90 days.

To reproduce it, check out that commit, write the input to a file and replay it:

```
base64 -d > failing-input <<'END'
{encoded}END
make fuzz-replay FILE=failing-input
```

{MARKER.format(failure.name)}
"""


def gh(*arguments: str, body: str | None = None) -> str:
    return subprocess.run(["gh", *arguments], input=body, stdout=subprocess.PIPE, text=True, check=True).stdout


def post(texts: dict[str, str]) -> None:
    """Posts the text of each failure that the open issue does not have yet. Opens an issue if there is none."""
    # Only issues that a workflow opened, so that nobody else's issue is taken for the fuzzer's.
    fields = ["--json", "number,body,comments", "--limit", "1000"]
    issues = json.loads(gh("issue", "list", "--app", "github-actions", "--state", "open", *fields))
    issue = next((issue for issue in issues if ANY_MARKER in issue["body"]), None)
    number = str(issue["number"]) if issue else None
    known = "\n".join([issue["body"], *(comment["body"] for comment in issue["comments"])]) if issue else ""
    for name, text in texts.items():
        if MARKER.format(name) in known:
            print(f"Issue {number} has failure {name} already.")
        elif number:
            print(gh("issue", "comment", number, "--body-file", "-", body=text))
        else:
            labels = ["--label", "bug", "--label", "core"]
            url = gh("issue", "create", "--title", ISSUE_TITLE, *labels, "--body-file", "-", body=text).strip()
            print(url)
            number = url.rsplit("/", 1)[1]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    collecting = commands.add_parser("collect", help="keep one input for each kind of failure")
    collecting.add_argument("found", type=Path, help="the directory where libFuzzer wrote the failing inputs")
    collecting.add_argument("failures", type=Path, help="the directory to write to; must not have failures in it")
    collecting.add_argument("fuzzer", nargs="+", help="the fuzzer and its options, as they were in the run")
    reporting = commands.add_parser("report", help="describe the failures, and post them if asked to")
    reporting.add_argument("failures", type=Path, help="the directory that `collect` wrote")
    reporting.add_argument("--commit", required=True, help="the commit that was fuzzed")
    reporting.add_argument("--job-url", required=True, help="the page of the job that failed")
    reporting.add_argument("--download-url", required=True, help="where the failures can be downloaded")
    reporting.add_argument("--post", action="store_true", help="also write to GitHub; needs GH_TOKEN and GH_REPO")
    arguments = parser.parse_args()

    if arguments.command == "collect":
        return collect(arguments.found, arguments.failures, arguments.fuzzer)
    texts = {
        failure.name: describe(failure, arguments.commit, arguments.job_url, arguments.download_url)
        for failure in sorted(arguments.failures.iterdir())
    }
    print("\n".join(texts.values()))
    if arguments.post:
        post(texts)
    return 0


if __name__ == "__main__":
    sys.exit(main())
