// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/core/Cursor.h"

#include "mx/core/IdIntegrity.h"
#include "mx/core/Lexical.h"
#include "mx/core/Token.h"

#include <utility>

namespace mx::core
{

// Adds "/name[index]" to a path. The root does not have an index.
void cursorAppendToPath(std::string &path, std::string_view name, int index)
{
    const bool isRoot = path.empty();
    path += "/";
    path += name;
    if (!isRoot)
    {
        path += "[";
        path += formatInt(index);
        path += "]";
    }
}

Cursor::Cursor(ParseContext context) : m_context{std::move(context)}
{
    openDocumentOrElement({}, 1);
}

xml::ParseResult Cursor::openFile(const char *path)
{
    return opened(m_reader.openFile(path));
}

xml::ParseResult Cursor::openString(std::string_view text)
{
    return opened(m_reader.openString(text));
}

xml::ParseResult Cursor::openStream(std::istream &in)
{
    return opened(m_reader.openStream(in));
}

xml::ParseResult Cursor::opened(xml::ParseResult result)
{
    assert(m_place == Place::notOpened && "a Cursor is opened once");
    if (result)
    {
        arrive();
    }
    return result;
}

const xml::AttributeView *Cursor::attribute(std::string_view name)
{
    for (const xml::AttributeView &attribute : attributes())
    {
        if (attribute.name == name)
        {
            return &attribute;
        }
    }
    return nullptr;
}

void Cursor::descend()
{
    assert((m_place == Place::arrived || m_place == Place::textRead) && "there is no element to open");
    const OpenElement &parent = m_open[m_depth - 1];
    openDocumentOrElement(m_reader.name(), parent.children[parent.latest].count);
    m_reader.descend();
    arrive();
}

void Cursor::next()
{
    assert(m_place != Place::notOpened && m_place != Place::atEnd && "there is no element to go past");
    m_reader.next();
    arrive();
}

bool Cursor::findLater(std::string_view name)
{
    assert(m_place != Place::notOpened && "there is no element to start from");
    if (!atElement())
    {
        return false;
    }
    do
    {
        m_reader.next();
    } while (m_reader.atElement() && m_reader.name() != name);
    // None of the siblings passed over has this name, so counting this one as
    // the next child gives it the right index.
    arrive();
    return atElement();
}

void Cursor::ascend()
{
    assert(m_place == Place::atEnd && "some of the children have not gone by");
    assert(m_depth > 1 && "there is no open element to close");
    m_reader.ascend();
    --m_depth;
    m_place = Place::ascended;
}

std::string_view Cursor::parentName() const
{
    return m_open[m_depth - 1].name;
}

std::string_view Cursor::previousName() const
{
    const OpenElement &parent = m_open[m_depth - 1];
    const std::size_t previous = atElement() ? parent.beforeLatest : parent.latest;
    return previous == kNone ? std::string_view{} : parent.children[previous].name;
}

std::string Cursor::path() const
{
    if (!atElement())
    {
        return parentPath();
    }
    const OpenElement &parent = m_open[m_depth - 1];
    // For the root this is "", and not the "/" of parentPath().
    std::string path = m_depth > 1 ? parentPath() : std::string{};
    cursorAppendToPath(path, name(), parent.children[parent.latest].count);
    return path;
}

std::string Cursor::parentPath() const
{
    std::string path;
    for (std::size_t i = 1; i < m_depth; ++i)
    {
        cursorAppendToPath(path, m_open[i].name, m_open[i].index);
    }
    return path.empty() ? "/" : path;
}

// This does not call arrive(), so a second root element is not counted and its
// id is not noted: nothing under it is parsed either.
void Cursor::scanToEnd()
{
    assert(m_depth == 1 && "the root is not current");
    while (m_reader.atElement())
    {
        m_reader.next();
    }
    m_place = Place::atEnd;
    if (!m_reader.error())
    {
        throwReaderError();
    }
}

void Cursor::finish()
{
    assert(m_place == Place::ascended && "the root has not been parsed");
    scanToEnd();
    for (Diagnostic &duplicate : m_duplicateIds)
    {
        m_context.report(std::move(duplicate));
    }
    for (OpenReference &reference : m_openReferences)
    {
        const auto found = m_ids.find(reference.value);
        const char *foundElement = found == m_ids.end() ? nullptr : found->second->element;
        if (!foundElement || std::string_view{foundElement} != reference.attribute->target)
        {
            m_context.report(Diagnostic{DiagnosticCode::danglingIdReference, std::move(reference.path),
                                        danglingIdMessage(*reference.attribute, reference.value, foundElement)});
        }
    }
}

// Every move of the reader ends here. Counts the element that the reader is now
// on as a child of the innermost open element, and notes its id.
void Cursor::arrive()
{
    if (!m_reader.atElement())
    {
        m_place = Place::atEnd;
        // A reader goes to the end when it finds an error, too.
        if (!m_reader.error())
        {
            throwReaderError();
        }
        return;
    }
    m_place = Place::arrived;

    OpenElement &parent = m_open[m_depth - 1];
    parent.beforeLatest = parent.latest;
    // Children with the same name often follow each other, as notes do. Then
    // the entry does not have to be looked up.
    if (parent.latest == kNone || parent.children[parent.latest].name != m_reader.name())
    {
        parent.latest = childEntry(parent.children, m_reader.name());
    }
    ++parent.children[parent.latest].count;

    if (m_context.hasHandler())
    {
        noteId();
    }
}

void Cursor::openDocumentOrElement(std::string_view name, int index)
{
    if (m_depth == m_open.size())
    {
        m_open.emplace_back();
    }
    OpenElement &element = m_open[m_depth];
    element.name = name;
    element.index = index;
    element.children.clear();
    element.latest = kNone;
    element.beforeLatest = kNone;
    ++m_depth;
}

// Returns where the entry for `name` is, after adding one with a count of 0 if
// there was none.
//
// The linear search is fast because `children` stays short, whatever is in the
// document. The generated parsers go on to the next child only after one that the
// schema allows, and throw at the first one that it does not. So there are only
// names from the schema here, a few dozen at most, and one other. Code that moves
// over children without checking their names must not count them here, or the time
// grows with the square of the number of names. findLater() is an example.
std::size_t Cursor::childEntry(std::vector<ChildCount> &children, std::string_view name)
{
    for (std::size_t i = 0; i < children.size(); ++i)
    {
        if (children[i].name == name)
        {
            return i;
        }
    }
    children.push_back(ChildCount{name, 0});
    return children.size() - 1;
}

// Looks for an id, or a reference to one, on the current element.
void Cursor::noteId()
{
    const IdAttribute *idAttribute = classifyIdAttribute(m_reader.name());
    if (!idAttribute)
    {
        return;
    }
    const xml::AttributeView *found = attribute(idAttribute->attribute);
    if (!found)
    {
        return;
    }
    const std::string_view value = idValue(found->value);

    if (idAttribute->kind == IdAttributeKind::definition)
    {
        // The first element with an id keeps it, so a reference that resolves
        // now still resolves at the end.
        const auto [first, isNew] = m_ids.emplace(value, idAttribute);
        if (!isNew)
        {
            std::string message = "duplicate ID \"";
            message += value;
            message += "\"; an earlier <";
            message += first->second->element;
            message += "> already uses it";
            m_duplicateIds.push_back(Diagnostic{DiagnosticCode::duplicateId, path(), std::move(message)});
        }
        return;
    }

    const auto definition = m_ids.find(value);
    if (definition == m_ids.end() || std::string_view{definition->second->element} != idAttribute->target)
    {
        m_openReferences.push_back(OpenReference{idAttribute, value, path()});
    }
}

// The value that the parsed document has for an id that the input spells as
// `text`. Two ids that are different in the input can be the same after the
// repair, and then they count as duplicates. The result is valid for as long as
// the Cursor is.
std::string_view Cursor::idValue(std::string_view text)
{
    const std::string_view trimmed = trimWhitespace(text);
    if (Token::isValid(trimmed))
    {
        return trimmed;
    }
    return m_repairedIds.emplace_front(Token::parse(text).value());
}

void Cursor::throwReaderError() const
{
    throw ParseError{readerError(m_reader.error())};
}

Error readerError(const xml::ParseResult &result)
{
    const ErrorCode code =
        result.status == xml::ParseStatus::malformed ? ErrorCode::malformedXml : ErrorCode::unreadableInput;
    return Error{code, {}, result.description, result.offset};
}

} // namespace mx::core
