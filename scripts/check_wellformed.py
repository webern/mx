#!/usr/bin/env python3
# MusicXML Class Library
# Copyright (c) by Matthew James Briggs
# Distributed under the MIT License

"""Checks that every file under a directory is a well-formed document that mx wrote.

  check_wellformed.py DIR

Each file must begin with the declaration and the DOCTYPE that mx writes, end with the root's end
tag and a line feed, and be accepted by expat, the XML parser in the Python standard library. mx
reads its own output with pugixml, which accepts many documents that are not XML.

`make api-wellformed` runs this over every corpus file after mx has written it. The exit status is
1 when a file fails or when there are no files.
"""

from __future__ import annotations

import os
import sys
import xml.parsers.expat
from typing import Optional

DECLARATION = b'<?xml version="1.0" encoding="UTF-8" standalone="no"?>\n'


def doctype(root: str, name: str) -> bytes:
    """The DOCTYPE line mx writes for a root element."""
    return (
        f'<!DOCTYPE {root} PUBLIC "-//Recordare//DTD MusicXML 4.0 {name}//EN" '
        f'"http://www.musicxml.org/dtds/{name.lower()}.dtd">\n'
    ).encode("ascii")


# The line that follows the declaration, for each root element.
DOCTYPES = {
    b"score-partwise": doctype("score-partwise", "Partwise"),
    b"score-timewise": doctype("score-timewise", "Timewise"),
}


def parse_error(data: bytes) -> Optional[str]:
    """Returns expat's message when data is not a well-formed document, or None."""
    parser = xml.parsers.expat.ParserCreate()
    try:
        parser.Parse(data, True)
    except xml.parsers.expat.ExpatError as error:
        return str(error)
    return None


def check_document(data: bytes) -> Optional[str]:
    """Returns what is wrong with a document that mx wrote, or None."""
    if not data.startswith(DECLARATION):
        return f"does not begin with {DECLARATION!r}"
    rest = data[len(DECLARATION) :]
    for root, line in DOCTYPES.items():
        if rest.startswith(line):
            break
    else:
        return "the second line is not one of the DOCTYPE lines that mx writes"
    if not rest.startswith(b"<" + root + b" ", len(line)):
        return f"the DOCTYPE is not followed by <{root.decode()}"
    if not data.endswith(b"\n</" + root + b">\n"):
        return f"does not end with </{root.decode()}> and a line feed"

    # expat does not report an entity it does not know, such as &B; in "R&B; x", when the document
    # names an external DTD, because the DTD could define it. Without the DOCTYPE it does. The
    # spaces keep the positions in its messages right.
    blank = b" " * (len(line) - 1) + b"\n"
    return parse_error(DECLARATION + blank + rest[len(line) :])


# Each of these, as the content of a root element, gives a document that is not well-formed.
NOT_WELL_FORMED = {
    "a bare & in text": b"a & b",
    "an unknown entity in text": b"R&B; x",
    "an unknown entity in an attribute": b'<a b="R&B; x"/>',
    "a < in an attribute": b'<a b="a<b"/>',
    "a double quote in a double-quoted attribute": b'<a b="a"b"/>',
    "a reference to a control character": b"&#01;",
    "a control character": b"\x01",
    "a byte that is not UTF-8": b"\xff",
    "the character U+FFFE": b"\xef\xbf\xbe",
    "]]> in text": b"]]>",
    "an end tag that does not match": b"<a></b>",
    "a repeated attribute": b'<a b="1" b="2"/>',
    "an element without an end tag": b"<a>",
    "two root elements": b'</score-partwise>\n<score-partwise version="4.0">',
}

WELL_FORMED = (
    b'<a b="&amp;&lt;>&quot;\'&#09;&#10;&#13;"><c/>&amp;&lt;&gt;"\'\t\n\r\x7f'
    b"\xc3\xa9\xf0\x9d\x84\x9e<d>   </d></a>"
)


def document(content: bytes) -> bytes:
    """A document that begins and ends as mx's do, with this content in the root element."""
    start = DECLARATION + DOCTYPES[b"score-partwise"] + b'<score-partwise version="4.0">\n'
    return start + content + b"\n</score-partwise>\n"


def check_parser() -> list[str]:
    """Checks that this machine's expat is strict enough for this script to mean something."""
    failures = [
        f"a document with {what} was accepted"
        for what, content in NOT_WELL_FORMED.items()
        if check_document(document(content)) is None
    ]
    problem = check_document(document(WELL_FORMED))
    if problem is not None:
        failures.append(f"a well-formed document was rejected: {problem}")
    return failures


def main(arguments: list[str]) -> int:
    if len(arguments) != 1:
        print(__doc__, file=sys.stderr)
        return 2
    failures = check_parser()
    if failures:
        for failure in failures:
            print(f"check_wellformed: {failure}")
        return 1

    count = 0
    failed = 0
    for directory, subdirectories, names in os.walk(arguments[0]):
        subdirectories.sort()
        for name in sorted(names):
            path = os.path.join(directory, name)
            with open(path, "rb") as file:
                problem = check_document(file.read())
            count += 1
            if problem is not None:
                failed += 1
                print(f"FAIL\t{ascii(path)[1:-1]}\t{problem}")
    print(f"check_wellformed: {count} files, {failed} failed")
    if count == 0:
        print(f"check_wellformed: there are no files under {arguments[0]}")
    return 1 if failed or not count else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
