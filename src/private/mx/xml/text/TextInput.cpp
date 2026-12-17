// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Adapted from pugixml 1.16, which has this license:
//
// Copyright (c) 2006-2026 Arseny Kapoulkine
//
// Permission is hereby granted, free of charge, to any person
// obtaining a copy of this software and associated documentation
// files (the "Software"), to deal in the Software without
// restriction, including without limitation the rights to use,
// copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the
// Software is furnished to do so, subject to the following
// conditions:
//
// The above copyright notice and this permission notice shall be
// included in all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
// EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES
// OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
// NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
// HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
// WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
// FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
// OTHER DEALINGS IN THE SOFTWARE.

#include "mx/xml/text/TextInput.h"

#include "mx/xml/text/Utf8.h"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <istream>
#include <new>
#include <utility>
#include <vector>

#if defined(__linux__) || defined(__APPLE__)
#include <sys/stat.h>
#endif

namespace mx::xml
{

enum class TextInputEncoding
{
    utf8,
    utf16BigEndian,
    utf16LittleEndian,
    utf32BigEndian,
    utf32LittleEndian,
    latin1,
};

// Makes room for `size` bytes and the zero byte after them, and writes that
// zero. The other bytes are not set, because writing zeros first would take
// time for nothing. False when there is not enough memory.
bool textInputAllocate(std::size_t size, TextInput &input)
{
    input.bytes.reset(new (std::nothrow) char[size + 1]);
    input.size = size;
    if (!input.bytes)
    {
        return false;
    }
    input.bytes[size] = '\0';
    return true;
}

constexpr bool textInputIsSpace(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

std::string_view textInputWithoutLeadingSpace(std::string_view text)
{
    const auto first = std::find_if_not(text.begin(), text.end(), textInputIsSpace);
    return text.substr(static_cast<std::size_t>(first - text.begin()));
}

// What the XML declaration at the start of the document says the encoding is,
// for example ISO-8859-1 for <?xml version="1.0" encoding="ISO-8859-1"?>. Empty
// when it does not say, and when there is no declaration.
std::string_view textInputDeclaredEncoding(std::string_view bytes)
{
    using namespace std::string_view_literals;

    constexpr auto start = "<?xml"sv;
    if (!bytes.starts_with(start) || bytes.size() == start.size() || !textInputIsSpace(bytes[start.size()]))
    {
        return {};
    }
    // The declaration ends at the next question mark. The only thing that can
    // come before the encoding is the version, which does not have "en" in it.
    std::string_view rest = bytes.substr(start.size() + 1);
    rest = rest.substr(0, rest.find('?'));
    rest = rest.substr(std::min(rest.find("en"), rest.size()));

    constexpr auto name = "encoding"sv;
    if (!rest.starts_with(name))
    {
        return {};
    }
    rest = textInputWithoutLeadingSpace(rest.substr(name.size()));
    if (!rest.starts_with('='))
    {
        return {};
    }
    rest = textInputWithoutLeadingSpace(rest.substr(1));
    if (!rest.starts_with('"') && !rest.starts_with('\''))
    {
        return {};
    }
    const char quote = rest.front();
    rest.remove_prefix(1);
    const std::size_t end = rest.find(quote);
    return end == std::string_view::npos ? std::string_view{} : rest.substr(0, end);
}

// Compares without looking at the case of the letters A to Z. `lowerCase` has
// to be in lower case.
bool textInputIsSameWord(std::string_view word, std::string_view lowerCase)
{
    return std::equal(word.begin(), word.end(), lowerCase.begin(), lowerCase.end(), [](char a, char b) {
        return (a >= 'A' && a <= 'Z' ? static_cast<char>(a - 'A' + 'a') : a) == b;
    });
}

TextInputEncoding textInputDetectEncoding(std::string_view bytes)
{
    using namespace std::string_view_literals;

    struct Start
    {
        std::string_view bytes;
        TextInputEncoding encoding;
    };

    // A file can begin with a byte-order mark, which is the character U+FEFF. A
    // file that does not should begin with <, which is the byte 3C. In both
    // cases the zeros and the order of the bytes tell the encoding. The order
    // of the rows matters, since some are the beginning of another one. The
    // mark in UTF-8 is not here because UTF-8 is the answer without it too.
    constexpr Start starts[] = {
        {"\x00\x00\xFE\xFF"sv, TextInputEncoding::utf32BigEndian},
        {"\xFF\xFE\x00\x00"sv, TextInputEncoding::utf32LittleEndian},
        {"\xFE\xFF"sv, TextInputEncoding::utf16BigEndian},
        {"\xFF\xFE"sv, TextInputEncoding::utf16LittleEndian},
        {"\x00\x00\x00<"sv, TextInputEncoding::utf32BigEndian},
        {"<\x00\x00\x00"sv, TextInputEncoding::utf32LittleEndian},
        {"\x00<"sv, TextInputEncoding::utf16BigEndian},
        {"<\x00"sv, TextInputEncoding::utf16LittleEndian},
    };
    // With fewer bytes than the longest row pugixml does not look at them.
    if (bytes.size() >= 4)
    {
        for (const Start &start : starts)
        {
            if (bytes.starts_with(start.bytes))
            {
                return start.encoding;
            }
        }
    }

    // Of the encodings that a declaration can name, only Latin-1 counts. When
    // it names another one the text is taken to be UTF-8. ASCII is the part of
    // Latin-1 below 0x80, and it is the same in UTF-8.
    const std::string_view declared = textInputDeclaredEncoding(bytes);
    if (textInputIsSameWord(declared, "iso-8859-1") || textInputIsSameWord(declared, "latin1"))
    {
        const bool isAscii =
            std::all_of(bytes.begin(), bytes.end(), [](char c) { return static_cast<unsigned char>(c) < 0x80; });
        return isAscii ? TextInputEncoding::utf8 : TextInputEncoding::latin1;
    }
    return TextInputEncoding::utf8;
}

// Puts `count` bytes together into one number. In big-endian order the highest
// byte comes first, in little-endian order it comes last.
template <int count, bool isBigEndian> std::uint32_t textInputUnit(const char *bytes)
{
    std::uint32_t unit = 0;
    for (int i = 0; i < count; ++i)
    {
        const int position = isBigEndian ? count - 1 - i : i;
        unit |= static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[i])) << (8 * position);
    }
    return unit;
}

