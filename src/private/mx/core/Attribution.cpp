// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/core/Attribution.h"

#include "mx/core/Version.h"

namespace mx::core
{

std::string mxSoftwareAttribution()
{
    return std::string{kMxSoftwareMarker} + " version=" + gitSha;
}

} // namespace mx::core
