// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/xml/pugixml/TreeWriter.h"

#include <cassert>
#include <new>
#include <ostream>

namespace mx::xml
{

// pugixml does not throw when it runs out of memory. It gives back a null
// handle, or one whose name or value is missing, and goes on. The two functions
// below turn that into std::bad_alloc, so that a document is never written with
// a part missing.

// Returns an element or attribute that pugixml was just asked to create. The
// name of a null handle is empty too.
template <typename Handle> Handle treeWriterCreated(Handle handle)
{
    if (handle.name()[0] == '\0')
    {
        throw std::bad_alloc{};
    }
    return handle;
}

// Sets the value of a pugixml node or attribute. The set_value that takes a
// size arrived in pugixml 1.13 (PUGIXML_VERSION is major * 1000 + minor * 10).
// An older release needs a null-terminated string, so it gets a copy. On a null
// handle, set_value returns false.
template <typename Handle> void treeWriterSetValue(Handle handle, std::string_view value)
{
#if PUGIXML_VERSION >= 1130
    const bool isSet = handle.set_value(value.data(), value.size());
#else
    const bool isSet = handle.set_value(std::string{value}.c_str());
#endif
    if (!isSet)
    {
        throw std::bad_alloc{};
    }
}

TreeWriter::TreeWriter(std::ostream &out, WriteOptions options)
    : m_out{out}, m_indent{options.indent}, m_flags{options.flags}, m_document{}, m_current{m_document}
{
}

void TreeWriter::declaration(std::string_view version, std::string_view encoding, std::string_view standalone)
{
    assert(!m_document.first_child() && "the declaration comes before everything else");
    pugixml_ns::xml_node node = treeWriterCreated(m_document.append_child(pugixml_ns::node_declaration));
    treeWriterSetValue(treeWriterCreated(node.append_attribute("version")), version);
    treeWriterSetValue(treeWriterCreated(node.append_attribute("encoding")), encoding);
    treeWriterSetValue(treeWriterCreated(node.append_attribute("standalone")), standalone);
}

void TreeWriter::doctype(std::string_view text)
{
    assert((!m_document.last_child() || m_document.last_child().type() == pugixml_ns::node_declaration) &&
           "only the declaration can come before the doctype");
    treeWriterSetValue(m_document.append_child(pugixml_ns::node_doctype), text);
}

void TreeWriter::startElement(const char *name)
{
    assert((m_current != m_document || !m_document.document_element()) && "a document has one top-level element");
    m_current = treeWriterCreated(m_current.append_child(name));
}

void TreeWriter::attribute(const char *name, std::string_view value)
{
    assert(m_current != m_document && "an attribute needs an open element");
    assert(!m_current.first_child() && "attributes come before the content of an element");
    treeWriterSetValue(treeWriterCreated(m_current.append_attribute(name)), value);
}

void TreeWriter::text(std::string_view value)
{
    assert(m_current != m_document && "text needs an open element");
    if (value.empty())
    {
        return;
    }
    treeWriterSetValue(m_current.append_child(pugixml_ns::node_pcdata), value);
}

void TreeWriter::endElement()
{
    assert(m_current != m_document && "there is no open element to end");
    m_current = m_current.parent();
}

bool TreeWriter::finish()
{
    assert(m_current == m_document && "an element is still open");

    // pugixml adds <?xml version="1.0"?> when the tree does not have a
    // declaration, unless it is told not to. This does not stop it from
    // writing a declaration that is in the tree.
    unsigned format = pugixml_ns::format_default | pugixml_ns::format_no_declaration;
    if (hasFlag(m_flags, SaveFlags::raw))
    {
        format |= pugixml_ns::format_raw;
    }
    m_document.save(m_out, m_indent.c_str(), format);

    // A buffered stream may accept every byte and fail only when they go to
    // their destination.
    m_out.flush();

    // Not only fail(): a stream that has been read to its end has just eofbit
    // set, and it ignores what is written to it too.
    return m_out.good();
}

} // namespace mx::xml
