// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.
//
// The helpers that the generated parsers and serializers call. Parsers read
// through a Cursor and serializers write through an Emitter.

#pragma once

#include <string>
#include <string_view>

namespace mx::core
{

class Cursor;
class Emitter;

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

// Error throwers for the generated parsers (internal throw, converted to
// Result at the document boundary).

// These are about the element that `in` is on.

[[noreturn]] void throwUnknownElement(const Cursor &in);

/// The parent allows an element with this name, but not at this position: wrongElementOrder,
/// with a message that names the element before it.
[[noreturn]] void throwMisplacedElement(const Cursor &in);

[[noreturn]] void throwUnknownAttribute(const Cursor &in, std::string_view attribute_name);

[[noreturn]] void throwMissingAttribute(const Cursor &in, const char *attribute_name);

[[noreturn]] void throwTooManyElements(const Cursor &in);

// These are about the innermost open element. `in` is on the child that was
// found where `missing` should have been, or at the end.

[[noreturn]] void throwMissingElement(const Cursor &in, const char *missing);

/// Looks for `missing` in the rest of the children, which moves `in`. The error
/// is wrongElementOrder when it is there (it exists, out of order), and
/// missingRequiredElement otherwise. When the input turns out not to be
/// well-formed before the search is over, that is the error.
[[noreturn]] void throwMissingOrMisplaced(Cursor &in, const char *missing);

} // namespace mx::core
