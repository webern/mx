// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// TextReader goes through the text of a document by itself, and mx's copy of pugixml builds a tree of it.
// They have to find the same document, or the same error at the same place, because which one a build uses
// must not change what mx reads. These tests give both the same bytes and compare the results.
//
// pugixml's answer is the one of load_buffer. For a malformed document that declares Latin-1 but has only
// ASCII in it, such as <?xml version='1.0' encoding='latin1'?><a, its load_file and load(stream) can report
// another error or another offset. TextReader does not care where the bytes come from.
//
// They name the reader, so they check the same thing whichever XML backend the build selected.
// XmlReaderCases.h and ReadFixtures.cpp have the expected result of many documents written out.

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/xml/text/TextReader.h"
#include "mxpugi/mxpugi.hpp"
#include "mxtest/api/WriteBytes.h"
#include "mxtest/core/XmlReaderCases.h"
#include "mxtest/file/Path.h"
#include "mxtest/xmlread/ReadFixtures.h"

#include <array>
#include <cstddef>
#include <fstream>
#include <istream>
#include <iterator>
#include <random>
#include <sstream>
#include <stdexcept>
#include <streambuf>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using mx::xml::AttributeView;
using mx::xml::ParseStatus;
using mx::xml::TextReader;

// What a document has in it, one thing on each line: the start of an element, its attributes, its text if
// there is any, and its end. The strings come from a reader or a tree and are not copied before `toString` is
// called. That is after the whole document was read, so a string that the reader changed later is noticed.
class XmlReaderParityLog
{
  public:
    void start(std::string_view name)
    {
        m_lines.push_back({"start ", name, {}});
    }

    void attribute(std::string_view name, std::string_view value)
    {
        m_lines.push_back({"attribute ", name, value});
    }

    void text(std::string_view text)
    {
        if (!text.empty())
        {
            m_lines.push_back({"text ", text, {}});
        }
    }

    void end()
    {
        m_lines.push_back({"end", {}, {}});
    }

    std::string toString() const
    {
        std::string out;
        for (const Line &line : m_lines)
        {
            out.append(line.kind).append(line.first);
            if (!line.second.empty())
            {
                out.append("=").append(line.second);
            }
            out += '\n';
        }
        return out;
    }

  private:
    struct Line
    {
        std::string_view kind;
        std::string_view first;
        std::string_view second;
    };

    std::vector<Line> m_lines;
};

std::string xmlReaderParityError(std::string_view description, std::ptrdiff_t offset)
{
    return "error: " + std::string{description} + " at " + std::to_string(offset);
}

// The reason why reading stopped, or nothing when it did not.
std::string xmlReaderParityError(const TextReader &reader)
{
    if (reader.error())
    {
        return {};
    }
    CHECK(reader.error().status == ParseStatus::malformed);
    return xmlReaderParityError(reader.error().description, reader.error().offset);
}

void xmlReaderParityWalkTree(mxpugi::xml_node parent, XmlReaderParityLog &log)
{
    for (const mxpugi::xml_node node : parent.children())
    {
        if (node.type() == mxpugi::node_element)
        {
            log.start(node.name());
            for (const mxpugi::xml_attribute attribute : node.attributes())
            {
                log.attribute(attribute.name(), attribute.value());
            }
            log.text(node.text().get());
            xmlReaderParityWalkTree(node, log);
            log.end();
        }
    }
}

// Asks every element for everything. An element with children is asked for its text too, so the reader has
// to look for it after them and then come back.
void xmlReaderParityWalk(TextReader &reader, XmlReaderParityLog &log)
{
    for (; reader.atElement(); reader.next())
    {
        log.start(reader.name());
        for (const AttributeView &attribute : reader.attributes())
        {
            log.attribute(attribute.name, attribute.value);
        }
        log.text(reader.text());
        reader.descend();
        xmlReaderParityWalk(reader, log);
        reader.ascend();
        log.end();
    }
}

// What is in the document, or the error, after the reader was opened.
std::string xmlReaderParityReadAll(TextReader &reader)
{
    XmlReaderParityLog log;
    xmlReaderParityWalk(reader, log);
    const std::string error = xmlReaderParityError(reader);
    return error.empty() ? log.toString() : error;
}

