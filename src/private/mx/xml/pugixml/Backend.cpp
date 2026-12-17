// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/xml/pugixml/Backend.h"

// Nothing else in the library includes the handles. They are included here so
// that they are compiled and the adapter is checked against XmlBackend.
#include "mx/xml/Xml.h"

#include <istream>

namespace mx::xml
{

constexpr unsigned kPugiParseFlags = pugixml_ns::parse_default | pugixml_ns::parse_doctype;

ParseResult pugiParseResult(const pugixml_ns::xml_parse_result &result)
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

ParseResult Backend::loadFile(DocumentHandle &document, const char *path)
{
    return pugiParseResult(document.load_file(path, kPugiParseFlags));
}

ParseResult Backend::loadString(DocumentHandle &document, std::string_view xml)
{
    return pugiParseResult(document.load_buffer(xml.data(), xml.size(), kPugiParseFlags));
}

ParseResult Backend::load(DocumentHandle &document, std::istream &in)
{
    return pugiParseResult(document.load(in, kPugiParseFlags));
}

} // namespace mx::xml
