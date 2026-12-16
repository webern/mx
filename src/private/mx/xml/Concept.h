// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The contract an XML backend has to satisfy. It has two halves:
//
// - For reading, a Backend struct that satisfies XmlBackend. mx::core walks a
//   tree through the handles in mx/xml/Xml.h, and those handles forward every
//   operation to a static function of the struct.
// - For writing, a Writer class that satisfies XmlWriter. It receives a
//   document piece by piece and produces the text.
//
// The pugixml adapter in pugixml/Backend.h is the one mx ships. A build that
// prefers another XML library supplies both types in a header of its own and
// points MX_XML_BACKEND_HEADER at it. See docs/ai/design/xml-backend.md.

#pragma once

#include <concepts>
#include <cstddef>
#include <iosfwd>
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
    /// knows it; 0 otherwise.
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

/// What a backend provides for reading. The three handle types and the static
/// functions below are the whole of it.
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
