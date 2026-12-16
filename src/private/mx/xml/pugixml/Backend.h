// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The pugixml backend for mx::xml. Each function is a one-line call into
// pugixml; the handles in mx/xml/Xml.h forward to them. Pugixml.h says which
// pugixml that is.

#pragma once

#include "mx/xml/Concept.h"
#include "mx/xml/pugixml/Pugixml.h"
#include "mx/xml/pugixml/TreeReader.h"
#include "mx/xml/pugixml/TreeWriter.h"
#include "mx/xml/text/TextReader.h"
#include "mx/xml/text/TextWriter.h"

#include <cstddef>
#include <iosfwd>
#include <string>
#include <string_view>

namespace mx::xml
{

struct Backend
{
    using NodeHandle = pugixml_ns::xml_node;
    using AttributeHandle = pugixml_ns::xml_attribute;
    using DocumentHandle = pugixml_ns::xml_document;

    // Nodes.

    static bool nodeIsNull(NodeHandle node)
    {
        return !node;
    }

    static NodeType nodeType(NodeHandle node)
    {
        switch (node.type())
        {
        case pugixml_ns::node_document:
            return NodeType::document;
        case pugixml_ns::node_element:
            return NodeType::element;
        case pugixml_ns::node_pcdata:
            return NodeType::pcdata;
        case pugixml_ns::node_cdata:
            return NodeType::cdata;
        case pugixml_ns::node_comment:
            return NodeType::comment;
        case pugixml_ns::node_pi:
            return NodeType::processingInstruction;
        case pugixml_ns::node_declaration:
            return NodeType::declaration;
        case pugixml_ns::node_doctype:
            return NodeType::doctype;
        case pugixml_ns::node_null:
            break;
        }
        return NodeType::null;
    }

    static const char *nodeName(NodeHandle node)
    {
        return node.name();
    }

    static const char *nodeValue(NodeHandle node)
    {
        return node.value();
    }

    static const char *nodeText(NodeHandle node)
    {
        return node.text().get();
    }

    static NodeHandle firstChild(NodeHandle node)
    {
        return node.first_child();
    }

    static NodeHandle nextSibling(NodeHandle node)
    {
        return node.next_sibling();
    }

    static NodeHandle previousSibling(NodeHandle node)
    {
        return node.previous_sibling();
    }

    static NodeHandle parent(NodeHandle node)
    {
        return node.parent();
    }

    static NodeHandle child(NodeHandle node, const char *name)
    {
        return node.child(name);
    }

    static AttributeHandle attribute(NodeHandle node, const char *name)
    {
        return node.attribute(name);
    }

    static AttributeHandle firstAttribute(NodeHandle node)
    {
        return node.first_attribute();
    }

    // Attributes.

    static bool attributeIsNull(AttributeHandle attribute)
    {
        return !attribute;
    }

    static const char *attributeName(AttributeHandle attribute)
    {
        return attribute.name();
    }

    static const char *attributeValue(AttributeHandle attribute)
    {
        return attribute.value();
    }

    static AttributeHandle nextAttribute(AttributeHandle attribute)
    {
        return attribute.next_attribute();
    }

    // Documents.

    // A pugixml document is itself the document node.
    static NodeHandle root(const DocumentHandle &document)
    {
        return document;
    }

    static NodeHandle documentElement(const DocumentHandle &document)
    {
        return document.document_element();
    }

    static ParseResult loadFile(DocumentHandle &document, const char *path);

    static ParseResult loadString(DocumentHandle &document, std::string_view xml);

    static ParseResult load(DocumentHandle &document, std::istream &in);
};

/// mx has a reader and a writer of its own, which do not need pugixml, so a
/// build uses those unless it asks for the ones that go through pugixml. CMake
/// defines this macro for MX_XML_BACKEND=pugixml, and it chooses both. The two
/// readers find the same document in the same text. The two writers produce the
/// same text, except with pugixml 1.9, which escapes a > in an attribute value
/// and does not escape a tab there.
#ifdef MX_XML_PUGI_TREE_WRITER
using Reader = TreeReader;
using Writer = TreeWriter;
#else
using Reader = TextReader;
using Writer = TextWriter;
#endif

} // namespace mx::xml
