// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

#pragma once

#include "mx/core/Error.h"
#include "mx/core/PackStage.h"
#include "mx/core/ParseContext.h"
#include "mx/xml/Backend.h"

#include <cassert>
#include <cstddef>
#include <forward_list>
#include <iosfwd>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace mx::core
{

struct IdAttribute;

/// What the generated parsers read through. It is a place in a document that
/// moves from the start to the end and never back. The text is taken apart by
/// the mx::xml::Reader that the Cursor owns. The comment on the XmlReader
/// concept (mx/xml/Concept.h) explains the places a reader can be, with an
/// example, and a Cursor is in the same place as its reader: on an element,
/// which is then the current element, or at the end of the children of the
/// element that is open.
///
/// A parser cannot look back, so the Cursor remembers what mx needs from the
/// part that has gone by:
///
/// - The names of the open elements and how many children of each name they have
///   had. The paths and the messages of errors and diagnostics come from that.
/// - The ids, when the ParseContext has a handler. finish() reports an id that
///   two elements have, and a reference that does not name an id.
///
/// The functions have to be called in the order that their comments describe.
/// Only a mistake in mx can break that order, never a document, so a debug build
/// asserts it and a release build does not check it. Without the assert, the
/// result of a wrong call is undefined. Some only leave the Cursor somewhere else
/// than the caller thinks. Others, such as closing more elements than were
/// opened, read memory that is not there.
///
/// text(), descend(), next(), scanToEnd() and finish() throw a ParseError when
/// the input turns out not to be well-formed XML. A reader that finds every such
/// problem when it is opened never makes them throw. After any ParseError the
/// Cursor is not used again.
class Cursor
{
  public:
    /// Without a handler in `context`, repairs and problems with ids are not
    /// reported.
    explicit Cursor(ParseContext context);
    Cursor(const Cursor &) = delete;
    Cursor &operator=(const Cursor &) = delete;

    /// Opens the document and goes to its root element. Call one of these, once.
    /// When the result is not ok, there is nothing to read and the Cursor is not
    /// used any more.
    xml::ParseResult openFile(const char *path);
    xml::ParseResult openString(std::string_view text);
    xml::ParseResult openStream(std::istream &in);

    /// True on an element, false at the end.
    bool atElement() const
    {
        return m_reader.atElement();
    }

    /// The name of the current element; empty at the end.
    std::string_view name() const
    {
        return m_reader.name();
    }

    /// True when the current element has this name. False at the end.
    bool is(std::string_view name) const
    {
        return m_reader.name() == name;
    }

    /// The attributes of the current element. Ask for them before its text and
    /// its children. The span is valid until the next call of a function that is
    /// not const. The strings in it, like every string_view from a Cursor, are
    /// valid for as long as the Cursor exists.
    std::span<const xml::AttributeView> attributes()
    {
        assert(m_place == Place::arrived && "attributes come before the text and the children");
        return m_reader.attributes();
    }

    /// The first attribute with this name, or null. The same rules hold as for
    /// attributes().
    const xml::AttributeView *attribute(std::string_view name);

    /// The text inside the current element, or an empty string. The text of its
    /// children does not count, and when there are several pieces, with a child or
    /// a comment between them, this is the first. Ask for it before the children.
    std::string_view text()
    {
        assert((m_place == Place::arrived || m_place == Place::textRead) && "the text comes before the children");
        m_place = Place::textRead;
        const std::string_view text = m_reader.text();
        if (!m_reader.error())
        {
            throwReaderError();
        }
        return text;
    }

    /// Opens the current element and goes to its first child element, or to the
    /// end when it does not have one.
    void descend();

    /// Goes to the next sibling of the current element, or to the end. Whatever
    /// has not been read of the current element is passed over.
    void next();

    /// Only for the error that a parser throws when a required element is
    /// missing: goes forward to the next sibling with this name, or to the end,
    /// and returns true when there is one. At the end, it stays there.
    ///
    /// The siblings on the way have not been checked, so each of them can have
    /// another name. They are passed over without being counted, which would take
    /// a long time for a great many names. After this call, name(), path() and
    /// the functions about the parent are right, but previousName() and the paths
    /// of later siblings can be wrong, so the parse has to end.
    bool findLater(std::string_view name);

    /// Only at the end: closes the innermost open element, which becomes the
    /// current element again. After that, only its name and path can be asked
    /// for, and next() goes on.
    void ascend();

    /// The name of the innermost open element. Empty when the root is current.
    std::string_view parentName() const;

    /// The name of the element before the current one, inside the same parent. At
    /// the end, that is the last child. Empty when there is none.
    std::string_view previousName() const;

    /// The path of the current element for errors and diagnostics, for example
    /// /score-partwise/part[1]/measure[3]/note[2]. At the end, the path of the
    /// innermost open element.
    ///
    /// Every element below the root has an index, even when it is the only one
    /// with its name. The index is 1 plus the number of earlier siblings with the
    /// same name, so a path does not depend on what comes after the element.
    /// Names are compared and printed as the document spells them, including any
    /// prefix.
    std::string path() const;

    /// The path of the innermost open element, or "/" when the root is current.
    std::string parentPath() const;

    const ParseContext &context() const
    {
        return m_context;
    }

    /// Where the parsers keep the members of the elements that are not finished yet.
    PackScratch &scratch() noexcept
    {
        return m_scratch;
    }

    /// The context of the elements that are parsed. Their blocks are in its
    /// arena. The document takes it over when the root is parsed.
    ///
    /// What a parser returns does not keep this arena alive. A packed element
    /// does not know which arena its blocks are in. So an element that a parser
    /// returned must not be used after the cursor is gone, unless the context
    /// went with it, as it does to the document in parse(Cursor &).
    PackContext &pack() noexcept
    {
        return m_pack;
    }

    /// Only with the root current: goes to the end of the document, past
    /// everything that is left. The parser calls this before it rejects the root,
    /// so that a file that is not XML at all is reported as that, and not as a
    /// score with the wrong root.
    void scanToEnd();

    /// Call this once, after the root has been parsed, with the root current.
    /// Goes to the end of the document and then reports the problems with ids:
    /// first the ids that two elements have, then the references that do not
    /// resolve, each in the order of the document.
    ///
    /// They are reported this late because a reference can come before the id it
    /// names, and because the parsers report an id that they repaired. When the
    /// repair made it the same as another id, that report has to come first.
    void finish();

  private:
    // What has happened to the current element. Only the asserts look at this.
    enum class Place
    {
        notOpened,
        // Just arrived at an element. Everything about it can still be asked for.
        arrived,
        // On an element whose text was asked for.
        textRead,
        // On an element whose children have gone by.
        ascended,
        atEnd,
    };

    // How many children with this name an element has had.
    struct ChildCount
    {
        std::string_view name;
        int count;
    };

    // An element that is open, or the document, whose only child is the root.
    struct OpenElement
    {
        // Empty for the document.
        std::string_view name;

        // The element's position among its siblings with the same name, counted
        // from 1.
        int index = 1;

        // One entry for each different name.
        std::vector<ChildCount> children;

        // Where in `children` the name of the latest child is, and the name of
        // the child before that. kNone when there is no such child.
        std::size_t latest = kNone;
        std::size_t beforeLatest = kNone;
    };

    // An index that no entry has.
    static constexpr std::size_t kNone = static_cast<std::size_t>(-1);

    // A reference to an id that had not been defined when the reference went by.
    struct OpenReference
    {
        const IdAttribute *attribute;
        std::string_view value;
        std::string path;
    };

    xml::ParseResult opened(xml::ParseResult result);
    void arrive();
    void openDocumentOrElement(std::string_view name, int index);
    static std::size_t childEntry(std::vector<ChildCount> &children, std::string_view name);
    void noteId();
    std::string_view idValue(std::string_view text);
    [[noreturn]] void throwReaderError() const;

    const ParseContext m_context;
    PackContext m_pack;
    PackScratch m_scratch{m_pack};
    xml::Reader m_reader;
    Place m_place = Place::notOpened;

    // The first m_depth entries are the document and the open elements,
    // outermost first. The entries after them are left from elements that have
    // been closed. They are kept so that the next element at that depth can reuse
    // their memory.
    std::vector<OpenElement> m_open;
    std::size_t m_depth = 0;

    // The ids so far, and the attribute entry of the first element that has each
    // one. Empty without a handler, like the members after it.
    std::unordered_map<std::string_view, const IdAttribute *> m_ids;

    // The text of ids that are not valid in the document, after the repair. m_ids
    // and m_openReferences point into it. In a list the strings never move.
    std::forward_list<std::string> m_repairedIds;

    std::vector<Diagnostic> m_duplicateIds;
    std::vector<OpenReference> m_openReferences;
};

/// The error for input that a reader could not read or that is not XML.
Error readerError(const xml::ParseResult &result);

} // namespace mx::core
