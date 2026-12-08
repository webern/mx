// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ClefData.h"
#include "mx/api/MeasureData.h"
#include "mx/api/StaffData.h"
#include "mx/api/StaffDetailsData.h"
#include "mx/impl/DiagnosticsContext.h"

#include <optional>
#include <string>
#include <vector>

// The clef and staff-details changes of a staff, which the writer puts at their exact ticks.
//
// A change partway through a measure sits in an <attributes> element between the notes. The writer
// groups the clefs and staff-details of one staff at one tick into one change, and MeasureWriter
// writes each change where the write position can stand at its tick without splitting a voice.

namespace mx
{
namespace impl
{

// True when the entry does not change a setting; its tick alone does not count.
bool isStaffDetailsEmpty(const api::StaffDetailsData &inDetails);

// Applies inLater on top of ioEarlier, for two changes of one staff at one tick. Each setting that
// inLater sets replaces the one in ioEarlier. A line count brings its line details along. Returns
// the MusicXML names of the settings both set to different values, for diagnostics.
std::vector<std::string> mergeStaffDetails(api::StaffDetailsData &ioEarlier, const api::StaffDetailsData &inLater);

// The clefs and staff-details change of one staff at one tick, written in one <attributes>.
struct StaffAttributesChange
{
    int tickTimePosition = 0;
    std::vector<api::ClefData> clefs;
    std::optional<api::StaffDetailsData> staffDetails;
};

// The latest tick a note of the measure reaches: its start plus its duration, where a grace note
// adds nothing. 0 for a measure without notes.
int measureEndTick(const api::MeasureData &inMeasure);

// Validates and repairs one staff's clefs and staff-details and groups them by tick, in tick order.
// A tick below 0 or past inMeasureEndTick is moved to the nearest end, lists out of tick order are
// sorted, staff-details entries at one tick are merged, and settings that cannot be written alone
// are dropped; each repair is reported. inLocation names the part, measure and staff.
std::vector<StaffAttributesChange> makeStaffAttributesChanges(const api::StaffData &inStaff, int inMeasureEndTick,
                                                              const DiagnosticsContext &inDiagnostics,
                                                              api::Location inLocation);

} // namespace impl
} // namespace mx
