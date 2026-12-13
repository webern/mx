// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/DirectionPlacement.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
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
// numbers separately.
static std::uint8_t directionPlacementLineKinds(const api::DirectionData &inDirection)
{
    std::uint8_t kinds = 0;
    for (const auto &type : inDirection.directionTypes)
    {
        if (type.isWedgeStart() || type.isWedgeStop())
        {
            kinds |= std::uint8_t{1};
        }
        else if (type.isOttavaStart() || type.isOttavaStop())
        {
            kinds |= std::uint8_t{2};
        }
        else if (type.isBracketStart() || type.isBracketStop())
        {
            kinds |= std::uint8_t{4};
        }
        else if (type.isDashesStart() || type.isDashesStop())
        {
            kinds |= std::uint8_t{8};
        }
        else if (type.isPedal())
        {
            kinds |= std::uint8_t{16};
        }
    }
    return kinds;
}

static int directionPlacementTick(const api::DirectionData &inDirection)
{
    return std::max(0, inDirection.tickTimePosition);
}

bool isGraceGroupStart(const api::NoteData *inPrevious, const api::NoteData &inNote)
{
    if (!inNote.isGrace)
    {
        return false;
    }
    const bool isLaterChordNote = inNote.isChord && inPrevious != nullptr && inPrevious->isChord &&
                                  inPrevious->isGrace && inPrevious->tickTimePosition == inNote.tickTimePosition;
    return !isLaterChordNote;
}

// The number of grace groups the pass writes at inTick.
static int directionPlacementGraceCount(const VoicePass &inPass, int inTick)
{
    const auto &notes = inPass.notes();
    int count = 0;
    for (std::size_t index = 0; index < notes.size(); ++index)
    {
        const api::NoteData *previous = index == 0 ? nullptr : &notes.at(index - 1);
        if (notes.at(index).tickTimePosition == inTick && isGraceGroupStart(previous, notes.at(index)))
        {
            ++count;
        }
    }
    return count;
}

// The number of the pass's grace groups at inTick that come before grace group inIndex of the voice
// keyed inVoice, or nullopt when the pass does not write that grace group.
static std::optional<int> directionPlacementGracesBefore(const VoicePass &inPass, int inVoice, int inIndex, int inTick)
{
    const auto &notes = inPass.notes();
    int passCount = 0;
    int voiceCount = 0;
    for (std::size_t index = 0; index < notes.size(); ++index)
    {
        const api::NoteData *previous = index == 0 ? nullptr : &notes.at(index - 1);
        if (notes.at(index).tickTimePosition != inTick || !isGraceGroupStart(previous, notes.at(index)))
        {
            continue;
        }
        if (inPass.written.at(index).voice->first == inVoice)
        {
            if (voiceCount == inIndex)
            {
                return passCount;
            }
            ++voiceCount;
        }
        ++passCount;
    }
    return std::nullopt;
}

std::vector<int> directionGracesBeforeNotes(const VoicePass &inPass)
{
    const auto &notes = inPass.notes();
    std::vector<int> result;
    result.reserve(notes.size());
    int count = 0;
    for (std::size_t index = 0; index < notes.size(); ++index)
    {
        const auto &note = notes.at(index);
        const api::NoteData *previous = index == 0 ? nullptr : &notes.at(index - 1);
        const bool isFirstAtTick = previous == nullptr || previous->tickTimePosition != note.tickTimePosition;
        if (isFirstAtTick)
        {
            count = 0;
        }
        // The first note at a tick, each grace group and the first note after the grace notes.
        const bool isAfterGraces = !note.isGrace && previous != nullptr && previous->isGrace && !isFirstAtTick;
        if (isFirstAtTick || isGraceGroupStart(previous, note) || isAfterGraces)
        {
            result.push_back(count);
        }
        else
        {
            result.push_back(-1);
        }
        if (isGraceGroupStart(previous, note))
        {
            ++count;
        }
    }
    return result;
}

// The pass and tick for a direction that does not name a grace note, among the passes from
// inFirstPass on.
static DirectionSlot directionPlacementChooseTick(const api::DirectionData &inDirection,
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

// The slot for one direction, among the passes from inFirstPass on.
static DirectionSlot directionPlacementChoose(const api::DirectionData &inDirection,
                                              const std::vector<VoicePass> &inPasses, std::size_t inFirstPass)
{
    const int tick = directionPlacementTick(inDirection);
    if (inDirection.beforeGraceNote.has_value())
    {
        const auto &graceNote = *inDirection.beforeGraceNote;
        for (std::size_t pass = inFirstPass; pass < inPasses.size(); ++pass)
        {
            if (isDirectionPlacementNegative(inPasses.at(pass)))
            {
                continue;
            }
            const auto graces =
                directionPlacementGracesBefore(inPasses.at(pass), graceNote.voice, graceNote.index, tick);
            if (graces.has_value())
            {
                return DirectionSlot{pass, tick, *graces};
            }
        }
    }

    // After every grace note at the tick.
    std::size_t firstPass = inFirstPass;
    for (std::size_t pass = inFirstPass; pass < inPasses.size(); ++pass)
    {
        if (!isDirectionPlacementNegative(inPasses.at(pass)) &&
            directionPlacementGraceCount(inPasses.at(pass), tick) > 0)
        {
            firstPass = pass;
        }
    }
    auto slot = directionPlacementChooseTick(inDirection, inPasses, firstPass);
    if (slot.pass < inPasses.size())
    {
        slot.graces = directionPlacementGraceCount(inPasses.at(slot.pass), slot.tick);
    }
    return slot;
}

std::vector<DirectionSlot> placeDirections(const std::vector<api::DirectionData> &inDirections,
                                           const std::vector<VoicePass> &inPasses)
{
    std::vector<DirectionSlot> slots;
    slots.reserve(inDirections.size());
    for (std::size_t index = 0; index < inDirections.size(); ++index)
    {
        const auto &direction = inDirections.at(index);
        const std::uint8_t lineKinds = directionPlacementLineKinds(direction);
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
        for (std::size_t earlier = 0; earlier < index; ++earlier)
        {
            const auto &earlierDirection = inDirections.at(earlier);
            const auto &earlierSlot = slots.at(earlier);
            const bool isSameLineKind = (directionPlacementLineKinds(earlierDirection) & lineKinds) != 0;
            const bool isConstraint = isSameLineKind || directionPlacementTick(earlierDirection) == tick;
            if (isConstraint && earlierSlot.pass == slot.pass && earlierSlot.tick == slot.tick)
            {
                slot.graces = std::max(slot.graces, earlierSlot.graces);
            }
        }
        slots.push_back(slot);
    }
    return slots;
}
} // namespace impl
} // namespace mx
