// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/core/Xml.h"

#include "mx/core/Emitter.h"
#include "mx/core/Error.h"
#include "mx/core/Lexical.h"

#include <utility>

namespace mx::core
{

xml::Node firstElement(xml::Node parent)
{
    for (xml::Node n = parent.firstChild(); n; n = n.nextSibling())
    {
        if (n.type() == xml::NodeType::element)
        {
            return n;
        }
    }
    return {};
}

xml::Node nextElement(xml::Node node)
{
    for (xml::Node n = node.nextSibling(); n; n = n.nextSibling())
    {
        if (n.type() == xml::NodeType::element)
        {
            return n;
        }
    }
    return {};
}

xml::Node previousElement(xml::Node node)
{
    for (xml::Node n = node.previousSibling(); n; n = n.previousSibling())
    {
        if (n.type() == xml::NodeType::element)
        {
            return n;
        }
    }
    return {};
}

bool cursorIs(xml::Node node, std::string_view name)
{
    return node && std::string_view{node.name()} == name;
}

const char *childText(xml::Node el)
{
    return el.text();
}

bool isNamespaceDecl(std::string_view attribute_name)
{
    if (attribute_name == "xmlns")
    {
        return true;
    }
    return attribute_name.size() > 6 && attribute_name.substr(0, 6) == "xmlns:";
}

bool isSchemaLocationAttribute(std::string_view attribute_name)
{
    return attribute_name == "xsi:schemaLocation" || attribute_name == "xsi:noNamespaceSchemaLocation";
}

bool isNonSchemaAttribute(std::string_view attribute_name)
{
    return isNamespaceDecl(attribute_name) || isSchemaLocationAttribute(attribute_name);
}

// XML 1.0 forbids the C0 control characters other than tab/LF/CR; an XML
// writer would escape them as character references that are THEMSELVES
// illegal (&#01;), producing a non-well-formed document. Every generated
// write funnels through the helpers below, so dropping the illegal
// characters here makes them unrepresentable through any string-typed
// setter (the deterministic-repair policy applied at the
// serialization door).
bool xmlIsIllegalChar(char c) noexcept
{
    const auto u = static_cast<unsigned char>(c);
    return u < 0x20 && c != '\t' && c != '\n' && c != '\r';
}

bool xmlNeedsSanitize(std::string_view text) noexcept
{
    for (const char c : text)
    {
        if (xmlIsIllegalChar(c))
        {
            return true;
        }
    }
    return false;
}

std::string xmlSanitized(std::string_view text)
{
    std::string out;
    out.reserve(text.size());
    for (const char c : text)
    {
        if (!xmlIsIllegalChar(c))
        {
            out.push_back(c);
        }
    }
    return out;
}

void setAttribute(xml::Node el, const char *name, std::string_view value)
{
    if (xmlNeedsSanitize(value))
    {
        el.appendAttribute(name).setValue(xmlSanitized(value));
        return;
    }
    el.appendAttribute(name).setValue(value);
}

void writeTextElement(xml::Node parent, const char *tag, std::string_view text)
{
    setText(parent.appendChild(tag), text);
}

void setText(xml::Node el, std::string_view text)
{
    if (text.empty())
    {
        return;
    }
    if (xmlNeedsSanitize(text))
    {
        el.appendChild(xml::NodeType::pcdata).setValue(xmlSanitized(text));
        return;
    }
    el.appendChild(xml::NodeType::pcdata).setValue(text);
}

void setAttribute(Emitter &out, const char *name, std::string_view value)
{
    if (xmlNeedsSanitize(value))
    {
        out.attribute(name, xmlSanitized(value));
        return;
    }
    out.attribute(name, value);
}

void writeTextElement(Emitter &out, const char *tag, std::string_view text)
{
    out.start(tag);
    setText(out, text);
    out.end();
}

void setText(Emitter &out, std::string_view text)
{
    if (text.empty())
    {
        return;
    }
    if (xmlNeedsSanitize(text))
    {
        out.text(xmlSanitized(text));
        return;
    }
    out.text(text);
}

std::string nodePath(xml::Node node)
{
    std::string path;
    for (xml::Node n = node; n && n.type() == xml::NodeType::element; n = n.parent())
    {
        std::string segment = "/";
        segment += n.name();
        const xml::Node parent = n.parent();
        const bool isRoot = !parent || parent.type() != xml::NodeType::element;
        if (!isRoot)
        {
            int index = 1;
            for (xml::Node s = previousElement(n); s; s = previousElement(s))
            {
                if (cursorIs(s, n.name()))
                {
                    ++index;
                }
            }
            segment += "[";
            segment += formatInt(index);
            segment += "]";
        }
        path.insert(0, segment);
    }
    return path.empty() ? "/" : path;
}

[[noreturn]] void throwUnknownElement(xml::Node el)
{
    throw ParseError{
        Error{ErrorCode::unknownElement, nodePath(el), std::string{"unknown element <"} + el.name() + ">"}};
}

[[noreturn]] void throwMisplacedElement(xml::Node el)
{
    // The parent's schema allows this element name, so the problem is where it sits. Either it is
    // truly out of order, or an earlier element picked a form of the parent that does not include
    // it: a <grace/> note has no <duration>, for example. The parser does not know which, so the
    // message names the element before it to help the reader see what ruled it out. That is the
    // element before it in the document, which may be one the parser skipped, such as a <tie>
    // dropped from a note.
    const std::string name = el.name();
    const std::string parent = el.parent().name();
    std::string message = "element <" + name + "> ";
    const xml::Node previous = previousElement(el);
    if (!previous)
    {
        message +=
            "cannot come first in <" + parent + ">; <" + parent + "> allows <" + name + "> elsewhere, but not here";
    }
    else if (std::string_view{previous.name()} == name)
    {
        message += "cannot follow another <" + name + "> in <" + parent + ">; <" + parent +
                   "> does not allow another <" + name + "> here";
    }
    else
    {
        message += std::string{"cannot come after <"} + previous.name() + "> in <" + parent + ">; <" + parent +
                   "> allows <" + name + "> elsewhere, but not here given the elements before it";
    }
    throw ParseError{Error{ErrorCode::wrongElementOrder, nodePath(el), std::move(message)}};
}

[[noreturn]] void throwUnknownAttribute(xml::Node el, const char *attribute_name)
{
    throw ParseError{Error{ErrorCode::unknownAttribute, nodePath(el),
                           std::string{"unknown attribute \""} + attribute_name + "\" on <" + el.name() + ">"}};
}

[[noreturn]] void throwMissingElement(xml::Node parent, const char *missing)
{
    throw ParseError{Error{ErrorCode::missingRequiredElement, nodePath(parent),
                           std::string{"missing required element <"} + missing + "> in <" + parent.name() + ">"}};
}

[[noreturn]] void throwMissingOrMisplaced(xml::Node parent, xml::Node cursor, const char *missing)
{
    for (xml::Node n = cursor; n; n = n.nextSibling())
    {
        if (n.type() == xml::NodeType::element && std::string_view{n.name()} == missing)
        {
            // The required element is here, but later than the parser expected it. The message
            // names what the parser found where it expected the missing element; the path points
            // at the missing element.
            throw ParseError{Error{ErrorCode::wrongElementOrder, nodePath(n),
                                   std::string{"expected <"} + missing + "> in <" + parent.name() + "> but found <" +
                                       cursor.name() + ">; <" + missing + "> appears later"}};
        }
    }
    throwMissingElement(parent, missing);
}

[[noreturn]] void throwMissingAttribute(xml::Node el, const char *attribute_name)
{
    throw ParseError{
        Error{ErrorCode::missingRequiredAttribute, nodePath(el),
              std::string{"missing required attribute \""} + attribute_name + "\" on <" + el.name() + ">"}};
}

[[noreturn]] void throwTooManyElements(xml::Node el)
{
    throw ParseError{
        Error{ErrorCode::tooManyElements, nodePath(el), std::string{"too many <"} + el.name() + "> elements"}};
}

} // namespace mx::core
