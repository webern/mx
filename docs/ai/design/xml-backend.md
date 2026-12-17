# The XML backend seam (`mx::xml`)

Tracking issue: webern/mx#478.

## Background

`mx::core` is a typed model of MusicXML. Most of its code is generated, and all of it reads or
writes XML. The part of mx that takes XML text apart, and the part that puts it together, are
behind a small interface called the seam. mx has its own code there, so the default build does not
use an XML library. A build can put something else behind the seam.

### Glossary

- Backend: what is behind the seam. It is two classes, a reader and a writer.
- Reader: goes through a document from its start to its end and says what is there.
- Writer: receives a document piece by piece and produces the text.
- Tree: the whole document in memory, with a node for every element, attribute and piece of text.
  It takes several times as much memory as the text.
- Stock pugixml: pugixml as its author publishes it, in the `pugi` namespace.
- `mxpugi`: the copy of pugixml in `src/private/mxpugi/`, renamed into a namespace of its own. Only
  mx's tests use it.

## Problem

People build mx into something larger, and the XML library can get in their way.

1. Symbol collisions. Many programs link pugixml. If mx also had a pugixml in it, under the same
   names, the linker would find every function twice. Whether it complains or silently picks one
   depends on the versions and the build flags.
2. Other XML libraries. Some projects standardize on one, such as libxml2 or a platform's parser,
   and want everything in the program to read XML with it.
3. Memory. A large score is tens of megabytes of text. A tree of it, next to the typed model that
   mx builds, is too much for some platforms, such as a browser.

## Solution

Reading and writing each go through one class. In both directions the document goes by once, from
start to end, so a backend does not need a tree.

```
text -> Reader -> Cursor -> generated parsers
                  paths for errors and diagnostics,
                  ids and their diagnostics

generated serializers -> Emitter -> Writer -> text
                         root attributes,
                         mx's <software> stamp,
                         ids and their diagnostics
```

The generated code does not call the backend. It reads through `mx::core::Cursor` and writes through
`mx::core::Emitter`. Each of them owns one `mx::xml::Reader` or `mx::xml::Writer`, and does the work
that belongs to a whole document and not to one element.

The CMake variable `MX_XML_BACKEND` chooses the backend when mx is configured:

| `MX_XML_BACKEND` | Reads with | Writes with | Links |
|---|---|---|---|
| `text` (the default) | `TextReader` | `TextWriter` | nothing |
| `pugixml` | `TreeReader` | `TreeWriter` | your pugixml |
| `custom` | your `Reader` | your `Writer` | what you give it |

`mx::api` looks the same with every backend. No public header under `src/include` names an XML type.

## Design

### The two concepts

`src/private/mx/xml/Concept.h` holds the whole contract, in two C++20 concepts:

- `XmlReader<R>`: a class with functions that open a file, a string or a stream, move through the
  elements, and ask about the one it is on.
- `XmlWriter<W>`: a class constructed from a stream and `WriteOptions`, with one function per event
  (start an element, add an attribute, add text, end the element) and a `finish()` that says whether
  the stream took everything.

The comments there list what a reader or writer can rely on and what it has to do. The main points:

- Names, values and text come back from a reader as `std::string_view`s. They are valid for as long
  as the reader exists, so looking at a name or a value does not allocate.
- A reader does not throw when the XML is broken. It goes to the end and keeps the error, which
  `error()` returns.
- A reader has to accept what pugixml accepts, and find the same errors in the same places.
  `checkXmlReader` in `src/private/mxtest/core/XmlReaderCases.h` can check any reader for that.
- A writer has to produce the bytes that pugixml does, so that the output is the same with every
  backend.

The concepts have exactly the functions that `mx::core` uses. When one of them loses its last
caller, it goes, and so does its line in the concept. A smaller contract is less for the author of a
backend to write.

`src/private/mx/xml/Backend.h` includes the header named by the macro `MX_XML_BACKEND_HEADER`, or
`mx/xml/text/Backend.h` when the build does not define it. That header defines `mx::xml::Reader` and
`mx::xml::Writer`, each a class or an alias for one. `Backend.h` has a `static_assert` for each, so a
backend that misses something does not compile, and the message names the concept.

