// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The pugixml that mx's pugixml adapter compiles against. Two macros choose
// it: mx's vendored copy under the mxpugi namespace by default, or a stock
// pugixml when the build defines MX_XML_PUGI_HEADER as "pugixml.hpp" and
// MX_XML_PUGI_NAMESPACE as pugi. The adapter does not depend on the vendored
// copy in particular: any pugixml from 1.9 on works, built in its default
// char mode with the STL parts enabled (streams and std::string).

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

// The one place the namespace macro is spelled out.
namespace pugixml_ns = MX_XML_PUGI_NAMESPACE;

} // namespace mx::xml
