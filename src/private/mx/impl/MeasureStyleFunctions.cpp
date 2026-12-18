// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/MeasureStyleFunctions.h"
#include "mx/core/OptRef.h"
#include "mx/core/generated/BeatRepeat.h"
#include "mx/core/generated/Empty.h"
#include "mx/core/generated/MeasureRepeat.h"
#include "mx/core/generated/MeasureStyle.h"
#include "mx/core/generated/MeasureStyleChoice.h"
#include "mx/core/generated/PositiveInteger.h"
#include "mx/core/generated/PositiveIntegerOrEmpty.h"
#include "mx/core/generated/Slash.h"
#include "mx/core/generated/SlashGroup.h"
#include "mx/core/generated/SlashGroupGroup.h"
#include "mx/core/generated/StaffNumber.h"
#include "mx/core/generated/StartStop.h"
#include "mx/core/generated/YesNo.h"
#include "mx/impl/Converter.h"
#include "mx/impl/FontFunctions.h"
#include "mx/impl/PrintFunctions.h"

#include <algorithm>
#include <string>

namespace mx
{
namespace impl
{

MeasureStyleFormatting readMeasureStyleFormatting(const core::MeasureStyle &measureStyle)
{
    MeasureStyleFormatting formatting;
    formatting.fontData = getFontData(measureStyle);
    if (measureStyle.color().has_value())
    {
        formatting.color = getColor(measureStyle);
    }
    return formatting;
}

void writeMeasureStyleFormatting(const api::FontData &fontData, const std::optional<api::ColorData> &color,
                                 core::MeasureStyle &outMeasureStyle)
{
    setAttributesFromFontData(fontData, outMeasureStyle);
    if (color.has_value())
    {
        setAttributesFromColorData(*color, outMeasureStyle);
    }
}

bool slashNotationContinues(const api::SlashNotationChoice &a, const api::SlashNotationChoice &b)
{
    auto left = a;
    auto right = b;
    left.tickTimePosition = 0;
    left.stopTickTimePosition.reset();
    right.tickTimePosition = 0;
    right.stopTickTimePosition.reset();
    return left == right;
}

// The name MusicXML gives a voice in <voice> and <except-voice>.
std::string measureStyleVoiceName(int voiceKey, const api::VoiceData &voice)
{
    return voice.label.empty() ? std::to_string(voiceKey + 1) : voice.label;
}

bool isMeasureStyleStart(const core::MeasureStyleChoice &choice)
{
    switch (choice.kind())
    {
    case core::MeasureStyleChoice::Kind::measureRepeat:
        return choice.asMeasureRepeat().type().tag() == core::StartStop::Tag::start;
    case core::MeasureStyleChoice::Kind::beatRepeat:
        return choice.asBeatRepeat().type().tag() == core::StartStop::Tag::start;
    case core::MeasureStyleChoice::Kind::slash:
        return choice.asSlash().type().tag() == core::StartStop::Tag::start;
    case core::MeasureStyleChoice::Kind::multipleRest:
    default:
        return false;
    }
}

api::MeasureRepeatData readMeasureRepeat(const core::MeasureRepeat &repeat)
{
    api::MeasureRepeatData data;
    if (repeat.value().isPositiveInteger())
    {
        data.measures = repeat.value().asPositiveInteger();
    }
    if (repeat.slashes().has_value())
    {
        data.slashes = repeat.slashes()->value();
    }
    return data;
}

// Reads the slash beat and the excepted voices. A voice name that matches none of the staff's
// voices is kept as a voice key when it is a number, and dropped otherwise.
void readMeasureStyleSlashGroup(core::OptRef<core::SlashGroup> group, const api::StaffData &staff,
                                api::SlashNotationChoice &outChoice, const DiagnosticsContext &diagnostics,
                                const api::Location &location)
{
    if (!group.has_value())
    {
        return;
    }

    if (group->group().has_value())
    {
        const Converter converter;
        outChoice.beatDurationName = converter.convert(group->group()->slashType());
        outChoice.beatDots = static_cast<int>(group->group()->slashDot().size());
    }

    for (const auto &exceptVoice : group->exceptVoice())
    {
        const std::string name{exceptVoice};
        const auto match = std::find_if(staff.voices.cbegin(), staff.voices.cend(), [&name](const auto &pair) {
            return measureStyleVoiceName(pair.first, pair.second) == name;
        });

        if (match != staff.voices.cend())
        {
            outChoice.exceptVoices.push_back(match->first);
            continue;
        }

        const bool isNumber =
            !name.empty() && std::all_of(name.cbegin(), name.cend(), [](char c) { return c >= '0' && c <= '9'; });

        if (isNumber && name.size() < 9 && std::stoi(name) >= 1)
        {
            outChoice.exceptVoices.push_back(std::stoi(name) - 1);
            continue;
        }

        diagnostics.report(api::Severity::warning, api::DiagnosticCode::droppedData, location,
                           "except-voice '" + name + "' does not name a voice of the staff and is not read");
    }
}

api::SlashNotationChoice readSlashNotation(const core::MeasureStyleChoice &choice, int tick,
                                           const api::StaffData &staff, const DiagnosticsContext &diagnostics,
                                           const api::Location &location)
{
    const Converter converter;
    api::SlashNotationChoice result;

    if (choice.isBeatRepeat())
    {
        const auto &beatRepeat = choice.asBeatRepeat();
        api::BeatRepeatData data;
        if (beatRepeat.slashes().has_value())
        {
            data.slashes = beatRepeat.slashes()->value();
        }
        result = api::SlashNotationChoice{data};
        if (beatRepeat.useDots().has_value())
        {
            result.useDots = converter.convert(*beatRepeat.useDots());
        }
        readMeasureStyleSlashGroup(beatRepeat.slash(), staff, result, diagnostics, location);
    }
    else
    {
        const auto &slash = choice.asSlash();
        api::SlashData data;
        if (slash.useStems().has_value())
        {
            data.useStems = converter.convert(*slash.useStems());
        }
        result = api::SlashNotationChoice{data};
        if (slash.useDots().has_value())
        {
            result.useDots = converter.convert(*slash.useDots());
        }
        readMeasureStyleSlashGroup(slash.slash(), staff, result, diagnostics, location);
    }

    result.tickTimePosition = tick;
    return result;
}

// Replays one staff's events, in tick order, against the styles the previous measure left open.
void applyStaffMeasureStyleEvents(const std::vector<const MeasureStyleEvent *> &events, api::StaffData &ioStaff,
                                  OpenMeasureStyles &ioOpen, const DiagnosticsContext &diagnostics,
                                  const api::Location &location)
{
    // A measure repeat covers whole measures: a start anywhere in the measure covers it, and a stop
    // anywhere in it ends the run at its opening barline.
    std::optional<api::MeasureRepeatData> measureRepeat = ioOpen.measureRepeat;
    bool isMeasureRepeatStarted = false;

    // Slash notation and beat repeats cover ticks. Only the last entry can be open.
    std::vector<api::SlashNotationChoice> entries;
    bool isLastEntryOpen = false;
    if (ioOpen.slashNotation.has_value())
    {
        entries.push_back(*ioOpen.slashNotation);
        entries.back().tickTimePosition = 0;
        entries.back().stopTickTimePosition.reset();
        isLastEntryOpen = true;
    }

    const auto closeOpenEntry = [&entries, &isLastEntryOpen](int tick) {
        if (!isLastEntryOpen)
        {
            return;
        }
        isLastEntryOpen = false;
        if (tick <= entries.back().tickTimePosition)
        {
            entries.pop_back();
        }
        else
        {
            entries.back().stopTickTimePosition = tick;
        }
    };

    for (const auto *event : events)
    {
        const auto &choice = event->choice;
        const bool isStart = isMeasureStyleStart(choice);

        if (choice.isMeasureRepeat())
        {
            if (isStart)
            {
                measureRepeat = readMeasureRepeat(choice.asMeasureRepeat());
                measureRepeat->fontData = event->formatting.fontData;
                measureRepeat->color = event->formatting.color;
                ioOpen.measureRepeat = measureRepeat;
                isMeasureRepeatStarted = true;
            }
            else
            {
                if (!isMeasureRepeatStarted)
                {
                    measureRepeat.reset();
                }
                ioOpen.measureRepeat.reset();
            }
        }
        else if (choice.isSlash() || choice.isBeatRepeat())
        {
            closeOpenEntry(event->tickTimePosition);
            if (isStart)
            {
                entries.push_back(readSlashNotation(choice, event->tickTimePosition, ioStaff, diagnostics, location));
                entries.back().fontData = event->formatting.fontData;
                entries.back().color = event->formatting.color;
                isLastEntryOpen = true;
            }
        }
    }

    ioStaff.measureRepeat = measureRepeat;
    ioStaff.slashNotation = std::move(entries);
    if (isLastEntryOpen)
    {
        ioOpen.slashNotation = ioStaff.slashNotation.back();
    }
    else
    {
        ioOpen.slashNotation.reset();
    }
}

void applyMeasureStyleEvents(std::vector<MeasureStyleEvent> events, std::vector<api::StaffData> &ioStaves,
                             std::vector<OpenMeasureStyles> &ioOpen, const DiagnosticsContext &diagnostics,
                             const api::Location &location)
{
    const int staffCount = static_cast<int>(ioStaves.size());
    ioOpen.resize(ioStaves.size());

    std::stable_sort(events.begin(), events.end(), [](const MeasureStyleEvent &a, const MeasureStyleEvent &b) {
        return a.tickTimePosition < b.tickTimePosition;
    });

    for (const auto &event : events)
    {
        if (event.staffIndex >= staffCount)
        {
            auto eventLocation = location;
            eventLocation.tickTimePosition = event.tickTimePosition;
            diagnostics.report(api::Severity::warning, api::DiagnosticCode::droppedData, std::move(eventLocation),
                               "measure-style staff number " + std::to_string(event.staffIndex + 1) +
                                   " is out of range and is not read");
        }
    }

    for (int staffIndex = 0; staffIndex < staffCount; ++staffIndex)
    {
        std::vector<const MeasureStyleEvent *> staffEvents;
        for (const auto &event : events)
        {
            if (event.staffIndex == api::INDEX_UNSPECIFIED || event.staffIndex == staffIndex)
            {
                staffEvents.push_back(&event);
            }
        }

        auto staffLocation = location;
        staffLocation.staffIndex = staffIndex;
        applyStaffMeasureStyleEvents(staffEvents, ioStaves.at(static_cast<size_t>(staffIndex)),
                                     ioOpen.at(static_cast<size_t>(staffIndex)), diagnostics, staffLocation);
    }
}

core::PositiveInteger measureStylePositive(int value, const char *what, const DiagnosticsContext &diagnostics,
                                           const api::Location &location)
{
    if (value < 1)
    {
        diagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted, location,
                           std::string{what} + " " + std::to_string(value) + " is below 1 and is written as 1");
        return core::PositiveInteger{1};
    }
    return core::PositiveInteger{value};
}

core::MeasureStyleChoice makeMeasureRepeatStart(const api::MeasureRepeatData &data,
                                                const DiagnosticsContext &diagnostics, const api::Location &location)
{
    core::MeasureRepeat repeat;
    repeat.setType(core::StartStop::start());
    repeat.setValue(core::PositiveIntegerOrEmpty::positiveInteger(
        measureStylePositive(data.measures, "measure repeat measures", diagnostics, location).value()));
    if (data.slashes.has_value())
    {
        repeat.setSlashes(measureStylePositive(*data.slashes, "measure repeat slashes", diagnostics, location));
    }
    return core::MeasureStyleChoice::measureRepeat(std::move(repeat));
}

core::MeasureStyleChoice makeMeasureRepeatStop()
{
    core::MeasureRepeat repeat;
    repeat.setType(core::StartStop::stop());
    repeat.setValue(core::PositiveIntegerOrEmpty::empty());
    return core::MeasureStyleChoice::measureRepeat(std::move(repeat));
}

std::optional<core::SlashGroup> makeMeasureStyleSlashGroup(const api::SlashNotationChoice &choice,
                                                           const api::StaffData &staff,
                                                           const DiagnosticsContext &diagnostics,
                                                           const api::Location &location,
                                                           core::PackContext &packContext)
{
    core::SlashGroup group{packContext};
    bool isUsed = false;

    if (choice.beatDurationName != api::DurationName::unspecified)
    {
        const Converter converter;
        core::SlashGroupGroup beat{packContext};
        beat.setSlashType(converter.convert(choice.beatDurationName));
        for (int i = 0; i < choice.beatDots; ++i)
        {
            beat.addSlashDot(core::Empty{});
        }
        group.setGroup(std::move(beat));
        isUsed = true;
    }
    else if (choice.beatDots > 0)
    {
        diagnostics.report(api::Severity::warning, api::DiagnosticCode::droppedData, location,
                           "slash beat dots are not written without a beat duration");
    }

    for (const int voiceKey : choice.exceptVoices)
    {
        const auto voice = staff.voices.find(voiceKey);
        if (voice != staff.voices.cend())
        {
            group.addExceptVoice(measureStyleVoiceName(voiceKey, voice->second));
        }
        else
        {
            group.addExceptVoice(std::to_string(voiceKey + 1));
        }
        isUsed = true;
    }

    if (!isUsed)
    {
        return std::nullopt;
    }
    return group;
}

core::MeasureStyleChoice makeSlashNotationStart(const api::SlashNotationChoice &choice, const api::StaffData &staff,
                                                const DiagnosticsContext &diagnostics, const api::Location &location,
                                                core::PackContext &packContext)
{
    const Converter converter;
    std::optional<core::YesNo> useDots;
    if (choice.useDots != api::Bool::unspecified)
    {
        useDots = converter.convert(choice.useDots);
    }

    if (choice.isBeatRepeat())
    {
        core::BeatRepeat beatRepeat{packContext};
        beatRepeat.setType(core::StartStop::start());
        const auto slashes = choice.beatRepeat().slashes;
        if (slashes.has_value())
        {
            beatRepeat.setSlashes(measureStylePositive(*slashes, "beat repeat slashes", diagnostics, location));
        }
        beatRepeat.setUseDots(useDots);
        beatRepeat.setSlash(makeMeasureStyleSlashGroup(choice, staff, diagnostics, location, packContext));
        return core::MeasureStyleChoice::beatRepeat(std::move(beatRepeat));
    }

    core::Slash slash{packContext};
    slash.setType(core::StartStop::start());
    slash.setUseDots(useDots);
    const auto useStems = choice.slash().useStems;
    if (useStems != api::Bool::unspecified)
    {
        slash.setUseStems(converter.convert(useStems));
    }
    slash.setSlash(makeMeasureStyleSlashGroup(choice, staff, diagnostics, location, packContext));
    return core::MeasureStyleChoice::slash(std::move(slash));
}

core::MeasureStyleChoice makeSlashNotationStop(const api::SlashNotationChoice &choice)
{
    if (choice.isBeatRepeat())
    {
        core::BeatRepeat beatRepeat;
        beatRepeat.setType(core::StartStop::stop());
        return core::MeasureStyleChoice::beatRepeat(std::move(beatRepeat));
    }

    core::Slash slash;
    slash.setType(core::StartStop::stop());
    return core::MeasureStyleChoice::slash(std::move(slash));
}

std::vector<api::SlashNotationChoice> sortedSlashNotation(const api::StaffData &staff)
{
    auto entries = staff.slashNotation;
    std::stable_sort(entries.begin(), entries.end(),
                     [](const api::SlashNotationChoice &a, const api::SlashNotationChoice &b) {
                         return a.tickTimePosition < b.tickTimePosition;
                     });
    return entries;
}

// A <measure-style> element holding choice. Stops are written without formatting.
core::MeasureStyle makeMeasureStyleElement(core::MeasureStyleChoice choice, core::PackContext &packContext,
                                           const api::FontData &fontData = {},
                                           const std::optional<api::ColorData> &color = std::nullopt)
{
    core::MeasureStyle style{packContext};
    writeMeasureStyleFormatting(fontData, color, style);
    style.setChoice(std::move(choice));
    return style;
}

struct MeasureStyleChange
{
    int tickTimePosition = 0;

