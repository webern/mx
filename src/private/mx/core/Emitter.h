// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

#pragma once

#include "mx/core/ParseContext.h"
#include "mx/xml/Xml.h"

#include <cstddef>
#include <functional>
#include <iosfwd>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mx::core
{

struct IdAttribute;

/// What can be chosen about writing a document.
struct SerializeOptions
{
    /// The layout of the text.
    xml::WriteOptions write;

    /// When set, the version attribute of the root element has this value,
    /// whatever version the document holds.
    std::optional<std::string> rootVersion;

    /// When true, the <encoding> of the score says that mx wrote it, in a
    /// <software> element with the text mxSoftwareAttribution().
    /// <identification> and <encoding> are created when the document does not
    /// have them, and a stamp that an earlier write left behind is replaced.
    bool stampAttribution = false;
};

/// What the generated serializers write through. A serializer describes its
/// element as a series of events, in document order: start an element, add an
/// attribute, add text, end the element. The Emitter passes them on to an
/// mx::xml::Writer, which produces the text.
///
/// An element that has been passed on cannot be changed, so whatever mx adds
/// or corrects when it writes a document has to happen here, while the events
/// go by:
///
/// - the root element's version and its extra attributes
/// - mx's own <software> stamp
/// - the ids: a second element with the same id is given a new one, and a
///   reference that does not name an id is reported
///
/// The first element is the root, whatever its name. A test can therefore
/// write a fragment, such as a single <pitch>, the same way that a document is
/// written.
class Emitter
{
  public:
    /// `out` has to outlive the Emitter; the other two are copied. An empty
    /// handler discards the diagnostics.
    Emitter(std::ostream &out, const SerializeOptions &options, const DiagnosticHandler &handler);
    Emitter(const Emitter &) = delete;
    Emitter &operator=(const Emitter &) = delete;

    /// The XML declaration and the DOCTYPE. Each can be called once, in this
    /// order, before the first element starts.
    void declaration(std::string_view version, std::string_view encoding, std::string_view standalone);
    void doctype(std::string_view text);

    /// Adds an attribute to the root element, after the attributes that the
    /// root's own serializer writes. Call it before the root starts. `name`
    /// and `value` have to stay valid until the root ends.
    void addRootAttribute(const char *name, std::string_view value);

    /// Starts an element inside the one that is open. `tag` has to outlive the
    /// Emitter, which a string literal does.
    void start(const char *tag);

    /// Adds an attribute to the element that just started. Attributes come
    /// before the element's text or children.
    void attribute(const char *name, std::string_view value);

    /// The text of the element that just started. An element has either text
    /// or children.
    void text(std::string_view value);

    /// Ends the innermost element that is still open.
    void end();

    /// Call this last, after the root has ended. Reports the id references
    /// that do not resolve and writes whatever is left to the stream. Returns
    /// false when the stream is in a failed state.
    bool finish();

  private:
    // How many children with this name an element has had.
    struct ChildCount
    {
        const char *name;
        int count;
    };

    // An element that has started and not ended.
    struct OpenElement
    {
        const char *name = nullptr;

        // The element's position among its siblings with the same name,
        // counted from 1.
        int index = 1;

        // Which attribute of this element is an id or refers to one; null when
        // the element does not have such an attribute.
        const IdAttribute *idAttribute = nullptr;

        std::vector<ChildCount> children;
    };

    struct RootAttribute
    {
        const char *name;
        std::string_view value;
    };

    // A reference to an id that had not been defined when the reference was
    // written.
    struct OpenReference
    {
        const IdAttribute *attribute;
        std::string value;
        std::string path;
    };

    // Whether the stamp code has come across an element of the score header.
    enum class HeaderElement
    {
        notStarted,
        open,
        ended,
    };

    // The <software> element that the stamp code is holding back.
    enum class HeldSoftware
    {
        none,
        // It has started, but the writer has not been told, because the text
        // will show whether it is an old stamp.
        waitingForText,
        // It is an old stamp. The writer is never told about it.
        discarded,
    };

    // The stamp. These look at an event before it goes any further.
    bool stampHoldsBack(const char *tag);
    void stampBeforeStart(const char *tag);
    void stampBeforeEnd();
    void releaseHeldSoftware();
    void writeStampIdentification();
    void writeStampEncoding();
    void writeStampSoftware();

    // The events, after the stamp code has seen them.
    void startElement(const char *tag);
    void writeText(std::string_view value);
    void endElement();

    static int countChild(std::vector<ChildCount> &children, const char *tag);
    void finishRootTag();
    std::string_view defineId(const IdAttribute &attribute, std::string_view value);
    void referToId(const IdAttribute &attribute, std::string_view value);
    std::string path() const;

    const DiagnosticHandler m_handler;
    const std::optional<std::string> m_rootVersion;
    const bool m_stampAttribution;
    xml::Writer m_writer;

    // The first m_depth entries are the open elements, outermost first. The
    // entries after them are left from elements that have ended. They are kept
    // so that the next element at that depth can reuse their memory.
    std::vector<OpenElement> m_elements;
    std::size_t m_depth = 0;

    std::vector<RootAttribute> m_rootAttributes;

    // True from the start of the root until its first text, child or end, which
    // is while attributes can still be added to it.
    bool m_rootTagOpen = false;
    bool m_rootVersionWritten = false;

    HeaderElement m_identification = HeaderElement::notStarted;
    HeaderElement m_encoding = HeaderElement::notStarted;
    HeldSoftware m_heldSoftware = HeldSoftware::none;

    // Every id written so far, and the attribute entry of the element that has
    // it. std::less<> lets a std::string_view be looked up without a copy.
    std::map<std::string, const IdAttribute *, std::less<>> m_ids;
    std::vector<OpenReference> m_openReferences;
};

} // namespace mx::core
