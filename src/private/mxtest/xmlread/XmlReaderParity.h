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

// What was found in a document, one thing on each line: the start of an element, its attributes, its text if
// there is any, and its end. Or, when the document is malformed, only the error. The strings come from a
// reader or a tree and are not copied before `toString` is called. That is after the whole document was read,
// so a string that the reader changed later is noticed.
class XmlReaderParityLog
{
  public:
    void start(std::string_view name)
    {
        m_lines.push_back({"start ", name});
    }

    void attribute(std::string_view name, std::string_view value)
    {
        m_lines.push_back({"attribute ", name, value});
    }

    void text(std::string_view text)
    {
        if (!text.empty())
        {
            m_lines.push_back({"text ", text});
        }
    }

    void end()
    {
        m_lines.push_back({"end"});
    }

    // What came before the error is forgotten. pugixml and the reader do not have to agree on that.
    void error(std::string_view description, std::ptrdiff_t offset)
    {
        m_lines = {{kError, description, {}, offset}};
    }

    std::string toString() const
    {
        std::string out;
        for (const Line &line : m_lines)
        {
            out.append(line.kind).append(line.first);
            if (line.kind == kError)
            {
                return out + " at " + std::to_string(line.offset);
            }
            if (!line.second.empty())
            {
                out.append("=").append(line.second);
            }
            out += '\n';
        }
        return out;
    }

    bool operator==(const XmlReaderParityLog &) const = default;

  private:
    static constexpr std::string_view kError = "error: ";

    struct Line
    {
        std::string_view kind;
        std::string_view first = {};
        std::string_view second = {};
        std::ptrdiff_t offset = 0;

        bool operator==(const Line &) const = default;
    };

    std::vector<Line> m_lines;
};

// Logs the reason why reading stopped, if it did.
inline void xmlReaderParityLogError(const mx::xml::TextReader &reader, XmlReaderParityLog &log)
{
    const mx::xml::ParseResult &error = reader.error();
    if (!error)
    {
        const bool isMalformed = error.status == mx::xml::ParseStatus::malformed;
        log.error(isMalformed ? std::string_view{error.description} : "the status is not malformed", error.offset);
    }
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

// What is in the document, or the error, after the reader was opened.
inline std::string xmlReaderParityReadAll(mx::xml::TextReader &reader)
{
    XmlReaderParityLog log;
    xmlReaderParityWalk(reader, log);
    xmlReaderParityLogError(reader, log);
    return log.toString();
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

// Compares what was found on one walk through the document. `walk` says what kind of walk it was. Returns what
// xmlReaderParityDifference does.
inline std::string xmlReaderParityCompare(std::string_view walk, const mxpugi::xml_parse_result &result,
                                          XmlReaderParityLog pugixmlLog, const mx::xml::TextReader &reader,
                                          XmlReaderParityLog readerLog)
{
    if (!result)
    {
        pugixmlLog.error(result.description(), result.offset);
    }
    xmlReaderParityLogError(reader, readerLog);
    if (pugixmlLog == readerLog)
    {
        return {};
    }
    const bool pugixmlFails = !result;
    const bool readerFails = !reader.error();
    const std::string kind = pugixmlFails && readerFails ? "TextReader has another error than pugixml"
                             : pugixmlFails              ? "pugixml has an error and TextReader does not"
                             : readerFails               ? "TextReader has an error and pugixml does not"
                                                         : "TextReader finds something else than pugixml";
    return kind + "\nwhen " + std::string{walk} + ", with pugixml's result as the expected one\n" +
           writeBytesDifference(pugixmlLog.toString(), readerLog.toString());
}

// Compares TextReader with pugixml. Whichever way a caller goes through the document, it has to find the same
// things and get the same error. Returns an empty string when the two agree.
//
// Otherwise it describes the first difference. The first line says which of four kinds it is. The fuzzer takes
// two failures of one kind for the same, so there are only a few, and they do not say more. A single mistake in
// the reader can make it go wrong in many places and report all sorts of errors.
inline std::string xmlReaderParityDifference(std::string_view bytes, std::mt19937 &random)
{
    mxpugi::xml_document tree;
    const mxpugi::xml_parse_result result =
        tree.load_buffer(bytes.data(), bytes.size(), mxpugi::parse_default | mxpugi::parse_doctype);

    XmlReaderParityLog pugixmlLog;
    XmlReaderParityLog readerLog;
    xmlReaderParityWalkTree(tree, pugixmlLog);
    mx::xml::TextReader full;
    full.openString(bytes);
    xmlReaderParityWalk(full, readerLog);
    std::string difference = xmlReaderParityCompare("reading everything", result, pugixmlLog, full, readerLog);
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
    difference = xmlReaderParityCompare("skipping everything", result, {}, skipping, {});

    for (int walks = 0; walks < 2 && difference.empty(); ++walks)
    {
        pugixmlLog = {};
        readerLog = {};
        mx::xml::TextReader mixed;
        mixed.openString(bytes);
        xmlReaderParityWalkRandomly(mixed, tree.first_child(), random, pugixmlLog, readerLog);
        difference = xmlReaderParityCompare("reading some elements", result, pugixmlLog, mixed, readerLog);
    }
    return difference;
}

} // namespace mxtest
