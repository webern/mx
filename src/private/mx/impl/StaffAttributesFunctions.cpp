// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/StaffAttributesFunctions.h"

#include <algorithm>
#include <string>
#include <utility>

namespace mx
{
namespace impl
{

int measureEndTick(const api::MeasureData &inMeasure)
{
    int endTick = 0;
    for (const auto &staff : inMeasure.staves)
    {
        for (const auto &[voiceIndex, voice] : staff.voices)
        {
            for (const auto &note : voice.notes)
            {
                if (note.tickTimePosition < 0)
                {
                    continue;
                }
                const int ticks = note.isGrace ? 0 : std::max(note.durationData.durationTimeTicks, 0);
                endTick = std::max(endTick, note.tickTimePosition + ticks);
            }
        }
    }
    return endTick;
}

// Moves inTick into 0 ..= inMeasureEndTick and reports a move. A <forward> past the notes would make
// the measure longer, so a change cannot be written there.
int staffAttributesClampedTick(int inTick, int inMeasureEndTick, const DiagnosticsContext &inDiagnostics,
                               api::Location inLocation, const std::string &inName)
{
    const int clamped = std::clamp(inTick, 0, std::max(inMeasureEndTick, 0));
    inLocation.tickTimePosition = inTick;
    reportAdjusted(inDiagnostics, std::move(inLocation), inName, inTick, clamped);
    return clamped;
}

bool staffAttributesHasStaffDetails(const api::StaffData &inStaff)
{
    return inStaff.staffLines >= 0 || inStaff.staffSize >= 0.0 || !inStaff.staffTunings.empty() ||
           inStaff.capo.has_value() || inStaff.showFrets != api::ShowFrets::unspecified;
}

std::vector<StaffAttributesChange> makeStaffAttributesChanges(const api::StaffData &inStaff, int inMeasureEndTick,
                                                              const DiagnosticsContext &inDiagnostics,
                                                              api::Location inLocation)
{
    const std::string staffNumber = std::to_string(inLocation.staffIndex + 1);

    auto clefs = inStaff.clefs;
    for (auto &clef : clefs)
    {
        clef.tickTimePosition =
            staffAttributesClampedTick(clef.tickTimePosition, inMeasureEndTick, inDiagnostics, inLocation, "clef tick");
    }

    const auto isEarlierClef = [](const api::ClefData &inLeft, const api::ClefData &inRight) {
        return inLeft.tickTimePosition < inRight.tickTimePosition;
    };
    if (!std::is_sorted(clefs.cbegin(), clefs.cend(), isEarlierClef))
    {
        std::stable_sort(clefs.begin(), clefs.end(), isEarlierClef);
        inDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted, inLocation,
                             "the clefs of staff " + staffNumber +
                                 " are not in tick order; they are written in tick order");
    }

    // MusicXML only allows <line-detail> after <staff-lines>, so line details without a line count
    // cannot be written.
    if (inStaff.staffLines < 0 && !inStaff.lineDetails.empty())
    {
        auto location = inLocation;
        location.tickTimePosition = inStaff.staffDetailsTickTimePosition;
        inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, std::move(location),
                             "staff line details are not written because the staff does not have a line count");
    }

    std::vector<StaffAttributesChange> changes;
    const auto changeAt = [&changes](int inTick) -> StaffAttributesChange & {
        const auto found =
            std::find_if(changes.begin(), changes.end(), [inTick](const StaffAttributesChange &inChange) {
                return inChange.tickTimePosition == inTick;
            });
        if (found != changes.end())
        {
            return *found;
        }
        changes.emplace_back();
        changes.back().tickTimePosition = inTick;
        return changes.back();
    };

    for (const auto &clef : clefs)
    {
        changeAt(clef.tickTimePosition).clefs.push_back(clef);
    }

    if (staffAttributesHasStaffDetails(inStaff))
    {
        const int tick = staffAttributesClampedTick(inStaff.staffDetailsTickTimePosition, inMeasureEndTick,
                                                    inDiagnostics, inLocation, "staff-details tick");
        changeAt(tick).hasStaffDetails = true;
    }

    std::stable_sort(changes.begin(), changes.end(),
                     [](const StaffAttributesChange &inLeft, const StaffAttributesChange &inRight) {
                         return inLeft.tickTimePosition < inRight.tickTimePosition;
                     });
    return changes;
}

} // namespace impl
} // namespace mx
