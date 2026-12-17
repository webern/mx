// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Shared by the tests that check the exact bytes that mx writes: a comparison that says where two
// documents first differ, and a destination that fails after a number of bytes. The fuzzer uses the
// comparison too, so this does not include the test framework. A test that uses CHECK_BYTES does.

#pragma once

#include <algorithm>
#include <cstddef>
#include <ios>
#include <sstream>
#include <streambuf>
#include <string>
#include <string_view>

// Makes every byte visible in a failure message: a byte that is not printable ASCII becomes \xNN.
inline std::string writeBytesVisible(std::string_view bytes)
{
    constexpr std::string_view hex = "0123456789ABCDEF";
    std::string out;
    for (const char c : bytes)
    {
        const auto byte = static_cast<unsigned char>(c);
        if (c == '\\')
        {
            out += "\\\\";
        }
        else if (byte >= 0x20 && byte < 0x7F)
        {
            out += c;
        }
        else
        {
            out += "\\x";
            out += hex[byte >> 4];
            out += hex[byte & 0x0F];
        }
    }
    return out;
}

// The line of bytes that holds the position, with every byte visible. A long line is cut to the part
// near the position.
inline std::string writeBytesLineAt(std::string_view bytes, size_t position)
{
    if (position >= bytes.size())
    {
        return "(the end)";
    }
    constexpr size_t context = 40;
    const auto lineFeed = position == 0 ? std::string_view::npos : bytes.rfind('\n', position - 1);
    const size_t lineStart = lineFeed == std::string_view::npos ? 0 : lineFeed + 1;
    const size_t lineEnd = std::min(bytes.find('\n', position), bytes.size() - 1) + 1;
    const size_t start = position - lineStart > context ? position - context : lineStart;
    const size_t end = lineEnd - position > context ? position + context : lineEnd;
    return (start > lineStart ? "..." : "") + writeBytesVisible(bytes.substr(start, end - start)) +
           (end < lineEnd ? "..." : "");
}

// Says where two strings of bytes first differ, and shows that line of each. Returns an empty string
// when they are the same.
inline std::string writeBytesDifference(std::string_view expected, std::string_view actual)
{
    if (expected == actual)
    {
        return {};
    }
    const auto mismatch = std::mismatch(expected.begin(), expected.end(), actual.begin(), actual.end());
    const auto position = static_cast<size_t>(mismatch.first - expected.begin());
    const auto line = 1 + std::count(expected.begin(), mismatch.first, '\n');
    std::ostringstream out;
    out << "first difference at line " << line << ", byte " << position << "\n"
        << "expected (" << expected.size() << " bytes): " << writeBytesLineAt(expected, position) << "\n"
        << "actual (" << actual.size() << " bytes): " << writeBytesLineAt(actual, position);
    return out.str();
}

// Compares two strings of bytes. A failure shows the first line that is different.
#define CHECK_BYTES(expected, actual) CHECK(writeBytesDifference(expected, actual) == "")

// Accepts a number of bytes and then refuses the rest, as a full disk would. It takes the part of a
// chunk that still fits, so what it receives does not depend on the size of the writer's chunks.
class WriteBytesLimitedBuffer : public std::streambuf
{
  public:
    explicit WriteBytesLimitedBuffer(size_t limit) : myReceived{}, myLimit{limit}
    {
    }

    const std::string &received() const
    {
        return myReceived;
    }

  protected:
    int_type overflow(int_type c) override
    {
        if (traits_type::eq_int_type(c, traits_type::eof()) || myReceived.size() >= myLimit)
        {
            return traits_type::eof();
        }
        myReceived.push_back(traits_type::to_char_type(c));
        return c;
    }

    std::streamsize xsputn(const char *bytes, std::streamsize count) override
    {
        const auto accepted = std::min(myLimit - myReceived.size(), static_cast<size_t>(count));
        myReceived.append(bytes, accepted);
        return static_cast<std::streamsize>(accepted);
    }

  private:
    std::string myReceived;
    size_t myLimit;
};