// Goes through the document in a way that depends on `random`: it leaves out some elements and some texts.
// Uses % instead of the standard distributions, which give other numbers on other platforms.
void xmlReaderParityWalkRandomly(TextReader &reader, std::mt19937 &random)
{
    for (; reader.atElement(); reader.next())
    {
        const auto choice = random() % 8;
        if (choice & 1)
        {
            reader.text();
        }
        if (choice & 2)
        {
            reader.descend();
            if ((choice & 4) && reader.atElement())
            {
                reader.next();
            }
            xmlReaderParityWalkRandomly(reader, random);
            reader.ascend();
        }
    }
}

// Compares TextReader with pugixml. Whichever way a caller goes through the document, it has to get the
// same error.
void xmlReaderParityCheck(std::string_view bytes)
{
    CAPTURE(writeBytesVisible(bytes.substr(0, 4000)));
    std::string expected;
    std::string expectedError;
    mxpugi::xml_document tree;
    const mxpugi::xml_parse_result result =
        tree.load_buffer(bytes.data(), bytes.size(), mxpugi::parse_default | mxpugi::parse_doctype);
    if (result)
    {
        XmlReaderParityLog log;
        xmlReaderParityWalkTree(tree, log);
        expected = log.toString();
    }
    else
    {
        expectedError = xmlReaderParityError(result.description(), result.offset);
        expected = expectedError;
    }

    TextReader full;
    full.openString(bytes);
    CHECK_BYTES(expected, xmlReaderParityReadAll(full));

    TextReader skipping;
    skipping.openString(bytes);
    while (skipping.atElement())
    {
        skipping.next();
    }
    CHECK_BYTES(expectedError, xmlReaderParityError(skipping));

    for (unsigned seed = 0; seed < 2; ++seed)
    {
        CAPTURE(seed);
        std::mt19937 random{seed};
        TextReader mixed;
        mixed.openString(bytes);
        xmlReaderParityWalkRandomly(mixed, random);
        CHECK_BYTES(expectedError, xmlReaderParityError(mixed));
    }
}

// A document with every construct that the reader knows, and most of their odd forms.
constexpr std::string_view kXmlReaderParityEverything =
    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"no\"?>\r\n"
    "<!DOCTYPE score-partwise PUBLIC \"-//Recordare//DTD MusicXML 4.0 Partwise//EN\" 'partwise.dtd' [\n"
    "  <!ENTITY foo \"bar>baz\">\n"
    "  <!-- c > -->\n"
    "  <?pi x > ?>\n"
    "  <![IGNORE[ <![INCLUDE[ x ]]> ]]>\n"
    "  <!ELEMENT a (b)>\n"
    "]>\n"
    "<!-- top comment -->\n"
    "<?top pi?>\n"
    "<score-partwise version=\"4.0\" xmlns:xlink = 'http://www.w3.org/1999/xlink'>\r\n"
    "  <work><work-title>A &amp; B &lt;&gt; &quot;q&quot; &apos;a&apos; &#233; &#x1D11E; &unknown; &#; &#x; "
    "&amp</work-title></work>\n"
    "  <a x=\"1\"\ty = \"t\tab\r\nnl\rcr &lt;&#10;\"  z='it\"s'/>\n"
    "  <b>  <!--c--> text <!--d--> more</b>\n"
    "  <c><![CDATA[ raw <&>\r\n ]] ]]>tail</c>\n"
    "  <d>  <![CDATA[]]>x</d>\n"
    "  <e>line1\r\nline2\rline3</e>\n"
    "  <f><g/>after<h></h>  </f>\n"
    "  <i><?pi in?>t</i>\n"
    "  <empty></empty><ws>   </ws><self />\n"
    "  <j a=\"1\" b=\"2\">x<k/>y<![CDATA[z]]></j>\n"
    "</score-partwise >\n"
    "<!-- trailing -->\n";

// Text in all kinds of places after a child element, where the reader has to look ahead to find it.
constexpr std::string_view kXmlReaderParityLateText = "<r>\n"
                                                      " <a><b/>late &lt;x&gt; &amp;&#0;z</a>\n"
                                                      " <c><d>in</d><!--c--> <![CDATA[cd <&>\r\n]]>tail<e/></c>\n"
                                                      " <f><g><h/>deep &lt;1</g>  after-g &lt;2 <i/> more</f>\n"
                                                      " <j> <k/> <l/> </j>\n"
                                                      " <m><n/><?pi?><o>x</o>\r\n t&#13;\r\n</m>\n"
                                                      " <p><q><s><t/>3</s>2</q>1</p>\n"
                                                      " <u><v/><![CDATA[]]>w</u><x><y/>&lt;</x><z><z1/>t&lt;</z>\n"
                                                      "</r>\n";

