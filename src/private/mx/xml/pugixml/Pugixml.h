// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The pugixml that the reader and writer in this directory use. Two macros choose
// it, and their defaults are mx's vendored copy under the mxpugi namespace. Only
// mx's tests use the defaults, to compare TextWriter with TreeWriter. A build with
// MX_XML_BACKEND=pugixml defines MX_XML_PUGI_HEADER as "pugixml.hpp" and
// MX_XML_PUGI_NAMESPACE as pugi. Any pugixml from 1.9 on works, built in its
// default char mode with the STL parts enabled (streams and std::string).

#pragma once

#ifndef MX_XML_PUGI_HEADER
#define MX_XML_PUGI_HEADER "mxpugi/mxpugi.hpp"
#endif

#ifndef MX_XML_PUGI_NAMESPACE
#define MX_XML_PUGI_NAMESPACE mxpugi
#endif

#include MX_XML_PUGI_HEADER

namespace mx::xml
{

// The only place in mx::xml that uses the namespace macro.
namespace pugixml_ns = MX_XML_PUGI_NAMESPACE;

} // namespace mx::xml
