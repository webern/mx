// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ColorData.h"
#include "mx/api/FontData.h"
#include "mx/api/MeasureData.h"
#include "mx/core/generated/MeasureStyle.h"
#include "mx/core/generated/MeasureStyleChoice.h"
#include "mx/core/generated/PositiveInteger.h"
#include "mx/impl/DiagnosticsContext.h"

#include <optional>
#include <vector>

// Measure repeats, beat repeats and slash notation (docs/ai/design/measure-styles.md).
//
// MusicXML turns these styles on and off with start and stop events in <measure-style> elements.
// mx::api stores the style in effect on each staff of each measure instead. The reader replays the
// events against the styles left open by the measure before; the writer recovers the events by
// comparing each measure with the one before it.

namespace mx
{
namespace core
{
class PackContext;
} // namespace core

namespace impl
{

// The font and color attributes of a <measure-style>. They format whatever the element draws.
struct MeasureStyleFormatting
{
    api::FontData fontData;
    std::optional<api::ColorData> color;
};

MeasureStyleFormatting readMeasureStyleFormatting(const core::MeasureStyle &measureStyle);
void writeMeasureStyleFormatting(const api::FontData &fontData, const std::optional<api::ColorData> &color,
                                 core::MeasureStyle &outMeasureStyle);

// A positive count for a measure-style value or attribute, such as the measures of a multiple rest.
// A value below 1 becomes 1 and is reported as a warning, which names the value with what.
core::PositiveInteger measureStylePositive(int value, const char *what, const DiagnosticsContext &diagnostics,
                                           const api::Location &location);

// One <measure-style> event other than a multiple rest, at the tick where the reader found it.
struct MeasureStyleEvent
{
    int tickTimePosition = 0;

    // The staff the event names with its number attribute, or INDEX_UNSPECIFIED for every staff.
    int staffIndex = api::INDEX_UNSPECIFIED;

    core::MeasureStyleChoice choice;

    // Applies to the style a start event begins. A stop event's formatting is not read.
    MeasureStyleFormatting formatting;
};

// True when b, at the start of a measure, continues the stretch that a leaves open at the end of
// the measure before: the two are equal apart from their ticks.
bool slashNotationContinues(const api::SlashNotationChoice &a, const api::SlashNotationChoice &b);

// Applies a measure's events to its staves. ioOpen holds the styles left open by the previous
// measure, one entry per staff, and is updated to the styles left open by this one. Call it after
// the voices of the measure are final, because <except-voice> names are matched to voice keys.
void applyMeasureStyleEvents(std::vector<MeasureStyleEvent> events, std::vector<api::StaffData> &ioStaves,
                             std::vector<OpenMeasureStyles> &ioOpen, const DiagnosticsContext &diagnostics,
                             const api::Location &location);

// One <measure-style> element to write.
struct MeasureStyleWrite
{
    int tickTimePosition = 0;

    // The staff whose pass writes it. The style carries a number attribute only when the part has
    // more than one staff and the staves do not all make the same changes.
    int staffIndex = 0;

    core::MeasureStyle style;
};

// The <measure-style> elements that start and stop the measure repeats, beat repeats and slash
// notation of measure, compared with previous (nullptr for the first measure of the part). They are
// ordered by staff and then by tick, with a stop ahead of a start at the same tick.
std::vector<MeasureStyleWrite> makeMeasureStyleWrites(const api::MeasureData *previous, const api::MeasureData &measure,
                                                      int partStaffCount, const DiagnosticsContext &diagnostics,
                                                      const api::Location &location, core::PackContext &packContext);

} // namespace impl
} // namespace mx
