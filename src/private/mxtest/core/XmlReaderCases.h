// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// What every reader has to do (see the XmlReader concept in mx/xml/Concept.h),
// as test cases that take the reader as a template parameter. A test calls
// checkXmlReader<R>() to run them all on the reader R:
//
//     TEST(MyReader, XmlReader)
//     {
//         checkXmlReader<MyReader>();
//     }
//
// One reader parses the whole input when it is opened and finds an error then.
// Another finds it when it gets there. The cases allow both, by going through
// the whole document before they look at the error.

#pragma once

#include "cpul/cpulTestHarness.h"

#include "mx/xml/Concept.h"

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <ios>
#include <random>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Goes through the current element and everything in it, and returns what the
// reader says about it. For <a x="1"><b>hi</b></a> that is: a x="1" { b 'hi' }
template <typename R> std::string xmlReaderCaseElement(R &reader)
{
    std::string out{reader.name()};
    for (const mx::xml::AttributeView &attribute : reader.attributes())
    {
        out += " " + std::string{attribute.name} + "=\"" + std::string{attribute.value} + "\"";
    }
    const std::string text{reader.text()};
    if (!text.empty())
    {
        out += " '" + text + "'";
    }
    reader.descend();
    if (reader.atElement())
    {
        out += " {";
        for (; reader.atElement(); reader.next())
        {
            out += " " + xmlReaderCaseElement(reader);
        }
        out += " }";
    }
    reader.ascend();
    return out;
}

// The same for the whole document. Normally that is one element, the root. Ends
// with the reason when there is an error.
template <typename R> std::string xmlReaderCaseDocument(std::string_view xml)
{
    R reader;
    reader.openString(xml);
    std::string out;
    for (; reader.atElement(); reader.next())
    {
        out += (out.empty() ? "" : " ") + xmlReaderCaseElement(reader);
    }
    if (!reader.error())
    {
        out += (out.empty() ? "error: " : " error: ") + reader.error().description;
    }
    return out;
}

// What the reader reports after going through a document that has an error.
template <typename R> mx::xml::ParseResult xmlReaderCaseError(std::string_view xml)
{
    R reader;
    reader.openString(xml);
    for (; reader.atElement(); reader.next())
    {
        xmlReaderCaseElement(reader);
    }
    return reader.error();
}

// A file that exists for as long as this object does.
class XmlReaderCaseFile
{
  public:
    explicit XmlReaderCaseFile(std::string_view content)
        : m_path{std::filesystem::temp_directory_path() /
                 ("mx-xml-reader-" + std::to_string(std::random_device{}()) + ".xml")}
    {
        // Binary, because in text mode Windows changes the line ends.
        std::ofstream file{m_path, std::ios::binary};
        file << content;
    }

    ~XmlReaderCaseFile()
    {
        std::error_code ignored;
        std::filesystem::remove(m_path, ignored);
    }

    XmlReaderCaseFile(const XmlReaderCaseFile &) = delete;
    XmlReaderCaseFile &operator=(const XmlReaderCaseFile &) = delete;

    std::string path() const
    {
        return m_path.string();
    }

  private:
    const std::filesystem::path m_path;
};

// The example in the comment on the XmlReader concept.
template <typename R> void xmlReaderCaseEachStep()
{
    R reader;
    CHECK(!reader.atElement());
    CHECK(reader.error());

    const mx::xml::ParseResult result = reader.openString("<a><b>hi</b><c/></a>");
    CHECK(result);
    CHECK(reader.atElement());
    CHECK_EQUAL(std::string{"a"}, reader.name());

    reader.descend();
    CHECK(reader.atElement());
    CHECK_EQUAL(std::string{"b"}, reader.name());
    CHECK_EQUAL(std::string{"hi"}, reader.text());

    reader.next();
    CHECK(reader.atElement());
    CHECK_EQUAL(std::string{"c"}, reader.name());

    reader.next();
    CHECK(!reader.atElement());
    CHECK_EQUAL(std::string{}, reader.name());

    reader.ascend();
    CHECK(reader.atElement());
    CHECK_EQUAL(std::string{"a"}, reader.name());

    reader.next();
    CHECK(!reader.atElement());
    CHECK(reader.error());
}