    // The element to write, without its number attribute.
    core::MeasureStyle style;

    bool operator==(const MeasureStyleChange &other) const = default;
};

// The changes one staff makes, compared with the same staff in the previous measure.
std::vector<MeasureStyleChange> makeStaffMeasureStyleChanges(const api::StaffData *previous,
                                                             const api::StaffData &staff,
                                                             const DiagnosticsContext &diagnostics,
                                                             const api::Location &location,
                                                             core::PackContext &packContext)
{
    std::vector<MeasureStyleChange> changes;

    const std::optional<api::MeasureRepeatData> previousRepeat =
        previous != nullptr ? previous->measureRepeat : std::nullopt;
    const bool isRepeatContinued = previousRepeat.has_value() && staff.measureRepeat == previousRepeat;
    if (previousRepeat.has_value() && !isRepeatContinued)
    {
        changes.push_back({0, makeMeasureStyleElement(makeMeasureRepeatStop(), packContext)});
    }
    if (staff.measureRepeat.has_value() && !isRepeatContinued)
    {
        const auto &repeat = *staff.measureRepeat;
        changes.push_back({0, makeMeasureStyleElement(makeMeasureRepeatStart(repeat, diagnostics, location),
                                                      packContext, repeat.fontData, repeat.color)});
    }

    std::optional<api::SlashNotationChoice> previousOpen;
    if (previous != nullptr)
    {
        const auto previousEntries = sortedSlashNotation(*previous);
        if (!previousEntries.empty() && !previousEntries.back().stopTickTimePosition.has_value())
        {
            previousOpen = previousEntries.back();
        }
    }

    const auto entries = sortedSlashNotation(staff);
    const bool isSlashContinued = previousOpen.has_value() && !entries.empty() &&
                                  entries.front().tickTimePosition <= 0 &&
                                  slashNotationContinues(*previousOpen, entries.front());

    if (previousOpen.has_value() && !isSlashContinued)
    {
        changes.push_back({0, makeMeasureStyleElement(makeSlashNotationStop(*previousOpen), packContext)});
    }

    for (size_t i = 0; i < entries.size(); ++i)
    {
        const auto &entry = entries[i];
        const int start = std::max(entry.tickTimePosition, 0);
        if (i > 0 || !isSlashContinued)
        {
            changes.push_back({start, makeMeasureStyleElement(
                                          makeSlashNotationStart(entry, staff, diagnostics, location, packContext),
                                          packContext, entry.fontData, entry.color)});
        }

        std::optional<int> stop = entry.stopTickTimePosition;
        if (!stop.has_value() && i + 1 < entries.size())
        {
            // The next stretch begins where this one ends.
            stop = entries[i + 1].tickTimePosition;
        }

        if (stop.has_value())
        {
            if (*stop <= start && entry.stopTickTimePosition.has_value())
            {
                auto stopLocation = location;
                stopLocation.tickTimePosition = *stop;
                diagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted, std::move(stopLocation),
                                   "a slash notation stop at or before its start is written at the start");
            }
            changes.push_back(
                {std::max(*stop, start), makeMeasureStyleElement(makeSlashNotationStop(entry), packContext)});
        }
    }

