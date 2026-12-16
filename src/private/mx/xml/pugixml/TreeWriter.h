// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The writer of a build with MX_XML_BACKEND=pugixml. pugixml cannot write XML
// piece by piece: it can only save a tree that is complete. So this writer
// builds a tree from the calls it receives and saves the tree in finish().
//
// Other builds compile it too, but only the tests use it there: they compare
// TextWriter with it.

#pragma once

#include "mx/xml/Concept.h"
#include "mx/xml/pugixml/Pugixml.h"

#include <iosfwd>
#include <string>
#include <string_view>

namespace mx::xml
{

/// Satisfies XmlWriter, which documents the order the calls have to come in.
/// Nothing reaches the stream before finish().
///
/// Calls that come out of order stop a debug build at an assert. A release
/// build adds the node to the tree wherever pugixml allows it, so the text can
/// be malformed while finish() returns true: a second root element, for example,
/// is written after the first. Where pugixml does not allow the node, as for an
/// attribute without an element, the call throws std::bad_alloc, because
/// pugixml reports that in the same way as running out of memory.
class TreeWriter
{
  public:
    TreeWriter(std::ostream &out, WriteOptions options);
    TreeWriter(const TreeWriter &) = delete;
    TreeWriter &operator=(const TreeWriter &) = delete;

    void declaration(std::string_view version, std::string_view encoding, std::string_view standalone);
    void doctype(std::string_view text);
    void startElement(const char *name);
    void attribute(const char *name, std::string_view value);
    void text(std::string_view value);
    void endElement();
    bool finish();

  private:
    std::ostream &m_out;
    const std::string m_indent;
    const SaveFlags m_flags;
    pugixml_ns::xml_document m_document;

    // Where the next node goes: the element that is open, or the document
    // itself when no element is open.
    pugixml_ns::xml_node m_current;
};

} // namespace mx::xml
