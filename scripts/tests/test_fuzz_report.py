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


def _difference(kind, shown):
    return f"Running: x\nDEDUP_TOKEN: mxfuzz: {kind}\nexpected: {shown}\n==7== ERROR: libFuzzer: deadly signal\n"


def _memory_error(caller, address):
    return f"""\
==7==ERROR: AddressSanitizer: heap-buffer-overflow on address {address}
    #0 {address} in strstr (/w/mxfuzz+0x1b66e1)
    #1 {address} in char* mx::xml::textReaderFindAfter<(mx::xml::Mode)1>(char*, char const*) /w/src/TextReader.cpp:127:12
    #2 {address} in mx::xml::TextReader::{caller}(char*) /w/src/TextReader.cpp:659:31

DEDUP_TOKEN: strstr--mx::xml::textReaderFindAfter--mx::xml::TextReader::{caller}
SUMMARY: AddressSanitizer: heap-buffer-overflow /w/src/TextReader.cpp:127:12 in strstr
"""


class SignatureTest(unittest.TestCase):
    def test_does_not_depend_on_the_document_or_on_addresses(self):
        for first, second in (
            (_difference("another error", "at 1"), _difference("another error", "at 2")),
            (_memory_error("next", "0x1"), _memory_error("text", "0x2")),
        ):
            self.assertEqual(fuzz_report.signature(first), fuzz_report.signature(second))

    def test_names_the_innermost_function_of_mx(self):
        self.assertEqual(
            fuzz_report.signature(_memory_error("next", "0x1")),
            "AddressSanitizer: heap-buffer-overflow in mx::xml::textReaderFindAfter",
        )

    def test_finds_mx_only_in_the_name_of_a_function(self):
        stack = "    #0 0x1 in walk(mx::xml::TextReader&) /w/a.h:1\n"
        stack += "    #1 0x2 in mxpugi::impl::(anonymous namespace)::parse(char*) /w/b.cpp:2\n"
        self.assertEqual(
            fuzz_report.signature(stack + "SUMMARY: UndefinedBehaviorSanitizer: undefined-behavior src/b.cpp:2\n"),
            "UndefinedBehaviorSanitizer: undefined-behavior in mxpugi::impl::parse",
        )

    def test_a_timeout_does_not_have_a_place(self):
        log = "    #0 0x1 in mx::xml::TextReader::next() /w/a.cpp:1\nSUMMARY: libFuzzer: timeout\n"
        self.assertEqual(fuzz_report.signature(log), "libFuzzer: timeout")

    def test_is_none_without_a_failure(self):
        self.assertIsNone(fuzz_report.signature("Executed x in 0 ms\n"))


class ReportTest(unittest.TestCase):
    def test_the_command_in_the_text_gives_back_the_input(self):
        # Ends without a line feed, and is long enough for several lines of base64.
        contents = bytes(range(256)) + b"\n```\n</details> $(exit 1) 'END'\nEND"
        with tempfile.TemporaryDirectory() as directory:
            failure = Path(directory, "0123456789ab")
            failure.mkdir()
            (failure / "failing-input").write_bytes(contents)
            (failure / "log.txt").write_text(_difference("another error", "\n```` <!-- mx-fuzz"))
            text = fuzz_report.describe(failure, "abc", "https://job", "https://download")

            self.assertIn("`````\nanother error", text)
            self.assertTrue(text.endswith("<!-- mx-fuzz 0123456789ab -->\n"))
            command = text[text.index("base64 -d") : text.index("make fuzz-replay")]
            subprocess.run(["sh", "-e"], input=command, text=True, cwd=directory, check=True)
            self.assertEqual(Path(directory, "failing-input").read_bytes(), contents)

    def _post(self, issues):
        """Posts the failures a and b, and returns what `gh` was asked to do after listing `issues`."""
        calls = []

        def gh(*arguments, body=None):
            if arguments[:2] == ("issue", "list"):
                return json.dumps(issues)
            calls.append((arguments[1], *([arguments[2]] if arguments[1] == "comment" else []), body))
            return "https://github.com/webern/mx/issues/9\n"

        with mock.patch.object(fuzz_report, "gh", gh), contextlib.redirect_stdout(io.StringIO()):
            fuzz_report.post({"a": "text a", "b": "text b"})
        return calls

    def test_opens_one_issue_and_comments_on_it(self):
        other = {"number": 3, "body": "from another workflow", "comments": []}
        self.assertEqual(self._post([other]), [("create", "text a"), ("comment", "9", "text b")])

    def test_posts_only_what_the_open_issue_does_not_have(self):
        issue = {"number": 5, "body": "<!-- mx-fuzz b -->", "comments": []}
        self.assertEqual(self._post([issue]), [("comment", "5", "text a")])
        issue["comments"].append({"body": "<!-- mx-fuzz a -->"})
        self.assertEqual(self._post([issue]), [])


if __name__ == "__main__":
    unittest.main()