// A document in each encoding. The Latin-1 one has a byte above 127, since otherwise it would be UTF-8.
std::vector<std::string> xmlReaderParityEncodings(std::string_view utf8)
{
    using namespace std::string_literals;
    using enum mxtest::XmlReadEncoding;
    return {
        std::string{utf8},
        "\xEF\xBB\xBF" + std::string{utf8},
        "\xFF\xFE" + mxtest::xmlReadEncode(utf16LittleEndian, utf8),
        mxtest::xmlReadEncode(utf16BigEndian, utf8),
        mxtest::xmlReadEncode(utf32LittleEndian, utf8),
        "\0\0\xFE\xFF"s + mxtest::xmlReadEncode(utf32BigEndian, utf8),
        "<?xml version='1.0' encoding='latin1'?><!--\xE9-->" + std::string{utf8.substr(utf8.find("?>") + 2)},
    };
}

// Changes up to three places in the bytes. Most of the characters that it puts in mean something in XML.
std::string xmlReaderParityDamage(std::string bytes, std::mt19937 &random)
{
    using namespace std::string_view_literals;
    constexpr auto characters = "<>/&;\"'= \t\r\n!?-[]#xA0\0\x80\xFF"sv;
    const auto below = [&random](std::size_t limit) { return static_cast<std::size_t>(random()) % limit; };
    for (std::size_t edits = 1 + below(3); edits > 0 && !bytes.empty(); --edits)
    {
        const std::size_t position = below(bytes.size());
        const char character = characters[below(characters.size())];
        switch (below(4))
        {
        case 0:
            bytes[position] = character;
            break;
        case 1:
            bytes.erase(position, 1 + below(4));
            break;
        case 2:
            bytes.insert(position, 1, character);
            break;
        default:
            bytes.insert(position, std::string{bytes, below(bytes.size()), 1 + below(12)});
        }
    }
    return bytes;
}

// Every beginning of the document, and then the document with random damage.
void xmlReaderParityCheckDamaged(std::string_view document, int damagedDocuments)
{
    for (std::size_t size = 0; size <= document.size(); ++size)
    {
        xmlReaderParityCheck(document.substr(0, size));
    }
    std::mt19937 random{1};
    for (int i = 0; i < damagedDocuments; ++i)
    {
        xmlReaderParityCheck(xmlReaderParityDamage(std::string{document}, random));
    }
}

