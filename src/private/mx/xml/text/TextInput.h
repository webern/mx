// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Gets a whole XML document into memory as UTF-8, whatever it comes from and
// however it is encoded. It does not look at the XML, except at the first few
// characters to find out the encoding.

#pragma once

#include "mx/xml/Concept.h"

#include <cstddef>
#include <iosfwd>
#include <memory>
#include <string_view>

namespace mx::xml
{

struct TextInput
{
    /// `size` bytes of text, and then a zero byte that is not part of the text.
    /// The text can have zero bytes in it as well.
    std::unique_ptr<char[]> bytes;
    std::size_t size = 0;
};

// Each of these sets `input` and returns `ok`, or returns why it could not. In
// that case `input` is not to be used. Like pugixml, they recognize UTF-8, UTF-16
// and UTF-32 in both byte orders, and Latin-1 when the XML declaration names it.
// Text that is not valid in its encoding is not an error.

/// `fileNotFound` when the file cannot be opened, and `ioError` when it cannot
/// be read or is not a file but a directory, for example.
ParseStatus textInputFromFile(const char *path, TextInput &input);

/// `bytes` is copied, so it does not have to outlive the call.
ParseStatus textInputFromString(std::string_view bytes, TextInput &input);

/// Reads from the stream's current position to its end. `ioError` when the
/// stream has failed, before or during the call.
ParseStatus textInputFromStream(std::istream &stream, TextInput &input);

} // namespace mx::xml
