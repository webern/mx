// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// mx has two XML writers. TextWriter produces the text itself, and TreeWriter builds a pugixml tree
// and has pugixml save it. They have to write the same bytes, because which one a build uses must not
// change the files it writes. These tests give both the same document and compare the results.
//
// A build can give TreeWriter another release of pugixml than mx's own copy. The oldest one that works,
// 1.9, escapes attribute values differently: it escapes a > and does not escape a tab, so many of these
// tests fail with it. From 1.10 on, the writers agree on every document that mx can write. Before 1.16
// they still differ on some values that begin with a NUL, which are tested here but never happen in mx.
//
// They name the writers, so they check the same thing whichever XML backend the build selected.
// XmlWriterTest.cpp and WriteBytesTest.cpp have the expected text of a few documents written out.

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/xml/pugixml/TreeWriter.h"
#include "mx/xml/text/TextWriter.h"
#include "mxpugi/mxpugi.hpp"
#include "mxtest/api/WriteBytes.h"
#include "mxtest/file/Path.h"

#include <array>
#include <cstddef>
#include <initializer_list>
#include <ostream>
#include <random>
#include <sstream>
#include <string>
#include <string_view>

using mx::xml::SaveFlags;
using mx::xml::TextWriter;
using mx::xml::TreeWriter;
using mx::xml::WriteOptions;

// The layout mx uses comes first. The raw layout has to ignore its indent.
constexpr std::array kXmlParityLayouts{WriteOptions{"  "}, WriteOptions{"\t"}, WriteOptions{""}, WriteOptions{"12345"},
                                       WriteOptions{"  ", SaveFlags::raw}};

// In these tests a document is a function that takes a writer of either type and makes the calls for
// the document, except for finish(). This runs it on a new writer and returns the text. `bufferSize`
// is for a TextWriter, and can be left out.
template <typename Writer, typename Document, typename... BufferSize>
std::string xmlParityWrite(const Document &document, const WriteOptions &layout, BufferSize... bufferSize)
{
    std::ostringstream out;
    Writer writer{out, layout, bufferSize...};
    document(writer);
    CHECK(writer.finish());
    return out.str();
}

// Compares the two writers in every layout.
template <typename Document> void xmlParityCheck(const Document &document)
{
    for (const WriteOptions &layout : kXmlParityLayouts)
    {
        CAPTURE(writeBytesVisible(layout.indent));
        CAPTURE(hasFlag(layout.flags, SaveFlags::raw));
        const std::string expected = xmlParityWrite<TreeWriter>(document, layout);
        CHECK_BYTES(expected, xmlParityWrite<TextWriter>(document, layout));
        // A buffer of a few bytes is full in the middle of almost everything.
        CHECK_BYTES(expected, xmlParityWrite<TextWriter>(document, layout, std::size_t{7}));
    }
}

// Writes an element of a pugixml tree and everything inside it.
template <typename Writer> void xmlParityWalkElement(Writer &writer, mxpugi::xml_node element)
{
    writer.startElement(element.name());
    for (const mxpugi::xml_attribute attribute : element.attributes())
    {
        writer.attribute(attribute.name(), attribute.value());
    }
    for (const mxpugi::xml_node child : element.children())
    {
        if (child.type() == mxpugi::node_element)
        {
            xmlParityWalkElement(writer, child);
        }
        else
        {
            REQUIRE(child.type() == mxpugi::node_pcdata);
            writer.text(child.value());
        }
    }
    writer.endElement();
}

// Writes a whole pugixml tree. The trees in these tests do not have a declaration, because pugixml leaves
// it out when it loads them.
template <typename Writer> void xmlParityWalk(Writer &writer, const mxpugi::xml_document &tree)
{
    for (const mxpugi::xml_node node : tree.children())
    {
        if (node.type() == mxpugi::node_doctype)
        {
            writer.doctype(node.value());
        }
        else
        {
            REQUIRE(node.type() == mxpugi::node_element);
            xmlParityWalkElement(writer, node);
        }
    }
}

