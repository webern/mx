// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/core/Xml.h"

#include "mx/core/Cursor.h"
#include "mx/core/Emitter.h"
#include "mx/core/Error.h"

#include <utility>

namespace mx::core
{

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

[[noreturn]] void throwUnknownElement(const Cursor &in)
{
    throw ParseError{Error{ErrorCode::unknownElement, in.path(), "unknown element <" + std::string{in.name()} + ">"}};
}

[[noreturn]] void throwMisplacedElement(const Cursor &in)
{
    // The parent's schema allows this element name, so the problem is where it sits. Either it is
    // truly out of order, or an earlier element picked a form of the parent that does not include
    // it: a <grace/> note has no <duration>, for example. The parser does not know which, so the
    // message names the element before it to help the reader see what ruled it out. That is the
    // element before it in the document, which may be one the parser skipped, such as a <tie>
    // dropped from a note.
    const std::string name{in.name()};
    const std::string parent{in.parentName()};
    const std::string previous{in.previousName()};
    std::string message = "element <" + name + "> ";
    if (previous.empty())
    {
        message +=
            "cannot come first in <" + parent + ">; <" + parent + "> allows <" + name + "> elsewhere, but not here";
    }
    else if (previous == name)
    {
        message += "cannot follow another <" + name + "> in <" + parent + ">; <" + parent +
                   "> does not allow another <" + name + "> here";
    }
    else
    {
        message += "cannot come after <" + previous + "> in <" + parent + ">; <" + parent + "> allows <" + name +
                   "> elsewhere, but not here given the elements before it";
    }
    throw ParseError{Error{ErrorCode::wrongElementOrder, in.path(), std::move(message)}};
}

[[noreturn]] void throwUnknownAttribute(const Cursor &in, std::string_view attribute_name)
{
    throw ParseError{
        Error{ErrorCode::unknownAttribute, in.path(),
              "unknown attribute \"" + std::string{attribute_name} + "\" on <" + std::string{in.name()} + ">"}};
}

[[noreturn]] void throwMissingAttribute(const Cursor &in, const char *attribute_name)
{
    throw ParseError{Error{ErrorCode::missingRequiredAttribute, in.path(),
                           std::string{"missing required attribute \""} + attribute_name + "\" on <" +
                               std::string{in.name()} + ">"}};
}

[[noreturn]] void throwTooManyElements(const Cursor &in)
{
    throw ParseError{
        Error{ErrorCode::tooManyElements, in.path(), "too many <" + std::string{in.name()} + "> elements"}};
}

[[noreturn]] void throwMissingElement(const Cursor &in, const char *missing)
{
    throw ParseError{
        Error{ErrorCode::missingRequiredElement, in.parentPath(),
              std::string{"missing required element <"} + missing + "> in <" + std::string{in.parentName()} + ">"}};
}

[[noreturn]] void throwMissingOrMisplaced(Cursor &in, const char *missing)
{
    const std::string found{in.name()};
    while (in.atElement())
    {
        in.next();
        if (in.is(missing))
        {
            // The required element is here, but later than the parser expected it. The message
            // names what the parser found where it expected the missing element; the path points
            // at the missing element.
            throw ParseError{Error{ErrorCode::wrongElementOrder, in.path(),
                                   std::string{"expected <"} + missing + "> in <" + std::string{in.parentName()} +
                                       "> but found <" + found + ">; <" + missing + "> appears later"}};
        }
    }
    throwMissingElement(in, missing);
}

} // namespace mx::core
