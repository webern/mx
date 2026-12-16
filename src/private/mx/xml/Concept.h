// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The contract an XML backend has to satisfy. A backend provides two types:
//
// - For reading, a Reader class that satisfies XmlReader. mx::core walks a
//   document with it from start to end, without going back.
// - For writing, a Writer class that satisfies XmlWriter. It receives a
//   document piece by piece and produces the text.
//
// There is a third concept, XmlBackend, for the Backend struct that the handles
// in mx/xml/Xml.h forward to. They give access to a whole tree in any order. mx
// does not use them any more, and only its pugixml adapter has the struct.
//
// The pugixml adapter in pugixml/Backend.h is the one mx ships. A build that
// prefers another XML library supplies the two types in a header of its own
// and points MX_XML_BACKEND_HEADER at it. See docs/ai/design/xml-backend.md.

#pragma once

#include <concepts>
#include <cstddef>
#include <iosfwd>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>

namespace mx::xml
{

/// The kinds of node an XML tree holds. mx::core reads the elements and their
/// text, and skips every other kind.
enum class NodeType
{
    null,
    document,
    element,
    pcdata,
    cdata,
    comment,
    processingInstruction,
    declaration,
    doctype,
};

/// Why a load failed. mx::api tells the file-level failures apart from a
/// document that would not parse, so those are the only distinctions made;
/// every parse failure is `malformed`.
enum class ParseStatus
{
    ok,
    fileNotFound,
    ioError,
    outOfMemory,
    malformed,
};

struct ParseResult
{
    ParseStatus status = ParseStatus::ok;

    /// Byte offset into the input where parsing stopped, when the backend
    /// knows it; 0 otherwise. Input in another encoding is converted to UTF-8
    /// first, and the bytes are counted after that.
    std::ptrdiff_t offset = 0;

    /// A short reason in the backend's own words, for error messages.
    std::string description;

    explicit operator bool() const noexcept
    {
        return status == ParseStatus::ok;
    }
};

/// Options for writing a document out.
enum class SaveFlags : unsigned
{
    none = 0,

    /// Write the document without indentation or line breaks between elements.
    raw = 1u << 0,
};

/// True when `flags` contains `flag`.
constexpr bool hasFlag(SaveFlags flags, SaveFlags flag) noexcept
{
    return (static_cast<unsigned>(flags) & static_cast<unsigned>(flag)) != 0;
}

/// How a writer lays out the text it produces.
struct WriteOptions
{
    /// Written once per level of nesting in front of each line. Ignored when
    /// the flags say raw.
    std::string_view indent = "  ";

