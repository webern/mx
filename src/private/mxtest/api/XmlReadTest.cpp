// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/Diagnostics.h"
#include "mx/api/MusicXml.h"
#include "mx/api/Result.h"
#include "mx/api/ScoreData.h"
#include "mxtest/file/Path.h"
#include "mxtest/file/StupidFileFunctions.h"
#include "mxtest/xmlread/ReadFixtures.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <istream>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <streambuf>
#include <string>
#include <utility>
#include <variant>

using namespace mx::api;
using namespace mxtest;
using namespace std::string_literals;

// These tests record how mx turns the bytes of a file into text, and what it reports when it cannot. The
// inputs are in mxtest/xmlread/ReadFixtures.cpp.

constexpr const char *const kXmlReadCompressedFileMessage =
    "it looks like you are trying to parse a compressed musicxml file";

// A stream buffer that can only be read forward, like a pipe or a socket. mx cannot ask it for its size, so
// it has to read in chunks.
class XmlReadForwardOnlyBuffer : public std::streambuf
{
  public:
    explicit XmlReadForwardOnlyBuffer(std::string bytes) : m_bytes{std::move(bytes)}
    {
        setg(m_bytes.data(), m_bytes.data(), m_bytes.data() + m_bytes.size());
    }

  private:
    std::string m_bytes;
};

// Makes the bytes that a terminal would not show visible.
std::string xmlReadEscape(const std::string &bytes)
{
    std::string out;
    for (const char c : bytes)
    {
        const unsigned char byte = static_cast<unsigned char>(c);
        if (byte >= 0x20 && byte < 0x7F)
        {
            out.push_back(c);
        }
        else
        {
            char escaped[5];
            std::snprintf(escaped, sizeof(escaped), "\\x%02X", byte);
            out += escaped;
        }
    }
    return out;
}

// What came of a read, on one line, so that a failed check shows all of it.
std::string xmlReadDescribe(const std::string &title, const std::optional<std::string> &rightsType,
                            const std::string &rights, const std::string &partName)
{
    return "title=[" + xmlReadEscape(title) +
           "] type=" + (rightsType.has_value() ? "[" + xmlReadEscape(*rightsType) + "]" : std::string{"absent"}) +
           " rights=[" + xmlReadEscape(rights) + "] name=[" + xmlReadEscape(partName) + "]";
}

std::string xmlReadDescribe(Result<MusicXml> read, const Diagnostics &diagnostics)
{
    if (!read.ok())
    {
        return formatError(read.error());
    }
    const auto result = intoScore(std::move(read).value());
    if (!result.ok())
    {
        return "read, but not converted to a score: " + formatError(result.error());
    }
    const ScoreData &score = result.value();
    if (score.parts.size() != 1)
    {
        return "read, but with " + std::to_string(score.parts.size()) + " parts";
    }
    if (!diagnostics.all().empty())
    {
        std::string out = "read, but with diagnostics:";
        for (const Diagnostic &diagnostic : diagnostics.all())
        {
            out += " " + formatDiagnostic(diagnostic) + ";";
        }
        return out;
    }
    return xmlReadDescribe(score.workTitle, score.copyrightType, score.copyright, score.parts.front().name);
}

std::string xmlReadDescribe(const XmlReadFixture &fixture)
{
    if (const auto *const text = std::get_if<XmlReadText>(&fixture.expected))
    {
        return xmlReadDescribe(text->title, text->rightsType, text->rights, text->partName);
    }

    ApiError error{};
    if (const auto *const syntax = std::get_if<XmlReadSyntaxError>(&fixture.expected))
    {
        error.code = ResultCode::xmlSyntaxError;
        error.location.byteOffset = syntax->offset;
        error.message = syntax->message;
    }
    else if (const auto *const document = std::get_if<XmlReadDocumentError>(&fixture.expected))
    {
        error.code = ResultCode::invalidDocument;
        error.location.xmlPath = document->xmlPath;
        error.message = document->message;
    }
    return formatError(error);
}

std::string xmlReadFromStream(std::istream &stream)
{
    Diagnostics diagnostics;
    auto read = MusicXml::fromStream(stream, diagnostics);
    return xmlReadDescribe(std::move(read), diagnostics);
}

std::string xmlReadFromFile(const std::string &path)
{
    Diagnostics diagnostics;
    auto read = MusicXml::fromFile(path, diagnostics);
    return xmlReadDescribe(std::move(read), diagnostics);
}

std::string xmlReadOutputPath(const std::string &fileName)
{
    return filePath(TEST_OUTPUT_DIRECTORY_NAME, "XmlRead." + fileName);
}

// Without std::ios::binary, Windows would write every LF as CR LF.
void xmlReadWriteFile(const std::string &path, const std::string &bytes)
{
    std::ofstream file{path, std::ios::binary};
    file << bytes;
    file.close();
    if (!file)
    {
        throw std::runtime_error{"could not write " + path};
    }
}

const XmlReadFixture &xmlReadFixtureNamed(const std::string &name)
{
    for (const auto &fixture : xmlReadFixtures())
    {
        if (fixture.name == name)
        {
            return fixture;
        }
    }
    throw std::runtime_error{"there is no read fixture named " + name};
}

