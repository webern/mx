# The XML backend seam (`mx::xml`)

Tracking issue: webern/mx#478.

## The problem

`mx::core` is generated code that reads and writes XML. Until 0.6 it used pugixml's DOM,
called directly: every generated parser took a `pugi::xml_node`, every serializer appended to one,
and `mx::core::parse` took a `pugi::xml_document`. That was the right call when the typed model was
designed (the earlier `ezxml` virtual-interface wrapper allocated a
`shared_ptr` and copied a `std::string` per node access, and retiring it made the core fast). It
left two problems for people who build mx into something larger.

1. **Symbol collisions.** A consumer who already links pugixml got two definitions of every
   `pugi::` symbol, one from their copy and one from mx's vendored copy. Whether the linker
   complained or silently picked one depended on versions and build flags.
2. **Consumers who want another XML library.** Some projects standardize on libxml2, tinyxml2 or a
   platform parser, and do not want a second XML library in the binary.

## Step one: the rename (PR #479)

The vendored pugixml moved to `src/private/mxpugi/` and was compiled under the `mxpugi` namespace
(`scripts/vendor_pugixml.py` does the renaming; `make vendor-pugixml VERSION=x.y` refreshes it).
That ended the collisions: mx does not define a `pugi::` symbol, and `make symbol-check` fails CI
if one ever appears. It did not solve problem 2, and it left `mxpugi::` spelled across the generated
code, the runtime, `mx::api` and the tests.

## Step two: the seam (this document)

Reading and writing each go through one class, and in both cases the document goes by once, from
start to end.

**Reading** goes through `mx::xml::Reader`, a class that opens a file, a string or a stream and then
moves forward from one element to the next. Generated parsers do not call it directly. They read
through `mx::core::Cursor` (`src/private/mx/core/Cursor.h`), which owns the reader and remembers
what mx needs from the part that has gone by:

```
text -> Reader -> Cursor -> generated parsers
                  paths for errors and diagnostics,
                  ids and their diagnostics
```

The reader that mx has, `TreeReader`, has pugixml build a tree when it is opened and then walks it.
The order in which it is called would also suit a reader that does not build a tree.

**Writing** goes through `mx::xml::Writer`, a class that receives the document as a series of events
(start an element, add an attribute, add text, end the element) and produces text on a
`std::ostream`. Generated serializers do not call it directly. They write through
`mx::core::Emitter` (`src/private/mx/core/Emitter.h`), which owns the writer and does the work that
belongs to a whole document and not to one element:

```
generated serializers -> Emitter -> Writer -> text
                         root attributes,
                         mx's <software> stamp,
                         ids and their diagnostics
```

An event that has gone to the writer cannot be changed, so the Emitter does all of this while the
document goes by. `SerializeOptions` chooses the version on the root and whether the stamp is added.

The ids are not a choice. Two elements with the same id would make the document invalid, so
`serialize` always gives the second one a new id. The new id must not be one that a later element
already has. When the Emitter finds the first duplicate, it therefore goes through the document once
more, without writing, to collect every id. A document without duplicates is gone through once.

The signatures that matter are

```cpp
Result<Document> mx::core::parseFile(const char *path, const ParseContext &);
Result<Document> mx::core::parseString(std::string_view text, const ParseContext &);
Result<Document> mx::core::parseStream(std::istream &, const ParseContext &);
bool mx::core::serialize(const Document &, std::ostream &, const SerializeOptions & = {},
                         const DiagnosticHandler & = {});
```

and every generated `parseX` takes a `Cursor &`, and every `serializeX` an `Emitter &`.

### What a backend is

`src/private/mx/xml/Concept.h` holds the whole contract, in three C++20 concepts:

- `mx::xml::XmlReader<R>` is for reading: a class with functions that open the input, move through
  the elements, and ask about the one it is on.
- `mx::xml::XmlWriter<W>` is for writing: a class constructed from a stream and `WriteOptions`, with
  one function per event and a `finish()` that says whether the stream took everything.
- `mx::xml::XmlBackend<B>` is for the handles in `src/private/mx/xml/Xml.h`. `Document`, `Node` and
  `Attribute` give access to a whole tree in any order, and forward every operation to a static
  function of a `struct mx::xml::Backend`. mx does not use the handles any more, so only its pugixml
  adapter has that struct. A custom backend does not need it.

The comments on `XmlReader` and `XmlWriter` list what a reader or writer can rely on and what it has
to do. A reader has to accept what pugixml accepts and find the same errors in the same places.
`checkXmlReader` in `src/private/mxtest/core/XmlReaderCases.h` can check any reader for that. A
writer does not need a tree, but it has to produce the bytes that pugixml does, so that the output
is the same with every backend.

mx has two writers:

| Writer | Where | How it works |
|---|---|---|
| `TextWriter` | `src/private/mx/xml/text/` | Turns each event into text at once and sends the text to the stream through a 16 KiB buffer. It does not use an XML library. |
| `TreeWriter` | `src/private/mx/xml/pugixml/` | Builds a pugixml tree from the events and has pugixml save it in `finish()`, because pugixml can only save a complete tree. |