// Compares the two writers with each other and with what pugixml writes when it saves the tree
// directly.
inline void xmlParityCheckTree(const mxpugi::xml_document &tree)
{
    const auto document = [&tree](auto &writer) { xmlParityWalk(writer, tree); };
    xmlParityCheck(document);
    for (const WriteOptions &layout : kXmlParityLayouts)
    {
        CAPTURE(writeBytesVisible(layout.indent));
        const bool isRaw = hasFlag(layout.flags, SaveFlags::raw);
        CAPTURE(isRaw);
        std::ostringstream saved;
        // Without format_no_declaration, pugixml adds a declaration that is not in the tree.
        tree.save(saved, std::string{layout.indent}.c_str(),
                  mxpugi::format_default | mxpugi::format_no_declaration | (isRaw ? mxpugi::format_raw : 0));
        CHECK_BYTES(saved.str(), xmlParityWrite<TextWriter>(document, layout));
    }
}

// Compares the writers on a document that has a value as its DOCTYPE, as an attribute and as text.
inline void xmlParityCheckValue(std::string_view value)
{
    CAPTURE(writeBytesVisible(value.substr(0, 100)));
    xmlParityCheck([value](auto &writer) {
        writer.doctype(value);
        writer.startElement("root");
        writer.startElement("a");
        writer.attribute("b", value);
        writer.text(value);
        writer.endElement();
        writer.endElement();
    });
}

TEST(everyByte, XmlWriterParity)
{
    std::string all;
    for (int byte = 1; byte < 256; ++byte)
    {
        const char c = static_cast<char>(byte);
        all += c;
        xmlParityCheckValue(std::string{c});
        xmlParityCheckValue(std::string{'x', c, c, 'y'});
    }
    xmlParityCheckValue(all);
}

T_END

// mx::core removes a NUL before a writer sees it. pugixml takes one for the end of the string.
TEST(valuesEndAtTheFirstNul, XmlWriterParity)
{
    using namespace std::string_literals;
    for (const std::string &value : {"ab\0cd"s, "ab\0"s, "\0ab"s, "\0"s, "a<\0>&"s})
    {
        xmlParityCheckValue(value);
        xmlParityCheck([&value](auto &writer) { writer.declaration(value, value, value); });
    }
}

T_END

TEST(textThatLooksLikeMarkup, XmlWriterParity)
{
    for (const char *value :
         {"&amp;", "&#65;", "&", "]]>", "<![CDATA[x]]>", "<!-- c -->", "<?pi?>", "</a>", "--", "?>"})
    {
        xmlParityCheckValue(value);
    }
}

T_END

TEST(spacesAndLineEnds, XmlWriterParity)
{
    for (const char *value : {" ", "   ", " a", "a ", "a  b", "\n", "\r\n", "\r", "\t", "a\nb\r\nc\rd\te"})
    {
        xmlParityCheckValue(value);
    }
}

T_END

// Characters of two, three and four bytes, and then several kinds of invalid UTF-8.
TEST(bytesThatAreNotAscii, XmlWriterParity)
{
    for (const char *value : {"caf\xC3\xA9", "\xE2\x99\xAD and \xE2\x99\xAF", "\xF0\x9D\x84\x9E", "\xEF\xBB\xBF",
                              "\xC3", "\xE2\x99", "\x80", "\xFF\xFE", "\xED\xA0\x80", "\xC0\xAF"})
    {
        xmlParityCheckValue(value);
    }
}

T_END

// Values that are longer than the buffer of either writer. A value without escapes goes to the stream
// in one piece, past the buffer. One with escapes is written as the many short pieces between them.
//
// The second value also has characters of two, three and four bytes, for the DOCTYPE. pugixml writes a
// DOCTYPE in pieces, and it looks for a place between two characters to divide it.
TEST(longValues, XmlWriterParity)
{
    constexpr std::size_t size = 100000;
    std::string plain;
    while (plain.size() < size)
    {
        plain += "0123456789";
    }
    xmlParityCheckValue(plain);

    std::string mixed;
    while (mixed.size() < size)
    {
        mixed += "plain text a&b<c>d\"e'f\t\r\n\xC3\xA9 \xE2\x99\xAD \xF0\x9D\x84\x9E";
    }
    xmlParityCheckValue(mixed);
}

T_END

