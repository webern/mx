// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/xml/pugixml/TreeReader.h"

#include "mx/xml/pugixml/Backend.h"

#include <utility>

namespace mx::xml
{

ParseResult TreeReader::openFile(const char *path)
{
    return opened(Backend::loadFile(m_document, path));
}

ParseResult TreeReader::openString(std::string_view text)
{
    return opened(Backend::loadString(m_document, text));
}

ParseResult TreeReader::openStream(std::istream &in)
{
    return opened(Backend::load(m_document, in));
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