A tree takes several times as much memory as the text it becomes, which is why `TextWriter` is the
default. With mx's copy of pugixml, or any release from 1.10 on, the two produce the same bytes for
every document that mx can write. pugixml 1.9 escapes a `>` in attribute values and does not escape a
tab there.

`Backend.h` has a `static_assert` for the reader and one for the writer, so a backend that misses
something in either fails to compile with a message that names the concept. The one for `XmlBackend`
is in `Xml.h`. Only `pugixml/Backend.cpp` includes that, so it checks mx's adapter and never a custom
backend.

A reader and a writer have exactly the functions that `mx::core` uses. Strings come back from a
reader as `std::string_view`s that are valid for as long as the reader exists, so a name or value
lookup never allocates. The seam does not expose the backend's types, so nothing on the mx side can come to
depend on one backend by accident. When a member of the seam loses its last caller, it goes, and so
does its line in the concept: a smaller contract is less for a backend author to write.

### How the backend is chosen

`src/private/mx/xml/Backend.h` includes the header named by `MX_XML_BACKEND_HEADER`, defaulting to
`"mx/xml/pugixml/Backend.h"`. That header must define `mx::xml::Reader` and `mx::xml::Writer`. The
modes differ in what they read and write with:

| `MX_XML_BACKEND` | Reads with | Writes with |
|---|---|---|
| `vendored` | `TreeReader`, with mx's copy of pugixml | `TextWriter` |
| `pugixml` | `TreeReader`, with the consumer's pugixml | `TreeWriter`, with the consumer's pugixml |
| `custom` | the consumer's `Reader` | the consumer's `Writer` |

`pugixml/Backend.h` serves the first two modes. Its `Writer` is an alias for `TextWriter`, or for
`TreeWriter` when `MX_XML_PUGI_TREE_WRITER` is defined, which only the `pugixml` mode does. A build
that does not define anything, such as the Swift package, therefore writes with `TextWriter`.

The pugixml adapter (`src/private/mx/xml/pugixml/`) is itself parameterized on two macros with
defaults, in `Pugixml.h`: `MX_XML_PUGI_HEADER` (`"mxpugi/mxpugi.hpp"`) and `MX_XML_PUGI_NAMESPACE`
(`mxpugi`). A single `namespace pugixml_ns = MX_XML_PUGI_NAMESPACE;` alias inside the adapter keeps
the macro to one place. The adapter does not assume anything particular to the vendored copy; it
compiles against a stock pugixml from 1.9 on (a movable `xml_document`), in pugixml's default char
mode with its STL support enabled.

### Why not a virtual interface, and why not a templated core

A virtual interface (what `ezxml` was) costs a virtual call per node access and, in `ezxml`'s case,
an allocation. The core walks every node and attribute of every file it reads, so that cost is paid
hundreds of thousands of times per score.

A core templated on the backend would be zero-cost but would compile the entire generated model
(hundreds of translation units) once per backend, and would move the whole model into headers. The
core compiles once; that is a property worth keeping.

The seam gets the zero-cost result a different way: the backend is fixed at configure time, so an
optimizing build can inline the calls into it. In Debug nothing inlines, so each operation pays one
call per layer.

Measured when the seam landed, with the parsers still reading from the handles of `Xml.h`, on the
corert suite (842 corpus files), warm build, second run, with the Docker and CMake overhead included
in the wall time:

| Build   | Before the seam | With the seam |
|---------|-----------------|---------------|
| Debug   | 67 s            | 66.8 s        |
| Release | 9.8 s           | 11.5 s        |

The Release numbers were taken on a loaded machine and the after-number also includes the harness
now crossing the seam by text twice per file; the bare Release test binary ran in 6.5 s wall with
three runs within 0.3 s of each other. The Release `libmx_core.a` has the adapter's loaders
and `TreeWriter` as functions of their own, while nearly every handle forwarder is inlined away.

### Test strategy

The tests link `mxpugi` for their own DOM work (`Compare`, `Fixer`, `Normalize`, the api round-trip
canonicalizers, `IdSchemaDriftTest` reading the XSD). When a test needs to hand something to
`mx::core` or read what it wrote, it crosses the seam as text: save the mxpugi document to a string,
give the string to `mx::core::parseString`, serialize to a string, load that into mxpugi. The corert
harness does exactly this (`CoreRoundtripImpl.cpp`, steps 3 and 4).

`XmlReaderTest.cpp` checks the reader of whichever backend the build has, and `CursorTest.cpp`
checks the Cursor.

`XmlWriterTest.cpp` has the exact text that a writer has to produce, and it uses `mx::xml::Writer`,
so it checks the writer of whichever backend the build has. `XmlWriterParityTest.cpp` gives the same
documents to `TextWriter`, to `TreeWriter` and, for documents that are loaded from text, to pugixml
directly, and requires the same bytes. `EmitterTest.cpp` checks the Emitter by giving it events by
hand.

