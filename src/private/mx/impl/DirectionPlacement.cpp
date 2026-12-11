// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/DirectionPlacement.h"
#include "mx/api/MarkData.h"

#include <algorithm>
#include <optional>

namespace mx
{
namespace impl
{
// How a pass can reach a tick: not at all, between its notes, or where one of its notes starts or
// ends.
enum class DirectionReach
{
    none,
    gap,
    note
};

// The notes of a pass that start at one tick, such as a chord or a grace note and its main note, and
// where the write position stands after them.
struct DirectionPlacementGroup
{
    int tick = 0;
    int cursorAfter = 0;
};

static int directionPlacementNoteEnd(const api::NoteData &inNote)
{
    // a grace note does not take up time
    const int ticks = inNote.isGrace ? 0 : std::max(inNote.durationData.durationTimeTicks, 0);
    return inNote.tickTimePosition + ticks;
}

static std::vector<DirectionPlacementGroup> directionPlacementGroups(const VoicePass &inPass)
{
    // After the notes at one tick, MeasureWriter::advanceCursorIfNeeded moves the write position on by
    // the last of them.
    std::vector<DirectionPlacementGroup> groups;
    for (const auto &note : inPass.notes())
    {
        if (groups.empty() || groups.back().tick != note.tickTimePosition)
        {
            groups.push_back(DirectionPlacementGroup{note.tickTimePosition, note.tickTimePosition});
        }
        groups.back().cursorAfter = directionPlacementNoteEnd(note);
    }
    return groups;
}

static bool isDirectionPlacementNegative(const VoicePass &inPass)
{
    // MeasureWriter writes a note with a negative tick wherever the write position stands, so the
    // pass's times are not known.
    const auto &notes = inPass.notes();
    return std::any_of(notes.cbegin(), notes.cend(),
                       [](const api::NoteData &inNote) { return inNote.tickTimePosition < 0; });
}

static DirectionReach directionReach(const VoicePass &inPass, int inTick)
{
    const auto &notes = inPass.notes();
    if (notes.empty() || isDirectionPlacementNegative(inPass))
    {
        return DirectionReach::none;
    }

    bool isAtNote = false;
    for (const auto &note : notes)
    {
        const int end = directionPlacementNoteEnd(note);
        if (note.tickTimePosition < inTick && inTick < end)
        {
            return DirectionReach::none;
        }
        isAtNote = isAtNote || note.tickTimePosition == inTick || end == inTick;
    }

    // The write position can stop at the tick between two groups of notes, before the first or after
    // the last. It moves only forward between two notes of a pass, unless a <backup> comes before the
    // next note anyway, as it does before a pass's first note.
    const auto reach = isAtNote ? DirectionReach::note : DirectionReach::gap;
    std::optional<int> cursor;
    for (const auto &group : directionPlacementGroups(inPass))
    {
        const bool isBackupHere = !cursor.has_value() || group.tick < *cursor;
        if (inTick <= group.tick && (isBackupHere || inTick >= *cursor))
        {
            return reach;
        }
        cursor = group.cursorAfter;
    }

    return inTick >= *cursor ? reach : DirectionReach::none;
}

// The tick of the pass's last group of notes that starts at or before inTick, or nullopt if there is
// not one.
static std::optional<int> directionPlacementTickBefore(const VoicePass &inPass, int inTick)
{
    if (isDirectionPlacementNegative(inPass))
    {
        return std::nullopt;
    }

    std::optional<int> result;
    for (const auto &group : directionPlacementGroups(inPass))
    {
        if (group.tick <= inTick)
        {
            result = group.tick;
        }
    }
    return result;
}

// The kinds of line that a direction starts or stops, one bit for each kind that SpannerResolver
// numbers separately. Pedal marks are counted with pedal lines.
static unsigned directionPlacementLineKinds(const api::DirectionData &inDirection)
{
    unsigned kinds = 0;
    for (const auto &type : inDirection.directionTypes)
    {
        if (type.isWedgeStart() || type.isWedgeStop())
        {
            kinds |= 1u;
        }
        else if (type.isOttavaStart() || type.isOttavaStop())
        {
            kinds |= 2u;
        }
        else if (type.isBracketStart() || type.isBracketStop())
        {
            kinds |= 4u;
        }
        else if (type.isDashesStart() || type.isDashesStop())
        {
            kinds |= 8u;
        }
        else if (type.isPedal() || (type.isMark() && api::isMarkPedal(type.mark().markType)))
        {
            kinds |= 16u;
        }
    }
    return kinds;
}

static int directionPlacementTick(const api::DirectionData &inDirection)
{
    return std::max(0, inDirection.tickTimePosition);
}

// The slot for one direction, among the passes from inFirstPass on.
static DirectionSlot directionPlacementChoose(const api::DirectionData &inDirection,
                                              const std::vector<VoicePass> &inPasses, std::size_t inFirstPass)
{
    const int tick = directionPlacementTick(inDirection);
    std::optional<std::size_t> gapPass;
    for (std::size_t pass = inFirstPass; pass < inPasses.size(); ++pass)
    {
        const auto reach = directionReach(inPasses.at(pass), tick);
        if (reach == DirectionReach::note)
        {
            return DirectionSlot{pass, tick};
        }
        if (reach == DirectionReach::gap && !gapPass.has_value())
        {
            gapPass = pass;
        }
    }

    if (gapPass.has_value())
    {
        return DirectionSlot{*gapPass, tick};
    }

    // Without an <offset> of its own, the direction can take one that reaches its tick, so it does not
    // need to go to the end of the staff.
    if (!inDirection.offset.has_value() && inFirstPass == 0 && !inPasses.empty())
    {
        const auto before = directionPlacementTickBefore(inPasses.front(), tick);
        if (before.has_value())
        {
            return DirectionSlot{0, *before};
        }
    }

    return DirectionSlot{inPasses.size(), tick};
}

std::vector<DirectionSlot> placeDirections(const std::vector<api::DirectionData> &inDirections,
                                           const std::vector<VoicePass> &inPasses)
{
    std::vector<DirectionSlot> slots;
    slots.reserve(inDirections.size());
    for (std::size_t index = 0; index < inDirections.size(); ++index)
    {
        const auto &direction = inDirections.at(index);
        const unsigned lineKinds = directionPlacementLineKinds(direction);
        const int tick = directionPlacementTick(direction);
        std::size_t firstPass = 0;
        for (std::size_t earlier = 0; earlier < index; ++earlier)
        {
            const auto &earlierDirection = inDirections.at(earlier);
            const bool isSameLineKind = (directionPlacementLineKinds(earlierDirection) & lineKinds) != 0;
            if (isSameLineKind || directionPlacementTick(earlierDirection) == tick)
            {
                firstPass = std::max(firstPass, slots.at(earlier).pass);
            }
        }

        auto slot = directionPlacementChoose(direction, inPasses, 0);
        if (slot.pass < firstPass)
        {
            slot = directionPlacementChoose(direction, inPasses, firstPass);
        }
        slots.push_back(slot);
    }
    return slots;
}
} // namespace impl
} // namespace mx
