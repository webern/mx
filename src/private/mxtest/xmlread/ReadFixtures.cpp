// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// An introduction to encodings
// ============================
//
// A file is a row of bytes, each a number from 0 to 255. Text is a row of characters. Unicode gives
// every character a number, called its code point and written U+ and then hexadecimal digits: A is
// U+0041, e with an acute accent is U+00E9, the eighth note is U+266A and the G clef is U+1D11E. An
// encoding is the rule for writing those numbers as bytes. Bytes are in hexadecimal from here on.
//
//     Encoding   A            U+00E9       U+266A       U+1D11E
//     UTF-8      41           C3 A9        E2 99 AA     F0 9D 84 9E
//     UTF-16LE   41 00        E9 00        6A 26        34 D8 1E DD
//     UTF-16BE   00 41        00 E9        26 6A        D8 34 DD 1E
//     UTF-32LE   41 00 00 00  E9 00 00 00  6A 26 00 00  1E D1 01 00
//     Latin-1    41           E9           cannot       cannot
//
// UTF-8 takes one to four bytes per character. Every byte below 80 is an ASCII character. The first
// byte of a longer character says how many bytes it has, and the bytes after it are all in the range
// 80 to BF. This means that most rows of bytes are not valid UTF-8. Latin-1 text with an accent in it
// rarely is.
//
// UTF-16 takes two bytes per character, which can count only as far as U+FFFF. A character above that
// is written as two units, a "surrogate pair": one from D800 to DBFF, then one from DC00 to DFFF. Those
// numbers are set aside and are not characters, so half of a pair does not mean anything alone. The G
// clef above is the pair D834 DD1E.
//
// UTF-16 and UTF-32 units are bigger than a byte, so there are two orders to write their bytes in.
// Little-endian (LE) puts the low byte first and big-endian (BE) puts the high byte first. UTF-8 does
// not have this question.
//
// Latin-1, whose official name is ISO-8859-1, takes one byte per character. The byte is the code point,
// so it can only write the first 256. Windows-1252 is often confused with it. The two agree except for
// bytes 80 to 9F, where Windows-1252 has curly quotes and dashes and Latin-1 has control characters
// that nobody uses.
//
// What goes wrong
// ---------------
//
// Nothing in the bytes themselves says which rule was used, and a reader that picks the wrong one gets
// wrong text, usually without an error. The UTF-8 bytes C3 A9 read as Latin-1 are two characters, a
// capital A with a tilde and a copyright sign. Text with two odd characters where there should be one
// accented letter has usually been through this. In the other direction, the Latin-1 byte E9 read as
// UTF-8 is the start of a three-byte character whose other two bytes are missing.
//
// How an XML file says what it is
// -------------------------------
//
// There are two ways, and a file can use both, one or neither.
//
// A byte-order mark is the character U+FEFF at the very start of the file. It is not part of the text.
// Each encoding writes it with different bytes, so it identifies the encoding and the byte order:
//
//     EF BB BF      UTF-8
//     FF FE         UTF-16LE
//     FE FF         UTF-16BE
//     FF FE 00 00   UTF-32LE
//     00 00 FE FF   UTF-32BE
//
// The UTF-32LE mark begins with the two bytes of the UTF-16LE mark. A reader has to look for the longer
// one first, or it would take UTF-32LE for UTF-16LE with a zero character at the start.
//
// An XML declaration is the first line, such as <?xml version="1.0" encoding="ISO-8859-1"?>. It seems
// circular, because the line has to be read before its encoding is known. It works because an XML file
// starts with <? and the first four bytes are enough to tell the families apart. 3C 00 3F 00 can only be
// UTF-16LE. A file that starts with 3C 3F uses the ASCII bytes for the rest of the declaration too, so
// that line can be read, and then it says which of the ASCII-like encodings the rest is in.
//
// What mx does
// ------------
//
// mx converts everything to UTF-8 as it reads, and every string in ScoreData is UTF-8. It chooses the
// encoding by the first of these rules that fits:
//
//     1. An input of fewer than four bytes is UTF-8.
//     2. A byte-order mark decides.
//     3. If the first character is < written in UTF-16 or UTF-32, it is that encoding.
//     4. If the first bytes are <?xm, and the declaration's encoding is ISO-8859-1 or latin1, in upper
//        or lower case, it is Latin-1.
//     5. Anything else is UTF-8.
//
// The declaration matters only in rule 4. When it names some other encoding, such as Windows-1252, mx
// takes the bytes as UTF-8. It does not check that they are valid UTF-8, so the caller gets them as
// they were in the file. The fixtures in xmlReadMislabeledFixtures show this.
//
// How the fixtures are written
// ----------------------------
//
// Compilers disagree about non-ASCII characters in source code, so every byte above 7E is written as an
// escape. A hexadecimal escape does not have a fixed length. It takes in every hexadecimal digit that
// follows, so "\xE9a" is one oversized character. Where an escape comes before such a letter the
// literal is split: "\xE9" "a". A literal with a zero byte in it ends with the suffix s, which makes a
// std::string of the whole literal instead of stopping at the zero.

#include "mxtest/xmlread/ReadFixtures.h"

#include <cstddef>
#include <cstdint>
#include <utility>

using namespace std::string_literals;