// Reads each fixture of one kind in the three ways a caller can: from a stream that can seek, from a stream
// that cannot, and from a file. All three have to give the expected result. This uses CHECK so that one run
// lists every fixture that differs.
void xmlReadCheckFixtures(XmlReadClass kind, bool isSyntaxError)
{
    int count = 0;
    for (const auto &fixture : xmlReadFixtures())
    {
        if (fixture.kind != kind || std::holds_alternative<XmlReadSyntaxError>(fixture.expected) != isSyntaxError)
        {
            continue;
        }
        ++count;
        INFO("fixture: " << fixture.name);
        const std::string expected = xmlReadDescribe(fixture);

        std::istringstream seekable{fixture.bytes};
        const std::string fromSeekable = xmlReadFromStream(seekable);
        CHECK(expected == fromSeekable);

        XmlReadForwardOnlyBuffer buffer{fixture.bytes};
        std::istream forwardOnly{&buffer};
        const std::string fromForwardOnly = xmlReadFromStream(forwardOnly);
        CHECK(expected == fromForwardOnly);

        const std::string path = xmlReadOutputPath(fixture.name + ".xml");
        xmlReadWriteFile(path, fixture.bytes);
        const std::string fromFile = xmlReadFromFile(path);
        deleteFileNoThrow(path);
        CHECK(expected == fromFile);
    }
    CHECK(count > 0);
}

// The wide and Latin-1 fixtures are only as good as the function that makes them, so it is compared with
// bytes written by hand. The text is A, e with an accent, an eighth note and a G clef.
TEST(encodersWriteKnownBytes, XmlRead)
{
    const std::string text = "A\xC3\xA9\xE2\x99\xAA\xF0\x9D\x84\x9E";
    CHECK("\x41\x00\xE9\x00\x6A\x26\x34\xD8\x1E\xDD"s == xmlReadEncode(XmlReadEncoding::utf16LittleEndian, text));
    CHECK("\x00\x41\x00\xE9\x26\x6A\xD8\x34\xDD\x1E"s == xmlReadEncode(XmlReadEncoding::utf16BigEndian, text));
    CHECK("\x41\x00\x00\x00\xE9\x00\x00\x00\x6A\x26\x00\x00\x1E\xD1\x01\x00"s ==
          xmlReadEncode(XmlReadEncoding::utf32LittleEndian, text));
    CHECK("\x00\x00\x00\x41\x00\x00\x00\xE9\x00\x00\x26\x6A\x00\x01\xD1\x1E"s ==
          xmlReadEncode(XmlReadEncoding::utf32BigEndian, text));
    CHECK("A\xE9\xFF"s == xmlReadEncode(XmlReadEncoding::latin1, "A\xC3\xA9\xC3\xBF"));

    // Half of a surrogate pair, which two fixtures need.
    CHECK("\x34\xD8"s == xmlReadEncode(XmlReadEncoding::utf16LittleEndian, "\xED\xA0\xB4"));
}

T_END

// The names are used as file names, and macOS and Windows treat upper and lower case as the same.
TEST(fixtureNamesAreUnique, XmlRead)
{
    std::set<std::string> names;
    for (const auto &fixture : xmlReadFixtures())
    {
        std::string lower = fixture.name;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });
        INFO("fixture: " << fixture.name);
        CHECK(names.insert(lower).second);
    }
}

T_END

TEST(contractText, XmlRead)
{
    xmlReadCheckFixtures(XmlReadClass::contract, false);
}

T_END

TEST(contractSyntaxErrors, XmlRead)
{
    xmlReadCheckFixtures(XmlReadClass::contract, true);
}

T_END

// The accident cases hold results that nobody chose. See XmlReadClass::accident for what to do when a change
// to mx makes one of them fail.
TEST(accidentText, XmlRead)
{
    xmlReadCheckFixtures(XmlReadClass::accident, false);
}

T_END

TEST(accidentSyntaxErrors, XmlRead)
{
    xmlReadCheckFixtures(XmlReadClass::accident, true);
}

T_END

