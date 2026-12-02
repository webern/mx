// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/impl/Cursor.h"

#include <optional>
#include <string>
#include <vector>

namespace mx
{
namespace impl
{
// The measure repeat and slash notation still in effect on one staff at the barline that ends a
// measure (see MeasureStyleFunctions.h).
struct OpenMeasureStyles
{
    std::optional<api::MeasureRepeatData> measureRepeat;

    // Its ticks are not meaningful: the next measure carries it in at tick 0.
    std::optional<api::SlashNotationChoice> slashNotation;
};

class MeasureCursor : public Cursor
{
  public:
    int partIndex;
    int measureIndex;

    // The id of the part's instrument, which the part's instrument changes refer to.
    std::string instrumentId;

    // The uniqueIds of all of the part's instruments, which the part's notes may name.
    std::vector<std::string> partInstrumentIds;

    // While reading, the styles each staff leaves open at the end of the measure, by staff index.
    std::vector<OpenMeasureStyles> openMeasureStyles;

    MeasureCursor(int numStaves, int globalTicksPerQuarter)
        : Cursor{numStaves, globalTicksPerQuarter}, partIndex{0}, measureIndex{0}, instrumentId{}, partInstrumentIds{}
    {
    }

    MeasureCursor() : Cursor{-1, -1}, partIndex{-1}, measureIndex{-1}, instrumentId{}, partInstrumentIds{}
    {
    }
};
} // namespace impl
} // namespace mx
