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

bool isStaffDetailsEmpty(const api::StaffDetailsData &inDetails)
{
    return inDetails.staffType == api::StaffType::unspecified && !inDetails.staffLines.has_value() &&
           inDetails.lineDetails.empty() && inDetails.staffTunings.empty() && !inDetails.capo.has_value() &&
           inDetails.showFrets == api::ShowFrets::unspecified && !inDetails.staffSize.has_value() &&
           !inDetails.staffScaling.has_value() && inDetails.printObject == api::Bool::unspecified &&
           inDetails.printSpacing == api::Bool::unspecified;
}

// Replaces ioEarlier with inLater when inLater is not inUnset, and adds inName to ioConflicts when
// both were set to different values.
template <typename T>
void mergeStaffDetailsSetting(T &ioEarlier, const T &inLater, const T &inUnset, const char *inName,
                              std::vector<std::string> &ioConflicts)
{
    if (inLater == inUnset)
    {
        return;
    }
    if (ioEarlier != inUnset && ioEarlier != inLater)
    {
        ioConflicts.emplace_back(inName);
    }
    ioEarlier = inLater;
}

std::vector<std::string> mergeStaffDetails(api::StaffDetailsData &ioEarlier, const api::StaffDetailsData &inLater)
{
    std::vector<std::string> conflicts;
    mergeStaffDetailsSetting(ioEarlier.staffType, inLater.staffType, api::StaffType::unspecified, "staff-type",
                             conflicts);

    // Line details belong to the line count they were written with, so a later line count brings
    // its own line details, even none.
    if (inLater.staffLines.has_value())
    {
        if (ioEarlier.staffLines.has_value())
        {
            if (*ioEarlier.staffLines != *inLater.staffLines)
            {
                conflicts.emplace_back("staff-lines");
            }
            if (ioEarlier.lineDetails != inLater.lineDetails)
            {
                conflicts.emplace_back("line-detail");
            }
        }
        ioEarlier.staffLines = inLater.staffLines;
        ioEarlier.lineDetails = inLater.lineDetails;
    }
    else if (!inLater.lineDetails.empty())
    {
        ioEarlier.lineDetails = inLater.lineDetails;
    }

    mergeStaffDetailsSetting(ioEarlier.staffTunings, inLater.staffTunings, std::vector<api::StaffTuningData>{},
                             "staff-tuning", conflicts);
    mergeStaffDetailsSetting(ioEarlier.capo, inLater.capo, std::optional<int>{}, "capo", conflicts);
    mergeStaffDetailsSetting(ioEarlier.showFrets, inLater.showFrets, api::ShowFrets::unspecified, "show-frets",
                             conflicts);
    mergeStaffDetailsSetting(ioEarlier.staffSize, inLater.staffSize, std::optional<double>{}, "staff-size", conflicts);
    mergeStaffDetailsSetting(ioEarlier.staffScaling, inLater.staffScaling, std::optional<double>{}, "scaling",
                             conflicts);
    mergeStaffDetailsSetting(ioEarlier.printObject, inLater.printObject, api::Bool::unspecified, "print-object",
                             conflicts);
    mergeStaffDetailsSetting(ioEarlier.printSpacing, inLater.printSpacing, api::Bool::unspecified, "print-spacing",
                             conflicts);
    return conflicts;
}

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

// Sorts inItems by tick, keeping the order of items at one tick, and reports when they were not in
// tick order.
template <typename T>
void staffAttributesSortByTick(std::vector<T> &ioItems, const DiagnosticsContext &inDiagnostics,
                               const api::Location &inLocation, const std::string &inWhat)
{
    const auto isEarlier = [](const T &inLeft, const T &inRight) {
        return inLeft.tickTimePosition < inRight.tickTimePosition;
    };
    if (std::is_sorted(ioItems.cbegin(), ioItems.cend(), isEarlier))
    {
        return;
    }
    std::stable_sort(ioItems.begin(), ioItems.end(), isEarlier);
    inDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted, inLocation,
                         inWhat + " of staff " + std::to_string(inLocation.staffIndex + 1) +
                             " are not in tick order; they are written in tick order");
}

