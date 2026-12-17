"""Tests for scripts/fuzz_report.py, which reports what the fuzzer of the XML reader found.

Run with: make bench-test, or python3 -m unittest discover -s scripts/tests
"""

from __future__ import annotations

import contextlib
import importlib.util
import io
import json
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest import mock

_PATH = Path(__file__).resolve().parent.parent / "fuzz_report.py"
_SPEC = importlib.util.spec_from_file_location("fuzz_report", _PATH)
fuzz_report = importlib.util.module_from_spec(_SPEC)
_SPEC.loader.exec_module(fuzz_report)


class FuzzReportTest(unittest.TestCase):
    def test_kinds(self):
        stack = """\
    #0 0x1 in walk(mx::xml::TextReader&) /w/a.h:1
    #1 0x2 in char* mxpugi::impl::(anonymous namespace)::find<(mx::xml::Mode)1>(char*) /w/b.cpp:2:3
    #2 0x3 in mx::xml::TextReader::next() /w/c.cpp:4
"""
        for log, kind in (
            ("DEDUP_TOKEN: mxfuzz: another error\nat 1\nSUMMARY: libFuzzer: deadly signal\n", "another error"),
            (stack + "SUMMARY: AddressSanitizer: SEGV /w/b.cpp:2:3\n", "AddressSanitizer: SEGV in mxpugi::impl::find"),
            (stack + "SUMMARY: libFuzzer: timeout\n", "libFuzzer: timeout"),
            ("Executed x in 0 ms\n", None),
        ):
            self.assertEqual(fuzz_report.signature(log), kind)

    def test_the_command_in_the_text_gives_back_the_input(self):
        # Ends without a line feed, and is long enough for several lines of base64.
        contents = bytes(range(256)) + b"\n```\n</details> $(exit 1) 'END'\nEND"
        with tempfile.TemporaryDirectory() as directory:
            failure = Path(directory, "0123456789ab")
            failure.mkdir()
            (failure / "failing-input").write_bytes(contents)
            (failure / "log.txt").write_text("DEDUP_TOKEN: mxfuzz: another error\n````\n")
            text = fuzz_report.describe(failure, "abc", "https://job", "")

            self.assertIn("\n`````\nanother error\n````\n`````\n", text)
            command = text[text.index("base64 -d") : text.index("make fuzz-replay")]
            subprocess.run(["sh", "-e"], input=command, text=True, cwd=directory, check=True)
            self.assertEqual(Path(directory, "failing-input").read_bytes(), contents)

    def test_posts_only_what_the_open_issue_does_not_have(self):
        def comment(author):
            return {"author": {"login": author}, "body": "<!-- mx-fuzz a -->"}

        other = {"number": 3, "body": "from another workflow", "comments": []}
        issue = {"number": 5, "body": "<!-- mx-fuzz b -->", "comments": [comment("stranger")]}
        reported = {**issue, "comments": [comment("github-actions")]}
        for issues, expected in (
            ([other], [("create", "text a"), ("comment", "9", "text b")]),
            ([other, issue], [("comment", "5", "text a")]),
            ([reported], []),
        ):
            calls = []

            def gh(*arguments, body=None):
                if arguments[1] == "list":
                    return json.dumps(issues)
                calls.append((*arguments[1 : 3 if arguments[1] == "comment" else 2], body))
                return "https://github.com/webern/mx/issues/9\n"

            with mock.patch.object(fuzz_report, "gh", gh), contextlib.redirect_stdout(io.StringIO()):
                fuzz_report.post({"a": "text a", "b": "text b"})
            self.assertEqual(calls, expected)


if __name__ == "__main__":
    unittest.main()