The text that mxpugi saves is always UTF-8, and it has lost the byte-order mark, the comments and
the line ends of the file. To test that mx can read files as they are, corert has a short list of
files whose bytes are unusual in some way (`kRawFiles` in `CoreRoundtripTest.cpp`). Each of these
has a second case that gives its raw bytes to `mx::core::parseString`. `XmlReadTest.cpp` reads raw
bytes through `mx::api`, for small inputs with other encodings, unusual text and broken XML.

## Configure-time selection

The choice is the CMake cache variable `MX_XML_BACKEND`, with three values
(`set_property(CACHE ... STRINGS)` lists them; anything else is a configure error). CMake prints
the chosen value as `mx: MX_XML_BACKEND=...`.

### `vendored`

The default, always; it is never chosen by detecting another pugixml target. mx reads with the
pugixml adapter, which runs against mx's private `mxpugi` copy, and writes with `TextWriter`.
`mx_core` links `mxpugi` and does not get an extra definition. No `pugi::` symbol; nothing to
install.

### `pugixml`

The pugixml adapter runs against the consumer's pugixml, not the vendored mxpugi, and mx writes
through it as well.
`MX_PUGIXML_TARGET` (cache string, default `pugixml`, which is the target upstream pugixml's CMake
defines as an interface over `pugixml-static`) names the CMake target.

The target has to exist when `add_subdirectory(mx)` runs. Otherwise the configure fails with a
`FATAL_ERROR` telling the consumer to create it (FetchContent, `find_package`, or
`add_subdirectory` on a checkout).

`mx_core` links that target `PUBLIC` and gets the `PUBLIC` compile definitions
`MX_XML_PUGI_NAMESPACE=pugi`, `MX_XML_PUGI_HEADER="pugixml.hpp"` and `MX_XML_PUGI_TREE_WRITER`.
`mxpugi` is not linked into `mx_core` or `mx`.

### `custom`

The consumer provides two settings, and the configure fails naming them if either is missing:

- `MX_XML_BACKEND_HEADER`: the include path of a header that defines `mx::xml::Reader` satisfying
  `XmlReader` and `mx::xml::Writer` satisfying `XmlWriter`, written the way it would appear between
  the quotes of an `#include`. `Reader` and `Writer` can each be a class or an alias for one.
- `MX_XML_BACKEND_TARGET`: a CMake target, INTERFACE or library, carrying the header's include
  directory, any sources, and the link to the XML library. It exists before
  `add_subdirectory(mx)`, so a source on it that includes `mx/xml/Concept.h` has to carry mx's
  `src/private` include path itself.

`mx_core` links the target `PUBLIC`, gets the `PUBLIC` compile definition
`MX_XML_BACKEND_HEADER="..."`, and does not compile the sources in `src/private/mx/xml/pugixml/`
(they include pugixml). The `static_assert`s in `Backend.h` check that the two types satisfy the
concepts. This mode is a documented contract: there is no CI job and no example backend beyond the
pugixml one.

### All modes

The link and the definitions are `PUBLIC` on `mx_core` because `Backend.h` is included by the core's
headers: the `mx` library, the tests and the consumer all have to see the same backend.

`TextWriter` is compiled in every mode, so a custom backend can name it as its `Writer`.
`TreeWriter` is compiled in every mode too, for the parity test. In the `custom` mode it is part of
`mxtest` instead of `mx_core`, and uses `mxpugi`.

In every mode the `mxpugi` target exists and the test executables (`mxtest-core`,
`mxtest-core-dev`, `mxtest`, `mxtest-api-roundtrip`) link it, because the tests do their own DOM
work with it and cross the seam as text (the test strategy above). In the `pugixml` mode a test
translation unit therefore includes both `pugixml.hpp` and `mxpugi.hpp`. The two have distinct
file names, include guards and namespaces, and the `PUGIXML_*` configuration macros are each
behind `#ifndef` in both, so this compiles. In the non-vendored modes `mxpugi` is excluded from
`all`, so a consumer who builds only the `mx` target does not compile a second pugixml (a
default `MX_API=ON` build of everything still does, because `mxtest` links it).

The `pugixml` mode has a gate. `cmake/backend-pugixml/CMakeLists.txt` is a consumer project that
fetches pugixml 1.16 with FetchContent, sets `MX_XML_BACKEND=pugixml`, `MX_CORE_DEV=ON` and
`MX_API=OFF` (the backend lives in `mx_core`; the core suites are what runs), and
adds the repository root as a subdirectory.

`make backend-pugixml-test` configures it into
`build/backend-pugixml`, builds it, runs the corert and core unit binaries, and then checks with
`nm -g | c++filt` that `libmx_core.a` in that tree references `pugi::` and does not hold an
`mxpugi::` symbol, which is the proof that the mode took. The CI job `backend: pugixml` runs that target.

`make symbol-check` is the gate for the vendored build only; in the pugixml mode `mx_core`
references `pugi::` on purpose.

The Swift package (`Package.swift`) and the release XCFramework always build the `vendored` mode;
there is no switch for them. The Emscripten CI job builds it too.

No public header under `src/include` names an XML type in any mode; the choice is invisible to
`mx::api` users.