std::vector<StaffAttributesChange> makeStaffAttributesChanges(const api::StaffData &inStaff, int inMeasureEndTick,
                                                              const DiagnosticsContext &inDiagnostics,
                                                              api::Location inLocation)
{
    const std::string staffNumber = std::to_string(inLocation.staffIndex + 1);
    const auto locationAt = [&inLocation](int inTick) {
        auto location = inLocation;
        location.tickTimePosition = inTick;
        return location;
    };

    auto clefs = inStaff.clefs;
    for (auto &clef : clefs)
    {
        clef.tickTimePosition =
            staffAttributesClampedTick(clef.tickTimePosition, inMeasureEndTick, inDiagnostics, inLocation, "clef tick");
    }
    auto details = inStaff.staffDetails;
    for (auto &entry : details)
    {
        entry.tickTimePosition = staffAttributesClampedTick(entry.tickTimePosition, inMeasureEndTick, inDiagnostics,
                                                            inLocation, "staff-details tick");
    }

    staffAttributesSortByTick(clefs, inDiagnostics, inLocation, "the clefs");
    staffAttributesSortByTick(details, inDiagnostics, inLocation, "the staff-details changes");

    std::vector<api::StaffDetailsData> merged;
    for (const auto &entry : details)
    {
        if (merged.empty() || merged.back().tickTimePosition != entry.tickTimePosition)
        {
            merged.push_back(entry);
            continue;
        }
        const int tick = entry.tickTimePosition;
        inDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted, locationAt(tick),
                             "two staff-details changes of staff " + staffNumber + " at tick " + std::to_string(tick) +
                                 " are written as one");
        for (const auto &name : mergeStaffDetails(merged.back(), entry))
        {
            inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, locationAt(tick),
                                 "two staff-details changes of staff " + staffNumber + " at tick " +
                                     std::to_string(tick) + " both set " + name + "; the later value is written");
        }
    }

    for (auto &entry : merged)
    {
        // MusicXML only allows <line-detail> after <staff-lines>, and the scaling of a staff only
        // with its <staff-size>.
        if (!entry.staffLines.has_value() && !entry.lineDetails.empty())
        {
            inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData,
                                 locationAt(entry.tickTimePosition),
                                 "staff line details are not written because the staff does not have a line count");
            entry.lineDetails.clear();
        }
        if (!entry.staffSize.has_value() && entry.staffScaling.has_value())
        {
            inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData,
                                 locationAt(entry.tickTimePosition),
                                 "staff scaling is not written because the staff does not have a staff size");
            entry.staffScaling.reset();
        }
    }
    merged.erase(std::remove_if(merged.begin(), merged.end(), isStaffDetailsEmpty), merged.end());

    // Both lists are in tick order, so the changes are built in tick order by walking them together.
    std::vector<StaffAttributesChange> changes;
    const auto changeAt = [&changes](int inTick) -> StaffAttributesChange & {
        if (changes.empty() || changes.back().tickTimePosition != inTick)
        {
            changes.emplace_back();
            changes.back().tickTimePosition = inTick;
        }
        return changes.back();
    };
    auto clefIter = clefs.cbegin();
    auto detailsIter = merged.cbegin();
    while (clefIter != clefs.cend() || detailsIter != merged.cend())
    {
        const bool isClefNext =
            detailsIter == merged.cend() ||
            (clefIter != clefs.cend() && clefIter->tickTimePosition <= detailsIter->tickTimePosition);
        if (isClefNext)
        {
            changeAt(clefIter->tickTimePosition).clefs.push_back(*clefIter);
            ++clefIter;
        }
        else
        {
            changeAt(detailsIter->tickTimePosition).staffDetails = *detailsIter;
            ++detailsIter;
        }
    }
    return changes;
}

} // namespace impl
} // namespace mx
