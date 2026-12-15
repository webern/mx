// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include <string>
#include <string_view>
#include <variant>
#include <vector>

// Small inputs for testing how mx turns the bytes of a file into text. Each one is a row of bytes
// together with what reading those bytes gives. ReadFixtures.cpp begins with an introduction to
// encodings.
//
// This table uses only the standard library. It does not name mx::api or an XML library, so any test
// binary can compile it and run the same inputs through whatever part of mx it tests.

namespace mxtest
{

// Why a result is what it is.
enum class XmlReadClass
{
    // Behavior that callers can rely on: encodings are converted, entities are decoded, line ends are
    // folded, and broken XML gives a certain error at a certain place.
    contract,

    // What happens today with input that is not well-formed XML, or that is not in the encoding it
    // declares. The result is a side effect of how the XML library is written. It is recorded so that a
    // change to it gets noticed. If a change is an improvement, edit the expectation.
    accident,
};

// The four pieces of text that a fixture is checked for. These are the values of the plain fixture
// document, and most fixtures change only one of them.
struct XmlReadText
{
    std::string title = "T";              // <work-title>, which becomes ScoreData::workTitle
    std::string rightsType = "copyright"; // <rights type="">, which becomes ScoreData::copyrightType
    std::string rights = "R";             // <rights>, which becomes ScoreData::copyright
    std::string partName = "N";           // <part-name>, which becomes PartData::name
};

// The input is not XML that can be read. The offset counts bytes of the input after its conversion to
// UTF-8, which for a UTF-8 file is the same as counting bytes of the file.
struct XmlReadSyntaxError
{
    long long offset = 0;
    std::string message;
};

// The input can be read as XML, but it is not a MusicXML document.
struct XmlReadDocumentError
{
    std::string xmlPath;
    std::string message;
};

struct XmlReadFixture
{
    // Unique even when upper and lower case are treated as the same, so that it can name a file.
    std::string name;
    XmlReadClass kind = XmlReadClass::contract;
    std::string bytes;
    std::variant<XmlReadText, XmlReadSyntaxError, XmlReadDocumentError> expected;
};

const std::vector<XmlReadFixture> &xmlReadFixtures();

enum class XmlReadEncoding
{
    utf16LittleEndian,
    utf16BigEndian,
    utf32LittleEndian,
    utf32BigEndian,
    latin1,
};

// Converts UTF-8 text to another encoding, without adding a byte-order mark. Half of a surrogate pair,
// which is not a character, can be asked for by its number: "\xED\xA0\xB4" becomes the single UTF-16
// unit D834. Latin-1 holds only the characters up to U+00FF, so the text must not have others.
std::string xmlReadEncode(XmlReadEncoding encoding, std::string_view utf8);

} // namespace mxtest