### When a reader finds an error

A reader may go through the text while mx parses it, or parse everything when it is opened. Both are
correct, and both give the same result for a document that mx can read. The difference shows in a
document with two problems, one in the XML and one in the MusicXML:

| Reader | Finds a syntax error | What mx reports |
|---|---|---|
| `TextReader` | when it gets there | the first problem that it meets |
| `TreeReader` | when it is opened | always the syntax error |

With `TextReader`, mx sometimes has to read further before it can report a problem, and then a syntax
error on the way is reported instead. For a root element that is not MusicXML, or a version that is
too new, the `Cursor` goes on to the end of the document, so that a file that is not well-formed XML
is always reported as that.

Diagnostics about repairs that mx made before it came to the syntax error stay in the caller's
`Diagnostics`. Duplicate ids and references that do not name an id are only known at the end of the
document, so they are not reported when a read fails.

### Writing in one pass

An event that has gone to the writer cannot be changed, so the Emitter does its work while the
document goes by. `SerializeOptions` chooses the version on the root and whether mx's `<software>`
stamp is added.

The ids are not a choice. Two elements with the same id would make the document invalid, so
`serialize` always gives the second one a new id. The new id must not be one that a later element
already has. When the Emitter finds the first duplicate, it therefore goes through the document once
more, without writing, to collect every id. A document without duplicates is gone through once.

### The `text` backend

The code in `src/private/mx/xml/text/` does not use an XML library. `TextReader` holds the text of the document in one
buffer, converts it to UTF-8 if it has to, and goes through it without building a tree. It decodes
references and line ends in place, which is why the views it returns can point into the buffer. It is
adapted from pugixml's parser, under pugixml's MIT license, because it has to agree with pugixml
about broken input as well. A new release of pugixml does not change it.

`TextWriter` turns each event into text at once and sends the text to the stream through a 16 KiB
buffer.

These files are compiled in every mode, so a custom backend can name one of the two classes as its
own `Reader` or `Writer`. This mode does not add a link or a compile definition to `mx_core`.

The mode was once called `vendored`. CMake accepts that name and treats it as `text`, because it is
in the cache of older build trees.

### The `pugixml` backend

`src/private/mx/xml/pugixml/` has `TreeReader`, which lets pugixml build a tree and then walks it,
and `TreeWriter`, which builds a tree from the events and lets pugixml save it in `finish()`. pugixml
can only load and save a complete tree, so this mode holds one in memory in both directions.

