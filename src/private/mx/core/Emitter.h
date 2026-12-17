// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

#pragma once

#include "mx/core/Diagnostic.h"
#include "mx/core/SerializeOptions.h"
#include "mx/xml/Backend.h"

#include <cstddef>
#include <functional>
#include <iosfwd>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace mx::core
{

struct IdAttribute;

class Emitter;

/// Writes one whole document to the Emitter it is given: every event from the
/// declaration to the end of the root. It does not call finish().
using DocumentEvents = std::function<void(Emitter &)>;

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
///
/// The events have to come in the order that the comments below describe. Only
/// a mistake in mx can break that order, so it is asserted. This is the one
/// place that checks it for every writer.
class Emitter
{
  public:
    /// `out` has to outlive the Emitter; the others are copied. An empty
    /// handler discards the diagnostics.
    ///
    /// `events` is for documents in which two elements have the same id. One
    /// of them needs a new id, and it must not be one that an element further
    /// on already has. The Emitter has not seen that element yet, so it calls
    /// `events` to go through the document once more and collect its ids.
    /// `events` is not called for any other document.
    ///
    /// Without `events`, a new id is only different from the ids before it. An
    /// element further on that already has the new id is then a duplicate, and
    /// is given another id itself.
    Emitter(std::ostream &out, const SerializeOptions &options, const DiagnosticHandler &handler,
            const DocumentEvents &events = {});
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
    /// before the element's text or children. `value` must not contain control
    /// characters that XML cannot hold; the helpers in mx/core/Xml.h remove
    /// them. The same is true for text().
    void attribute(const char *name, std::string_view value);

    /// The text of the element that just started. An element has either one
    /// text or children. A text of zero length counts as its text too.
    void text(std::string_view value);

    /// Ends the innermost element that is still open.
    void end();

    /// Call this once, at the end, after the root has ended. Reports the id references
    /// that do not resolve and writes whatever is left to the stream. Returns
    /// false when the stream is not good() afterwards.
    bool finish();

  private:
    using IdSet = std::set<std::string, std::less<>>;

    // An Emitter that does not write anything and only adds every id that an
    // element has to `collectedIds`.
    explicit Emitter(IdSet &collectedIds);

    // How far the document has come, in the order that it has to come.
    enum class Progress
    {
        nothing,
        declaration,
        doctype,
        rootStarted,
        rootEnded,
        finished,
    };

    // What an element has had between its tags so far.
    enum class Content
    {
        none,
        text,
        children,
    };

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

        Content content = Content::none;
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
    void collectIdsOfDocument();
    bool isIdTaken(const std::string &id) const;
    void referToId(const IdAttribute &attribute, std::string_view value);
    std::string path() const;

    const DiagnosticHandler m_handler;
    const std::optional<std::string> m_rootVersion;
    const bool m_stampAttribution;
    const DocumentEvents m_events;

    // Empty only in an Emitter that collects ids.
    std::optional<xml::Writer> m_writer;

    Progress m_progress = Progress::nothing;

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

    // Every id that the document has, also further on. Filled by m_events when
    // the first duplicate is found, and empty until then.
    IdSet m_idsOfDocument;
    bool m_idsOfDocumentCollected = false;

    // For an Emitter that collects ids: where they go, and the attribute entry
    // of the element that started last. Null in every other Emitter.
    IdSet *const m_collectedIds = nullptr;
    const IdAttribute *m_collectedElement = nullptr;
};

} // namespace mx::core