template <typename R> void xmlReaderCaseElements()
{
    // Nothing to descend into.
    for (const std::string xml : {"<a/>", "<a></a>", "<a>hi</a>", "<a><!--x--></a>"})
    {
        R reader;
        REQUIRE(reader.openString(xml));
        reader.descend();
        CHECK(!reader.atElement());
        reader.ascend();
        CHECK_EQUAL(std::string{"a"}, reader.name());
    }

    // ascend() finds the right element again at each depth.
    CHECK_EQUAL(std::string{"a { b { c { d } c } b { c } }"},
                xmlReaderCaseDocument<R>("<a><b><c><d/></c><c/></b><b><c/></b></a>"));

    // A prefix is a part of the name.
    CHECK_EQUAL(std::string{"x:a { y:b }"}, xmlReaderCaseDocument<R>("<x:a><y:b/></x:a>"));
}

// Whatever the caller did not read of an element, next() goes past it.
template <typename R> void xmlReaderCaseNextSkipsWhatIsLeft()
{
    const std::string xml = "<a><b x=\"1\">t<c><d>u</d></c><e/></b><f/></a>";
    enum class Read
    {
        nothing,
        attributes,
        text,
        children,
    };
    for (const Read read : {Read::nothing, Read::attributes, Read::text, Read::children})
    {
        R reader;
        REQUIRE(reader.openString(xml));
        reader.descend();
        CHECK_EQUAL(std::string{"b"}, reader.name());
        if (read == Read::attributes)
        {
            CHECK_EQUAL(std::size_t{1}, reader.attributes().size());
        }
        if (read == Read::text)
        {
            CHECK_EQUAL(std::string{"t"}, reader.text());
        }
        if (read == Read::children)
        {
            xmlReaderCaseElement(reader);
        }
        reader.next();
        CHECK_EQUAL(std::string{"f"}, reader.name());
        reader.next();
        CHECK(!reader.atElement());
        reader.ascend();
        CHECK_EQUAL(std::string{"a"}, reader.name());
    }
}

template <typename R> void xmlReaderCaseWhatIsNotAPosition()
{
    CHECK_EQUAL(std::string{"a { b c }"},
                xmlReaderCaseDocument<R>("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<?pi x?>\n<!DOCTYPE a>\n"
                                         "<!-- <z/> -->\n<a>\n  <!-- <z/> -->\n  <b/>\n  <?pi <z/> ?>\n  <c/>\n</a>\n"
                                         "<!-- <z/> -->\n"));
}

template <typename R> void xmlReaderCaseAttributes()
{
    CHECK_EQUAL(std::string{"a b=\"1\" xmlns:x=\"u\" x:a=\"\" c=\"2\""},
                xmlReaderCaseDocument<R>("<a b='1' xmlns:x=\"u\" x:a=\"\"\n  c = '2'/>"));

    // XML does not allow the same name twice, but the reader gives both.
    CHECK_EQUAL(std::string{"a x=\"1\" x=\"2\""}, xmlReaderCaseDocument<R>("<a x=\"1\" x=\"2\"/>"));

    // References are decoded, and a tab or a line end becomes a space.
    CHECK_EQUAL(std::string{"a x=\"<\xC3\xA9> 1 2 3\""}, xmlReaderCaseDocument<R>("<a x=\"&lt;&#233;>\t1\n2\r\n3\"/>"));

    // They can be asked for again until the reader moves on, and each element
    // has only its own.
    R reader;
    REQUIRE(reader.openString("<a x=\"1\" y=\"2\"><b z=\"3\"/><c/></a>"));
    CHECK_EQUAL(std::size_t{2}, reader.attributes().size());
    CHECK_EQUAL(std::size_t{2}, reader.attributes().size());
    reader.descend();
    REQUIRE(reader.attributes().size() == 1);
    CHECK_EQUAL(std::string{"z"}, reader.attributes()[0].name);
    reader.next();
    CHECK(reader.attributes().empty());
}