// A stream that cannot seek is read in chunks, which are put together before the text is parsed. The
// fixtures are too small to need a second chunk, so this one is about 100 KB, which takes several.
//
// The title is 25,000 different characters of four bytes each, so a chunk that is lost, repeated or out of
// order changes it. It is read four times, with zero to three letters in front. That moves the characters by
// one byte each time, so that in at least three of the reads each chunk ends inside a character.
TEST(longTitleFromForwardOnlyStream, XmlRead)
{
    std::string characters;
    for (std::uint32_t codePoint = 0x10000; codePoint < 0x10000 + 25000; ++codePoint)
    {
        characters.push_back(static_cast<char>(0xF0 | (codePoint >> 18)));
        characters.push_back(static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F)));
        characters.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
        characters.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
    }

    const std::string plain = xmlReadFixtureNamed("plain").bytes;
    const std::string plainTitle = "<work-title>T</work-title>";
    const auto titlePosition = plain.find(plainTitle);
    REQUIRE(titlePosition != std::string::npos);

    for (std::size_t shift = 0; shift < 4; ++shift)
    {
        INFO("letters in front: " << shift);
        const std::string title = std::string(shift, 'x') + characters;
        std::string bytes = plain;
        bytes.replace(titlePosition, plainTitle.size(), "<work-title>" + title + "</work-title>");

        XmlReadForwardOnlyBuffer buffer{bytes};
        std::istream stream{&buffer};
        auto read = MusicXml::fromStream(stream);
        INFO((read.ok() ? std::string{"the XML was read"} : formatError(read.error())));
        REQUIRE(read.ok());
        const auto score = intoScore(std::move(read).value());
        REQUIRE(score.ok());

        // The titles are compared outside CHECK, which would print all of both.
        const std::string &actual = score.value().workTitle;
        const auto difference = std::mismatch(title.begin(), title.end(), actual.begin(), actual.end());
        INFO("the titles agree for " << (difference.first - title.begin()) << " bytes");
        CHECK(title.size() == actual.size());
        const bool isSame = title == actual;
        CHECK(isSame);
    }
}

T_END

TEST(missingFileIsAnIoError, XmlRead)
{
    const std::string path = xmlReadOutputPath("does-not-exist.xml");
    CHECK("mx: ioError: could not read '" + path + "' (File was not found)" == xmlReadFromFile(path));
    CHECK("mx: ioError: could not read '' (File was not found)" == xmlReadFromFile(""));
}

T_END

// The rest of the message depends on the operating system.
TEST(directoryIsAnIoError, XmlRead)
{
    const auto read = MusicXml::fromFile(getResourcesDirectoryPath() + TEST_OUTPUT_DIRECTORY_NAME);
    REQUIRE(!read.ok());
    CHECK(ResultCode::ioError == read.error().code);
    CHECK(-1 == read.error().location.byteOffset);
}

T_END

// The explanation about compressed files is only for a file that exists and turns out not to be XML.
TEST(missingMxlIsAnIoError, XmlRead)
{
    const std::string path = xmlReadOutputPath("does-not-exist.mxl");
    CHECK("mx: ioError: could not read '" + path + "' (File was not found)" == xmlReadFromFile(path));
}

T_END

TEST(zipBytesNamedMxl, XmlRead)
{
    const std::string path = xmlReadOutputPath("zip.mxl");
    xmlReadWriteFile(path, xmlReadFixtureNamed("zip").bytes);
    const auto read = MusicXml::fromFile(path);
    deleteFileNoThrow(path);

    REQUIRE(!read.ok());
    CHECK(ResultCode::xmlSyntaxError == read.error().code);
    CHECK(10 == read.error().location.byteOffset);
    const std::string &message = read.error().message;
    INFO(message);
    CHECK(message.starts_with(kXmlReadCompressedFileMessage));
    CHECK(message.ends_with("(No document element found)"));
}

T_END

TEST(emptyStream, XmlRead)
{
    std::istringstream stream;
    const auto read = MusicXml::fromStream(stream);
    REQUIRE(!read.ok());
    CHECK(ResultCode::xmlSyntaxError == read.error().code);
    CHECK(0 == read.error().location.byteOffset);
    CHECK("No document element found" == read.error().message);
}

T_END

// A stream that cannot be read is an input failure, but fromStream reports it as a syntax error. Like the
// accident fixtures, this records what happens today.
TEST(accidentFailedStreamIsASyntaxError, XmlRead)
{
    const auto checkStream = [](std::istream &stream) {
        const auto read = MusicXml::fromStream(stream);
        REQUIRE(!read.ok());
        CHECK(ResultCode::xmlSyntaxError == read.error().code);
        CHECK(0 == read.error().location.byteOffset);
        CHECK("Error reading from file/stream" == read.error().message);
    };
    const std::string &plain = xmlReadFixtureNamed("plain").bytes;

    std::istringstream failed{plain};
    failed.setstate(std::ios::failbit);
    checkStream(failed);

    std::istringstream bad{plain};
    bad.setstate(std::ios::badbit);
    checkStream(bad);

    std::ifstream unopened{xmlReadOutputPath("does-not-exist.xml"), std::ios::binary};
    checkStream(unopened);
}

T_END

TEST(endOfFileBitDoesNotPreventReading, XmlRead)
{
    const XmlReadFixture &plain = xmlReadFixtureNamed("plain");
    std::istringstream stream{plain.bytes};
    stream.setstate(std::ios::eofbit);
    CHECK(xmlReadDescribe(plain) == xmlReadFromStream(stream));
}

T_END

// The read starts where the stream is, not at the beginning of its data.
TEST(accidentStreamNotAtStart, XmlRead)
{
    const XmlReadFixture &plain = xmlReadFixtureNamed("plain");
    const XmlReadFixture &remainder = xmlReadFixtureNamed("stream-not-at-start");
    REQUIRE(plain.bytes.substr(10) == remainder.bytes);

    std::istringstream stream{plain.bytes};
    stream.seekg(10);
    CHECK(xmlReadDescribe(remainder) == xmlReadFromStream(stream));
}

T_END

#endif