`MX_PUGIXML_TARGET` (default `pugixml`, the target that upstream's CMake defines) names the CMake
target. It has to exist before `add_subdirectory(mx)` runs; otherwise the configure fails and says
how to create it. Any pugixml from 1.9 on works, in its default char mode with its STL support
enabled. Version 1.9 escapes a `>` in attribute values and does not escape a tab there. Later ones
write the same bytes as `TextWriter`.

`mx_core` links the target and gets three compile definitions. `MX_XML_BACKEND_HEADER` names
`mx/xml/pugixml/Backend.h`. `MX_XML_PUGI_HEADER` and `MX_XML_PUGI_NAMESPACE` make the code in that
directory use `pugixml.hpp` and `pugi`. Without the last two it uses `mxpugi`, which is how the tests
compile `TreeWriter` in the other modes.

`cmake/backend-pugixml/CMakeLists.txt` is a consumer project that uses this mode and can be copied.

### The `custom` backend

The consumer provides two settings, and the configure fails, naming them, if either is missing:

- `MX_XML_BACKEND_HEADER`: the include path of the header that defines `mx::xml::Reader` and
  `mx::xml::Writer`, written as it would appear between the quotes of an `#include`.
- `MX_XML_BACKEND_TARGET`: a CMake target, INTERFACE or library, that carries the header's include
  directory, any sources, and the link to the XML library. It exists before
  `add_subdirectory(mx)`, so a source on it that includes `mx/xml/Concept.h` has to carry mx's
  `src/private` include path itself.

### Why the backend is fixed at configure time

The core goes through every element and attribute of every file, hundreds of thousands of times per
score. A virtual interface would cost a virtual call each time.

A core templated on the backend would not have that cost, but it would compile the entire generated
model (hundreds of translation units) once per backend, and would move the whole model into headers.

With the backend fixed at configure time, the core compiles once and an optimizing build can inline
the calls into it. The price is that one program cannot use two backends.

The link and the definitions are `PUBLIC` on `mx_core` because `Backend.h` is included by the core's
headers: the `mx` library, the tests and the consumer all have to see the same backend.

### Tests

The test programs link `mxpugi` in every mode. They look at XML with it and exchange text with
`mx::core`, so they work with every backend. In the `pugixml` mode a test program has two copies of
pugixml in it. That is why `mxpugi` has names of its own, for its files, include guards and
namespace. `scripts/vendor_pugixml.py` does the renaming, and `make vendor-pugixml VERSION=x.y`
refreshes the copy. The target is not in `all`, so a consumer who builds only `mx` does not compile
it.

| Test | What it checks |
|---|---|
| `XmlReaderTest.cpp`, `XmlWriterTest.cpp` | the reader and the writer that the build has |
| `CursorTest.cpp`, `EmitterTest.cpp` | the Cursor, and the Emitter |
| `XmlReaderParityTest.cpp` | that `TextReader` sees the same document as `mxpugi`, and the same errors |
| `XmlWriterParityTest.cpp` | that `TextWriter`, `TreeWriter` and `mxpugi` write the same bytes |
| `XmlReadTest.cpp` | reading raw bytes through `mx::api`: encodings, unusual text and broken XML |
| the core round trip (corert) | every file of the corpus, and a few from their bytes on disk |
| the fuzzer (`src/private/mxtest/fuzz/`) | the same as `XmlReaderParityTest.cpp`, on documents that it makes up |

The two parity tests show any difference that a new pugixml brings.

### The fuzzer

The parity test has the same documents every time. The fuzzer looks for others that `TextReader`
gets wrong. libFuzzer, which comes with Clang, changes documents at random and goes on from the ones
that reach new code. Address and undefined behavior sanitizers stop the program when the reader
leaves its memory, for example.

The workflow `.github/workflows/fuzz.yaml` does this for 15 minutes every third night, and from its
"Run workflow" button. It does not run on pull requests. It opens an issue for a failing document, or
comments on the one that is open. The text has the document in it, and the command that reads it
again:

```
make fuzz-replay FILE=failing-input
```

That works with any GCC or Clang, also Apple's. `make fuzz` is the search, and needs a Clang with
libFuzzer. After a fix, add the document to `XmlReaderParityTest.cpp`, so that every pull request
checks it, and close the issue. If the two are meant to differ, change the comparison, which both use:
`src/private/mxtest/xmlread/XmlReaderParity.h`.

Failures of one kind count as the same one, and the kinds are broad. A second mistake of the same
kind is reported by the first run after the issue was closed. An open issue also weakens later runs:
when many documents fail, the fuzzer spends its time on starting again, and tries far fewer.

When the job fails without an issue, its log says why. A document that does not fail a second time
is such a case.

### Gates

- `make symbol-check` is for the default build. It fails when `libmx.a` or `libmx_core.a` has a
  symbol in `pugi::` or `mxpugi::`. The release workflow checks the XCFramework in the same way.
- `make backend-pugixml-test` builds `cmake/backend-pugixml`, which fetches pugixml 1.16, and runs
  the core suites. It then checks that `libmx_core.a` uses `pugi::` and not `mxpugi::`. The CI job
  `backend: pugixml` runs it.
- There is no CI job for the `custom` mode.

The Swift package (`Package.swift`) and the XCFramework always build the `text` mode. `Package.swift`
leaves out `mxpugi` and the `pugixml` backend, because Swift would otherwise compile every source file
it finds.
