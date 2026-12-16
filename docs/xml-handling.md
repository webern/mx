# How mx reads and writes XML text

This page is for people who use `mx::api`. It explains what mx does with file encodings, unusual
text and broken XML. The short version is in the comments of `src/include/mx/api/MusicXml.h`.

The tests for reading are the fixtures in `src/private/mxtest/xmlread/ReadFixtures.cpp`. That file
begins with an introduction to encodings, for anyone who is new to them.

## Encodings

Every string in `mx::api` is UTF-8. When mx reads a file, it converts the text to UTF-8. It finds
the encoding of the file with the first of these rules that fits:

1. An input of fewer than four bytes is UTF-8.
2. If there is a byte-order mark, it decides. It can be UTF-8, UTF-16 or UTF-32.
3. If the file begins with a `<` in UTF-16 or UTF-32, it is in that encoding.
4. If the file begins with an XML declaration whose encoding is `ISO-8859-1` or `latin1`, in upper
   or lower case, it is Latin-1.
5. Anything else is UTF-8.

mx does not use the declaration for anything except rule 4. This has some effects that may surprise
you:

| The file | What you get |
|---|---|
| declares UTF-16, but is written in UTF-8 | the correct text |
| is in Windows-1252, or declares any other encoding that the rules do not mention | the bytes of the file, as they were. ASCII is correct, but an accented letter is invalid UTF-8 |
| is in Latin-1, but does not declare it | the same |
| declares Latin-1, but is written in UTF-8 | two or more wrong characters in place of each character that is not ASCII |

mx does not check that the text is valid UTF-8, and it does not report any of these cases. If you
read files from unknown sources, check the strings before you give them to code that needs valid
UTF-8.

## Text

- CR LF and a lone CR each become LF. A CR written as a reference, `&#13;`, stays a CR.
- A tab or a line end inside an attribute value becomes one space.
- Spaces around text are kept. An element that has only spaces and line ends is read as empty,
  unless they are written as references or in a CDATA section.
- `&#233;`, `&#xE9;` and the five names `&lt;`, `&gt;`, `&amp;`, `&apos;` and `&quot;` are decoded.
  mx does not read the entities that a DOCTYPE declares, so any other name, such as `&nbsp;`, stays
  as it is written.
- The content of a CDATA section is taken as it is, except for its line ends.
- A comment, a processing instruction or a CDATA section inside an element divides its text into
  pieces, and mx keeps only the first. `C<!--x-->D` is read as `C`.

Comments and processing instructions are ignored, and they are not written again.

## Broken XML

Some mistakes are errors, and some are accepted.

When the tags do not match, an attribute does not have quotes, a `<` appears in text, or the file
stops too early, mx returns `ResultCode::xmlSyntaxError`. `Location::byteOffset` says where. It
counts bytes after the conversion to UTF-8, so it is the position in the file only when the file is
UTF-8.

mx accepts these, although XML does not allow them:

- a `&` that does not begin a reference, which stays in the text as it is
- a reference that is not finished, such as `&#65` without the semicolon, which also stays as it is
- the same attribute twice on one element, where the last one is used
- text, or a second element, after the root element, which is ignored
- a reference to a character that XML does not allow, such as `&#1;`

A zero byte ends the input, as if the file stopped there.

A file can have a mistake in its XML and also something that MusicXML does not allow. mx goes through
the file from start to end and usually reports the problem that comes first. There are three cases
where a mistake in the XML is reported even if it comes second:

- The root element is not one of MusicXML's. mx reads the rest of the file before it says so.
- The version of the file is newer than mx knows. This is the same.
- An element does not have a child that it needs. mx reads the element to its end before it says so,
  because the message says whether the child comes later.

When a read fails, the `Diagnostics` you passed to it keeps what mx found before it stopped, such as
a value that it adjusted. It does not have anything about ids, because mx checks those at the end of
the file.

## Writing

mx always writes UTF-8, whatever the encoding of the file that the document came from. It does not
write a byte-order mark.

Control characters are removed from text and attribute values, except for the tab, LF and CR. XML
does not have a way to write them.

Strings are not checked in any other way. If a string in `ScoreData` is not valid UTF-8, its bytes
are written as they are, and the file is not well-formed XML. Another program may refuse to read it.

mx sends the text to the file or stream in pieces. When a write returns an error, the first part of
the document may already be there. `writeToFile` empties an existing file before it writes, so a
write that fails later does not leave the old content. To keep the old file until the new one is
complete, write to another path and rename that file after the write succeeds.

## What you can rely on

We mean to keep the encoding rules, the handling of text, and the errors for broken XML. That mx
accepts an unknown entity, or a file that declares UTF-16 and is written in UTF-8, is also on
purpose.

The rest of what happens with mislabeled or broken files is a side effect of how mx is written, and
it may change. The fixtures mark these cases as `accident`.