template <typename R> void xmlReaderCaseText()
{
    const std::vector<std::pair<std::string, std::string>> textOfElement{
        {"<a>hi</a>", "hi"},
        {"<a/>", ""},
        {"<a></a>", ""},
        // White space is kept around other text. Alone, it does not count.
        {"<a> hi\t</a>", " hi\t"},
        {"<a> \n\t </a>", ""},
        {"<a>&#32;</a>", " "},
        // References and line ends are decoded.
        {"<a>&lt;&amp;&#xE9;</a>", "<&\xC3\xA9"},
        {"<a>1\r\n2\r3</a>", "1\n2\n3"},
        // An entity that is not declared stays as it is.
        {"<a>&copy;</a>", "&copy;"},
        {"<a><![CDATA[<b/>&amp;]]></a>", "<b/>&amp;"},
        {"<a><![CDATA[ ]]></a>", " "},
        {"<a><![CDATA[]]>C</a>", ""},
        // Only the first of several pieces, wherever it is.
        {"<a>C<!--x-->D</a>", "C"},
        {"<a>C<?x?>D</a>", "C"},
        {"<a>C<![CDATA[D]]>E</a>", "C"},
        {"<a><!--x-->C</a>", "C"},
        {"<a><b/>C</a>", "C"},
        {"<a> <b>B</b> <b/>C<b/>D</a>", "C"},
        // Never the text of a child.
        {"<a><b>B</b></a>", ""},
    };
    for (const auto &[xml, text] : textOfElement)
    {
        R reader;
        REQUIRE(reader.openString(xml));
        CHECK_EQUAL(text, reader.text());
        CHECK_EQUAL(text, reader.text());
    }

    // Asking for the text does not change which elements the reader finds.
    CHECK_EQUAL(std::string{"a 'C' { b 'B' c d }"}, xmlReaderCaseDocument<R>("<a><b>B</b><c/>C<!--x--><d></d>D</a>"));
}

template <typename R> void xmlReaderCaseAfterTheRoot()
{
    // XML allows one top-level element and no text next to it, but the reader
    // accepts what pugixml accepts.
    CHECK_EQUAL(std::string{"a { b } c { d }"}, xmlReaderCaseDocument<R>("<a><b/></a><c><d/></c>"));
    CHECK_EQUAL(std::string{"a"}, xmlReaderCaseDocument<R>("junk<a/>junk"));

    R reader;
    REQUIRE(reader.openString("<a><b/></a><c/>"));
    reader.next();
    CHECK_EQUAL(std::string{"c"}, reader.name());
    reader.next();
    CHECK(!reader.atElement());
}

template <typename R> void xmlReaderCaseErrors()
{
    struct Malformed
    {
        std::string xml;
        std::ptrdiff_t offset;
        std::string description;
    };

    const std::vector<Malformed> documents{
        // Without a root element.
        {"", 0, "No document element found"},
        {"<!-- x -->", 10, "No document element found"},
        {"hi", 2, "No document element found"},
        // Before the root, in it and after it.
        {"<", 0, "Could not determine tag type"},
        {"<a><b></c></a>", 8, "Start-end tags mismatch"},
        {"<a><b x=1/></a>", 8, "Error parsing element attribute"},
        {"<a><b>", 5, "Start-end tags mismatch"},
        {"<a/><b>", 6, "Start-end tags mismatch"},
        {"<a/><!-- x", 9, "Error parsing comment"},
    };
    for (const Malformed &document : documents)
    {
        const mx::xml::ParseResult error = xmlReaderCaseError<R>(document.xml);
        CHECK(error.status == mx::xml::ParseStatus::malformed);
        CHECK_EQUAL(document.offset, error.offset);
        CHECK_EQUAL(document.description, error.description);

        // next() on the root finds the same error as going through it.
        R reader;
        reader.openString(document.xml);
        while (reader.atElement())
        {
            reader.next();
        }
        CHECK_EQUAL(error.offset, reader.error().offset);
        CHECK_EQUAL(error.description, reader.error().description);
    }
}

// After an error every function can be called, in any order, and the reader
// stays where it is.
template <typename R> void xmlReaderCaseCallsAfterAnError()
{
    for (const std::string xml : {"", "<", "<a><b x=\"1\">C</c></a>"})
    {
        R reader;
        reader.openString(xml);
        while (reader.atElement())
        {
            reader.next();
        }
        const std::ptrdiff_t offset = reader.error().offset;
        for (int i = 0; i < 3; ++i)
        {
            CHECK(reader.attributes().empty());
            CHECK(reader.text().empty());
            reader.descend();
            reader.next();
            reader.ascend();
            reader.ascend();
            CHECK(!reader.atElement());
            CHECK(reader.name().empty());
            CHECK(!reader.error());
            CHECK_EQUAL(offset, reader.error().offset);
        }
    }

    // What the caller read of an element is gone once next() finds an error in
    // it. A reader that finds every error when it is opened does not get that
    // far, and everything is empty from the start.
    R reader;
    reader.openString("<a x=\"1\">hi</b>");
    reader.attributes();
    reader.text();
    reader.next();
    CHECK(!reader.atElement());
    CHECK(!reader.error());
    CHECK(reader.name().empty());
    CHECK(reader.attributes().empty());
    CHECK(reader.text().empty());
}

