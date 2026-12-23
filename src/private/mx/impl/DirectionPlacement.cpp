// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/DirectionPlacement.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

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

// The start or stop of a spanner in a direction. A spanner is a mark drawn from one note to a later
// one: a wedge (hairpin), an octave shift, a bracket, dashes, or a pedal marking. kind has one bit
// for each kind that SpannerResolver numbers separately, and number is the MusicXML number
// attribute that tells overlapping spanners of one kind apart.
struct DirectionPlacementSpannerEnd
{
    std::uint8_t kind;
    api::SpannerNumber number;
};

// The spanner starts and stops in a direction.
static std::vector<DirectionPlacementSpannerEnd> directionPlacementSpannerEnds(const api::DirectionData &inDirection)
{
    std::vector<DirectionPlacementSpannerEnd> ends;
    for (const auto &type : inDirection.directionTypes)
    {
        if (type.isWedgeStart())
        {
            ends.push_back(DirectionPlacementSpannerEnd{1, type.wedgeStart().number});
        }
        else if (type.isWedgeStop())
        {
            ends.push_back(DirectionPlacementSpannerEnd{1, type.wedgeStop().number});
        }
        else if (type.isOttavaStart())
        {
            ends.push_back(DirectionPlacementSpannerEnd{2, type.ottavaStart().spannerStart.number});
        }
        else if (type.isOttavaStop())
        {
            ends.push_back(DirectionPlacementSpannerEnd{2, type.ottavaStop().spannerStop.number});
        }
        else if (type.isBracketStart())
        {
            ends.push_back(DirectionPlacementSpannerEnd{4, type.bracketStart().number});
        }
        else if (type.isBracketStop())
        {
            ends.push_back(DirectionPlacementSpannerEnd{4, type.bracketStop().number});
        }
        else if (type.isDashesStart())
        {
            ends.push_back(DirectionPlacementSpannerEnd{8, type.dashesStart().number});
        }
        else if (type.isDashesStop())
        {
            ends.push_back(DirectionPlacementSpannerEnd{8, type.dashesStop().number});
        }
        else if (type.isPedal())
        {
            ends.push_back(DirectionPlacementSpannerEnd{16, type.pedal().number});
        }
    }
    return ends;
}

// True when two directions start or stop the same kind of spanner, which SpannerResolver pairs and
// numbers in the order they are written. With inIsNumberUsed, the two ends must also have numbers
// that SpannerResolver can pair with each other: two spanners with different explicit numbers
// never pair, so their order does not matter. Without inIsNumberUsed, any two ends of the same kind
// pair.
static bool isDirectionPlacementSpannerPair(const std::vector<DirectionPlacementSpannerEnd> &inEnds,
                                            const std::vector<DirectionPlacementSpannerEnd> &inOtherEnds,
                                            bool inIsNumberUsed)
{
    for (const auto &end : inEnds)
    {
        for (const auto &other : inOtherEnds)
        {
            if (end.kind == other.kind && (!inIsNumberUsed || end.number == other.number))
            {
                return true;
            }
        }
    }
    return false;
}

static int directionPlacementTick(const api::DirectionData &inDirection)
{
    return std::max(0, inDirection.tickTimePosition);
}

bool isFiguredBassWritten(const api::DirectionData &inDirection)
{
    return std::any_of(inDirection.figuredBasses.cbegin(), inDirection.figuredBasses.cend(),
                       [](const api::FiguredBassData &inFiguredBass) { return !inFiguredBass.figures.empty(); });
}

