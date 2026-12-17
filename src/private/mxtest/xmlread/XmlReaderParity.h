// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Compares mx's own XML reader with pugixml on one document. XmlReaderParityTest.cpp does it with the
// documents that it has, and the fuzzer (src/private/mxtest/fuzz) with the ones that it makes up. This does not
// use the test framework, because the fuzzer does not have it.

#pragma once

#include "mx/xml/text/TextReader.h"
#include "mxpugi/mxpugi.hpp"
#include "mxtest/api/WriteBytes.h"

#include <cstddef>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace mxtest
{

// What is in a document, one thing on each line: the start of an element, its attributes, its text if there is
// any, and its end. The strings come from a reader or a tree and are not copied before `toString` is called.
// That is after the whole document was read, so a string that the reader changed later is noticed.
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

// No line of a log begins like this.
constexpr std::string_view kXmlReaderParityError = "error: ";

inline std::string xmlReaderParityError(std::string_view description, std::ptrdiff_t offset)
{
    return std::string{kXmlReaderParityError}.append(description) + " at " + std::to_string(offset);
}

// What the reader found, or only the error when reading stopped at one. pugixml and the reader do not have to
// agree on what came before an error.
inline std::string xmlReaderParityResult(const mx::xml::TextReader &reader, const XmlReaderParityLog &log)
{
    const mx::xml::ParseResult &error = reader.error();
    if (error)
    {
        return log.toString();
    }
    const bool isMalformed = error.status == mx::xml::ParseStatus::malformed;
    return xmlReaderParityError(isMalformed ? error.description : "the status is not malformed", error.offset);
}

inline void xmlReaderParityWalkTree(mxpugi::xml_node parent, XmlReaderParityLog &log)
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
inline void xmlReaderParityWalk(mx::xml::TextReader &reader, XmlReaderParityLog &log)
{
    for (; reader.atElement(); reader.next())
    {
        log.start(reader.name());
        for (const mx::xml::AttributeView &attribute : reader.attributes())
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

// Reads everything in a document that was opened.
inline std::string xmlReaderParityReadAll(mx::xml::TextReader &reader)
{
    XmlReaderParityLog log;
    xmlReaderParityWalk(reader, log);
    return xmlReaderParityResult(reader, log);
}

// Returns the node, or the first element after it when it is a comment or text, for example. Null when there
// is none.
inline mxpugi::xml_node xmlReaderParityElementFrom(mxpugi::xml_node node)
{
    while (node && node.type() != mxpugi::node_element)
    {
        node = node.next_sibling();
    }
    return node;
}

// Goes through the document in a way that depends on `random`: it leaves out some elements and some texts.
// `node` is the place in the tree where the reader is. Both move together. The tree returns empty strings and
// null nodes after its end, so the logs differ when the reader finds more than the tree has.
// Uses % instead of the standard distributions, which give other numbers on other platforms.
inline void xmlReaderParityWalkRandomly(mx::xml::TextReader &reader, mxpugi::xml_node node, std::mt19937 &random,
                                        XmlReaderParityLog &pugixmlLog, XmlReaderParityLog &readerLog)
{
    node = xmlReaderParityElementFrom(node);
    for (; reader.atElement(); reader.next(), node = xmlReaderParityElementFrom(node.next_sibling()))
    {
        pugixmlLog.start(node.name());
        readerLog.start(reader.name());
        const auto choice = random() % 8;
        if (choice & 1)
        {
            pugixmlLog.text(node.text().get());
            readerLog.text(reader.text());
        }
        if (choice & 2)
        {
            mxpugi::xml_node child = xmlReaderParityElementFrom(node.first_child());
            reader.descend();
            if ((choice & 4) && reader.atElement())
            {
                reader.next();
                child = child.next_sibling();
            }
            xmlReaderParityWalkRandomly(reader, child, random, pugixmlLog, readerLog);
            reader.ascend();
        }
    }
    if (node)
    {
        // The reader came to the end too early.
        pugixmlLog.start(node.name());
    }
}

// Describes the difference between the results of one walk through a document. `walk` says what kind of walk it
// was. Returns an empty string when there is no difference.
//
// The first line says which of four kinds of difference it is. The fuzzer takes two failures of one kind for the
// same, so there are only a few, and they do not say more. A single mistake in the reader can make it go wrong in
// many places and report all sorts of errors.
inline std::string xmlReaderParityCompare(std::string_view walk, const std::string &pugixml, const std::string &reader)
{
    if (pugixml == reader)
    {
        return {};
    }
    const bool pugixmlFails = pugixml.starts_with(kXmlReaderParityError);
    const bool readerFails = reader.starts_with(kXmlReaderParityError);
    const std::string kind = pugixmlFails && readerFails ? "TextReader has another error than pugixml"
                             : pugixmlFails              ? "pugixml has an error and TextReader does not"
                             : readerFails               ? "TextReader has an error and pugixml does not"
                                                         : "TextReader finds something else than pugixml";
    return kind + "\nwhen " + std::string{walk} + ", with pugixml's result as the expected one\n" +
           writeBytesDifference(pugixml, reader);
}

// Compares TextReader with pugixml. Whichever way a caller goes through the document, it has to find the same
// things and get the same error. Returns a description of the first difference, or an empty string when the two
// agree.
inline std::string xmlReaderParityDifference(std::string_view bytes, std::mt19937 &random)
{
    mxpugi::xml_document tree;
    const mxpugi::xml_parse_result parsed =
        tree.load_buffer(bytes.data(), bytes.size(), mxpugi::parse_default | mxpugi::parse_doctype);
    // When pugixml has an error, that is its result, whatever the walk.
    const std::string error = parsed ? "" : xmlReaderParityError(parsed.description(), parsed.offset);

    XmlReaderParityLog everything;
    xmlReaderParityWalkTree(tree, everything);
    mx::xml::TextReader full;
    full.openString(bytes);
    std::string difference = xmlReaderParityCompare("reading everything", parsed ? everything.toString() : error,
                                                    xmlReaderParityReadAll(full));
    if (!difference.empty())
    {
        return difference;
    }

    mx::xml::TextReader skipping;
    skipping.openString(bytes);
    while (skipping.atElement())
    {
        skipping.next();
    }
    difference = xmlReaderParityCompare("skipping everything", error, xmlReaderParityResult(skipping, {}));

    for (int walks = 0; walks < 2 && difference.empty(); ++walks)
    {
        XmlReaderParityLog pugixmlLog;
        XmlReaderParityLog readerLog;
        mx::xml::TextReader mixed;
        mixed.openString(bytes);
        xmlReaderParityWalkRandomly(mixed, tree.first_child(), random, pugixmlLog, readerLog);
        difference = xmlReaderParityCompare("reading some elements", parsed ? pugixmlLog.toString() : error,
                                            xmlReaderParityResult(mixed, readerLog));
    }
    return difference;
}

} // namespace mxtest