// A std::string_view can be a part of a longer string, so the byte after its last one is not a NUL. A
// writer that ignores the length writes too much.
TEST(valuesInsideLongerStrings, XmlWriterParity)
{
    constexpr std::string_view longer = "a&b";
    xmlParityCheckValue(longer.substr(0, 0));
    xmlParityCheckValue(longer.substr(0, 1));
    xmlParityCheck(
        [longer](auto &writer) { writer.declaration(longer.substr(0, 1), longer.substr(0, 0), longer.substr(1, 0)); });
}

T_END

// Elements, attributes and text in the orders that can occur. The spaces between tags are kept, so
// they are text. MusicXML does not have an element with both text and child elements, but the layout
// around them is easy to get wrong, and pugixml has rules for it.
TEST(structure, XmlWriterParity)
{
    for (const char *xml : {
             "<r/>",
             "<r a='1' b='' xmlns:x='y'/>",
             "<r>x</r>",
             "<r a='1'>x</r>",
             "<r a='1'><c/></r>",
             "<r><a/><b>x</b><c><d/></c><e a='1'/></r>",
             "<r>x<c/></r>",
             "<r><c/>x</r>",
             "<r>x<c>y</c>z<d><e/></d></r>",
             "<r> <c> </c>\n  <d/>\n</r>",
             "<!DOCTYPE r SYSTEM 'a&b.dtd'><r/>",
             "<!DOCTYPE r [\n<!ENTITY a 'b'>\n<!ELEMENT r (#PCDATA)>\n]><r><c/></r>",
         })
    {
        CAPTURE(xml);
        mxpugi::xml_document tree;
        REQUIRE(tree.load_string(xml, mxpugi::parse_default | mxpugi::parse_doctype | mxpugi::parse_ws_pcdata));
        xmlParityCheckTree(tree);
    }
}

T_END

TEST(documentsWithoutElements, XmlWriterParity)
{
    xmlParityCheck([](auto &) {});
    xmlParityCheck([](auto &writer) { writer.declaration("1.0", "UTF-8", "no"); });
    xmlParityCheck([](auto &writer) { writer.declaration("", "a&b<c>\"'", "\t\n"); });
    xmlParityCheck([](auto &writer) { writer.doctype("score-partwise"); });
    xmlParityCheck([](auto &writer) { writer.doctype(""); });
    xmlParityCheck([](auto &writer) {
        writer.declaration("1.0", "UTF-8", "no");
        writer.doctype("score-partwise");
    });
}

T_END

// Text of zero length is the same as no text, wherever it comes.
TEST(emptyText, XmlWriterParity)
{
    xmlParityCheck([](auto &writer) {
        writer.startElement("root");
        writer.text("");
        writer.startElement("only");
        writer.text("");
        writer.text("");
        writer.endElement();
        writer.text("");
        writer.startElement("before-text");
        writer.text("");
        writer.text("x");
        writer.text("");
        writer.text("y");
        writer.endElement();
        writer.text("");
        writer.endElement();
    });
}

T_END

TEST(deepNesting, XmlWriterParity)
{
    xmlParityCheck([](auto &writer) {
        constexpr int depth = 200;
        for (int i = 0; i < depth; ++i)
        {
            writer.startElement("a");
        }
        for (int i = 0; i < depth; ++i)
        {
            writer.endElement();
        }
    });
}

T_END

// A document with one of everything. The size of the buffer decides where it is full, so together the
// sizes put that point before and after every byte of the document.
TEST(everyBufferSize, XmlWriterParity)
{
    const auto document = [](auto &writer) {
        writer.declaration("1.0", "UTF-8", "no");
        writer.doctype("root SYSTEM \"x.dtd\"");
        writer.startElement("root");
        writer.attribute("a", "1&2\t\"");
        writer.attribute("b", "");
        writer.startElement("empty");
        writer.endElement();
        writer.startElement("child");
        writer.startElement("text");
        writer.text("<\xE2\x99\xAD> \x01");
        writer.endElement();
        writer.endElement();
        writer.endElement();
    };
    const std::string expected = xmlParityWrite<TreeWriter>(document, WriteOptions{});
    for (std::size_t bufferSize = 1; bufferSize <= expected.size() + 1; ++bufferSize)
    {
        CAPTURE(bufferSize);
        CHECK_BYTES(expected, xmlParityWrite<TextWriter>(document, WriteOptions{}, bufferSize));
    }
}