TEST(shortDocuments, XmlReaderParity)
{
    using namespace std::string_literals;
    for (const std::string &bytes : {
             // Cut off in every place.
             ""s,
             " "s,
             "x"s,
             "<"s,
             "<a"s,
             "<a "s,
             "<a b"s,
             "<a b "s,
             "<a b="s,
             "<a b= "s,
             "<a b=\""s,
             "<a b=\"c"s,
             "<a b='&"s,
             "<a b=\"c\""s,
             "<a/"s,
             "<a /"s,
             "<a>"s,
             "<a><"s,
             "<a> <"s,
             "<a>x"s,
             "<a>x<"s,
             "<a>&"s,
             "<a>&#"s,
             "<a>&#x"s,
             "<a>&am"s,
             "<a></"s,
             "<a></a"s,
             "<a></a "s,
             "<a/><"s,
             "<a/> <"s,
             "<a/>x<"s,
             "<a></a><b"s,
             "<!"s,
             "<!-"s,
             "<!--"s,
             "<!-->"s,
             "<!--->"s,
             "<?"s,
             "<?x?"s,
             "<a><![CDATA[x]]"s,
             "<a><b/><![CDATA[x]]"s,
             "<a><![CDATA[x]]><"s,
             "<a><b/><![CDATA[x]]><"s,
             "<a><b/>x<"s,
             "<a/><![CDATA[top"s,
             "<!DOCTYPE"s,
             "<!DOCTYPE a [ <!ENTITY e \"x\"> "s,
             "<!DOCTYPE a 'b"s,
             "<!DOCTYPE a [<!--"s,
             "<!DOCTYPE a [<![x"s,

             // Tags that are wrong, or look wrong.
             "<1/>"s,
             "<a$>"s,
             "<a $>"s,
             "<a b/>"s,
             "<a b=c/>"s,
             "<a b=\"c\"d=\"e\"/>"s,
             "<a b=\"c\"/d>"s,
             "<a/ >"s,
             "<a></a >"s,
             "<a></a x>"s,
             "<a></b>"s,
             "<a></ab>"s,
             "<ab></a>"s,
             "<ab></abc>"s,
             "</a>"s,
             "<a/></a>"s,
             "<a/><b>"s,
             "<a><b></a></b>"s,
             "<!x><a/>"s,
             "<a><!x></a>"s,
             "<a><!- x -->"s,
             "<a><!-- x --"s,
             "<a><![CDAT[x]]>"s,
             "<a><?pi"s,
             "<a><? x?></a>"s,

             // What comes before, between and after elements.
             "<a/><b/>"s,
             "<a/>junk"s,
             "junk<a/>"s,
             "<a><b>t</b></a>trailing"s,
             "<![CDATA[top]]><a/>"s,
             "<a/><!--t--><?p q?>\n"s,
             "<?xml version=\"1.0\"?>"s,
             "<!-- only -->"s,
             "<?xml?><a/>"s,
             "<a><?xml version=\"1.0\"?></a>"s,
             "<a><!DOCTYPE b></a>"s,
             "<a/><!DOCTYPE b>"s,
             "<!DOCTYPE a><!DOCTYPE b><a/>"s,
             "<!DOCTYPE a [<b>]><a/>"s,
             "<!DOCTYPE a [<!-x>]><a/>"s,
             "\xEF\xBB\xBF<a/>"s,
             "\xEF\xBB\xBF"s,
             "\xEF\xBB"s,

             // Latin-1, with each kind of white space in the declaration.
             "<?xml encoding='latin1'?><a>\xE9</a>"s,
             "<?xml\tencoding='latin1'?><a>\xE9</a>"s,
             "<?xml\nencoding\t=\r'latin1'?><a>\xE9</a>"s,
             "<?xml\rencoding\n=\t'latin1'?><a>\xE9</a>"s,

             // A zero ends the document.
             "<a>x\0y</a>"s,
             "<a/>\0<b>"s,
             "\0<a/>"s,
             "<a b\0/>"s,
             "<a>\0"s,

             // References. A zero from one ends the value, but not the document.
             "<a>&#0;x</a>"s,
             "<a>x&amp;&#0;y&amp;z</a>"s,
             "<a b=\"x&#0;y\" c=\"&#x0;\"/>"s,
             "<a>&#4294967296;x&#4294967361;</a>"s,
             "<a>&#x110000;&#xD800;&#xFFFFFFFFF;</a>"s,
             "<a>&#x7F;&#x80;&#x7FF;&#x800;&#xFFFF;&#x10000;&#x10ffff;</a>"s,
             "<a>&lt &amp;amp; &#65 &#x41; &#X41; &AMP; &#; &#x; &#xG; &#1a; &;&&amp;</a>"s,
             "<a>&amp&lt;&gt&quo;&apos&apo;</a>"s,

             // Attributes.
             "<a b='1' b='2'/>"s,
             "<a b = '1'\n\tc\r=\r\n\"2\"/>"s,
             "<a b='x\ny\r\nz\rw\tv &#10;&#13;&#9;\r\n'/>"s,
             "<a b='<>\"' c=\"'\" d=''/>"s,
             "<a:b xmlns:a='u' a:c='d'/>"s,
             "<\xC3\xA9l\xC3\xA9ment \xC3\xA0=\"1\"/>"s,
             "<a.b-c_d:e1 \xFF='\xFE'/>"s,

             // Text.
             "<a>\r\n</a>"s,
             "<a>x\r\ny\rz\n\r</a>"s,
             "<a>x\r</a>"s,
             "<a xml:space='preserve'>   </a>"s,
             "<a>x]]>y>z</a>"s,
             "<a>  <b/>  t  </a>"s,
             "<a> t <b/> u </a>"s,
             "<a><![CDATA[]]>t</a>"s,
             "<a> <![CDATA[ c\r\n\r]]]> t</a>"s,
             "<a>t<![CDATA[c]]></a>"s,
             "<a><!--c-->t<!--d-->u</a>"s,
         })
    {
        xmlReaderParityCheck(bytes);
    }
}

