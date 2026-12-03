// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/ColorData.h"
#include "mx/api/FontData.h"

#include <optional>

namespace mx
{
namespace api
{

// A measure drawn as a repeat sign (%) in place of its notes. The notes are still written in the
// measure: the sign only changes how they are displayed. Set it on each staff of each measure that
// is drawn this way. Consecutive measures with an equal MeasureRepeatData form one run of repeat
// signs, so a run of three measures sets it on all three. A change of font or color from one
// measure to the next starts a new run, which restarts the pattern of a two-bar sign.
//
// Example, a one-bar repeat sign in measures 2 and 3 of a one-staff part:
//   part.measures[1].staves[0].measureRepeat = MeasureRepeatData{};
//   part.measures[2].staves[0].measureRepeat = MeasureRepeatData{};
class MeasureRepeatData
{
  public:
    // How many measures the repeated pattern is: 1 for the one-bar sign, which repeats the measure
    // before it, and 2 for the two-bar sign drawn across a barline, which repeats the two measures
    // before it. Values below 1 are written as 1.
    int measures = 1;

    // The number of slashes in the repeat sign. Leave it absent for the usual sign.
    std::optional<int> slashes;

    // The font and color of the repeat sign and of any number drawn with it. Leave them at their
    // defaults to let the notation program choose. Only the font family, style, size and weight are
    // used.
    FontData fontData;
    std::optional<ColorData> color;
};

MXAPI_EQUALS_BEGIN(MeasureRepeatData)
MXAPI_EQUALS_MEMBER(measures)
MXAPI_EQUALS_MEMBER(slashes)
MXAPI_EQUALS_MEMBER(fontData)
MXAPI_EQUALS_MEMBER(color)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(MeasureRepeatData);

} // namespace api
} // namespace mx
