// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// mx's own XML writer. It does not need an XML library, so it is compiled
// whichever XML backend a build uses.

#pragma once

#include "mx/xml/Concept.h"

#include <cstddef>
#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>

namespace mx::xml
{

/// Satisfies XmlWriter, which documents the order the calls have to come in.
///
/// Every call is turned into text at once, and the document is not kept. The
/// text collects in a buffer that goes to the stream each time it is full, so
/// a write that stops halfway may already have sent part of the document.
///
/// The text is the same, byte for byte, as what mx's copy of pugixml writes for
/// the same document. XmlWriterParityTest.cpp compares the two.
class TextWriter
{
  public:
    /// `bufferSize` is the most text, in bytes, that waits in memory. Sizes
    /// from 2 KiB to 64 KiB were measured and are equally fast. 16 KiB is little
    /// memory and gives the stream fewer calls than the 2 KiB pugixml uses.
    /// Tests make it small, so that a short document fills it many times.
    TextWriter(std::ostream &out, WriteOptions options, std::size_t bufferSize = 16 * 1024);
    TextWriter(const TextWriter &) = delete;
    TextWriter &operator=(const TextWriter &) = delete;

    void declaration(std::string_view version, std::string_view encoding, std::string_view standalone);
    void doctype(std::string_view text);
    void startElement(const char *name);
    void attribute(const char *name, std::string_view value);
    void text(std::string_view value);
    void endElement();
    bool finish();

  private:
    // Where a value is written. Each place has its own characters to escape.
    enum class ValueKind
    {
        text,
        attribute,
    };

    // The last part of the document that has started, in the order in which
    // the parts have to come. Only the assertions use it.
    enum class Progress
    {
        nothing,
        declaration,
        doctype,
        root,
    };

    void putLineStart();
    void putAttribute(std::string_view name, std::string_view value);
    void putEscaped(std::string_view value, ValueKind kind);
    void put(std::string_view text);
    void flushBuffer();

    std::ostream &m_out;
    const bool m_raw;

    // Added to the indentation for each level of nesting. Empty when the
    // layout is raw.
    const std::string m_indent;

    // Text that is waiting to go to the stream: the first m_buffered bytes of
    // m_buffer, whose size does not change.
    std::vector<char> m_buffer;
    std::size_t m_buffered = 0;

    // What begins a new line at the current depth: a line feed and then
    // m_indent once for each open element. Always empty when the layout is
    // raw, which has no lines.
    std::string m_lineStart;

    // The names of the open elements, outermost first.
    std::vector<std::string_view> m_openElements;

    // True while the innermost element's start tag can still get attributes:
    // `<name a="1"` has been written, but not the `>` that ends the tag.
    bool m_tagOpen = false;

    // True when the next tag begins a new line. It does not at the start of the
    // document or right after text: <step>C</step> stays on one line.
    bool m_breakBeforeTag = false;

    Progress m_progress = Progress::nothing;
};

static_assert(XmlWriter<TextWriter>);

} // namespace mx::xml
