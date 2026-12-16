// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// What every mx::xml::Writer has to produce (see the XmlWriter concept in
// mx/xml/Concept.h). The tests use mx::xml::Writer and not one writer by name,
// so they check whichever writer the build selected. The expected text is
// what pugixml writes for the same document.

#include "cpul/cpulTestHarness.h"

#include "mx/xml/Backend.h"

#include <ios>
#include <ostream>
#include <sstream>
#include <streambuf>
#include <string>

using mx::xml::SaveFlags;
using mx::xml::WriteOptions;
using mx::xml::Writer;

// A small document with the cases that a writer can get wrong: an element
// without content, text of zero length, characters that need an escape in
// text and in an attribute, and an empty attribute.
inline std::string xmlWriterTestDocument(const WriteOptions &options)
{
    std::ostringstream out;
    Writer writer{out, options};
    writer.declaration("1.0", "UTF-8", "no");
    writer.doctype("score-partwise PUBLIC \"-//Recordare//DTD MusicXML 4.0 Partwise//EN\" "
                   "\"http://www.musicxml.org/dtds/partwise.dtd\"");
    writer.startElement("score-partwise");
    writer.attribute("version", "4.0");
    writer.attribute("xmlns:xlink", "http://www.w3.org/1999/xlink");
    writer.startElement("empty");
    writer.endElement();
    writer.startElement("emptytext");
    writer.text("");
    writer.endElement();
    writer.startElement("text");
    writer.attribute("a", "x\"<>&'\t\n");
    writer.text("hi <&> \"'");
    writer.endElement();
    writer.startElement("attronly");
    writer.attribute("k", "");
    writer.endElement();
    writer.endElement();
    CHECK(writer.finish());
    return out.str();
}

inline std::string xmlWriterTestFragment(const WriteOptions &options)
{
    std::ostringstream out;
    Writer writer{out, options};
    writer.startElement("pitch");
    writer.startElement("step");
    writer.text("C");
    writer.endElement();
    writer.endElement();
    CHECK(writer.finish());
    return out.str();
}

// An element that has `value` as its attribute and as its text.
inline std::string xmlWriterTestElement(const std::string &value)
{
    std::ostringstream out;
    Writer writer{out, WriteOptions{}};
    writer.startElement("words");
    writer.attribute("a", value);
    writer.text(value);
    writer.endElement();
    CHECK(writer.finish());
    return out.str();
}

TEST(IndentedDocument, XmlWriter)
{
    const std::string expected = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"no\"?>\n"
                                 "<!DOCTYPE score-partwise PUBLIC \"-//Recordare//DTD MusicXML 4.0 Partwise//EN\" "
                                 "\"http://www.musicxml.org/dtds/partwise.dtd\">\n"
                                 "<score-partwise version=\"4.0\" xmlns:xlink=\"http://www.w3.org/1999/xlink\">\n"
                                 "  <empty />\n"
                                 "  <emptytext />\n"
                                 "  <text a=\"x&quot;&lt;>&amp;'&#09;&#10;\">hi &lt;&amp;&gt; \"'</text>\n"
                                 "  <attronly k=\"\" />\n"
                                 "</score-partwise>\n";
    CHECK_EQUAL(expected, xmlWriterTestDocument(WriteOptions{}));
}

TEST(RawDocument, XmlWriter)
{
    const std::string expected = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"no\"?>"
                                 "<!DOCTYPE score-partwise PUBLIC \"-//Recordare//DTD MusicXML 4.0 Partwise//EN\" "
                                 "\"http://www.musicxml.org/dtds/partwise.dtd\">"
                                 "<score-partwise version=\"4.0\" xmlns:xlink=\"http://www.w3.org/1999/xlink\">"
                                 "<empty/>"
                                 "<emptytext/>"
                                 "<text a=\"x&quot;&lt;>&amp;'&#09;&#10;\">hi &lt;&amp;&gt; \"'</text>"
                                 "<attronly k=\"\"/>"
                                 "</score-partwise>";
    CHECK_EQUAL(expected, xmlWriterTestDocument(WriteOptions{"  ", SaveFlags::raw}));
}

TEST(WhiteSpaceCharacters, XmlWriter)
{
    // In an attribute they are written as references, because an XML reader
    // turns the characters themselves into spaces. In text they are written as
    // they are. A reader then turns the carriage return into a line feed, so it
    // is lost, but it is what pugixml writes.
    CHECK_EQUAL(std::string{"<words a=\"1&#13;2&#09;3&#10;4\">1\r2\t3\n4</words>\n"},
                xmlWriterTestElement("1\r2\t3\n4"));
}

