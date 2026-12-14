// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model. Never contains
// generated content (a regen-safe split).

#pragma once

#include <string>
#include <string_view>

namespace mx::xml
{
class Document;
class Node;
} // namespace mx::xml

namespace mx::core
{
class Document;

/// Prefix that identifies mx's own <software> provenance stamp. A <software>
/// whose text starts with this is mx attribution, not user content: the writer
/// replaces it (so re-serializing never accumulates stamps) and the api read
/// path drops it.
inline constexpr std::string_view kMxSoftwareMarker = "https://github.com/webern/mx";

/// The <software> text mx stamps onto every file it writes, e.g.
/// "https://github.com/webern/mx version=b987bfa16671". The version component
/// is the build's gitSha, carrying "-dirty"/"unknown" in the edge cases.
std::string mxSoftwareAttribution();

/// Adds mx's provenance <software> to the <encoding> of a serialized score,
/// given its root element. It creates <identification> and <encoding> in their
/// schema positions when they are missing, and replaces any earlier mx stamp.
/// Working on the XML means the typed document is not copied to stamp it.
void stampAttribution(xml::Node scoreElement);

/// Serialize, then stampAttribution. The product/api write path goes through
/// here; the generated serialize() stays pure so the roundtrip fidelity tests
/// are unaffected.
void serializeWithAttribution(const Document &d, xml::Document &out);

} // namespace mx::core
