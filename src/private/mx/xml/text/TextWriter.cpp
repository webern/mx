// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/xml/text/TextWriter.h"

#include <array>
#include <cassert>
#include <ostream>

namespace mx::xml
{

// Has an entry for each value that a byte can have, which is true when the byte
// cannot be written as it is.
using TextWriterEscapes = std::array<bool, 256>;

// The control characters, which are the bytes below 32 (the space), are escaped
// except for the ones in `plainControls`. Of the other bytes, only the ones in
// `markup` are.
constexpr TextWriterEscapes textWriterEscapes(std::string_view markup, std::string_view plainControls)
{
    TextWriterEscapes escapes{};
    for (std::size_t byte = 0; byte < 32; ++byte)
    {
        escapes[byte] = true;
    }
    for (const char c : plainControls)
    {
        escapes[static_cast<unsigned char>(c)] = false;
    }
    for (const char c : markup)
    {
        escapes[static_cast<unsigned char>(c)] = true;
    }
    return escapes;
}

// pugixml escapes these too. A > in text has to be escaped when it comes after
// ]], because XML does not allow ]]> in text, and it is escaped everywhere so
// that nobody has to look at what comes before it. A tab or a line end in an
// attribute value is escaped because a reader turns a plain one into a space.
constexpr TextWriterEscapes kTextWriterTextEscapes = textWriterEscapes("&<>", "\t\n\r");
constexpr TextWriterEscapes kTextWriterAttributeEscapes = textWriterEscapes("&<\"", "");

TextWriter::TextWriter(std::ostream &out, WriteOptions options, std::size_t bufferSize)
    : m_out{out}, m_raw{hasFlag(options.flags, SaveFlags::raw)}, m_indent{m_raw ? std::string_view{} : options.indent},
      m_buffer(bufferSize), m_lineStart{m_raw ? "" : "\n"}
{
}

void TextWriter::declaration(std::string_view version, std::string_view encoding, std::string_view standalone)
{
    assert(m_progress == Progress::nothing && "the declaration comes before everything else");
    m_progress = Progress::declaration;
    put("<?xml");
    putAttribute("version", version);
    putAttribute("encoding", encoding);
    putAttribute("standalone", standalone);
    put("?>");
    m_breakBeforeTag = true;
}

void TextWriter::doctype(std::string_view text)
{
    assert(m_progress < Progress::doctype && "only the declaration can come before the doctype");
    m_progress = Progress::doctype;
    putLineStart();
    put("<!DOCTYPE");
    if (!text.empty())
    {
        put(" ");
        // pugixml's strings end at the first NUL, if there is one.
        put(text.substr(0, text.find('\0')));
    }
    put(">");
    m_breakBeforeTag = true;
}

void TextWriter::startElement(const char *name)
{
    assert((m_progress < Progress::root || !m_openElements.empty()) && "a document has one top-level element");
    m_progress = Progress::root;
    if (m_tagOpen)
    {
        put(">");
    }
    putLineStart();
    put("<");
    put(m_openElements.emplace_back(name));
    m_lineStart += m_indent;
    m_tagOpen = true;
    m_breakBeforeTag = true;
}

void TextWriter::attribute(const char *name, std::string_view value)
{
    assert(m_tagOpen && "an attribute needs an open element, and comes before its content");
    putAttribute(name, value);
}

void TextWriter::text(std::string_view value)
{
    assert(!m_openElements.empty() && "text needs an open element");
    // A value ends at its first NUL (see putEscaped), so one that begins with
    // a NUL is empty too.
    if (value.empty() || value.front() == '\0')
    {
        return;
    }
    if (m_tagOpen)
    {
        put(">");
        m_tagOpen = false;
    }
    putEscaped(value, ValueKind::text);
    m_breakBeforeTag = false;
}

void TextWriter::endElement()
{
    assert(!m_openElements.empty() && "there is no open element to end");
    const std::string_view name = m_openElements.back();
    m_openElements.pop_back();
    m_lineStart.resize(m_lineStart.size() - m_indent.size());
    if (m_tagOpen)
    {
        // The element does not have any content, so its start tag is all of it.
        put(m_raw ? "/>" : " />");
        m_tagOpen = false;
    }
    else
    {
        putLineStart();
        put("</");
        put(name);
        put(">");
    }
    m_breakBeforeTag = true;
}

bool TextWriter::finish()
{
    assert(m_openElements.empty() && "an element is still open");
    // The last line ends with a line feed as well.
    putLineStart();
    flushBuffer();

    // A buffered stream may accept every byte and fail only when they go to
    // their destination.
    m_out.flush();

    // Not only fail(): a stream that has been read to its end has just eofbit
    // set, and it ignores what is written to it too.
    return m_out.good();
}

void TextWriter::putLineStart()
{
    if (m_breakBeforeTag)
    {
        put(m_lineStart);
    }
}

void TextWriter::putAttribute(std::string_view name, std::string_view value)
{
    put(" ");
    put(name);
    put("=\"");
    putEscaped(value, ValueKind::attribute);
    put("\"");
}

// Writes a value up to its end or its first NUL, which is where pugixml's
// strings end.
void TextWriter::putEscaped(std::string_view value, ValueKind kind)
{
    const TextWriterEscapes &escapes = kind == ValueKind::text ? kTextWriterTextEscapes : kTextWriterAttributeEscapes;

    // The first byte that has not been written yet.
    std::size_t pending = 0;
    for (std::size_t i = 0; i < value.size(); ++i)
    {
        const auto byte = static_cast<unsigned char>(value[i]);
        if (!escapes[byte])
        {
            continue;
        }
        put(value.substr(pending, i - pending));
        pending = i + 1;
        switch (byte)
        {
        case '\0':
            return;
        case '&':
            put("&amp;");
            break;
        case '<':
            put("&lt;");
            break;
        case '>':
            put("&gt;");
            break;
        case '"':
            put("&quot;");
            break;
        default: {
            // A control character, as its number in two decimal digits: &#09;
            const char reference[] = {'&', '#', static_cast<char>('0' + byte / 10), static_cast<char>('0' + byte % 10),
                                      ';'};
            put(std::string_view{reference, sizeof(reference)});
        }
        }
    }
    put(value.substr(pending));
}

void TextWriter::put(std::string_view text)
{
    if (text.size() > m_buffer.size() - m_buffered)
    {
        flushBuffer();
        if (text.size() >= m_buffer.size())
        {
            // It would fill the buffer by itself, so copying it there first does
            // not save anything.
            m_out.write(text.data(), static_cast<std::streamsize>(text.size()));
            return;
        }
    }
    m_buffered += text.copy(m_buffer.data() + m_buffered, text.size());
}

// Does not look at the state of the stream: one that is not good() ignores
// everything that is written to it, and finish() reports it.
void TextWriter::flushBuffer()
{
    m_out.write(m_buffer.data(), static_cast<std::streamsize>(m_buffered));
    m_buffered = 0;
}

} // namespace mx::xml
