// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.
//
// The helpers that the generated parsers and serializers call. Parsers read
// from mx::xml::Node (the seam over the XML library, see mx/xml/Xml.h), and
// this header includes it in full so that a generated source gets the complete
// type from the one include. Serializers write through an Emitter.

#pragma once

#include "mx/xml/Xml.h"

#include <string>
#include <string_view>

namespace mx::core
{

class Emitter;

// Element-walking helpers the generated strict in-order parsers use. A
// "cursor" is the current candidate sibling element (or a null node at the
// end); text and comment nodes are not content (MusicXML has no mixed
// content) and are skipped.

xml::Node firstElement(xml::Node parent);

xml::Node nextElement(xml::Node node);

xml::Node previousElement(xml::Node node);

bool cursorIs(xml::Node node, std::string_view name);

/// The element's DIRECT text content (first pcdata/cdata child), never null.
const char *childText(xml::Node el);

/// True for XML namespace declarations (`xmlns`, `xmlns:*`).
bool isNamespaceDecl(std::string_view attribute_name);

/// True for `xsi:schemaLocation` and `xsi:noNamespaceSchemaLocation`. XML
/// Schema allows these two on any element without the schema declaring
/// them. Other `xsi:` attributes are not accepted: `xsi:nil` is never valid
/// in MusicXML, which has no nillable elements, and `xsi:type` is valid only
/// when it repeats the element's own type. The names are matched with the
/// `xsi` prefix, not by the namespace it is bound to (see issue #161).
bool isSchemaLocationAttribute(std::string_view attribute_name);

/// True for attributes that any element may carry but that the MusicXML
/// schema does not describe: namespace declarations and the schema location
/// attributes. The strict attribute loop skips them, and the Document keeps
/// the root's and writes them back.
bool isNonSchemaAttribute(std::string_view attribute_name);

// Writing helpers. XML does not have a way to write most of the control
// characters, so these remove them from the values and text they are given.

/// Adds an attribute to the element that just started.
void setAttribute(Emitter &out, const char *name, std::string_view value);

/// Writes an element that has text and nothing else.
void writeTextElement(Emitter &out, const char *tag, std::string_view text);

/// Gives the element that just started its text.
void setText(Emitter &out, std::string_view text);

/// The path of an element for errors and diagnostics, for example
/// /score-partwise/part[1]/measure[3]/note[2]. Every element below the root
/// has an index, even when it is the only one with its name. The index is 1
/// plus the number of earlier sibling elements with the same name, so a path
/// does not depend on what comes after the element. Names are compared and
/// printed as the document spells them, including any prefix. The path of a
/// node that is not an element is "/".
std::string nodePath(xml::Node node);

// Error throwers for the generated parsers (internal throw, converted to
// Result at the document boundary).

[[noreturn]] void throwUnknownElement(xml::Node el);

/// The parent allows an element with this name, but not at this position: wrongElementOrder,
/// with a message that names the element before it.
[[noreturn]] void throwMisplacedElement(xml::Node el);

[[noreturn]] void throwUnknownAttribute(xml::Node el, const char *attribute_name);

[[noreturn]] void throwMissingElement(xml::Node parent, const char *missing);

/// A required element was not at the cursor: wrongElementOrder when it
/// occurs among the remaining siblings (it exists, out of order),
/// missingRequiredElement otherwise.
[[noreturn]] void throwMissingOrMisplaced(xml::Node parent, xml::Node cursor, const char *missing);

[[noreturn]] void throwMissingAttribute(xml::Node el, const char *attribute_name);

[[noreturn]] void throwTooManyElements(xml::Node el);

} // namespace mx::core
