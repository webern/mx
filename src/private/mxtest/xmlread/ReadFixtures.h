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
    // Behavior that mx means to keep. This includes being lenient with some imperfect files, such as one
    // that uses an entity it does not declare, or one that declares UTF-16 but is written in UTF-8.
    contract,

    // A side effect of how the code is written, which nobody chose. The input is usually damaged or
    // unusual, but it can be good XML that MusicXML has no use for. The result is recorded so that a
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

// What mx reads of the input is XML, but it is not a MusicXML document.
struct XmlReadDocumentError
{
    std::string resultCode; // the name of the mx::api::ResultCode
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