// The decoders below call `put` with each code point in `bytes`. Bytes that are
// left at the end, too few for another unit, are dropped.

// A code point of 0x10000 or more is two units in UTF-16, called a surrogate
// pair. The first is 0xD800 to 0xDBFF and the second 0xDC00 to 0xDFFF, and each
// has ten bits of the code point, after 0x10000 was subtracted from it. A
// surrogate that is not in a pair is dropped.
template <bool isBigEndian, typename Put> void textInputDecodeUtf16(std::string_view bytes, Put put)
{
    while (bytes.size() >= 2)
    {
        const std::uint32_t unit = textInputUnit<2, isBigEndian>(bytes.data());
        bytes.remove_prefix(2);
        if (unit < 0xD800 || unit > 0xDFFF)
        {
            put(unit);
        }
        else if (unit <= 0xDBFF && bytes.size() >= 2)
        {
            const std::uint32_t next = textInputUnit<2, isBigEndian>(bytes.data());
            if (next >= 0xDC00 && next <= 0xDFFF)
            {
                put(0x10000 + ((unit - 0xD800) << 10) + (next - 0xDC00));
                bytes.remove_prefix(2);
            }
        }
    }
}

template <bool isBigEndian, typename Put> void textInputDecodeUtf32(std::string_view bytes, Put put)
{
    for (; bytes.size() >= 4; bytes.remove_prefix(4))
    {
        put(textInputUnit<4, isBigEndian>(bytes.data()));
    }
}

template <typename Put> void textInputDecodeLatin1(std::string_view bytes, Put put)
{
    for (const char c : bytes)
    {
        put(static_cast<std::uint32_t>(static_cast<unsigned char>(c)));
    }
}

