// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mxpugi/mxpugi.hpp"

#include <string>
#include <vector>

namespace mxtest
{
namespace apiroundtrip
{

// What a value typed `divisions` (or a type derived from it) means.
enum class DivisionsFieldKind
{
    // The <divisions> element itself: how many divisions make a quarter note.
    scale,

    // An amount of time counted in divisions, such as a <duration> or an <offset>.
    length,

    // A value typed like a length that states divisions per quarter note instead, such as the
    // divisions attribute of <sound>.
    declaration
};

// One value in the MusicXML schema whose type is `divisions` or derived from it. The owner is the
// element that holds it, either as a child element or as an attribute.
struct DivisionsField
{
    std::string owner;
    std::string name;
    bool isAttribute;
    DivisionsFieldKind kind;
};

// Every value in the MusicXML schema whose type is `divisions` or derived from it. A unit test
// checks this list against the XSD.
const std::vector<DivisionsField> &divisionsFields();

// MusicXML has no score-wide divisions: each part declares its own and may change it partway
// through. mx::api has one clock for the whole score, so mx writes one <divisions> value in every
// part and every length in that scale. The music is the same, but the numbers differ.
//
// This converts the expected (source) side of the api round-trip comparison to the one scale the
// whole score needs: the least common multiple of every <divisions> value. Each part is walked in
// document order, tracking the divisions in effect, and every length is multiplied by the score
// scale over the divisions in effect. Every <divisions> becomes the score scale, and the later ones
// in each part restate the value in effect and are removed, as mx does not write them.
//
// It works out the conversion by itself and never calls the mx code under test, so a length that
// mx fails to convert still shows up as a difference.
//
// The conversion is exact or not done. When any step would need rounding or a guess (a decimal
// <divisions>, a scale too large for an int, a length that does not come out whole, a length before
// the part's first <divisions>, a declaration that differs from the divisions in effect), the
// document is left exactly as it was. A document whose <divisions> all have one value is also left
// alone.
//
// The document must already be normalized for comparison (see normalizeForComparison).
void normalizeDivisions(mxpugi::xml_node scoreRoot);

} // namespace apiroundtrip
} // namespace mxtest