    SaveFlags flags = SaveFlags::none;
};

/// The type that turns a document into text. mx::core gives it the document
/// piece by piece, in document order, and the text goes to the std::ostream
/// the writer was constructed with.
///
/// What a writer can rely on. Only a mistake in mx's own code can break these
/// rules, never a score or a file, so a writer does not have to handle calls
/// that come out of order. mx::core::Emitter, which makes the calls, asserts
/// the order in a debug build. A release build does not check it.
///
/// - `declaration` is called at most once and before anything else. `doctype`
///   is called at most once, before the first element.
/// - Elements are properly nested, and there is at most one top-level element.
///   When nothing is called before `finish`, nothing is written.
/// - An element's attributes come before its content.
/// - An element has either one text or child elements, never both.
/// - An element's name stays valid until that element ends. Every other
///   string is valid only during the call it is given to.
/// - Text and attribute values do not contain control characters below 32
///   (the space), except for tab, line feed and carriage return. XML does not
///   allow the others, so mx::core removes them before it calls the writer.
/// - `finish` is the last call, after the top-level element has ended. It may
///   never come, when an exception ends the writing early.
/// - The stream outlives the writer. `WriteOptions::indent` may not.
///
/// What a writer has to do:
///
/// - Produce the bytes that pugixml produces when it saves the same document,
///   including its escapes and its layout. XmlWriterTest.cpp has examples.
/// - Copy every byte of 128 or more as it is. Strings are meant to be UTF-8,
///   but nothing checks that, so a writer must accept invalid UTF-8 and must
///   not change it.
/// - Write an element as an empty element when its text has zero length.
/// - Write a declaration only when `declaration` is called.
/// - Copy `WriteOptions::indent` if it needs it after the constructor.
/// - Not write anything when it is destroyed. Bytes that have not been written
///   by then, because `finish` was never called, are dropped.
/// - Not throw, except for std::bad_alloc and whatever the stream throws when
///   the caller has asked it to throw on failure.
template <typename W>
concept XmlWriter = std::constructible_from<W, std::ostream &, WriteOptions> &&
                    requires(W &writer, const char *name, std::string_view text) {
                        // <?xml version="..." encoding="..." standalone="..."?>
                        { writer.declaration(text, text, text) } -> std::same_as<void>;
                        // <!DOCTYPE text>, with the text written as it is.
                        { writer.doctype(text) } -> std::same_as<void>;
                        { writer.startElement(name) } -> std::same_as<void>;
                        // Belongs to the element that started last.
                        { writer.attribute(name, text) } -> std::same_as<void>;
                        { writer.text(text) } -> std::same_as<void>;
                        // Ends the innermost element that is still open.
                        { writer.endElement() } -> std::same_as<void>;
                        // Writes whatever is left and flushes the stream. Returns true only when the
                        // stream is good() after that. A stream ignores what is written to it once it
                        // has failed or has been read to its end, even if that was before the writer
                        // had it.
                        { writer.finish() } -> std::same_as<bool>;
                    };

/// One attribute of an element, with its value decoded: `&amp;` is `&` here.
struct AttributeView
{
    std::string_view name;
    std::string_view value;
};

/// The type that turns text into a document. mx::core asks it one question at a
/// time, from the start of the document to its end, and cannot go back. So a
/// reader can build a tree when it is opened and then walk the tree, or it can
/// go through the text just far enough to answer each question.
///
/// Where a reader is. At any moment one element is open, or the document itself
/// is. The reader is either on one of the child elements of what is open, which
/// is then the current element, or at the end of those children. Comments,
/// processing instructions, the declaration, the DOCTYPE and text are not
/// positions. The reader steps over them.
///
/// For <a><b>hi</b><c/></a> the calls and positions are:
///
///     openString    the document is open, on <a>
///     descend       <a> is open, on <b>
///     text          "hi"
///     next          <a> is open, on <c>
///     next          <a> is open, at the end
///     ascend        the document is open, on <a> again
///     next          the document is open, at the end
///
/// What a reader can rely on. Only a mistake in mx's own code can break these
/// rules, never a score or a file, so a reader does not have to handle calls
/// that come out of order. mx::core::Cursor, which makes the calls, asserts
/// the order in a debug build. A release build does not check it.
///
/// - One of the `open` functions is called once, before anything else except
///   `atElement`, `name` and `error`. A reader is not opened again, even
///   after it failed to open.
/// - `atElement`, `name` and `error` can be called at any time.
/// - On one element the order is `attributes`, then `text`, then `descend` or
///   `next`. Each of them can be left out, and `attributes` and `text` can be
///   called more than once. So a reader can forget the attributes when it is
///   asked for the text, and both when it moves on.
/// - `descend` and `next` are only called on an element, and `ascend` only at
///   the end of the children of an open element.
/// - After `ascend` the element is current again, but only to ask for its name
///   and to call `next`.
/// - After an error, none of these rules hold. Every function can be called.
///
/// What a reader has to do:
///
/// - Read the same document, byte for byte, that pugixml reads with its flags
///   parse_default and parse_doctype. That includes which encodings it
///   recognizes, how it decodes references, line ends and the white space in an
///   attribute, and what it accepts although it is not well-formed.
///   XmlReaderCases.h has examples, and so does ReadFixtures.cpp.
/// - Be on the root element when it has been opened. A document without one is
///   an error.
/// - Not use the argument of an `open` function after that function returns.
/// - Keep every string_view that it gives out valid until it is destroyed. Only
///   the span around the attributes is valid for a shorter time, until the next
///   call of a function that is not const.
/// - Return every attribute, in the order of the document. That includes
///   namespace declarations, and both attributes when two have the same name.
/// - Go on after the root: a second top-level element is the one that `next`
///   finds there. XML does not allow it, but pugixml does.
/// - Not throw, except for std::bad_alloc and what a stream throws when the
///   caller has asked it to throw on failure. A problem in the input is an
///   error, described next.
///
/// Errors. When an `open` function fails, it returns the reason. When the reader
/// finds the problem later, the function that finds it returns as usual. `error`
/// returns the reason in both cases, and until there is one it returns a
/// result whose status is ok. The offset and the description are the ones that
/// pugixml gives, because users of mx::api see them.
///
/// After an error the reader is at the end for good: `atElement` is false, names
/// and texts are empty, there are no attributes, and no call has an effect. The
/// only functions that can find a problem are the `open` functions, `text`,
/// `descend` and `next`.
///
/// `next` finds a problem anywhere in the element it passes over, also when
/// nobody asked about the inside of that element. So a caller that gets from the
/// root to the end of the document has seen the first error of the document,
/// whichever way it went.
template <typename R>
concept XmlReader = std::default_initializable<R> && requires(R &reader, const R &constReader, const char *path,
                                                              std::string_view view, std::istream &in) {
    { reader.openFile(path) } -> std::same_as<ParseResult>;
    { reader.openString(view) } -> std::same_as<ParseResult>;
    // Reads from the stream's current position to its end.
    { reader.openStream(in) } -> std::same_as<ParseResult>;

    // True on an element, false at the end.
    { constReader.atElement() } -> std::same_as<bool>;
    // The current element's name with its prefix, as the document spells it; empty at the end.
    { constReader.name() } -> std::same_as<std::string_view>;
    { reader.attributes() } -> std::same_as<std::span<const AttributeView>>;
    // The current element's first piece of text, wherever it is among the children; empty when it
    // does not have any. A piece ends at the next tag, comment, CDATA section or processing
    // instruction. A piece that is nothing but literal white space does not count. White space does
    // count when it is in a CDATA section or written as a reference, such as &#32;.
    { reader.text() } -> std::same_as<std::string_view>;

    // Opens the current element and goes to its first child element, or to the end when it does not
    // have one.
    { reader.descend() } -> std::same_as<void>;
    // Goes past the current element and everything in it, to the next sibling element or to the end.
    { reader.next() } -> std::same_as<void>;
    // Closes the innermost open element, which becomes the current element.
    { reader.ascend() } -> std::same_as<void>;

    { constReader.error() } -> std::same_as<const ParseResult &>;
};

/// What a backend provides for the handles in mx/xml/Xml.h. The three handle
/// types and the static functions below are the whole of it.
///
/// NodeHandle and AttributeHandle are small values that refer into a tree a
/// DocumentHandle owns: copying one copies the reference, not the node, and
/// a default-constructed handle is the null handle (nodeIsNull /
/// attributeIsNull return true for it). A DocumentHandle starts out as an
/// empty document, is never copied, and can be moved.
///
/// Strings come back as `const char *` owned by the tree, never null (the
/// empty string stands for "none"), and stay valid until the document is
/// loaded again or destroyed.
template <typename B>
concept XmlBackend =
    std::is_trivially_copyable_v<typename B::NodeHandle> && std::default_initializable<typename B::NodeHandle> &&
    std::equality_comparable<typename B::NodeHandle> && std::is_trivially_copyable_v<typename B::AttributeHandle> &&
    std::default_initializable<typename B::AttributeHandle> && std::equality_comparable<typename B::AttributeHandle> &&
    std::default_initializable<typename B::DocumentHandle> &&
    std::is_move_constructible_v<typename B::DocumentHandle> && std::is_move_assignable_v<typename B::DocumentHandle> &&
    requires(const typename B::NodeHandle node, const typename B::AttributeHandle attribute,
             typename B::DocumentHandle &document, const typename B::DocumentHandle &constDocument, const char *name,
             std::string_view view, std::istream &in) {
        // Nodes.
        { B::nodeIsNull(node) } -> std::same_as<bool>;
        { B::nodeType(node) } -> std::same_as<NodeType>;
        // An element's tag; "" for the other kinds.
        { B::nodeName(node) } -> std::same_as<const char *>;
        // The text of a pcdata, cdata, comment or doctype node; "" for an element.
        { B::nodeValue(node) } -> std::same_as<const char *>;
        // An element's direct text: the value of its first pcdata or cdata child, "" when there is none.
        { B::nodeText(node) } -> std::same_as<const char *>;
        { B::firstChild(node) } -> std::same_as<typename B::NodeHandle>;
        { B::nextSibling(node) } -> std::same_as<typename B::NodeHandle>;
        { B::previousSibling(node) } -> std::same_as<typename B::NodeHandle>;
        { B::parent(node) } -> std::same_as<typename B::NodeHandle>;
        // The first child element with this tag, or null.
        { B::child(node, name) } -> std::same_as<typename B::NodeHandle>;
        { B::attribute(node, name) } -> std::same_as<typename B::AttributeHandle>;
        { B::firstAttribute(node) } -> std::same_as<typename B::AttributeHandle>;

        // Attributes.
        { B::attributeIsNull(attribute) } -> std::same_as<bool>;
        { B::attributeName(attribute) } -> std::same_as<const char *>;
        { B::attributeValue(attribute) } -> std::same_as<const char *>;
        { B::nextAttribute(attribute) } -> std::same_as<typename B::AttributeHandle>;

        // Documents.
        // The document node: the parent of the declaration, the doctype and the root element.
        { B::root(constDocument) } -> std::same_as<typename B::NodeHandle>;
        // The root element, or null when the document has none.
        { B::documentElement(constDocument) } -> std::same_as<typename B::NodeHandle>;
        // Each load replaces the tree.
        { B::loadFile(document, name) } -> std::same_as<ParseResult>;
        { B::loadString(document, view) } -> std::same_as<ParseResult>;
        { B::load(document, in) } -> std::same_as<ParseResult>;
    };

} // namespace mx::xml