int figuredBassTicks(const api::DirectionData &inDirection)
{
    int ticks = 0;
    for (const auto &figuredBass : inDirection.figuredBasses)
    {
        if (!figuredBass.figures.empty())
        {
            ticks += std::max(figuredBass.durationTimeTicks, 0);
        }
    }
    return ticks;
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

// One grace group of a voice: the pass that writes it, and how many of that pass's grace groups at
// the same tick come before it.
struct DirectionPlacementGrace
{
    std::size_t pass = 0;
    int passGracesBefore = 0;
};

// The grace groups of the voice keyed inVoice at inTick, in the order they are written.
static std::vector<DirectionPlacementGrace> directionPlacementVoiceGraces(const std::vector<VoicePass> &inPasses,
                                                                          int inVoice, int inTick)
{
    std::vector<DirectionPlacementGrace> result;
    for (std::size_t pass = 0; pass < inPasses.size(); ++pass)
    {
        const auto &voicePass = inPasses.at(pass);
        if (isDirectionPlacementNegative(voicePass))
        {
            continue;
        }
        const auto &notes = voicePass.notes();
        int passCount = 0;
        for (std::size_t index = 0; index < notes.size(); ++index)
        {
            const api::NoteData *previous = index == 0 ? nullptr : &notes.at(index - 1);
            if (notes.at(index).tickTimePosition != inTick || !isGraceGroupStart(previous, notes.at(index)))
            {
                continue;
            }
            if (voicePass.written.at(index).voice->first == inVoice)
            {
                result.push_back(DirectionPlacementGrace{pass, passCount});
            }
            ++passCount;
        }
    }
    return result;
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

// The index of the note of the pass that a direction at inTick, after inGraces of the pass's grace
// groups there, is written just before, or the number of notes when it is written after the last.
static std::size_t directionPlacementNoteAfter(const VoicePass &inPass, int inTick, int inGraces)
{
    const auto &notes = inPass.notes();
    const auto gracesBeforeNotes = directionGracesBeforeNotes(inPass);
    for (std::size_t index = 0; index < notes.size(); ++index)
    {
        const int gracesBefore = gracesBeforeNotes.at(index);
        const int tick = notes.at(index).tickTimePosition;
        if (gracesBefore >= 0 && (inTick < tick || (inTick == tick && inGraces <= gracesBefore)))
        {
            return index;
        }
    }
    return notes.size();
}

// The pass and tick for a direction, among the passes from inFirstPass on. A pass with a note that
// starts or ends at the tick comes first, and of those, the first without grace notes at the tick,
// so that the direction does not stand next to another voice's grace notes when a voice without them
// has a note there (spannerStartsBeforeGraceNoteAfterOtherVoice). On a staff without grace notes at the
// tick, that is the first such pass.
static DirectionSlot directionPlacementChooseTick(const api::DirectionData &inDirection,
                                                  const std::vector<VoicePass> &inPasses, std::size_t inFirstPass)
{
    const int tick = directionPlacementTick(inDirection);
    std::optional<std::size_t> notePass;
    std::optional<std::size_t> gapPass;
    for (std::size_t pass = inFirstPass; pass < inPasses.size(); ++pass)
    {
        const auto reach = directionReach(inPasses.at(pass), tick);
        if (reach == DirectionReach::note)
        {
            if (directionPlacementGraceCount(inPasses.at(pass), tick) == 0)
            {
                return DirectionSlot{pass, tick};
            }
            if (!notePass.has_value())
            {
                notePass = pass;
            }
        }
        if (reach == DirectionReach::gap && !gapPass.has_value())
        {
            gapPass = pass;
        }
    }

    if (notePass.has_value())
    {
        return DirectionSlot{*notePass, tick};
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

// The slot for a direction without a grace note position, among the passes from inFirstPass on: after
// every grace group of its pass at its tick.
static DirectionSlot directionPlacementChooseUnpositioned(const api::DirectionData &inDirection,
                                                          const std::vector<VoicePass> &inPasses,
                                                          std::size_t inFirstPass)
{
    auto slot = directionPlacementChooseTick(inDirection, inPasses, inFirstPass);
    if (slot.pass < inPasses.size())
    {
        slot.graces = directionPlacementGraceCount(inPasses.at(slot.pass), slot.tick);
    }

    // After the last note of its pass, the direction is followed by the next pass. When that pass
    // starts with grace notes at the direction's tick, no <backup> or <forward> comes between, so
    // the direction would stand in front of them. It goes after them instead.
    while (slot.pass + 1 < inPasses.size())
    {
        const auto &pass = inPasses.at(slot.pass);
        const auto &next = inPasses.at(slot.pass + 1);
        if (next.notes().empty() || !next.notes().front().isGrace ||
            next.notes().front().tickTimePosition != slot.tick ||
            directionPlacementNoteAfter(pass, slot.tick, slot.graces) < pass.notes().size())
        {
            break;
        }
        slot = DirectionSlot{slot.pass + 1, slot.tick, directionPlacementGraceCount(next, slot.tick)};
    }
    return slot;
}

// The slot that a direction's grace note position names, given the grace groups of its voice.
static DirectionSlot directionPlacementChoosePositioned(const api::DirectionData &inDirection,
                                                        const std::vector<DirectionPlacementGrace> &inGraces)
{
    const int tick = directionPlacementTick(inDirection);
    const int count = static_cast<int>(inGraces.size());
    const int gracesBefore = std::clamp(inDirection.graceNotePosition->gracesBefore, 0, count);
    DirectionSlot slot;
    if (gracesBefore < count)
    {
        const auto &grace = inGraces.at(static_cast<std::size_t>(gracesBefore));
        slot = DirectionSlot{grace.pass, tick, grace.passGracesBefore};
    }
    else
    {
        const auto &grace = inGraces.back();
        slot = DirectionSlot{grace.pass, tick, grace.passGracesBefore + 1};
    }
    if (gracesBefore != inDirection.graceNotePosition->gracesBefore)
    {
        slot.adjustment = GraceNotePositionAdjustment::clamped;
    }
    return slot;
}

// The tick at which a figured bass starts when it is written at inSlot, after the directions that are
// already there. inSlots are the slots of the first directions of the list.
static int directionPlacementFiguredBassTick(const DirectionSlot &inSlot,
                                             const std::vector<api::DirectionData> &inDirections,
                                             const std::vector<DirectionSlot> &inSlots)
{
    int tick = inSlot.tick;
    for (std::size_t index = 0; index < inSlots.size(); ++index)
    {
        if (inSlots.at(index).pass == inSlot.pass && inSlots.at(index).tick == inSlot.tick)
        {
            tick += figuredBassTicks(inDirections.at(index));
        }
    }
    return tick;
}

// The slot for the direction after the ones that have inSlots, which has a figured bass. inSlot is the
// one it would have without the figured bass. A figured bass belongs to the note after it, so inSlot is
// kept when a note starts there. If not, the direction joins the earlier figured basses whose durations
// reach its tick, in the passes from inFirstPass on, because they are written before a note. If there
// are not any, inSlot is kept when the figured bass starts at its tick there, and the direction goes to
// the end of the staff when it does not.
static DirectionSlot directionPlacementMoveFiguredBass(const DirectionSlot &inSlot,
                                                       const std::vector<api::DirectionData> &inDirections,
                                                       const std::vector<DirectionSlot> &inSlots,
                                                       const std::vector<VoicePass> &inPasses, std::size_t inFirstPass)
{
    const auto &direction = inDirections.at(inSlots.size());
    const int tick = directionPlacementTick(direction);
    const auto isNoteAt = [&](const DirectionSlot &inPlace) {
        const auto &notes = inPasses.at(inPlace.pass).notes();
        return std::any_of(notes.cbegin(), notes.cend(), [&](const api::NoteData &inNote) {
            return !inNote.isGrace && inNote.tickTimePosition == inPlace.tick;
        });
    };

    const bool isAtTick =
        inSlot.pass < inPasses.size() && directionPlacementFiguredBassTick(inSlot, inDirections, inSlots) == tick;
    if (isAtTick && isNoteAt(inSlot))
    {
        return inSlot;
    }

    // An <offset> of the direction's own counts from its tick, so the direction has to be written there.
    if (!direction.offset.has_value())
    {
        for (std::size_t index = 0; index < inSlots.size(); ++index)
        {
            const auto &slot = inSlots.at(index);
            if (slot.pass >= inFirstPass && slot.pass < inPasses.size() && slot.tick < tick &&
                figuredBassTicks(inDirections.at(index)) > 0 && isNoteAt(slot) &&
                directionPlacementFiguredBassTick(slot, inDirections, inSlots) == tick)
            {
                return DirectionSlot{slot.pass, slot.tick,
                                     directionPlacementGraceCount(inPasses.at(slot.pass), slot.tick)};
            }
        }
    }

    return isAtTick ? inSlot : DirectionSlot{inPasses.size(), tick};
}

std::vector<DirectionSlot> placeDirections(const std::vector<api::DirectionData> &inDirections,
                                           const std::vector<VoicePass> &inPasses)
{
    std::vector<DirectionSlot> slots;
    slots.reserve(inDirections.size());
    std::vector<bool> isPositioned;
    isPositioned.reserve(inDirections.size());
    std::vector<bool> isAtGraceNotes;
    isAtGraceNotes.reserve(inDirections.size());
    std::vector<std::vector<DirectionPlacementSpannerEnd>> spannerEnds;
    spannerEnds.reserve(inDirections.size());
    std::vector<int> graceTicks;
    for (const auto &pass : inPasses)
    {
        for (const auto &note : pass.notes())
        {
            if (note.isGrace)
            {
                graceTicks.push_back(note.tickTimePosition);
            }
        }
    }
    std::sort(graceTicks.begin(), graceTicks.end());
    for (std::size_t index = 0; index < inDirections.size(); ++index)
    {
        const auto &direction = inDirections.at(index);
        spannerEnds.push_back(directionPlacementSpannerEnds(direction));
        const int tick = directionPlacementTick(direction);
        std::vector<DirectionPlacementGrace> graces;
        if (direction.graceNotePosition.has_value())
        {
            graces = directionPlacementVoiceGraces(inPasses, direction.graceNotePosition->voice, tick);
        }
        isPositioned.push_back(!graces.empty());
        isAtGraceNotes.push_back(std::binary_search(graceTicks.begin(), graceTicks.end(), tick));

        // The earlier directions that this one cannot be written ahead of. Spanner numbers are looked at
        // only when one of the two directions is at the tick of grace notes, so a staff without grace
        // notes keeps every spanner of a kind in the order of its list.
        const auto isConstraint = [&](std::size_t inEarlier) {
            const bool isSpannerPair = isDirectionPlacementSpannerPair(
                spannerEnds.at(inEarlier), spannerEnds.back(), isAtGraceNotes.back() || isAtGraceNotes.at(inEarlier));
            const bool isUnpositionedAtTick = !isPositioned.back() && !isPositioned.at(inEarlier) &&
                                              directionPlacementTick(inDirections.at(inEarlier)) == tick;
            return isSpannerPair || isUnpositionedAtTick;
        };
        std::size_t firstPass = 0;
        for (std::size_t earlier = 0; earlier < index; ++earlier)
        {
            if (isConstraint(earlier))
            {
                firstPass = std::max(firstPass, slots.at(earlier).pass);
            }
        }

        DirectionSlot slot;
        if (isPositioned.back())
        {
            slot = directionPlacementChoosePositioned(direction, graces);
            if (slot.pass < firstPass)
            {
                slot = directionPlacementChooseUnpositioned(direction, inPasses, firstPass);
                slot.adjustment = GraceNotePositionAdjustment::spannerOrder;
            }
        }
        else
        {
            slot = directionPlacementChooseUnpositioned(direction, inPasses, 0);
            if (slot.pass < firstPass)
            {
                slot = directionPlacementChooseUnpositioned(direction, inPasses, firstPass);
            }
            if (direction.graceNotePosition.has_value())
            {
                slot.adjustment = GraceNotePositionAdjustment::unmatched;
            }
        }

        if (!isPositioned.back() && isFiguredBassWritten(direction))
        {
            const auto adjustment = slot.adjustment;
            slot = directionPlacementMoveFiguredBass(slot, inDirections, slots, inPasses, firstPass);
            slot.adjustment = adjustment;
        }

        for (std::size_t earlier = 0; earlier < index; ++earlier)
        {
            const auto &earlierSlot = slots.at(earlier);
            if (isConstraint(earlier) && earlierSlot.pass == slot.pass && earlierSlot.tick == slot.tick &&
                earlierSlot.graces > slot.graces)
            {
                slot.graces = earlierSlot.graces;
                if (isPositioned.back())
                {
                    slot.adjustment = GraceNotePositionAdjustment::spannerOrder;
                }
            }
        }
        slots.push_back(slot);
    }
    return slots;
}

} // namespace impl
} // namespace mx
