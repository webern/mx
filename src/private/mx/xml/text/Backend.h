// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The default backend: mx's own reader and writer, which go through the text
// without building a tree.

#pragma once

#include "mx/xml/text/TextReader.h"
#include "mx/xml/text/TextWriter.h"

namespace mx::xml
{

using Reader = TextReader;
using Writer = TextWriter;

} // namespace mx::xml
