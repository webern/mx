#!/usr/bin/env python3
"""Reports the failing inputs that the fuzzer of mx's XML reader found (src/private/mxtest/fuzz).

`make fuzz` runs `collect`. The fuzzer goes on after a failure, so it can find many inputs that fail for the
same reason. `collect` runs it on each again, and keeps the smallest input for each kind of failure, in a
directory of its own. It exits with 1 when there is a failing input, and also when that one does not fail
again. Nothing can be reported then, but somebody should look at the log.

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
import tempfile
import time
from pathlib import Path

# When a mistake breaks nearly every document, there can be thousands of failing inputs. `collect` stops
# after this many kinds of failure, or after looking for this long. The next run begins with the smallest
# inputs too, so it may not get to the rest before these are fixed.
MAX_FAILURES = 10
COLLECT_SECONDS = 600

# How long to make one input smaller, and how long libFuzzer tries to remove more before it gives up.
SHRINK_SECONDS = 60
SHRINK_SECONDS_WITHOUT_SUCCESS = 20

# In the hidden comment at the end of each text. It says which failure the text is about.
MARKER = "<!-- mx-fuzz {} -->"
ANY_MARKER = MARKER.split("{")[0]

# How `gh` calls the account of a workflow when it lists comments. Nobody else can have that name.
COMMENT_AUTHOR = "github-actions"

ISSUE_TITLE = "the fuzzer found a document that the XML reader gets wrong"


def signature(log: str) -> str | None:
    """Says what kind of failure the fuzzer printed. None when it did not fail.

    Two failures with the same words are taken for the same one, and the second is not reported while the
    issue with the first is open. The words are few on purpose. If they were more precise, one mistake
    would be reported many times, since it can fail in many ways.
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
    # 25 lines have the error and the stack down to the fuzzer's own functions. A line can be very long, when
    # it has the types of a template in it, and GitHub does not take a text of more than 65536 characters.
    start = re.search(r"^.*(Assertion|runtime error:|ERROR:)", log, re.M)
    return "\n".join(log[start.start() if start else 0 :].splitlines()[:25])[:5000]


def run(command: list[str], seconds: int | None = None) -> str:
    """Runs a program and returns what it printed. Bytes that are not text are replaced."""
    try:
        done = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=seconds, check=False)
        return done.stdout.decode(errors="replace")
    except subprocess.TimeoutExpired:
        return ""


def shrink(failing_input: Path, log: str, fuzzer: list[str]) -> str:
    """Makes a failing input smaller, in place. `log` is what the fuzzer printed about it. Returns the new log.

    libFuzzer takes away bytes until a smaller input fails in another way than the one before. Then it stops
    for good, and that one is its last result. So this keeps the smallest result that still has the same kind
    of failure, and starts libFuzzer again from there. It makes other random choices each time.
    """
    end = time.monotonic() + SHRINK_SECONDS
    while (seconds := end - time.monotonic()) > 0:
        with tempfile.TemporaryDirectory() as directory:
            options = [f"-max_total_time={SHRINK_SECONDS_WITHOUT_SUCCESS}", f"-artifact_prefix={directory}/"]
            run([*fuzzer, "-minimize_crash=1", *options, str(failing_input)], seconds)
            results = sorted(Path(directory).iterdir(), key=lambda path: path.stat().st_size)
            if not results:
                break
            for result in results:
                result_log = run([*fuzzer, str(result)])
                if signature(result_log) == signature(log):
                    shutil.copy(result, failing_input)
                    log = result_log
                    break
    return log


def collect(found: Path, failures: Path, fuzzer: list[str]) -> int:
    kept: set[str] = set()
    status = 0
    end = time.monotonic() + COLLECT_SECONDS
    for original in sorted(found.iterdir(), key=lambda path: (path.stat().st_size, path.name)):
        if len(kept) == MAX_FAILURES or time.monotonic() > end:
            print("There are more failing inputs, which were not looked at.")
            break
        # libFuzzer begins the file name with what went wrong. A slow unit only took long. All timeouts are
        # one kind of failure, and it takes long to run one again, so one is enough.
        problem = original.name.split("-")[0]
        if problem == "slow" or (problem == "timeout" and "libFuzzer: timeout" in kept):
            continue
        status = 1
        log = run([*fuzzer, str(original)])
        kind = signature(log)
        if kind is None:
            print(f"{original} did not fail when it was run again. What went wrong the first time is in the log above.")
        if kind is None or kind in kept:
            continue
        kept.add(kind)

        directory = failures / hashlib.sha256(kind.encode()).hexdigest()[:12]
        directory.mkdir(parents=True)
        failing_input = directory / "failing-input"
        shutil.copy(original, directory / "before-shrinking")
        shutil.copy(original, failing_input)
        log = shrink(failing_input, log, fuzzer)
        (directory / "log.txt").write_text(log)
        print(f"\nFAILURE: {excerpt(log)}\n\nTo see it again: make fuzz-replay FILE={failing_input}\n")
    return status


def describe(failure: Path, commit: str, job_url: str, download_url: str) -> str:
    """The text of an issue or a comment about one failure. `download_url` is empty when the upload failed."""
    shown = excerpt((failure / "log.txt").read_text())
    # A code block ends at a line with as many backticks as it began with. The document can have some.
    fence = "`" * max(3, 1 + max(map(len, re.findall("`+", shown)), default=0))
    encoded = base64.encodebytes((failure / "failing-input").read_bytes()).decode()
    download = (
        f"[Download]({download_url}) the input, also as it was before it was made smaller, and the log. "
        "GitHub keeps the download for 90 days."
    )
    return f"""\
The fuzzer gives made-up documents to mx's own XML reader, `TextReader`, and to pugixml, and they have to agree. This one fails:

{fence}
{shown}
{fence}

Commit {commit}. [The job that failed]({job_url}). {download if download_url else ""}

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
    # Anybody can write a marker. Only what a workflow wrote counts, or a stranger could stop a report. 1000 is
    # more than the issues that workflows have open. `gh` would stop at 30 without a number.
    fields = ["--json", "number,body,comments", "--limit", "1000"]
    issues = json.loads(gh("issue", "list", "--app", "github-actions", "--state", "open", *fields))
    issue = next((issue for issue in issues if ANY_MARKER in issue["body"]), None)
    number = str(issue["number"]) if issue else None
    comments = issue["comments"] if issue else []
    known = [issue["body"]] if issue else []
    known += [comment["body"] for comment in comments if comment["author"]["login"] == COMMENT_AUTHOR]
    for name, text in texts.items():
        if any(MARKER.format(name) in body for body in known):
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
    reporting.add_argument("--download-url", default="", help="where the failures can be downloaded, if they can")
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
