// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/core/Emitter.h"

#include "mx/core/Attribution.h"
#include "mx/core/IdIntegrity.h"
#include "mx/core/Lexical.h"
#include "mx/core/Xml.h"

#include <cassert>
#include <cstring>
#include <initializer_list>
#include <utility>

namespace mx::core
{

// The depths, counted in open elements, at which the stamp code has something
// to do: directly inside the root, inside the root's <identification> and
// inside that one's <encoding>.
constexpr std::size_t kEmitterInRoot = 1;
constexpr std::size_t kEmitterInIdentification = 2;
constexpr std::size_t kEmitterInEncoding = 3;

bool emitterIsOneOf(const char *tag, std::initializer_list<std::string_view> names)
{
    for (const std::string_view name : names)
    {
        if (name == tag)
        {
            return true;
        }
    }
    return false;
}

Emitter::Emitter(std::ostream &out, const SerializeOptions &options, const DiagnosticHandler &handler)
    : m_handler{handler}, m_rootVersion{options.rootVersion}, m_stampAttribution{options.stampAttribution},
      m_writer{out, options.write}
{
}

void Emitter::declaration(std::string_view version, std::string_view encoding, std::string_view standalone)
{
    m_writer.declaration(version, encoding, standalone);
}

void Emitter::doctype(std::string_view text)
{
    m_writer.doctype(text);
}

void Emitter::addRootAttribute(const char *name, std::string_view value)
{
    assert(m_elements.empty() && "the root has already started");
    m_rootAttributes.push_back(RootAttribute{name, value});
}

void Emitter::start(const char *tag)
{
    if (m_stampAttribution)
    {
        if (stampHoldsBack(tag))
        {
            return;
        }
        stampBeforeStart(tag);
    }
    startElement(tag);
}

void Emitter::attribute(const char *name, std::string_view value)
{
    assert(m_depth > 0 && "an attribute needs an open element");
    assert(m_heldSoftware == HeldSoftware::none && "<software> does not have attributes");

    if (m_rootTagOpen && m_rootVersion && std::string_view{name} == "version")
    {
        m_rootVersionWritten = true;
        m_writer.attribute(name, *m_rootVersion);
        return;
    }

    const IdAttribute *idAttribute = m_elements[m_depth - 1].idAttribute;
    if (idAttribute && std::string_view{name} == idAttribute->attribute)
    {
        if (idAttribute->kind == IdAttributeKind::definition)
        {
            value = defineId(*idAttribute, value);
        }
        else
        {
            referToId(*idAttribute, value);
        }
    }
    m_writer.attribute(name, value);
}

void Emitter::text(std::string_view value)
{
    if (m_heldSoftware == HeldSoftware::waitingForText)
    {
        if (value.starts_with(kMxSoftwareMarker))
        {
            m_heldSoftware = HeldSoftware::discarded;
            return;
        }
        releaseHeldSoftware();
    }
    writeText(value);
}

void Emitter::end()
{
    if (m_heldSoftware == HeldSoftware::discarded)
    {
        m_heldSoftware = HeldSoftware::none;
        return;
    }
    if (m_heldSoftware == HeldSoftware::waitingForText)
    {
        // It did not have any text, so it is not a stamp.
        releaseHeldSoftware();
    }
    else if (m_stampAttribution)
    {
        stampBeforeEnd();
    }
    endElement();
}

bool Emitter::finish()
{
    assert(m_depth == 0 && "an element is still open");

    // A reference can come before the id it names: <score-part> has its
    // <part-link> elements before its <score-instrument> elements. So a
    // reference can only be called dangling once every id has been written.
    for (OpenReference &reference : m_openReferences)
    {
        const auto found = m_ids.find(reference.value);
        const char *foundElement = found == m_ids.end() ? nullptr : found->second->element;
        if (!foundElement || std::string_view{foundElement} != reference.attribute->target)
        {
            m_handler(Diagnostic{DiagnosticCode::danglingIdReference, std::move(reference.path),
                                 danglingIdMessage(*reference.attribute, reference.value, foundElement)});
        }
    }
    return m_writer.finish();
}

// The stamp. mx puts its own <software> last in the <encoding> of the score's
// <identification>:
//
//   <score-partwise>
//     <work/> <movement-number/> <movement-title/>
//     <identification>
//       <creator/> <rights/>
//       <encoding>
//         <software>Finale</software>
//         <software>https://github.com/webern/mx version=...</software>
//       </encoding>
//       <source/> <relation/> <miscellaneous/>
//     </identification>
//     <defaults/> <credit/> <part-list/> ...
//
// When <identification> or <encoding> is missing, it has to be added where the
// schema allows it. Elements arrive in schema order, so the right moment is
// when the first element that the schema puts after it is about to start, or
// when the parent is about to end.
//
// <score-part> can also have an <identification>. It is deeper in the document
// and it is left alone, which is why these functions look at m_depth.

// True when `tag` is a <software> that has to wait for its text, because it may
// be a stamp from an earlier write. text() and end() decide what becomes of it.
bool Emitter::stampHoldsBack(const char *tag)
{
    assert(m_heldSoftware == HeldSoftware::none && "<software> does not have children");
    if (m_depth == kEmitterInEncoding && m_encoding == HeaderElement::open && std::string_view{tag} == "software")
    {
        m_heldSoftware = HeldSoftware::waitingForText;
        return true;
    }
    return false;
}

// Adds the part of the header that has to come before `tag`, if it is missing.
void Emitter::stampBeforeStart(const char *tag)
{
    if (m_depth == kEmitterInRoot && m_identification == HeaderElement::notStarted)
    {
        if (std::string_view{tag} == "identification")
        {
            m_identification = HeaderElement::open;
        }
        else if (emitterIsOneOf(tag, {"defaults", "credit", "part-list", "part", "measure"}))
        {
            writeStampIdentification();
        }
    }
    else if (m_depth == kEmitterInIdentification && m_identification == HeaderElement::open &&
             m_encoding == HeaderElement::notStarted)
    {
        if (std::string_view{tag} == "encoding")
        {
            m_encoding = HeaderElement::open;
        }
        else if (emitterIsOneOf(tag, {"source", "relation", "miscellaneous"}))
        {
            writeStampEncoding();
        }
    }
}

// Adds whatever of the stamp is still missing from the element that is about to
// end.
void Emitter::stampBeforeEnd()
{
    if (m_depth == kEmitterInEncoding && m_encoding == HeaderElement::open)
    {
        writeStampSoftware();
        m_encoding = HeaderElement::ended;
    }
    else if (m_depth == kEmitterInIdentification && m_identification == HeaderElement::open)
    {
        if (m_encoding == HeaderElement::notStarted)
        {
            writeStampEncoding();
        }
        m_identification = HeaderElement::ended;
    }
    else if (m_depth == kEmitterInRoot && m_identification == HeaderElement::notStarted)
    {
        writeStampIdentification();
    }
}

// The <software> that was held back is not a stamp, so it is written after all.
void Emitter::releaseHeldSoftware()
{
    m_heldSoftware = HeldSoftware::none;
    startElement("software");
}

void Emitter::writeStampIdentification()
{
    startElement("identification");
    writeStampEncoding();
    endElement();
    m_identification = HeaderElement::ended;
}

void Emitter::writeStampEncoding()
{
    startElement("encoding");
    writeStampSoftware();
    endElement();
    m_encoding = HeaderElement::ended;
}

void Emitter::writeStampSoftware()
{
    startElement("software");
    writeText(mxSoftwareAttribution());
    endElement();
}

void Emitter::startElement(const char *tag)
{
    const bool isRoot = m_depth == 0;
    int index = 1;
    if (!isRoot)
    {
        finishRootTag();

        // The index is only for the paths in diagnostics.
        if (m_handler)
        {
            index = countChild(m_elements[m_depth - 1].children, tag);
        }
    }

    if (m_depth == m_elements.size())
    {
        m_elements.emplace_back();
    }
    OpenElement &element = m_elements[m_depth];
    element.name = tag;
    element.index = index;
    element.idAttribute = classifyIdAttribute(tag);
    element.children.clear();
    ++m_depth;

    m_writer.startElement(tag);
    m_rootTagOpen = isRoot;
}

void Emitter::writeText(std::string_view value)
{
    assert(m_depth > 0 && "text needs an open element");
    finishRootTag();
    m_writer.text(value);
}

void Emitter::endElement()
{
    assert(m_depth > 0 && "there is no open element to end");
    finishRootTag();
    m_writer.endElement();
    --m_depth;
}

// Counts one more child named `tag` and returns how many there are. An element
// has only a handful of different child names, so a linear search is fast.
int Emitter::countChild(std::vector<ChildCount> &children, const char *tag)
{
    // Tags are string literals, so the same pointer means the same name. The
    // reverse is not true: the same literal can have another address in another
    // source file. So the characters are compared when no pointer matches.
    for (ChildCount &child : children)
    {
        if (child.name == tag)
        {
            return ++child.count;
        }
    }
    for (ChildCount &child : children)
    {
        if (std::strcmp(child.name, tag) == 0)
        {
            return ++child.count;
        }
    }
    children.push_back(ChildCount{tag, 1});
    return 1;
}

// Writes the attributes that come after the root's own. Every event that ends
// the root's start tag calls this, and only the first call does anything.
void Emitter::finishRootTag()
{
    if (!m_rootTagOpen)
    {
        return;
    }
    // First, so that attribute() does not take a "version" below for one that
    // the root's serializer wrote.
    m_rootTagOpen = false;
    for (const RootAttribute &rootAttribute : m_rootAttributes)
    {
        setAttribute(*this, rootAttribute.name, rootAttribute.value);
    }
    if (m_rootVersion && !m_rootVersionWritten)
    {
        m_writer.attribute("version", *m_rootVersion);
    }
}

// The id to write for an element whose id is `value`. The first element with an
// id keeps it. A later one gets the first of value-2, value-3, ... that has not
// been written. mx cannot know which ids are still to come, so if a later
// element already has the new id, that element is the one renamed next.
//
// The result is valid for as long as the Emitter is.
std::string_view Emitter::defineId(const IdAttribute &attribute, std::string_view value)
{
    const auto [first, isNew] = m_ids.emplace(value, &attribute);
    if (isNew)
    {
        return first->first;
    }

    std::string replacement;
    for (int suffix = 2;; ++suffix)
    {
        replacement = first->first + "-" + formatInt(suffix);
        if (m_ids.find(replacement) == m_ids.end())
        {
            break;
        }
    }
    if (m_handler)
    {
        m_handler(Diagnostic{DiagnosticCode::duplicateId, path(),
                             "duplicate ID \"" + first->first + "\"; renamed to \"" + replacement + "\""});
    }
    return m_ids.emplace(std::move(replacement), &attribute).first->first;
}

// Remembers a reference to look up in finish(), unless the id it names has
// already been written.
void Emitter::referToId(const IdAttribute &attribute, std::string_view value)
{
    if (!m_handler)
    {
        return;
    }
    const auto found = m_ids.find(value);
    if (found != m_ids.end() && std::string_view{found->second->element} == attribute.target)
    {
        return;
    }
    m_openReferences.push_back(OpenReference{&attribute, std::string{value}, path()});
}

// The path of the innermost open element, in the form that nodePath gives:
// /score-partwise/part-list[1]/score-part[2]. The root does not have an index.
std::string Emitter::path() const
{
    std::string path;
    for (std::size_t i = 0; i < m_depth; ++i)
    {
        path += "/";
        path += m_elements[i].name;
        if (i > 0)
        {
            path += "[";
            path += formatInt(m_elements[i].index);
            path += "]";
        }
    }
    return path;
}

} // namespace mx::core
