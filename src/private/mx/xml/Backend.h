// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Chooses the XML backend. The header named by MX_XML_BACKEND_HEADER must
// define two types: `mx::xml::Reader` and `mx::xml::Writer`. The concepts they
// have to satisfy are in Concept.h, and this header checks them.
// Without a definition from the build, mx reads and writes the text itself and
// does not need an XML library. See docs/ai/design/xml-backend.md.

#pragma once

#include "mx/xml/Concept.h"

#ifndef MX_XML_BACKEND_HEADER
#define MX_XML_BACKEND_HEADER "mx/xml/text/Backend.h"
#endif

#include MX_XML_BACKEND_HEADER

namespace mx::xml
{

static_assert(XmlReader<Reader>,
              "the selected XML backend's Reader does not satisfy mx::xml::XmlReader; see mx/xml/Concept.h");
static_assert(XmlWriter<Writer>,
              "the selected XML backend's Writer does not satisfy mx::xml::XmlWriter; see mx/xml/Concept.h");

} // namespace mx::xml