// Writes the text as UTF-8 into a new `input`. `decode` is one of the decoders.
// It runs twice: once to find out how long the result is, and once to write it.
template <typename Decode> bool textInputConvert(Decode decode, TextInput &input)
{
    std::size_t size = 0;
    decode([&size](std::uint32_t codePoint) { size += utf8Length(codePoint); });
    if (!textInputAllocate(size, input))
    {
        return false;
    }
    char *end = input.bytes.get();
    decode([&end](std::uint32_t codePoint) { end = utf8Write(end, codePoint); });
    assert(end == input.bytes.get() + size);
    return true;
}

// Not for text that is UTF-8 already.
bool textInputConvert(TextInputEncoding encoding, std::string_view bytes, TextInput &input)
{
    switch (encoding)
    {
    case TextInputEncoding::utf16BigEndian:
        return textInputConvert([bytes](auto put) { textInputDecodeUtf16<true>(bytes, put); }, input);
    case TextInputEncoding::utf16LittleEndian:
        return textInputConvert([bytes](auto put) { textInputDecodeUtf16<false>(bytes, put); }, input);
    case TextInputEncoding::utf32BigEndian:
        return textInputConvert([bytes](auto put) { textInputDecodeUtf32<true>(bytes, put); }, input);
    case TextInputEncoding::utf32LittleEndian:
        return textInputConvert([bytes](auto put) { textInputDecodeUtf32<false>(bytes, put); }, input);
    default:
        assert(encoding == TextInputEncoding::latin1);
        return textInputConvert([bytes](auto put) { textInputDecodeLatin1(bytes, put); }, input);
    }
}

// For a file or a stream, whose bytes are in memory that mx owns. UTF-8 stays
// where it is. Other text is converted into new memory, and `raw` is freed.
ParseStatus textInputFromRaw(TextInput raw, TextInput &input)
{
    const std::string_view bytes{raw.bytes.get(), raw.size};
    const TextInputEncoding encoding = textInputDetectEncoding(bytes);
    if (encoding == TextInputEncoding::utf8)
    {
        input = std::move(raw);
        return ParseStatus::ok;
    }
    return textInputConvert(encoding, bytes, input) ? ParseStatus::ok : ParseStatus::outOfMemory;
}

std::FILE *textInputOpenFile(const char *path)
{
#if defined(_MSC_VER)
    // Microsoft's compiler warns about fopen.
    std::FILE *file = nullptr;
    return fopen_s(&file, path, "rb") == 0 ? file : nullptr;
#else
    return std::fopen(path, "rb");
#endif
}

// The number of bytes in the file, or -1 when it does not have a size.
std::int64_t textInputFileSize(std::FILE *file)
{
#if defined(__linux__) || defined(__APPLE__)
    // A directory can be opened like a file here, but it cannot be read, and
    // the size that the code below finds for it does not mean anything.
    struct stat status;
    return fstat(fileno(file), &status) == 0 && S_ISREG(status.st_mode) ? static_cast<std::int64_t>(status.st_size)
                                                                        : -1;
#elif defined(_WIN32)
    // Windows has 32 bits in a long, which is what ftell returns. That is not
    // enough for a file of 2 GiB or more.
    _fseeki64(file, 0, SEEK_END);
    const std::int64_t size = _ftelli64(file);
    _fseeki64(file, 0, SEEK_SET);
    return size;
#else
    std::fseek(file, 0, SEEK_END);
    const std::int64_t size = std::ftell(file);
    std::fseek(file, 0, SEEK_SET);
    return size;
#endif
}

// Allocates room for a number of bytes that comes from outside, so it may not
// be possible to have that many in memory.
ParseStatus textInputAllocateForSize(std::int64_t size, TextInput &input)
{
    if (size < 0)
    {
        return ParseStatus::ioError;
    }
    // The size of the largest object there can be, less the zero byte.
    if (size >= PTRDIFF_MAX || !textInputAllocate(static_cast<std::size_t>(size), input))
    {
        return ParseStatus::outOfMemory;
    }
    return ParseStatus::ok;
}

ParseStatus textInputFromOpenFile(std::FILE *file, TextInput &input)
{
    TextInput raw;
    const ParseStatus status = textInputAllocateForSize(textInputFileSize(file), raw);
    if (status != ParseStatus::ok)
    {
        return status;
    }
    if (std::fread(raw.bytes.get(), 1, raw.size, file) != raw.size)
    {
        return ParseStatus::ioError;
    }
    return textInputFromRaw(std::move(raw), input);
}