T_END

TEST(readFixtures, XmlReaderParity)
{
    for (const mxtest::XmlReadFixture &fixture : mxtest::xmlReadFixtures())
    {
        CAPTURE(fixture.name);
        xmlReaderParityCheck(fixture.bytes);
    }
}

T_END

TEST(damagedDocuments, XmlReaderParity)
{
    xmlReaderParityCheckDamaged(kXmlReaderParityEverything, 2000);
    xmlReaderParityCheckDamaged(kXmlReaderParityLateText, 2000);
}

T_END

TEST(damagedEncodings, XmlReaderParity)
{
    // Characters of two, three and four bytes in UTF-8. In UTF-16 the last one is a surrogate pair, which the
    // damage splits.
    constexpr std::string_view small = "<?xml version='1.0'?>\n<a b='\xC3\xA9'>\xE2\x99\xAA&amp;\xF0\x9D\x84\x9E</a>";
    for (const std::string &document : xmlReaderParityEncodings(small))
    {
        xmlReaderParityCheckDamaged(document, 300);
    }
    for (const std::string &document : xmlReaderParityEncodings(kXmlReaderParityEverything))
    {
        xmlReaderParityCheck(document);
    }
}

T_END

// In UTF-16 a character above U+FFFF is a pair of surrogates. These are two units with the numbers at the
// edges of the ranges that the halves of a pair have, so only a few of the combinations are pairs.
TEST(surrogates, XmlReaderParity)
{
    constexpr std::array units{0xD7FF, 0xD800, 0xDBFF, 0xDC00, 0xDFFF, 0xE000};
    const auto encode = [](std::string_view ascii) {
        return mxtest::xmlReadEncode(mxtest::XmlReadEncoding::utf16BigEndian, ascii);
    };
    for (const int first : units)
    {
        for (const int second : units)
        {
            std::string bytes = encode("<a>");
            for (const int unit : {first, second})
            {
                bytes += static_cast<char>(unit >> 8);
                bytes += static_cast<char>(unit & 0xFF);
            }
            bytes += encode("</a>");
            xmlReaderParityCheck(bytes);
        }
    }
}

T_END

// Real files. Reading all of data/ takes too long for every test run, and the other tests have each
// construct. Together these files have most of the kinds of syntax that occur in data/.
TEST(corpusFiles, XmlReaderParity)
{
    for (const char *file : {
             "cuthbertsuite/46h-Barline-Fermata.musicxml",
             // Tabs, and a space in empty elements: <a />.
             "foundsuite/Yeah.xml",
             // Carriage returns, and a DOCTYPE with only a name.
             "generalxml/fake.xml",
             // Starts with a byte-order mark in UTF-8.
             "ksuite/k006b_Clefs_sign_F_ln_4_oct_0_Bass.xml",
             // Declares Latin-1, but holds only ASCII.
             "lysuite/ly43a_PianoStaff.xml",
             // A carriage return in text, written as &#xd;.
             "lysuite/ly41e_StaffGroups_InstrumentNames_Linebroken.xml",
             // Attributes in single quotes.
             "lysuite/ly99a_Sibelius5_IgnoreBeaming.xml",
             "mjbsuite/processing_instructions.xml",
             // UTF-16 in both byte orders.
             "recsuite/MozaChloSample.xml",
             "recsuite/MozaVeilSample.xml",
             // Elements with a prefix, and attributes on several lines.
             "ksuite/k007b_Notations_Dynamics_Attributes.xml",
             // Japanese text.
             "recsuite/Echigo_Jishi.xml",
         })
    {
        CAPTURE(file);
        std::ifstream stream{mxtest::getResourcesDirectoryPath() + file, std::ios::binary};
        REQUIRE(stream.is_open());
        xmlReaderParityCheck(std::string{std::istreambuf_iterator<char>{stream}, {}});
    }
}

T_END

// A stream buffer that can only be read forward, like a pipe. It cannot tell where it is.
class XmlReaderParityForwardOnlyBuffer : public std::streambuf
{
  public:
    explicit XmlReaderParityForwardOnlyBuffer(std::string bytes) : m_bytes{std::move(bytes)}
    {
        setg(m_bytes.data(), m_bytes.data(), m_bytes.data() + m_bytes.size());
    }

  private:
    std::string m_bytes;
};