namespace mxtest
{

constexpr XmlReadClass kXmlReadContract = XmlReadClass::contract;
constexpr XmlReadClass kXmlReadAccident = XmlReadClass::accident;

constexpr const char *const kXmlReadUtf8Declaration = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
constexpr const char *const kXmlReadUtf16Declaration = "<?xml version=\"1.0\" encoding=\"UTF-16\"?>\n";
constexpr const char *const kXmlReadUtf32Declaration = "<?xml version=\"1.0\" encoding=\"UTF-32\"?>\n";
constexpr const char *const kXmlReadLatin1Declaration = "<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?>\n";
constexpr const char *const kXmlReadDoctype =
    "<!DOCTYPE score-partwise PUBLIC \"-//Recordare//DTD MusicXML 3.0 Partwise//EN\" "
    "\"http://www.musicxml.org/dtds/partwise.dtd\">\n";

constexpr const char *const kXmlReadUtf8Mark = "\xEF\xBB\xBF";
constexpr const char *const kXmlReadUtf16LeMark = "\xFF\xFE";
constexpr const char *const kXmlReadUtf16BeMark = "\xFE\xFF";

// "Cafe" with an accent, an eighth note and a G clef. These need two, three and four bytes in UTF-8, and
// the clef needs a surrogate pair in UTF-16.
constexpr const char *const kXmlReadUnicode = "Caf\xC3\xA9 \xE2\x99\xAA \xF0\x9D\x84\x9E";

// "Cafe" with an accent, a copyright sign and a y with two dots. Latin-1 can write all of these.
constexpr const char *const kXmlReadWestern = "Caf\xC3\xA9 \xC2\xA9 \xC3\xBF";

// The same text as Latin-1 bytes.
constexpr const char *const kXmlReadWesternLatin1 = "Caf\xE9 \xA9 \xFF";

constexpr const char *const kXmlReadNoRoot = "No document element found";
constexpr const char *const kXmlReadBadTag = "Could not determine tag type";
constexpr const char *const kXmlReadBadInstruction = "Error parsing document declaration/processing instruction";
constexpr const char *const kXmlReadBadComment = "Error parsing comment";
constexpr const char *const kXmlReadBadCdata = "Error parsing CDATA section";
constexpr const char *const kXmlReadBadDoctype = "Error parsing document type declaration";
constexpr const char *const kXmlReadBadStart = "Error parsing start element tag";
constexpr const char *const kXmlReadBadAttribute = "Error parsing element attribute";
constexpr const char *const kXmlReadBadEnd = "Error parsing end element tag";
constexpr const char *const kXmlReadMismatch = "Start-end tags mismatch";

// Reads the code points out of UTF-8 text. It trusts the text to be complete.
std::vector<std::uint32_t> xmlReadCodePoints(std::string_view utf8)
{
    std::vector<std::uint32_t> result;
    std::size_t i = 0;
    while (i < utf8.size())
    {
        const std::uint32_t lead = static_cast<unsigned char>(utf8[i]);
        const int length = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;

        // The first byte of a longer character starts with one bit for each byte in the character and
        // then a zero. The bits after that are the top of the code point.
        std::uint32_t codePoint = length == 1 ? lead : lead & (0xFFu >> (length + 1));
        for (int k = 1; k < length; ++k)
        {
            codePoint = (codePoint << 6) | (static_cast<unsigned char>(utf8.at(i + k)) & 0x3Fu);
        }
        result.push_back(codePoint);
        i += static_cast<std::size_t>(length);
    }
    return result;
}

void xmlReadAppendUnit(std::string &out, std::uint32_t unit, int byteCount, bool bigEndian)
{
    for (int i = 0; i < byteCount; ++i)
    {
        const int shift = 8 * (bigEndian ? byteCount - 1 - i : i);
        out.push_back(static_cast<char>(static_cast<unsigned char>((unit >> shift) & 0xFFu)));
    }
}

std::string xmlReadEncode(XmlReadEncoding encoding, std::string_view utf8)
{
    const bool bigEndian = encoding == XmlReadEncoding::utf16BigEndian || encoding == XmlReadEncoding::utf32BigEndian;
    std::string out;
    for (const std::uint32_t codePoint : xmlReadCodePoints(utf8))
    {
        switch (encoding)
        {
        case XmlReadEncoding::utf16LittleEndian:
        case XmlReadEncoding::utf16BigEndian:
            if (codePoint < 0x10000)
            {
                xmlReadAppendUnit(out, codePoint, 2, bigEndian);
            }
            else
            {
                // What is left after subtracting hexadecimal 10000 fits in twenty bits. Each half of the pair
                // carries ten of them.
                const std::uint32_t bits = codePoint - 0x10000;
                xmlReadAppendUnit(out, 0xD800 + (bits >> 10), 2, bigEndian);
                xmlReadAppendUnit(out, 0xDC00 + (bits & 0x3FFu), 2, bigEndian);
            }
            break;
        case XmlReadEncoding::utf32LittleEndian:
        case XmlReadEncoding::utf32BigEndian:
            xmlReadAppendUnit(out, codePoint, 4, bigEndian);
            break;
        case XmlReadEncoding::latin1:
            xmlReadAppendUnit(out, codePoint, 1, bigEndian);
            break;
        }
    }
    return out;
}

std::string xmlReadUtf16Le(std::string_view utf8)
{
    return xmlReadEncode(XmlReadEncoding::utf16LittleEndian, utf8);
}

std::string xmlReadUtf16Be(std::string_view utf8)
{
    return xmlReadEncode(XmlReadEncoding::utf16BigEndian, utf8);
}

std::string xmlReadUtf32Le(std::string_view utf8)
{
    return xmlReadEncode(XmlReadEncoding::utf32LittleEndian, utf8);
}

std::string xmlReadUtf32Be(std::string_view utf8)
{
    return xmlReadEncode(XmlReadEncoding::utf32BigEndian, utf8);
}

std::string xmlReadLatin1(std::string_view utf8)
{
    return xmlReadEncode(XmlReadEncoding::latin1, utf8);
}

// The small score that the fixtures are variations of. Everything after the declaration is on one line,
// so a fixture has no whitespace except what it puts there itself.
struct XmlReadDocument
{
    std::string declaration = kXmlReadUtf8Declaration;
    std::string beforeRoot;
    std::string rootAttributes;
    std::string insideRoot;
    std::string titleElement = "<work-title>T</work-title>";
    std::string rightsElement = "<rights type=\"copyright\">R</rights>";
    std::string afterRoot;
};

std::string xmlReadDocumentText(const XmlReadDocument &document)
{
    return document.declaration + document.beforeRoot + "<score-partwise version=\"3.0\"" + document.rootAttributes +
           ">" + document.insideRoot + "<work>" + document.titleElement + "</work><identification>" +
           document.rightsElement +
           "</identification><part-list><score-part id=\"P1\"><part-name>N</part-name></score-part></part-list>"
           "<part id=\"P1\"><measure number=\"1\"/></part></score-partwise>" +
           document.afterRoot;
}

std::string xmlReadTitled(const std::string &declaration, const std::string &title)
{
    return xmlReadDocumentText({.declaration = declaration, .titleElement = "<work-title>" + title + "</work-title>"});
}

// An input that loads.
XmlReadFixture xmlReadLoads(std::string name, XmlReadClass kind, std::string bytes, XmlReadText expected = {})
{
    return {std::move(name), kind, std::move(bytes), std::move(expected)};
}

// A document with this between the tags of <work-title>.
XmlReadFixture xmlReadTitle(std::string name, XmlReadClass kind, const std::string &content, std::string expected)
{
    return xmlReadLoads(std::move(name), kind, xmlReadTitled(kXmlReadUtf8Declaration, content),
                        {.title = std::move(expected)});
}

XmlReadFixture xmlReadTitleUnchanged(std::string name, XmlReadClass kind, const std::string &content)
{
    return xmlReadTitle(std::move(name), kind, content, content);
}

// A document with this in place of the <rights> element, where what matters is the type attribute.
XmlReadFixture xmlReadRights(std::string name, XmlReadClass kind, std::string element, std::string expectedType)
{
    return xmlReadLoads(std::move(name), kind, xmlReadDocumentText({.rightsElement = std::move(element)}),
                        {.rightsType = std::move(expectedType)});
}

// A document with this between the quotes of the type attribute.
XmlReadFixture xmlReadType(std::string name, XmlReadClass kind, const std::string &value, std::string expected)
{
    return xmlReadRights(std::move(name), kind, "<rights type=\"" + value + "\">R</rights>", std::move(expected));
}

XmlReadFixture xmlReadTypeUnchanged(std::string name, XmlReadClass kind, const std::string &value)
{
    return xmlReadType(std::move(name), kind, value, value);
}

// An input that is not XML that can be read.
XmlReadFixture xmlReadFails(std::string name, XmlReadClass kind, std::string bytes, long long offset,
                            std::string message)
{
    return {std::move(name), kind, std::move(bytes), XmlReadSyntaxError{offset, std::move(message)}};
}

// Input in an encoding that mx recognizes. The text arrives whole.
std::vector<XmlReadFixture> xmlReadEncodingFixtures()
{
    const XmlReadText unicode{.title = kXmlReadUnicode};
    const std::string utf8 = xmlReadTitled(kXmlReadUtf8Declaration, kXmlReadUnicode);
    const std::string utf16 = xmlReadTitled(kXmlReadUtf16Declaration, kXmlReadUnicode);
    const std::string utf32 = xmlReadTitled(kXmlReadUtf32Declaration, kXmlReadUnicode);
    const std::string undeclared = xmlReadTitled("", kXmlReadUnicode);
    const std::string utf16LineEnds =
        xmlReadDocumentText({.declaration = kXmlReadUtf16Declaration,
                             .titleElement = "<work-title><![CDATA[A\r\nB]]></work-title>",
                             .rightsElement = "<rights type=\"a\r\nb\">R</rights>"});

    const XmlReadText western{.title = kXmlReadWestern};
    const auto latin1 = [](const std::string &declaration) {
        return xmlReadLatin1(xmlReadTitled(declaration, kXmlReadWestern));
    };

    return {
        xmlReadLoads("plain", kXmlReadContract, xmlReadDocumentText({})),
        xmlReadLoads("utf8", kXmlReadContract, utf8, unicode),
        xmlReadLoads("utf8-bom", kXmlReadContract, kXmlReadUtf8Mark + utf8, unicode),
        xmlReadLoads("utf16le-bom", kXmlReadContract, kXmlReadUtf16LeMark + xmlReadUtf16Le(utf16), unicode),
        xmlReadLoads("utf16be-bom", kXmlReadContract, kXmlReadUtf16BeMark + xmlReadUtf16Be(utf16), unicode),
        xmlReadLoads("utf16le-nobom", kXmlReadContract, xmlReadUtf16Le(utf16), unicode),
        xmlReadLoads("utf16be-nobom", kXmlReadContract, xmlReadUtf16Be(utf16), unicode),
        xmlReadLoads("utf16le-nobom-nodecl", kXmlReadContract, xmlReadUtf16Le(undeclared), unicode),
        xmlReadLoads("utf16be-nobom-nodecl", kXmlReadContract, xmlReadUtf16Be(undeclared), unicode),
        xmlReadLoads("utf16le-bom-declares-utf8", kXmlReadContract, kXmlReadUtf16LeMark + xmlReadUtf16Le(utf8),
                     unicode),
        xmlReadLoads("utf32le-bom", kXmlReadContract, "\xFF\xFE\0\0"s + xmlReadUtf32Le(utf32), unicode),
        xmlReadLoads("utf32be-bom", kXmlReadContract, "\0\0\xFE\xFF"s + xmlReadUtf32Be(utf32), unicode),
        xmlReadLoads("utf32le-nobom", kXmlReadContract, xmlReadUtf32Le(utf32), unicode),
        xmlReadLoads("utf32be-nobom", kXmlReadContract, xmlReadUtf32Be(utf32), unicode),
        xmlReadLoads("utf8-declares-utf16", kXmlReadContract, utf16, unicode),
        xmlReadLoads("utf16le-crlf", kXmlReadContract, kXmlReadUtf16LeMark + xmlReadUtf16Le(utf16LineEnds),
                     {.title = "A\nB", .rightsType = "a b"}),

        xmlReadLoads("latin1-iso-upper", kXmlReadContract, latin1(kXmlReadLatin1Declaration), western),
        xmlReadLoads("latin1-iso-lower", kXmlReadContract, latin1("<?xml version=\"1.0\" encoding=\"iso-8859-1\"?>\n"),
                     western),
        xmlReadLoads("latin1-iso-single-quoted", kXmlReadContract,
                     latin1("<?xml version=\"1.0\" encoding='ISO-8859-1'?>\n"), western),
        xmlReadLoads("latin1-name-lower", kXmlReadContract, latin1("<?xml version=\"1.0\" encoding=\"latin1\"?>\n"),
                     western),
        xmlReadLoads("latin1-name-mixed", kXmlReadContract, latin1("<?xml version=\"1.0\" encoding=\"Latin1\"?>\n"),
                     western),
        xmlReadLoads("latin1-spaces", kXmlReadContract, latin1("<?xml version=\"1.0\" encoding = \"ISO-8859-1\" ?>\n"),
                     western),
        xmlReadLoads("latin1-no-version", kXmlReadContract, latin1("<?xml encoding=\"ISO-8859-1\"?>\n"), western),
        xmlReadLoads("latin1-attribute", kXmlReadContract,
                     xmlReadDocumentText({.declaration = kXmlReadLatin1Declaration,
                                          .rightsElement = "<rights type=\"Caf\xE9\">R</rights>"}),
                     {.rightsType = "Caf\xC3\xA9"}),

        // Byte 93 is a curly quote in Windows-1252. In Latin-1 it is the control character U+0093.
        xmlReadLoads("latin1-c1", kXmlReadContract,
                     xmlReadTitled(kXmlReadLatin1Declaration, "A\x80\x93\x9F"
                                                              "B"),
                     {.title = "A\xC2\x80\xC2\x93\xC2\x9F"
                               "B"}),
    };
}

// Input that is not in the encoding it claims, or that is damaged. mx does not report any of these.
std::vector<XmlReadFixture> xmlReadMislabeledFixtures()
{
    const XmlReadText unicode{.title = kXmlReadUnicode};
    const std::string utf8 = xmlReadTitled(kXmlReadUtf8Declaration, kXmlReadUnicode);
    const std::string utf16 = xmlReadTitled(kXmlReadUtf16Declaration, kXmlReadUnicode);

    // Latin-1 bytes that were taken for UTF-8 arrive as they were.
    const XmlReadText notConverted{.title = kXmlReadWesternLatin1};
    const auto declares = [&](const std::string &name, const std::string &encoding) {
        const std::string declaration = "<?xml version=\"1.0\" encoding=\"" + encoding + "\"?>\n";
        return xmlReadLoads(name, kXmlReadAccident, xmlReadTitled(declaration, kXmlReadWesternLatin1), notConverted);
    };
    const std::string declaredLatin1 = xmlReadTitled(kXmlReadLatin1Declaration, kXmlReadWesternLatin1);

    const std::string highSurrogate = "\xED\xA0\xB4"; // U+D834
    const std::string lowSurrogate = "\xED\xB4\x9E";  // U+DD1E

    return {
        declares("declares-latin-1-hyphen", "latin-1"),
        declares("declares-iso_8859-1", "ISO_8859-1"),
        declares("declares-iso-8859-15", "ISO-8859-15"),
        declares("declares-windows-1252", "windows-1252"),
        declares("declares-us-ascii", "US-ASCII"),
        declares("latin1-bytes-declares-utf8", "UTF-8"),
        xmlReadLoads("latin1-bytes-no-declaration", kXmlReadAccident, xmlReadTitled("", kXmlReadWesternLatin1),
                     notConverted),

        // The declaration counts only when it is the first thing in the file.
        xmlReadLoads("latin1-after-newline", kXmlReadAccident, "\n" + declaredLatin1, notConverted),
        xmlReadLoads("latin1-after-utf8-bom", kXmlReadAccident, kXmlReadUtf8Mark + declaredLatin1, notConverted),

        // Each UTF-8 byte is taken for a Latin-1 character and converted to UTF-8 a second time.
        xmlReadLoads("utf8-text-declares-latin1", kXmlReadAccident,
                     xmlReadTitled(kXmlReadLatin1Declaration, kXmlReadUnicode),
                     {.title = "Caf\xC3\x83\xC2\xA9 \xC3\xA2\xC2\x99\xC2\xAA \xC3\xB0\xC2\x9D\xC2\x84\xC2\x9E"}),

        xmlReadTitleUnchanged("utf8-invalid", kXmlReadAccident,
                              "A\xFF\xFE\xC3"
                              "B"),

        // C0 AF is a slash written in two bytes instead of one, which UTF-8 does not allow.
        xmlReadTitleUnchanged("utf8-overlong", kXmlReadAccident,
                              "A\xC0\xAF"
                              "B"),

        // The second mark is taken for text before the root, which mx skips.
        xmlReadLoads("utf8-bom-twice", kXmlReadAccident, std::string(kXmlReadUtf8Mark) + kXmlReadUtf8Mark + utf8,
                     unicode),

        xmlReadLoads("utf16le-odd-length", kXmlReadAccident, kXmlReadUtf16LeMark + xmlReadUtf16Le(utf16) + "\x0A",
                     unicode),
        xmlReadLoads("utf16le-lone-high-surrogate", kXmlReadAccident,
                     kXmlReadUtf16LeMark +
                         xmlReadUtf16Le(xmlReadTitled(kXmlReadUtf16Declaration, "A" + highSurrogate + "B")),
                     {.title = "AB"}),
        xmlReadLoads("utf16le-lone-low-surrogate", kXmlReadAccident,
                     kXmlReadUtf16LeMark +
                         xmlReadUtf16Le(xmlReadTitled(kXmlReadUtf16Declaration, "A" + lowSurrogate + "B")),
                     {.title = "AB"}),
    };
}

// How the text of an element is found. Three rules explain these.
//
// The text is the element's first piece of text. A run of ordinary text and a CDATA section are separate
// pieces even when they touch, and a comment or a processing instruction ends a run.
//
// A run of nothing but spaces, tabs and line ends does not count as a piece. This looks at the text as it
// is written in the file, so a space written as &#32; does count. A CDATA section always counts.
//
// CR LF becomes LF, and so does a CR alone. A CR written as a reference stays a CR.
std::vector<XmlReadFixture> xmlReadTextFixtures()
{
    const auto empty = [](std::string name, std::string element) {
        return xmlReadLoads(std::move(name), kXmlReadContract,
                            xmlReadDocumentText({.titleElement = std::move(element)}), {.title = ""});
    };

    return {
        xmlReadTitle("cdata", kXmlReadContract, "<![CDATA[A < B & C ]]&gt; <x>]]>", "A < B & C ]]&gt; <x>"),
        xmlReadTitle("cdata-empty", kXmlReadContract, "<![CDATA[]]>", ""),
        xmlReadTitle("cdata-whitespace", kXmlReadContract, "<![CDATA[  ]]>", "  "),
        xmlReadTitle("cdata-references", kXmlReadContract, "<![CDATA[&amp;&#65;]]>", "&amp;&#65;"),
        xmlReadTitle("cdata-line-ends", kXmlReadContract, "<![CDATA[A\r\nB\rC]]>", "A\nB\nC"),
        xmlReadTitle("text-then-cdata", kXmlReadContract, "ab<![CDATA[cd]]>ef", "ab"),
        xmlReadTitle("cdata-then-text", kXmlReadContract, "<![CDATA[cd]]>ef", "cd"),
        xmlReadTitle("whitespace-then-cdata", kXmlReadContract, "  <![CDATA[cd]]>  ", "cd"),
        xmlReadTitle("split-by-comment", kXmlReadContract, "C<!--x-->D", "C"),
        xmlReadTitle("split-by-pi", kXmlReadContract, "C<?pi x?>D", "C"),
        xmlReadTitle("comment-then-text", kXmlReadContract, "<!--x-->D", "D"),
        xmlReadTitle("whitespace-comment-text", kXmlReadContract, " <!--x-->D", "D"),
        xmlReadTitle("comment-only", kXmlReadContract, "<!--x-->", ""),

        xmlReadTitle("crlf", kXmlReadContract, "A\r\nB", "A\nB"),
        xmlReadTitle("lone-cr", kXmlReadContract, "A\rB", "A\nB"),
        xmlReadTitle("cr-cr-lf", kXmlReadContract, "A\r\r\nB", "A\n\nB"),
        xmlReadTitle("lf-cr", kXmlReadContract, "A\n\rB", "A\n\nB"),
        xmlReadTitle("trailing-cr", kXmlReadContract, "A\r", "A\n"),
        xmlReadTitle("reference-cr", kXmlReadContract, "A&#13;B&#xD;&#10;C", "A\rB\r\nC"),

        xmlReadTitleUnchanged("tab", kXmlReadContract, "A\tB"),
        xmlReadTitle("whitespace-only", kXmlReadContract, "   ", ""),
        xmlReadTitle("whitespace-only-mixed", kXmlReadContract, "\n  \t\r\n", ""),
        xmlReadTitle("space-reference-only", kXmlReadContract, "&#32;", " "),
        xmlReadTitle("lf-reference-only", kXmlReadContract, "&#10;", "\n"),
        xmlReadTitleUnchanged("nbsp-only", kXmlReadContract, "\xC2\xA0"), // U+00A0, a no-break space
        xmlReadTitleUnchanged("outer-whitespace", kXmlReadContract, "  A  B  "),
        xmlReadTitleUnchanged("leading-newline", kXmlReadContract, "\n    A\n  "),
        xmlReadTitle("whitespace-around-reference", kXmlReadContract, "  &#65;  ", "  A  "),

        empty("empty-element", "<work-title/>"),
        empty("empty-pair", "<work-title></work-title>"),
        empty("self-close-space", "<work-title />"),

        // MusicXML does not mix text and child elements. These show that the first piece of text is found
        // wherever it is among the children.
        xmlReadTitle("child-in-text", kXmlReadAccident, "A<b>x</b>C", "A"),
        xmlReadTitle("text-after-child", kXmlReadAccident, "<b/>C", "C"),
        xmlReadTitle("whitespace-child-text", kXmlReadAccident, "  <b/>  C  ", "  C  "),
    };
}

// Characters written as references, such as &#233; or &amp;. What cannot be decoded is left as it is
// written.
std::vector<XmlReadFixture> xmlReadReferenceFixtures()
{
    const std::string accentAndNote = "\xC3\xA9\xE2\x99\xAA";
    const std::string clef = "\xF0\x9D\x84\x9E";

    return {
        xmlReadTitle("ref-decimal", kXmlReadContract, "&#233;&#9834;", accentAndNote),
        xmlReadTitle("ref-hex-lower", kXmlReadContract, "&#xe9;&#x266a;", accentAndNote),
        xmlReadTitle("ref-hex-upper", kXmlReadContract, "&#xE9;&#x266A;", accentAndNote),
        xmlReadTitle("ref-astral-hex", kXmlReadContract, "&#x1D11E;", clef),
        xmlReadTitle("ref-astral-decimal", kXmlReadContract, "&#119070;", clef),
        xmlReadTitle("ref-max", kXmlReadContract, "&#x10FFFF;", "\xF4\x8F\xBF\xBF"),
        xmlReadTitle("ref-leading-zeros", kXmlReadContract, "&#0000065;&#x00041;", "AA"),
        xmlReadTitle("ref-markup", kXmlReadContract, "A&#60;b&#62;&#38;", "A<b>&"),
        xmlReadTitle("ent-predefined", kXmlReadContract, "&lt;&gt;&amp;&apos;&quot;", "<>&'\""),
        xmlReadType("ent-predefined-attribute", kXmlReadContract, "&lt;&gt;&amp;&apos;&quot;", "<>&'\""),
        xmlReadTitleUnchanged("ent-unknown", kXmlReadContract, "A&nbsp;B&foo;C"),
        xmlReadTypeUnchanged("ent-unknown-attribute", kXmlReadContract, "A&nbsp;B"),
        xmlReadTitle("ent-decoded-once", kXmlReadContract, "&amp;amp;&amp;#65;", "&amp;&#65;"),
        xmlReadTitleUnchanged("raw-gt", kXmlReadContract, "A > B ]]> C"),
        xmlReadTitleUnchanged("raw-quotes", kXmlReadContract, "\"A\" 'B'"),

        xmlReadTitleUnchanged("ref-capital-x", kXmlReadAccident, "&#XE9;"),
        xmlReadTitleUnchanged("ref-empty-decimal", kXmlReadAccident, "A&#;B"),
        xmlReadTitleUnchanged("ref-empty-hex", kXmlReadAccident, "A&#x;B"),
        xmlReadTitleUnchanged("ref-no-semicolon", kXmlReadAccident, "A&#65 B"),
        xmlReadTitleUnchanged("ref-no-semicolon-hex", kXmlReadAccident, "A&#x41 B"),
        xmlReadTitleUnchanged("ref-bad-digit", kXmlReadAccident, "A&#6Z;B"),
        xmlReadTitleUnchanged("ref-bad-hex-digit", kXmlReadAccident, "A&#xZZ;B"),
        xmlReadTitleUnchanged("ref-unfinished", kXmlReadAccident, "A&#65"),
        xmlReadTitleUnchanged("ent-bare-ampersand", kXmlReadAccident, "A & B"),
        xmlReadTypeUnchanged("ent-bare-ampersand-attribute", kXmlReadAccident, "A & B"),
        xmlReadTitleUnchanged("ent-no-semicolon", kXmlReadAccident, "A &amp B &lt"),
        xmlReadTitleUnchanged("ent-uppercase", kXmlReadAccident, "&AMP;&LT;"),
        xmlReadTitle("ent-double-ampersand", kXmlReadAccident, "&&amp;", "&&"),
        xmlReadTitleUnchanged("ent-partial", kXmlReadAccident, "&a;&am;&ampx;&l;&g;&ap;&apo;&q;&quo;"),

        // This one decodes to a zero byte. mx takes the value as a C string, so it ends there.
        xmlReadTitle("ref-zero", kXmlReadAccident, "A&#0;B", "A"),
        xmlReadType("ref-zero-attribute", kXmlReadAccident, "A&#0;B", "A"),

        // XML does not allow these numbers, and they are not checked.
        xmlReadTitle("ref-control", kXmlReadAccident, "A&#1;&#x1F;B",
                     "A\x01\x1F"
                     "B"),
        xmlReadTitle("ref-noncharacter", kXmlReadAccident, "A&#xFFFE;&#xFFFF;B",
                     "A\xEF\xBF\xBE\xEF\xBF\xBF"
                     "B"),
        xmlReadTitle("ref-surrogate", kXmlReadAccident, "A&#xD800;B",
                     "A\xED\xA0\x80"
                     "B"),
        xmlReadTitle("ref-surrogate-pair", kXmlReadAccident, "A&#xD834;&#xDD1E;B",
                     "A\xED\xA0\xB4\xED\xB4\x9E"
                     "B"),
        xmlReadTitle("ref-above-max", kXmlReadAccident, "A&#x110000;B",
                     "A\xF4\x90\x80\x80"
                     "B"),

        // The number is too big for 32 bits and wraps around.
        xmlReadTitle("ref-huge", kXmlReadAccident, "A&#99999999999999999999;B",
                     "A\xF3\xBF\xBF\xBF"
                     "B"),
    };
}

// Attribute values. A tab, a line feed and a carriage return each become one space, and CR LF together
// becomes one space. Nothing is trimmed. Whitespace written as a reference is kept.
std::vector<XmlReadFixture> xmlReadAttributeFixtures()
{
    return {
        xmlReadTypeUnchanged("attr-outer-space", kXmlReadContract, "  a  b  "),
        xmlReadType("attr-tab-lf", kXmlReadContract, "a\tb\nc", "a b c"),
        xmlReadType("attr-crlf", kXmlReadContract, "a\r\nb", "a b"),
        xmlReadType("attr-lone-cr", kXmlReadContract, "a\rb", "a b"),
        xmlReadType("attr-reference-whitespace", kXmlReadContract, "a&#9;b&#10;c&#13;d&#32;e", "a\tb\nc\rd e"),
        xmlReadRights("attr-single-quoted", kXmlReadContract, "<rights type='a\"b'>R</rights>", "a\"b"),
        xmlReadTypeUnchanged("attr-apostrophe", kXmlReadContract, "a'b"),
        xmlReadTypeUnchanged("attr-raw-gt", kXmlReadContract, "a>b"),
        xmlReadTypeUnchanged("attr-empty", kXmlReadContract, ""),
        xmlReadRights("attr-spaces-around-equals", kXmlReadContract, "<rights type = \"a\">R</rights>", "a"),
        xmlReadRights("attr-newlines-in-tag", kXmlReadContract, "<rights\n\ttype=\"a\"\n>R</rights>", "a"),
        xmlReadTypeUnchanged("attr-non-ascii", kXmlReadContract, "Caf\xC3\xA9 \xF0\x9D\x84\x9E"),
        xmlReadRights("attr-end-tag-space", kXmlReadContract, "<rights type=\"a\" >R</rights >", "a"),

        xmlReadTypeUnchanged("attr-raw-lt", kXmlReadAccident, "a<b"),
        xmlReadRights("attr-duplicate", kXmlReadAccident, "<rights type=\"a\" type=\"b\">R</rights>", "b"),
    };
}

// What can stand before, after and just inside the root element. mx skips all of it, so these read the
// same as the plain document.
std::vector<XmlReadFixture> xmlReadAroundRootFixtures()
{
    const auto declaration = [](std::string name, XmlReadClass kind, std::string text) {
        return xmlReadLoads(std::move(name), kind, xmlReadDocumentText({.declaration = std::move(text)}));
    };
    const auto before = [](std::string name, XmlReadClass kind, std::string text) {
        return xmlReadLoads(std::move(name), kind, xmlReadDocumentText({.beforeRoot = std::move(text)}));
    };
    const auto inside = [](std::string name, XmlReadClass kind, std::string text) {
        return xmlReadLoads(std::move(name), kind, xmlReadDocumentText({.insideRoot = std::move(text)}));
    };
    const auto after = [](std::string name, XmlReadClass kind, std::string text) {
        return xmlReadLoads(std::move(name), kind, xmlReadDocumentText({.afterRoot = std::move(text)}));
    };

    // The entity foo is declared here, but mx does not read declarations, so &foo; stays as it is.
    const std::string internalSubset = "<!DOCTYPE score-partwise [\n"
                                       "  <!ENTITY foo \"bar\">\n"
                                       "  <!ELEMENT x (#PCDATA)>\n"
                                       "  <!-- c > ] -->\n"
                                       "  <?pi ]> ?>\n"
                                       "]>\n";
    const std::string subsetAfterPublic =
        "<!DOCTYPE score-partwise PUBLIC \"-//Recordare//DTD MusicXML 3.0 Partwise//EN\" "
        "\"http://www.musicxml.org/dtds/partwise.dtd\" "
        "[ <!ENTITY % x SYSTEM \"y\"> <!ATTLIST a b CDATA \"q>]\"> ]>\n";

    return {
        before("doctype-public", kXmlReadContract, kXmlReadDoctype),
        xmlReadLoads(
            "doctype-internal-subset", kXmlReadContract,
            xmlReadDocumentText({.beforeRoot = internalSubset, .titleElement = "<work-title>A&foo;B</work-title>"}),
            {.title = "A&foo;B"}),
        before("doctype-subset-after-public", kXmlReadContract, subsetAfterPublic),
        before("doctype-gt-in-quotes", kXmlReadContract, "<!DOCTYPE score-partwise SYSTEM \"a>b\">\n"),
        before("doctype-other-name", kXmlReadContract, "<!DOCTYPE html>\n"),

        before("comment-before-root", kXmlReadContract, "<!-- c -->\n"),
        after("comment-after-root", kXmlReadContract, "\n<!-- c -->\n"),
        inside("comment-inside-root", kXmlReadContract, "<!-- c -->"),
        inside("comment-double-dash", kXmlReadContract, "<!-- a -- b -->"),
        inside("comment-three-dashes", kXmlReadContract, "<!-- a --->"),
        inside("comment-markup", kXmlReadContract, "<!-- <work> & </nope> ]]> -->"),
        inside("comment-empty", kXmlReadContract, "<!---->"),

        before("pi-before-root", kXmlReadContract, "<?xml-stylesheet type=\"text/xsl\" href=\"x.xsl\"?>\n"),
        inside("pi-inside-root", kXmlReadContract, "<?foo bar?>"),
        after("pi-after-root", kXmlReadContract, "<?foo bar?>"),
        inside("pi-no-content", kXmlReadContract, "<?foo?>"),
        inside("pi-gt", kXmlReadContract, "<?foo a > b ?>"),

        declaration("declaration-none", kXmlReadContract, ""),
        declaration("declaration-standalone", kXmlReadContract,
                    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"no\"?>\n"),
        declaration("declaration-single-quotes", kXmlReadContract, "<?xml version='1.0' encoding='UTF-8'?>\n"),
        declaration("declaration-1.1", kXmlReadContract, "<?xml version=\"1.1\"?>\n"),
        declaration("declaration-no-newline", kXmlReadContract, "<?xml version=\"1.0\"?>"),
        declaration("crlf-after-declaration", kXmlReadContract, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\r\n"),

        after("whitespace-after-root", kXmlReadContract, "\n\n  \n"),
        xmlReadLoads("namespace-on-root", kXmlReadContract,
                     xmlReadDocumentText({.rootAttributes = " xmlns:xlink=\"http://www.w3.org/1999/xlink\""})),

        // None of these are well-formed. Outside the root, text is ignored and markup is not checked for
        // whether it belongs there.
        declaration("declaration-leading-whitespace", kXmlReadAccident, " \n"s + kXmlReadUtf8Declaration),
        declaration("comment-before-declaration", kXmlReadAccident, "<!-- c -->"s + kXmlReadUtf8Declaration),
        declaration("declaration-twice", kXmlReadAccident, kXmlReadUtf8Declaration + ""s + kXmlReadUtf8Declaration),
        declaration("declaration-uppercase", kXmlReadAccident, "<?XML version=\"1.0\"?>\n"),
        inside("declaration-inside-root", kXmlReadAccident, "<?xml version=\"1.0\"?>"),
        after("declaration-after-root", kXmlReadAccident, "<?xml version=\"1.0\"?>"),
        before("doctype-twice", kXmlReadAccident, kXmlReadDoctype + ""s + kXmlReadDoctype),
        after("doctype-after-root", kXmlReadAccident, kXmlReadDoctype),
        before("text-before-root", kXmlReadAccident, "junk"),
        after("text-after-root", kXmlReadAccident, "junk"),
        before("cdata-before-root", kXmlReadAccident, "<![CDATA[x]]>"),
        after("second-root", kXmlReadAccident, "<score-partwise/>"),

        // Reading stops at the zero byte.
        after("nul-after-root", kXmlReadAccident, "\0junk"s),

        XmlReadFixture{"other-element-first", kXmlReadAccident, xmlReadDocumentText({.beforeRoot = "<other/>"}),
                       XmlReadDocumentError{"/", "unknown root element <other>"}},

        // What is left of the plain document for a stream that has already been read ten bytes in. The
        // rest of the declaration is ignored as text.
        xmlReadLoads("stream-not-at-start", kXmlReadAccident, xmlReadDocumentText({}).substr(10)),
    };
}

// Broken XML. These are complete inputs and are kept short so that the offsets can be counted by eye. The
// first byte is at offset 0.
std::vector<XmlReadFixture> xmlReadMalformedFixtures()
{
    constexpr XmlReadClass contract = kXmlReadContract;

    return {
        // There is no root element. The offset is the size of the input.
        xmlReadFails("empty", contract, "", 0, kXmlReadNoRoot),
        xmlReadFails("input-whitespace-only", contract, " \n", 2, kXmlReadNoRoot),
        xmlReadFails("bom-only", contract, kXmlReadUtf8Mark, 3, kXmlReadNoRoot),
        xmlReadFails("declaration-only", contract, "<?xml version=\"1.0\"?>", 21, kXmlReadNoRoot),
        xmlReadFails("input-comment-only", contract, "<!-- c -->", 10, kXmlReadNoRoot),
        xmlReadFails("doctype-only", contract, "<!DOCTYPE a>", 12, kXmlReadNoRoot),
        xmlReadFails("text-only", contract, "hello", 5, kXmlReadNoRoot),
        xmlReadFails("zip", contract, "PK\x03\x04\x14\0\0\0\x08\0"s, 10, kXmlReadNoRoot),

        // Start and end tags that do not pair up.
        xmlReadFails("unclosed-root", contract, "<a>", 2, kXmlReadMismatch),
        xmlReadFails("mismatch", contract, "<a><b>x</c></a>", 9, kXmlReadMismatch),
        xmlReadFails("crossed", contract, "<a><b>x</a></b>", 9, kXmlReadMismatch),
        xmlReadFails("end-longer", contract, "<a><b>x</bb></a>", 9, kXmlReadMismatch),
        xmlReadFails("end-shorter", contract, "<a><bb>x</b></a>", 10, kXmlReadMismatch),
        xmlReadFails("extra-end", contract, "<a></a></a>", 9, kXmlReadMismatch),
        xmlReadFails("end-first", contract, "</a>", 2, kXmlReadMismatch),
        xmlReadFails("unclosed-inner", contract, "<a><b></a>", 8, kXmlReadMismatch),

        // A < that does not start anything.
        xmlReadFails("lt-only", contract, "<", 0, kXmlReadBadTag),
        xmlReadFails("lt-after-root", contract, "<a/><", 4, kXmlReadBadTag),
        xmlReadFails("lt-in-text", contract, "<a>x < y</a>", 6, kXmlReadBadTag),
        xmlReadFails("lt-space", contract, "<a>< b/></a>", 4, kXmlReadBadTag),
        xmlReadFails("digit-name", contract, "<a><1/></a>", 4, kXmlReadBadTag),
        xmlReadFails("bang", contract, "<a><!FOO></a>", 5, kXmlReadBadTag),

        // Start tags and their attributes.
        xmlReadFails("attr-unquoted", contract, "<a b=c/>", 5, kXmlReadBadAttribute),
        xmlReadFails("attr-no-value", contract, "<a b/>", 5, kXmlReadBadAttribute),
        xmlReadFails("attr-unterminated", contract, "<a b=\"c/>", 6, kXmlReadBadAttribute),
        xmlReadFails("attr-quote-mismatch", contract, "<a b=\"c'/>", 6, kXmlReadBadAttribute),
        xmlReadFails("attr-no-space", contract, "<a b=\"1\"c=\"2\"/>", 8, kXmlReadBadAttribute),
        xmlReadFails("tag-junk", contract, "<a b=\"c\" / >", 10, kXmlReadBadStart),
        xmlReadFails("self-close-junk", contract, "<a/ >", 3, kXmlReadBadStart),
        xmlReadFails("comment-in-tag", contract, "<a <!-- c --> b=\"c\"/>", 3, kXmlReadBadStart),

        // Comments, CDATA sections, processing instructions and DOCTYPEs.
        xmlReadFails("comment-unterminated", contract, "<a><!-- c </a>", 13, kXmlReadBadComment),
        xmlReadFails("comment-short", contract, "<a><!- c --></a>", 6, kXmlReadBadComment),
        xmlReadFails("cdata-unterminated", contract, "<a><![CDATA[x</a>", 12, kXmlReadBadCdata),
        xmlReadFails("cdata-lowercase", contract, "<a><![cdata[x]]></a>", 6, kXmlReadBadCdata),
        xmlReadFails("pi-unterminated", contract, "<a><?p q</a>", 11, kXmlReadBadInstruction),
        xmlReadFails("pi-no-target", contract, "<a><? ?></a>", 5, kXmlReadBadInstruction),
        xmlReadFails("declaration-unterminated", contract, "<?xml version=\"1.0\"", 18, kXmlReadBadInstruction),
        xmlReadFails("doctype-unterminated", contract, "<!DOCTYPE a [ <!ENTITY b \"c\"> <a/>", 30, kXmlReadBadDoctype),
        xmlReadFails("doctype-quote", contract, "<!DOCTYPE a SYSTEM \"x><a/>", 25, kXmlReadBadDoctype),
        xmlReadFails("doctype-in-element", contract, "<a><!DOCTYPE a></a>", 3, kXmlReadBadDoctype),
        xmlReadFails("doctype-lowercase", contract, "<!doctype a><a/>", 2, kXmlReadBadTag),

        // End tags.
        xmlReadFails("end-junk", contract, "<a></a x>", 7, kXmlReadBadEnd),
        xmlReadFails("end-no-gt", contract, "<a></a", 5, kXmlReadBadEnd),
        xmlReadFails("end-empty", contract, "<a></", 4, kXmlReadMismatch),

        // Input that stops too early. cut-attr-name reports an offset one past the end of the input.
        xmlReadFails("cut-name", contract, "<a", 1, kXmlReadBadStart),
        xmlReadFails("cut-self-close", contract, "<a/", 2, kXmlReadBadStart),
        xmlReadFails("cut-attr-name", contract, "<a b", 5, kXmlReadBadAttribute),
        xmlReadFails("cut-attr-equals", contract, "<a b=", 4, kXmlReadBadAttribute),
        xmlReadFails("cut-attr-value", contract, "<a b=\"c", 6, kXmlReadBadAttribute),
        xmlReadFails("cut-text", contract, "<a><b>text", 9, kXmlReadMismatch),
        xmlReadFails("cut-entity", contract, "<a>x&am", 6, kXmlReadMismatch),
        xmlReadFails("cut-after-open", contract, "<a><b>", 5, kXmlReadMismatch),
        xmlReadFails("cut-end-name", contract, "<a><b></b", 8, kXmlReadBadEnd),

        // A zero byte ends the input as if the file stopped there.
        xmlReadFails("nul-in-text", contract, "<a>x\0y</a>"s, 4, kXmlReadMismatch),
    };
}

// Broken XML where the encoding has an effect on the result. Offsets count bytes after the conversion to
// UTF-8. A byte-order mark is converted with the text, and counts as the three bytes it has in UTF-8.
std::vector<XmlReadFixture> xmlReadMalformedEncodingFixtures()
{
    const std::string mismatch = "<a>\xC3\xA9</b>";
    const std::string declaration = "<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?>";

    return {
        xmlReadFails("utf8-bom-mismatch", kXmlReadContract, kXmlReadUtf8Mark + "<a></b>"s, 8, kXmlReadMismatch),
        xmlReadFails("utf16le-bom-mismatch", kXmlReadContract, kXmlReadUtf16LeMark + xmlReadUtf16Le(mismatch), 10,
                     kXmlReadMismatch),
        xmlReadFails("utf16be-nobom-mismatch", kXmlReadContract, xmlReadUtf16Be(mismatch), 7, kXmlReadMismatch),
        xmlReadFails("utf32le-bom-mismatch", kXmlReadContract, "\xFF\xFE\0\0"s + xmlReadUtf32Le(mismatch), 10,
                     kXmlReadMismatch),

        // The b of the end tag is byte 49 of the file. The accented e before it grows from one byte to two.
        xmlReadFails("latin1-mismatch", kXmlReadContract, declaration + xmlReadLatin1(mismatch), 50, kXmlReadMismatch),

        // Too short for the mark to be looked at, so these two bytes are text without a root.
        xmlReadFails("utf16-bom-only", kXmlReadAccident, kXmlReadUtf16LeMark, 2, kXmlReadNoRoot),

        // Without a mark, UTF-16 is recognized only when < comes first. This is read as UTF-8 and the second
        // byte is a zero, which ends it.
        xmlReadFails("utf16le-leading-newline", kXmlReadAccident, xmlReadUtf16Le("\n<a/>"), 10, kXmlReadNoRoot),
        xmlReadFails("utf16le-cut-odd", kXmlReadAccident, kXmlReadUtf16LeMark + xmlReadUtf16Le("<a>") + "<", 5,
                     kXmlReadMismatch),

        // There is an unknown element before the mismatched tag. The syntax error is the one reported,
        // because the whole input is parsed as XML before mx looks at any element. A reader that does both
        // at once would report the unknown element.
        xmlReadFails("schema-error-then-syntax-error", kXmlReadAccident,
                     "<score-partwise version=\"3.0\"><bogus/><part-list></wrong></score-partwise>", 51,
                     kXmlReadMismatch),

        // Latin-1 text that is all ASCII does not need converting, so a file or a stream is parsed in place
        // and its last character is overwritten with a zero. The a is lost, and the message is about the <.
        // The same bytes given to the XML library as a string in memory are copied first and give "Error
        // parsing start element tag".
        xmlReadFails("latin1-ascii-cut", kXmlReadAccident, declaration + "<a", 44, kXmlReadBadTag),
    };
}

const std::vector<XmlReadFixture> &xmlReadFixtures()
{
    static const std::vector<XmlReadFixture> fixtures = [] {
        std::vector<XmlReadFixture> all;
        for (auto &&group : {xmlReadEncodingFixtures(), xmlReadMislabeledFixtures(), xmlReadTextFixtures(),
                             xmlReadReferenceFixtures(), xmlReadAttributeFixtures(), xmlReadAroundRootFixtures(),
                             xmlReadMalformedFixtures(), xmlReadMalformedEncodingFixtures()})
        {
            all.insert(all.end(), group.begin(), group.end());
        }
        return all;
    }();
    return fixtures;
}

} // namespace mxtest