    std::stable_sort(changes.begin(), changes.end(), [](const MeasureStyleChange &a, const MeasureStyleChange &b) {
        return a.tickTimePosition < b.tickTimePosition;
    });
    return changes;
}

std::vector<MeasureStyleWrite> makeMeasureStyleWrites(const api::MeasureData *previous, const api::MeasureData &measure,
                                                      int partStaffCount, const DiagnosticsContext &diagnostics,
                                                      const api::Location &location, core::PackContext &packContext)
{
    std::vector<std::vector<MeasureStyleChange>> staffChanges;
    for (size_t staffIndex = 0; staffIndex < measure.staves.size(); ++staffIndex)
    {
        const api::StaffData *previousStaff = nullptr;
        if (previous != nullptr && staffIndex < previous->staves.size())
        {
            previousStaff = &previous->staves[staffIndex];
        }

        auto staffLocation = location;
        staffLocation.staffIndex = static_cast<int>(staffIndex);
        staffChanges.push_back(makeStaffMeasureStyleChanges(previousStaff, measure.staves[staffIndex], diagnostics,
                                                            staffLocation, packContext));
    }

    std::vector<MeasureStyleWrite> writes;
    if (staffChanges.empty())
    {
        return writes;
    }

    // One element without a number speaks for every staff, so use it when the staves agree.
    const bool isMultiStaff = partStaffCount > 1;
    const bool isEveryStaffPresent = static_cast<int>(staffChanges.size()) == partStaffCount;
    const bool doStavesAgree =
        std::all_of(staffChanges.cbegin(), staffChanges.cend(),
                    [&staffChanges](const std::vector<MeasureStyleChange> &c) { return c == staffChanges.front(); });

    if (!isMultiStaff || (isEveryStaffPresent && doStavesAgree))
    {
        for (auto &change : staffChanges.front())
        {
            MeasureStyleWrite write;
            write.tickTimePosition = change.tickTimePosition;
            write.staffIndex = 0;
            write.style = std::move(change.style);
            writes.push_back(std::move(write));
        }
        return writes;
    }

    for (size_t staffIndex = 0; staffIndex < staffChanges.size(); ++staffIndex)
    {
        for (auto &change : staffChanges[staffIndex])
        {
            MeasureStyleWrite write;
            write.tickTimePosition = change.tickTimePosition;
            write.staffIndex = static_cast<int>(staffIndex);
            write.style = std::move(change.style);
            write.style.setNumber(core::StaffNumber{static_cast<int>(staffIndex) + 1});
            writes.push_back(std::move(write));
        }
    }
    return writes;
}

} // namespace impl
} // namespace mx