ParseStatus textInputFromFile(const char *path, TextInput &input)
{
    std::FILE *const file = textInputOpenFile(path);
    if (file == nullptr)
    {
        return ParseStatus::fileNotFound;
    }
    const ParseStatus status = textInputFromOpenFile(file, input);
    std::fclose(file);
    return status;
}

ParseStatus textInputFromString(std::string_view bytes, TextInput &input)
{
    const TextInputEncoding encoding = textInputDetectEncoding(bytes);
    if (encoding != TextInputEncoding::utf8)
    {
        return textInputConvert(encoding, bytes, input) ? ParseStatus::ok : ParseStatus::outOfMemory;
    }
    if (!textInputAllocate(bytes.size(), input))
    {
        return ParseStatus::outOfMemory;
    }
    std::copy(bytes.begin(), bytes.end(), input.bytes.get());
    return ParseStatus::ok;
}

// True when a read from the stream went wrong. Reaching the end sets failbit
// too, when there was less to read than was asked for, but that is fine.
bool textInputReadFailed(const std::istream &stream)
{
    return stream.bad() || (stream.fail() && !stream.eof());
}

// For a stream that can tell its position, such as a file. The position at the
// end says how much there is to read, so one allocation is enough.
ParseStatus textInputReadRest(std::istream &stream, TextInput &raw)
{
    const std::istream::pos_type start = stream.tellg();
    stream.seekg(0, std::ios::end);
    const std::int64_t size = stream.tellg() - start;
    stream.seekg(start);
    if (stream.fail())
    {
        return ParseStatus::ioError;
    }
    if (size < 0)
    {
        // The position is after the end, which a file allows. This is what
        // pugixml says about it.
        return ParseStatus::outOfMemory;
    }
    const ParseStatus status = textInputAllocateForSize(size, raw);
    if (status != ParseStatus::ok)
    {
        return status;
    }
    stream.read(raw.bytes.get(), static_cast<std::streamsize>(raw.size));
    if (textInputReadFailed(stream))
    {
        return ParseStatus::ioError;
    }
    // It can be less than `size`: Windows makes one character of each carriage
    // return and line feed when the stream is in text mode.
    raw.size = static_cast<std::size_t>(stream.gcount());
    raw.bytes[raw.size] = '\0';
    return ParseStatus::ok;
}

// For a stream that can only be read forward, such as a pipe. Nobody knows how
// much is coming, so it is read in pieces that are put together at the end.
ParseStatus textInputReadInPieces(std::istream &stream, TextInput &raw)
{
    // The size that pugixml uses.
    constexpr std::size_t pieceSize = 32 * 1024;
    std::vector<TextInput> pieces;
    std::size_t size = 0;
    while (!stream.eof())
    {
        TextInput &piece = pieces.emplace_back();
        if (!textInputAllocate(pieceSize, piece))
        {
            return ParseStatus::outOfMemory;
        }
        stream.read(piece.bytes.get(), static_cast<std::streamsize>(pieceSize));
        if (textInputReadFailed(stream))
        {
            return ParseStatus::ioError;
        }
        piece.size = static_cast<std::size_t>(stream.gcount());
        size += piece.size;
    }
    if (!textInputAllocate(size, raw))
    {
        return ParseStatus::outOfMemory;
    }
    char *end = raw.bytes.get();
    for (const TextInput &piece : pieces)
    {
        end = std::copy_n(piece.bytes.get(), piece.size, end);
    }
    return ParseStatus::ok;
}

ParseStatus textInputFromStream(std::istream &stream, TextInput &input)
{
    if (stream.fail())
    {
        return ParseStatus::ioError;
    }
    TextInput raw;
    ParseStatus status = ParseStatus::ok;
    if (stream.tellg() < 0)
    {
        // Asking for the position may have set failbit.
        stream.clear();
        status = textInputReadInPieces(stream, raw);
    }
    else
    {
        status = textInputReadRest(stream, raw);
    }
    return status == ParseStatus::ok ? textInputFromRaw(std::move(raw), input) : status;
}

} // namespace mx::xml