template <typename R> void xmlReaderCaseFailedOpen()
{
    // `open` returns what error() returns from then on.
    R empty;
    const mx::xml::ParseResult noRoot = empty.openString("");
    CHECK(noRoot.status == mx::xml::ParseStatus::malformed);
    CHECK_EQUAL(noRoot.description, empty.error().description);
    CHECK(!empty.atElement());

    R missing;
    const mx::xml::ParseResult notFound = missing.openFile("/mx/there/is/no/such/file.xml");
    CHECK(notFound.status == mx::xml::ParseStatus::fileNotFound);
    CHECK_EQUAL(std::ptrdiff_t{0}, notFound.offset);
    CHECK_EQUAL(std::string{"File was not found"}, notFound.description);
    CHECK(missing.error().status == mx::xml::ParseStatus::fileNotFound);
    CHECK(!missing.atElement());

    R failed;
    std::istringstream stream{"<a/>"};
    stream.setstate(std::ios::failbit);
    const mx::xml::ParseResult notRead = failed.openStream(stream);
    CHECK(notRead.status == mx::xml::ParseStatus::ioError);
    CHECK_EQUAL(std::string{"Error reading from file/stream"}, notRead.description);
    CHECK(!failed.atElement());
}

template <typename R> void xmlReaderCaseFilesAndStreams()
{
    const std::string xml = "<a x=\"1\">\r\n<b>\xC3\xA9</b>\r\n</a>";
    const std::string expected = "a x=\"1\" { b '\xC3\xA9' }";
    CHECK_EQUAL(expected, xmlReaderCaseDocument<R>(xml));

    const XmlReaderCaseFile file{xml};
    R fromFile;
    REQUIRE(fromFile.openFile(file.path().c_str()));
    CHECK_EQUAL(expected, xmlReaderCaseElement(fromFile));

    // A stream is read from where it is.
    std::istringstream stream{"first line\n" + xml};
    std::string firstLine;
    std::getline(stream, firstLine);
    R fromStream;
    REQUIRE(fromStream.openStream(stream));
    CHECK_EQUAL(expected, xmlReaderCaseElement(fromStream));
}

template <typename R> void xmlReaderCaseHowLongStringsAreValid()
{
    // Long enough that each string is in memory of its own, so that a tool that
    // checks memory notices a view of one that is gone.
    const std::string value = "a value that does not fit into a small string &amp; has to be decoded";
    const std::string decoded = "a value that does not fit into a small string & has to be decoded";
    std::string xml = "<root>";
    for (int i = 0; i < 100; ++i)
    {
        xml += "<child-with-a-long-name x=\"" + value + "\">" + value + "</child-with-a-long-name>";
    }
    xml += "</root>";

    R reader;
    REQUIRE(reader.openString(xml));
    // The reader must not need the input any more.
    xml.assign(xml.size(), '#');

    std::vector<std::string_view> names;
    std::vector<std::string_view> values;
    for (reader.descend(); reader.atElement(); reader.next())
    {
        names.push_back(reader.name());
        names.push_back(reader.attributes()[0].name);
        values.push_back(reader.attributes()[0].value);
        values.push_back(reader.text());
    }
    reader.ascend();
    reader.next();
    CHECK(reader.error());

    REQUIRE(names.size() == 200);
    REQUIRE(values.size() == 200);
    for (std::size_t i = 0; i < names.size(); i += 2)
    {
        CHECK_EQUAL(std::string{"child-with-a-long-name"}, names[i]);
        CHECK_EQUAL(std::string{"x"}, names[i + 1]);
        CHECK_EQUAL(decoded, values[i]);
        CHECK_EQUAL(decoded, values[i + 1]);
    }
}

template <mx::xml::XmlReader R> void checkXmlReader()
{
    xmlReaderCaseEachStep<R>();
    xmlReaderCaseElements<R>();
    xmlReaderCaseNextSkipsWhatIsLeft<R>();
    xmlReaderCaseWhatIsNotAPosition<R>();
    xmlReaderCaseAttributes<R>();
    xmlReaderCaseText<R>();
    xmlReaderCaseAfterTheRoot<R>();
    xmlReaderCaseErrors<R>();
    xmlReaderCaseCallsAfterAnError<R>();
    xmlReaderCaseFailedOpen<R>();
    xmlReaderCaseFilesAndStreams<R>();
    xmlReaderCaseHowLongStringsAreValid<R>();
}