// A document that comes from a file or a stream is the same document. A stream can be of two kinds: one
// that can tell its size, and one that can only be read forward.
TEST(filesAndStreams, XmlReaderParity)
{
    // Long enough that a stream of the second kind is read in several pieces.
    std::string document = "<a>";
    while (document.size() < 100000)
    {
        document += "<b c=\"1\xC2\xB2\">x&amp;y</b>\n";
    }
    document += "</a>";

    std::vector<std::string> documents = xmlReaderParityEncodings(document);
    documents.emplace_back();
    documents.emplace_back("<a>");
    // ASCII that declares Latin-1 and is cut off. This is where pugixml's own answers differ.
    documents.emplace_back("<?xml version='1.0' encoding='latin1'?><a");
    for (const std::string &bytes : documents)
    {
        TextReader fromString;
        fromString.openString(bytes);
        const std::string expected = xmlReaderParityReadAll(fromString);

        const XmlReaderCaseFile file{bytes};
        TextReader fromFile;
        fromFile.openFile(file.path().c_str());
        CHECK_BYTES(expected, xmlReaderParityReadAll(fromFile));

        std::istringstream stream{bytes};
        TextReader fromStream;
        fromStream.openStream(stream);
        CHECK_BYTES(expected, xmlReaderParityReadAll(fromStream));

        XmlReaderParityForwardOnlyBuffer buffer{bytes};
        std::istream forwardOnly{&buffer};
        TextReader fromForwardOnly;
        fromForwardOnly.openStream(forwardOnly);
        CHECK_BYTES(expected, xmlReaderParityReadAll(fromForwardOnly));
    }
}

T_END

// A file that cannot be read. What pugixml says about a directory depends on the platform.
TEST(filesThatCannotBeRead, XmlReaderParity)
{
    const std::string directory = mxtest::getResourcesDirectoryPath();
    for (const std::string &path : {directory, directory + "there is no such file.xml"})
    {
        CAPTURE(path);
        mxpugi::xml_document tree;
        TextReader reader;
        const mx::xml::ParseResult result = reader.openFile(path.c_str());
        CHECK(!result);
        CHECK_EQUAL(std::string{tree.load_file(path.c_str()).description()}, result.description);
        CHECK_EQUAL(std::ptrdiff_t{0}, result.offset);
    }
}

T_END

// A stream buffer that has less than it says. It is at the end after a few bytes, or it throws there as if a
// disk failed. std::istream catches what it throws and sets its badbit.
class XmlReaderParityShortBuffer : public std::streambuf
{
  public:
    XmlReaderParityShortBuffer(bool canTellItsSize, bool isThrowing)
        : m_canTellItsSize{canTellItsSize}, m_isThrowing{isThrowing}
    {
        setg(m_bytes, m_bytes, m_bytes + sizeof(m_bytes));
    }

  protected:
    int_type underflow() override
    {
        if (m_isThrowing)
        {
            throw std::runtime_error{"the disk failed"};
        }
        return traits_type::eof();
    }

    // Answers only what is asked to find out the size: the position now, and the one at the end.
    pos_type seekoff(off_type, std::ios::seekdir from, std::ios::openmode) override
    {
        if (!m_canTellItsSize)
        {
            return off_type{-1};
        }
        if (from == std::ios::end)
        {
            m_position = 1000;
        }
        return m_position;
    }

    pos_type seekpos(pos_type position, std::ios::openmode) override
    {
        m_position = position;
        return m_position;
    }

  private:
    const bool m_canTellItsSize;
    const bool m_isThrowing;
    off_type m_position = 0;
    char m_bytes[4] = {'<', 'a', '>', 'x'};
};

TEST(streamsThatEndEarly, XmlReaderParity)
{
    for (const bool canTellItsSize : {true, false})
    {
        CAPTURE(canTellItsSize);
        XmlReaderParityShortBuffer endingBuffer{canTellItsSize, false};
        std::istream ending{&endingBuffer};
        TextReader complete;
        complete.openStream(ending);
        // The offset shows that the reader knows how much it really got.
        CHECK_EQUAL(std::string{"error: Start-end tags mismatch at 3"}, xmlReaderParityReadAll(complete));

        XmlReaderParityShortBuffer failingBuffer{canTellItsSize, true};
        std::istream failing{&failingBuffer};
        TextReader reader;
        const mx::xml::ParseResult result = reader.openStream(failing);
        CHECK(result.status == ParseStatus::ioError);
        CHECK_EQUAL(std::string{"Error reading from file/stream"}, result.description);
        CHECK(!reader.atElement());

        // When the caller asked for it, the stream throws instead.
        XmlReaderParityShortBuffer throwingBuffer{canTellItsSize, true};
        std::istream throwing{&throwingBuffer};
        throwing.exceptions(std::ios::badbit);
        TextReader other;
        CHECK_THROWS_AS(other.openStream(throwing), std::runtime_error);
        CHECK(!other.atElement());
    }
}