T_END

// Makes a document of random elements, attributes and text. The same seed gives the same document, on
// every platform. About a quarter of the characters need an escape in text, in an attribute or in both.
template <typename Writer> void xmlParityRandomDocument(Writer &writer, unsigned seed)
{
    constexpr std::string_view characters = "abcdefghijklmnopqrstuv \xE2\x99\xAD\xFF&<>\"'\t\n\r\x01\x0B\x1F\x7F";
    constexpr std::array names{"a", "note", "xml:lang", "score-partwise"};
    std::mt19937 random{seed};
    const auto below = [&random](std::size_t limit) { return static_cast<std::size_t>(random()) % limit; };
    const auto value = [&below, characters] {
        std::string result;
        for (std::size_t length = below(12); length > 0; --length)
        {
            result += characters[below(characters.size())];
        }
        return result;
    };

    if (below(2) == 0)
    {
        writer.declaration("1.0", "UTF-8", "no");
    }
    if (below(2) == 0)
    {
        writer.doctype(value());
    }
    writer.startElement("root");
    std::size_t depth = 1;
    // Attributes cannot be added to an element that has content.
    bool canHaveAttributes = true;
    for (std::size_t calls = below(60); calls > 0; --calls)
    {
        switch (below(4))
        {
        case 0:
            writer.startElement(names.at(below(names.size())));
            ++depth;
            canHaveAttributes = true;
            break;
        case 1:
            if (canHaveAttributes)
            {
                writer.attribute(names.at(below(names.size())), value());
            }
            break;
        case 2:
            writer.text(value());
            canHaveAttributes = false;
            break;
        default:
            if (depth > 1)
            {
                writer.endElement();
                --depth;
                canHaveAttributes = false;
            }
        }
    }
    for (; depth > 0; --depth)
    {
        writer.endElement();
    }
}

TEST(randomDocuments, XmlWriterParity)
{
    for (unsigned seed = 0; seed < 500; ++seed)
    {
        CAPTURE(seed);
        xmlParityCheck([seed](auto &writer) { xmlParityRandomDocument(writer, seed); });
    }
}

T_END

// Real scores. The other tests cover the characters and the structure, so a few files are enough: every
// order of tags and text that occurs in data/ occurs in one of these.
TEST(corpusFiles, XmlWriterParity)
{
    for (const char *file : {
             // A whole song, with Japanese text and an & in a credit.
             "recsuite/Echigo_Jishi.xml",
             // Lyrics in Japanese.
             "kiritan_singing/kiritan_singing_43.xml",
             // A carriage return in text, written as &#13;.
             "lysuite/ly41e_StaffGroups_InstrumentNames_Linebroken.xml",
             // The deepest nesting in data/, which is nine elements.
             "synthetic/metronome-tuplet.3.0.xml",
             // A root with an xmlns attribute.
             "w3csuite/repeats-jumps-schematron-invalid.musicxml",
         })
    {
        CAPTURE(file);
        mxpugi::xml_document tree;
        REQUIRE(tree.load_file((mxtest::getResourcesDirectoryPath() + file).c_str(),
                               mxpugi::parse_default | mxpugi::parse_doctype));
        xmlParityCheckTree(tree);
    }
}

T_END

// The stream takes a number of bytes and then fails. What it took has to be the beginning of the
// document, and the calls that come after the failure have to be harmless.
TEST(textWriterReportsAStreamThatFails, XmlWriterParity)
{
    const auto document = [](auto &writer) { xmlParityRandomDocument(writer, 4); };
    const std::string complete = xmlParityWrite<TextWriter>(document, WriteOptions{});
    constexpr std::size_t bufferSize = 64;
    REQUIRE(complete.size() > 4 * bufferSize);
    for (std::size_t limit = 0; limit <= complete.size(); ++limit)
    {
        CAPTURE(limit);
        WriteBytesLimitedBuffer buffer{limit};
        std::ostream stream{&buffer};
        TextWriter writer{stream, WriteOptions{}, bufferSize};
        document(writer);
        CHECK_EQUAL(limit == complete.size(), writer.finish());
        CHECK_BYTES(complete.substr(0, limit), buffer.received());
    }
}

T_END

#endif
