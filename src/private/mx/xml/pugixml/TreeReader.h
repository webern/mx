// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The reader of a build with MX_XML_BACKEND=pugixml. pugixml cannot read XML piece by piece: it only
// gives back a tree that is complete. So this reader loads the whole tree when
// it is opened, and then walks it.

#pragma once

#include "mx/xml/Concept.h"
#include "mx/xml/pugixml/Pugixml.h"

#include <iosfwd>
#include <span>
#include <string_view>
#include <vector>

namespace mx::xml
{

/// Satisfies XmlReader, which documents the order the calls have to come in and
/// what each of them does.
///
/// pugixml parses the whole input in the `open` functions, so those find every
/// error there is. Nothing can go wrong after that.
///
/// Calls that come out of order are not noticed. pugixml gives an empty answer
/// to every question about a node that is not there, so they do no harm in
/// memory, but the reader can then be somewhere else in the document than the
/// caller thinks. Opening a reader again makes every string_view from before
/// invalid, because it frees the first tree.
///
/// Everything but the `open` functions is defined here so that it can be
/// inlined. mx::core calls these functions several times for every element.
class TreeReader
{
  public:
    TreeReader() = default;
    TreeReader(const TreeReader &) = delete;
    TreeReader &operator=(const TreeReader &) = delete;

    ParseResult openFile(const char *path);
    ParseResult openString(std::string_view text);
    ParseResult openStream(std::istream &in);

    bool atElement() const
    {
        return !m_current.empty();
    }

    std::string_view name() const
    {
        return m_name;
    }

    std::span<const AttributeView> attributes()
    {
        if (!m_attributesCollected)
        {
            m_attributes.clear();
            for (pugixml_ns::xml_attribute a = m_current.first_attribute(); a; a = a.next_attribute())
            {
                m_attributes.push_back(AttributeView{a.name(), a.value()});
            }
            m_attributesCollected = true;
        }
        return m_attributes;
    }

    std::string_view text()
    {
        return m_current.text().get();
    }

    void descend()
    {
        m_open = m_current;
        goToElementFrom(m_open.first_child());
    }

    void next()
    {
        goToElementFrom(m_current.next_sibling());
    }

    void ascend()
    {
        goToElementFrom(m_open);
        m_open = m_open.parent();
    }

    const ParseResult &error() const
    {
        return m_result;
    }

  private:
    ParseResult opened(ParseResult result);

    // Makes `node` the current element or, when it is a comment or text, the
    // first element after it. Without one the reader is at the end.
    void goToElementFrom(pugixml_ns::xml_node node)
    {
        while (node && node.type() != pugixml_ns::node_element)
        {
            node = node.next_sibling();
        }
        m_current = node;
        m_name = node.name();
        m_attributesCollected = false;
    }

    pugixml_ns::xml_document m_document;

    // The element whose children the reader is going through, or the document.
    pugixml_ns::xml_node m_open;

    // Null at the end, and before the reader is opened.
    pugixml_ns::xml_node m_current;

    // The name of m_current. pugixml has a null-terminated string, whose length
    // would have to be counted each time somebody asks for the name.
    std::string_view m_name;

    // The attributes of m_current, when m_attributesCollected says so. Most
    // elements are asked for them once, some twice, and some never. One vector
    // serves every element, so that it does not allocate for each.
    std::vector<AttributeView> m_attributes;
    bool m_attributesCollected = false;

    ParseResult m_result;
};

} // namespace mx::xml