T_END

// The stream has nothing left to read, because it is at its end or because its position is after the end,
// which a file allows.
TEST(streamsWithNothingLeft, XmlReaderParity)
{
    const XmlReaderCaseFile file{"<a/>"};
    const auto open = [&file](std::ifstream &stream, bool isAfterTheEnd) {
        stream.open(file.path(), std::ios::binary);
        if (isAfterTheEnd)
        {
            stream.seekg(100);
        }
        else
        {
            std::string line;
            std::getline(stream, line);
            CHECK(stream.eof());
        }
    };
    for (const bool isAfterTheEnd : {true, false})
    {
        CAPTURE(isAfterTheEnd);
        std::ifstream treeStream;
        open(treeStream, isAfterTheEnd);
        mxpugi::xml_document tree;
        const std::string expected = tree.load(treeStream).description();

        std::ifstream stream;
        open(stream, isAfterTheEnd);
        TextReader reader;
        const mx::xml::ParseResult result = reader.openStream(stream);
        CHECK(!result);
        CHECK_EQUAL(expected, result.description);
    }
}

T_END

// The reader keeps a list of the open elements, so the depth of a document does not matter to it. A function
// that called itself for each level would run out of stack here.
TEST(deepNesting, XmlReaderParity)
{
    constexpr std::size_t depth = 100000;
    std::string document;
    for (std::size_t i = 0; i < depth; ++i)
    {
        document += "<a>";
    }
    for (std::size_t i = 0; i < depth; ++i)
    {
        document += "</a>";
    }

    TextReader skipping;
    REQUIRE(skipping.openString(document));
    CHECK(skipping.text().empty());
    skipping.next();
    CHECK(!skipping.atElement());
    CHECK(skipping.error());

    TextReader descending;
    REQUIRE(descending.openString(document));
    std::size_t levels = 0;
    for (; descending.atElement(); descending.descend())
    {
        ++levels;
    }
    CHECK_EQUAL(depth, levels);
    for (; levels > 0; --levels)
    {
        descending.ascend();
        descending.next();
    }
    CHECK(!descending.atElement());
    CHECK(descending.error());
}

T_END

// Calls that the XmlReader concept does not allow. TextReader ignores them.
TEST(callsOutOfOrder, XmlReaderParity)
{
    const auto callEverything = [](TextReader &reader) {
        CHECK(reader.attributes().empty());
        CHECK(reader.text().empty());
        reader.descend();
        reader.next();
    };

    TextReader reader;
    callEverything(reader);
    reader.ascend();
    CHECK(!reader.atElement());

    REQUIRE(reader.openString("<a><b>1</b><c x='2'/></a><d y='3'/>"));
    reader.ascend();
    CHECK_EQUAL(std::string{"a"}, reader.name());
    reader.descend();
    reader.ascend();
    CHECK_EQUAL(std::string{"b"}, reader.name());
    reader.next();
    reader.next();
    callEverything(reader);
    CHECK(!reader.atElement());

    // Back on <a>, whose content was read.
    reader.ascend();
    CHECK_EQUAL(std::string{"a"}, reader.name());
    CHECK(reader.text().empty());
    reader.descend();
    CHECK(!reader.atElement());
    reader.ascend();
    reader.next();
    CHECK_EQUAL(std::string{"d"}, reader.name());

    reader.next();
    callEverything(reader);
    reader.ascend();
    CHECK(!reader.atElement());
    CHECK(reader.error());

    // A reader that is opened again starts over, also after an error.
    CHECK(!reader.openString("<"));
    REQUIRE(reader.openString("<e>2</e>"));
    CHECK_EQUAL(std::string{"e"}, reader.name());
    CHECK_EQUAL(std::string{"2"}, reader.text());
    reader.next();
    CHECK(reader.text().empty());
}

T_END

#endif
