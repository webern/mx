// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model. Never contains
// generated content (a regen-safe split).

#pragma once

#include <string>
#include <string_view>

namespace mx::core
{

/// Prefix that identifies mx's own <software> provenance stamp. A <software>
/// whose text starts with this is mx attribution, not user content: the Emitter
/// replaces it (so re-serializing never accumulates stamps) and the api read
/// path drops it.
inline constexpr std::string_view kMxSoftwareMarker = "https://github.com/webern/mx";

/// The <software> text mx stamps onto every file it writes, e.g.
/// "https://github.com/webern/mx version=b987bfa16671". The version component
/// is the build's gitSha, carrying "-dirty"/"unknown" in the edge cases.
std::string mxSoftwareAttribution();

} // namespace mx::core
