// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/xml/pugixml/TreeReader.h"

#include <istream>
#include <utility>

namespace mx::xml
{

// The only flag that is not a default one is parse_doctype. It makes pugixml keep
// the DOCTYPE in the tree, and the reader steps over it there.
constexpr unsigned kTreeReaderFlags = pugixml_ns::parse_default | pugixml_ns::parse_doctype;

ParseResult treeReaderResult(const pugixml_ns::xml_parse_result &result)
{
    ParseResult out;
    switch (result.status)
    {
    case pugixml_ns::status_ok:
        out.status = ParseStatus::ok;
        break;
    case pugixml_ns::status_file_not_found:
        out.status = ParseStatus::fileNotFound;
        break;
    case pugixml_ns::status_io_error:
        out.status = ParseStatus::ioError;
        break;
    case pugixml_ns::status_out_of_memory:
        out.status = ParseStatus::outOfMemory;
        break;
    default:
        out.status = ParseStatus::malformed;
        break;
    }
    out.offset = result.offset;
    out.description = result.description();
    return out;
}

ParseResult TreeReader::openFile(const char *path)
{
    return opened(treeReaderResult(m_document.load_file(path, kTreeReaderFlags)));
}

ParseResult TreeReader::openString(std::string_view text)
{
    return opened(treeReaderResult(m_document.load_buffer(text.data(), text.size(), kTreeReaderFlags)));
}

ParseResult TreeReader::openStream(std::istream &in)
{
    return opened(treeReaderResult(m_document.load(in, kTreeReaderFlags)));
}

// Goes to the root element when the document loaded. After an error pugixml
// leaves the part of the tree that comes before the error in m_document. The
// reader does not go there.
ParseResult TreeReader::opened(ParseResult result)
{
    m_result = std::move(result);
    if (m_result)
    {
        m_open = m_document;
        goToElementFrom(m_open.first_child());
    }
    return m_result;
}

} // namespace mx::xml