TEST(BytesThatAreNotAscii, XmlWriter)
{
    // "é" and a treble clef, which take two and four bytes.
    const std::string valid = "\xC3\xA9 \xF0\x9D\x84\x9E";
    CHECK_EQUAL("<words a=\"" + valid + "\">" + valid + "</words>\n", xmlWriterTestElement(valid));

    // A byte that UTF-8 never has, a sequence that stops too early, and "é" in
    // Latin-1. They are copied.
    const std::string invalid = "\xFF \xF0\x9D \xE9";
    CHECK_EQUAL("<words a=\"" + invalid + "\">" + invalid + "</words>\n", xmlWriterTestElement(invalid));
}

TEST(DoesNotAddADeclaration, XmlWriter)
{
    CHECK_EQUAL(std::string{"<pitch>\n  <step>C</step>\n</pitch>\n"}, xmlWriterTestFragment(WriteOptions{}));
    CHECK_EQUAL(std::string{"<pitch><step>C</step></pitch>"}, xmlWriterTestFragment(WriteOptions{"", SaveFlags::raw}));
}

TEST(UsesTheGivenIndent, XmlWriter)
{
    CHECK_EQUAL(std::string{"<pitch>\n\t<step>C</step>\n</pitch>\n"}, xmlWriterTestFragment(WriteOptions{"\t"}));
    CHECK_EQUAL(std::string{"<pitch>\n<step>C</step>\n</pitch>\n"}, xmlWriterTestFragment(WriteOptions{""}));
}

TEST(CopiesTheIndent, XmlWriter)
{
    std::ostringstream out;
    std::string indent = "    ";
    Writer writer{out, WriteOptions{indent}};
    indent = "xxxx";
    writer.startElement("pitch");
    writer.startElement("step");
    writer.endElement();
    writer.endElement();
    CHECK(writer.finish());
    CHECK_EQUAL(std::string{"<pitch>\n    <step />\n</pitch>\n"}, out.str());
}

TEST(NoCallsGiveNoBytes, XmlWriter)
{
    std::ostringstream out;
    Writer writer{out, WriteOptions{}};
    CHECK(writer.finish());
    CHECK_EQUAL(std::string{}, out.str());
}

TEST(FinishReportsAStreamThatHadFailed, XmlWriter)
{
    std::ostringstream out;
    out.setstate(std::ios::failbit);
    Writer writer{out, WriteOptions{}};
    writer.startElement("pitch");
    writer.endElement();
    CHECK(!writer.finish());
    CHECK_EQUAL(std::string{}, out.str());
}

// Reading the number reaches the end of the stream. That sets eofbit, and the
// stream ignores writes from then on, although fail() is still false.
TEST(FinishReportsAStreamThatWasReadToItsEnd, XmlWriter)
{
    std::stringstream stream{"42"};
    int number = 0;
    stream >> number;
    CHECK(stream.eof());
    CHECK(!stream.fail());
    Writer writer{stream, WriteOptions{}};
    writer.startElement("pitch");
    writer.endElement();
    CHECK(!writer.finish());
    CHECK_EQUAL(std::string{"42"}, stream.str());
}

// Refuses every byte, like a full disk.
class XmlWriterTestRefusingBuffer : public std::streambuf
{
  protected:
    int_type overflow(int_type) override
    {
        return traits_type::eof();
    }
};

TEST(FinishReportsAStreamThatFails, XmlWriter)
{
    XmlWriterTestRefusingBuffer buffer;
    std::ostream out{&buffer};
    Writer writer{out, WriteOptions{}};
    writer.startElement("pitch");
    writer.endElement();
    CHECK(!writer.finish());
}

// Takes every byte, and fails when it is asked to pass them on. A file behaves
// like this when the disk fills up while the last bytes are still in memory.
class XmlWriterTestFailingFlushBuffer : public std::stringbuf
{
  protected:
    int sync() override
    {
        return -1;
    }
};

TEST(FinishFlushesTheStream, XmlWriter)
{
    XmlWriterTestFailingFlushBuffer buffer;
    std::ostream out{&buffer};
    Writer writer{out, WriteOptions{}};
    writer.startElement("pitch");
    writer.endElement();
    CHECK(!writer.finish());
    CHECK_EQUAL(std::string{"<pitch />\n"}, buffer.str());
}

// This is what happens when an exception ends a write early. The document is
// complete, so that a destructor that calls finish() would write the rest of it.
TEST(DoesNotWriteWhenItIsDestroyed, XmlWriter)
{
    std::ostringstream out;
    std::string beforeDestruction;
    {
        Writer writer{out, WriteOptions{}};
        writer.startElement("pitch");
        writer.endElement();
        beforeDestruction = out.str();
    }
    CHECK_EQUAL(beforeDestruction, out.str());
}
