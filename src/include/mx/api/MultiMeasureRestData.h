// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/ColorData.h"
#include "mx/api/FontData.h"
#include "mx/api/Id.h"

#include <optional>

namespace mx
{
namespace api
{

// A multi-measure rest: one rest symbol, with a count above it, that stands for several empty
// measures in a row. Set it on the first measure of the run only. The measures it covers still
// hold their own whole rests; this only changes how they are drawn.
//
// Example, a rest of 12 measures starting at measure 5:
//   part.measures[4].multiMeasureRest = MultiMeasureRestData{12};
class MultiMeasureRestData
{
  public:
    // How many measures the rest stands for, counting the measure it is set on. Values below 1
    // are written as 1.
    int measures = 1;

    // yes draws the rest with the 1-, 2- and 4-measure rest symbols instead of one wide bar.
    Bool useSymbols = Bool::unspecified;

    // Which staff of the part the rest is drawn on, zero-based from the top staff. Leave it absent
    // for every staff, which is the usual case. An index that is not a staff of the part is written
    // as every staff.
    std::optional<int> staffIndex;

    // The font and color of the rest and of the count drawn above it. Leave them at their defaults
    // to let the notation program choose. Only the font family, style, size and weight are used.
    FontData fontData;
    std::optional<ColorData> color;

    // The id attribute of the <measure-style> element that holds the rest (see Id.h).
    std::optional<Id> id;
};

MXAPI_EQUALS_BEGIN(MultiMeasureRestData)
MXAPI_EQUALS_MEMBER(measures)
MXAPI_EQUALS_MEMBER(useSymbols)
MXAPI_EQUALS_MEMBER(staffIndex)
MXAPI_EQUALS_MEMBER(fontData)
MXAPI_EQUALS_MEMBER(color)
MXAPI_EQUALS_MEMBER(id)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(MultiMeasureRestData);

} // namespace api
} // namespace mx
