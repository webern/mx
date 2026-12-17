// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The backend of a build with MX_XML_BACKEND=pugixml. Both directions go through
// a tree that pugixml keeps in memory, which takes several times as much memory
// as the text. Pugixml.h says which pugixml that is.

#pragma once

#include "mx/xml/pugixml/TreeReader.h"
#include "mx/xml/pugixml/TreeWriter.h"

namespace mx::xml
{

using Reader = TreeReader;
using Writer = TreeWriter;

} // namespace mx::xml
