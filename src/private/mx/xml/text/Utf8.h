// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Writes characters as UTF-8, which takes one to four bytes for each. The bits
// of the character's number (its code point) are divided over the bytes, the
// highest bits first:
//
//     below 0x80       0xxxxxxx
//     below 0x800      110xxxxx 10xxxxxx
//     below 0x10000    1110xxxx 10xxxxxx 10xxxxxx
//     the rest         11110xxx 10xxxxxx 10xxxxxx 10xxxxxx
//
// Numbers that are not characters are written by the same rule, so the result
// is not valid UTF-8 then. Those are the surrogates, 0xD800 to 0xDFFF, and
// everything above 0x10FFFF. A number above 0x1FFFFF has more bits than the last
// pattern has room for, so it cannot be told from the result any more. mx does
// all this because pugixml does.

#pragma once

#include <cstddef>
#include <cstdint>

namespace mx::xml
{

/// The number of bytes that utf8Write writes for the same code point.
constexpr std::size_t utf8Length(std::uint32_t codePoint)
{
    return codePoint < 0x80 ? 1 : codePoint < 0x800 ? 2 : codePoint < 0x10000 ? 3 : 4;
}

/// Writes the code point at `out`, which has to have room for it, and returns
/// the position after its last byte.
constexpr char *utf8Write(char *out, std::uint32_t codePoint)
{
    // Every byte after the first one holds the marker 10 and then six bits.
    const auto following = [](std::uint32_t bits) { return static_cast<char>(0x80 | (bits & 0x3F)); };
    switch (utf8Length(codePoint))
    {
    case 1:
        *out++ = static_cast<char>(codePoint);
        break;
    case 2:
        *out++ = static_cast<char>(0xC0 | (codePoint >> 6));
        *out++ = following(codePoint);
        break;
    case 3:
        *out++ = static_cast<char>(0xE0 | (codePoint >> 12));
        *out++ = following(codePoint >> 6);
        *out++ = following(codePoint);
        break;
    default:
        *out++ = static_cast<char>(0xF0 | (codePoint >> 18));
        *out++ = following(codePoint >> 12);
        *out++ = following(codePoint >> 6);
        *out++ = following(codePoint);
    }
    return out;
}

} // namespace mx::xml
