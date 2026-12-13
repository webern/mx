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

// One end of a line that a direction starts or stops: its kind, one bit for each kind that
// SpannerResolver numbers separately, and its number.
struct DirectionPlacementLine
{
    std::uint8_t kind;
    api::SpannerNumber number;
};

// The ends of lines that a direction starts or stops.
static std::vector<DirectionPlacementLine> directionPlacementLines(const api::DirectionData &inDirection)
{
    std::vector<DirectionPlacementLine> lines;
    for (const auto &type : inDirection.directionTypes)
    {
        if (type.isWedgeStart())
        {
            lines.push_back(DirectionPlacementLine{1, type.wedgeStart().number});
        }
        else if (type.isWedgeStop())
        {
            lines.push_back(DirectionPlacementLine{1, type.wedgeStop().number});
        }
        else if (type.isOttavaStart())
        {
            lines.push_back(DirectionPlacementLine{2, type.ottavaStart().spannerStart.number});
        }
        else if (type.isOttavaStop())
        {
            lines.push_back(DirectionPlacementLine{2, type.ottavaStop().spannerStop.number});
        }
        else if (type.isBracketStart())
        {
            lines.push_back(DirectionPlacementLine{4, type.bracketStart().number});
        }
        else if (type.isBracketStop())
        {
            lines.push_back(DirectionPlacementLine{4, type.bracketStop().number});
        }
        else if (type.isDashesStart())
        {
            lines.push_back(DirectionPlacementLine{8, type.dashesStart().number});
        }
        else if (type.isDashesStop())
        {
            lines.push_back(DirectionPlacementLine{8, type.dashesStop().number});
        }
        else if (type.isPedal())
        {
            lines.push_back(DirectionPlacementLine{16, type.pedal().number});
        }
    }
    return lines;
}

// True when two directions start or stop the same kind of line, which SpannerResolver pairs and
// numbers in the order they are written. With inIsNumberUsed, the lines must also have numbers that
// SpannerResolver can pair with each other: two lines with different explicit numbers never pair,
// so their order does not matter. Without inIsNumberUsed, any two lines of the same kind pair.
static bool isDirectionPlacementLinePair(const std::vector<DirectionPlacementLine> &inLines,
                                         const std::vector<DirectionPlacementLine> &inOtherLines, bool inIsNumberUsed)
{
    for (const auto &line : inLines)
    {
        for (const auto &other : inOtherLines)
        {
            if (line.kind == other.kind && (!inIsNumberUsed || line.number == other.number))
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

// The pass and tick for a direction, among the passes from inFirstPass on, as if there were no grace
// notes.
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
        if (directionPlacementNoteAfter(pass, slot.tick, slot.graces) < pass.notes().size() || next.notes().empty() ||
            !next.notes().front().isGrace || next.notes().front().tickTimePosition != slot.tick)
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

std::vector<DirectionSlot> placeDirections(const std::vector<api::DirectionData> &inDirections,
                                           const std::vector<VoicePass> &inPasses)
{
    std::vector<DirectionSlot> slots;
    slots.reserve(inDirections.size());
    std::vector<bool> isPositioned;
    isPositioned.reserve(inDirections.size());
    std::vector<bool> isAtGraceNotes;
    isAtGraceNotes.reserve(inDirections.size());
    for (std::size_t index = 0; index < inDirections.size(); ++index)
    {
        const auto &direction = inDirections.at(index);
        const auto lines = directionPlacementLines(direction);
        const int tick = directionPlacementTick(direction);
        std::vector<DirectionPlacementGrace> graces;
        if (direction.graceNotePosition.has_value())
        {
            graces = directionPlacementVoiceGraces(inPasses, direction.graceNotePosition->voice, tick);
        }
        isPositioned.push_back(!graces.empty());
        isAtGraceNotes.push_back(std::any_of(inPasses.begin(), inPasses.end(), [tick](const VoicePass &inPass) {
            return directionPlacementGraceCount(inPass, tick) > 0;
        }));

        // The earlier directions that this one cannot be written ahead of. Line numbers are looked at
        // only when one of the two directions is at the tick of grace notes, so a staff without grace
        // notes keeps every line of a kind in the order of its list.
        const auto isConstraint = [&](std::size_t inEarlier) {
            const bool isLinePair =
                isDirectionPlacementLinePair(directionPlacementLines(inDirections.at(inEarlier)), lines,
                                             isAtGraceNotes.back() || isAtGraceNotes.at(inEarlier));
            const bool isUnpositionedAtTick = !isPositioned.back() && !isPositioned.at(inEarlier) &&
                                              directionPlacementTick(inDirections.at(inEarlier)) == tick;
            return isLinePair || isUnpositionedAtTick;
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
                slot.adjustment = GraceNotePositionAdjustment::lineOrder;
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

        for (std::size_t earlier = 0; earlier < index; ++earlier)
        {
            const auto &earlierSlot = slots.at(earlier);
            if (isConstraint(earlier) && earlierSlot.pass == slot.pass && earlierSlot.tick == slot.tick &&
                earlierSlot.graces > slot.graces)
            {
                slot.graces = earlierSlot.graces;
                if (isPositioned.back())
                {
                    slot.adjustment = GraceNotePositionAdjustment::lineOrder;
                }
            }
        }
        slots.push_back(slot);
    }
    return slots;
}

// One note of a staff in the order the staff is written: its pass and its index in the pass.
struct DirectionPlacementNote
{
    std::size_t pass = 0;
    std::size_t index = 0;
};

// The note written just before inNote in the staff, if there is one.
static std::optional<DirectionPlacementNote> directionPlacementPreviousNote(const std::vector<VoicePass> &inPasses,
                                                                            DirectionPlacementNote inNote)
{
    if (inNote.index > 0)
    {
        return DirectionPlacementNote{inNote.pass, inNote.index - 1};
    }
    for (std::size_t pass = inNote.pass; pass > 0; --pass)
    {
        const auto &notes = inPasses.at(pass - 1).notes();
        if (!notes.empty())
        {
            return DirectionPlacementNote{pass - 1, notes.size() - 1};
        }
    }
    return std::nullopt;
}

// How many grace groups of the voice keyed inVoice at inTick the staff writes up to inNote, counting
// the group of inNote itself when inIsIncluded.
static int directionPlacementVoiceGracesTo(const std::vector<VoicePass> &inPasses, int inVoice, int inTick,
                                           DirectionPlacementNote inNote, bool inIsIncluded)
{
    int count = 0;
    for (std::size_t pass = 0; pass <= inNote.pass; ++pass)
    {
        const auto &voicePass = inPasses.at(pass);
        const auto &notes = voicePass.notes();
        const std::size_t end = pass < inNote.pass ? notes.size() : inNote.index + (inIsIncluded ? 1 : 0);
        for (std::size_t index = 0; index < end && index < notes.size(); ++index)
        {
            const api::NoteData *previous = index == 0 ? nullptr : &notes.at(index - 1);
            if (notes.at(index).tickTimePosition == inTick && voicePass.written.at(index).voice->first == inVoice &&
                isGraceGroupStart(previous, notes.at(index)))
            {
                ++count;
            }
        }
    }
    return count;
}

// The grace note position a reader gives a direction written at inSlot, as MeasureReader decides it
// from the notes next to the direction: the place before the next note when that is a grace note at
// inTick, or else the place after the previous note when that is one.
static std::optional<api::GraceNotePosition> directionPlacementWrittenPosition(const std::vector<VoicePass> &inPasses,
                                                                               const DirectionSlot &inSlot, int inTick)
{
    std::optional<DirectionPlacementNote> next;
    std::optional<DirectionPlacementNote> previous;
    if (inSlot.pass < inPasses.size())
    {
        const auto &pass = inPasses.at(inSlot.pass);
        const std::size_t index = directionPlacementNoteAfter(pass, inSlot.tick, inSlot.graces);
        if (index < pass.notes().size())
        {
            next = DirectionPlacementNote{inSlot.pass, index};
            previous = directionPlacementPreviousNote(inPasses, *next);
        }
        else
        {
            for (std::size_t later = inSlot.pass + 1; later < inPasses.size() && !next.has_value(); ++later)
            {
                if (!inPasses.at(later).notes().empty())
                {
                    next = DirectionPlacementNote{later, 0};
                }
            }
            previous =
                directionPlacementPreviousNote(inPasses, DirectionPlacementNote{inSlot.pass, pass.notes().size()});
        }
    }
    else if (!inPasses.empty())
    {
        previous = directionPlacementPreviousNote(
            inPasses, DirectionPlacementNote{inPasses.size() - 1, inPasses.back().notes().size()});
    }

    const auto noteAt = [&](const DirectionPlacementNote &inNote) -> const api::NoteData & {
        return inPasses.at(inNote.pass).notes().at(inNote.index);
    };
    const auto voiceAt = [&](const DirectionPlacementNote &inNote) {
        return inPasses.at(inNote.pass).written.at(inNote.index).voice->first;
    };
    if (next.has_value() && noteAt(*next).isGrace && noteAt(*next).tickTimePosition == inTick)
    {
        const int voice = voiceAt(*next);
        return api::GraceNotePosition{voice, directionPlacementVoiceGracesTo(inPasses, voice, inTick, *next, false)};
    }
    if (previous.has_value() && noteAt(*previous).isGrace && noteAt(*previous).tickTimePosition == inTick)
    {
        const int voice = voiceAt(*previous);
        return api::GraceNotePosition{voice, directionPlacementVoiceGracesTo(inPasses, voice, inTick, *previous, true)};
    }
    return std::nullopt;
}

// How many grace groups at inTick the staff writes before a direction at inSlot.
static int directionPlacementWrittenGraces(const std::vector<VoicePass> &inPasses, const DirectionSlot &inSlot,
                                           int inTick)
{
    int count = 0;
    for (std::size_t pass = 0; pass < inPasses.size() && pass <= inSlot.pass; ++pass)
    {
        const auto &voicePass = inPasses.at(pass);
        const auto &notes = voicePass.notes();
        const std::size_t end =
            pass < inSlot.pass ? notes.size() : directionPlacementNoteAfter(voicePass, inSlot.tick, inSlot.graces);
        for (std::size_t index = 0; index < end; ++index)
        {
            const api::NoteData *previous = index == 0 ? nullptr : &notes.at(index - 1);
            if (notes.at(index).tickTimePosition == inTick && isGraceGroupStart(previous, notes.at(index)))
            {
                ++count;
            }
        }
    }
    return count;
}

// True when the staff writes the direction at inSlot, at inIndex in its list, ahead of the one at
// inOtherSlot, at inOtherIndex.
static bool isDirectionPlacementWrittenAhead(const DirectionSlot &inSlot, std::size_t inIndex,
                                             const DirectionSlot &inOtherSlot, std::size_t inOtherIndex)
{
    if (inSlot.pass != inOtherSlot.pass)
    {
        return inSlot.pass < inOtherSlot.pass;
    }
    if (inSlot.tick != inOtherSlot.tick)
    {
        return inSlot.tick < inOtherSlot.tick;
    }
    if (inSlot.graces != inOtherSlot.graces)
    {
        return inSlot.graces < inOtherSlot.graces;
    }
    return inIndex < inOtherIndex;
}

// The time at which a direction takes effect in the order of a file: its tick and its <offset>.
static int directionPlacementTime(const api::DirectionData &inDirection)
{
    return inDirection.tickTimePosition + inDirection.offset.value_or(0);
}

// Chooses the grace note position of the direction at inIndex, as chooseGraceNotePositions
// describes, where inRead is the position MeasureReader read from the notes next to it. inVoices
// holds the staff's voice keys. Returns true when the position changes.
static bool chooseGraceNotePosition(std::vector<api::DirectionData> &ioDirections,
                                    const std::vector<VoicePass> &inPasses, const std::vector<int> &inVoices,
                                    std::size_t inIndex, const std::vector<DirectionFilePlace> &inPlaces,
                                    const std::optional<api::GraceNotePosition> &inRead)
{
    const auto &place = inPlaces.at(inIndex);
    auto &direction = ioDirections.at(inIndex);
    const int tick = directionPlacementTick(direction);
    const int time = directionPlacementTime(direction);
    int graceCount = 0;
    for (const auto &pass : inPasses)
    {
        graceCount += directionPlacementGraceCount(pass, tick);
    }
    if (place.gracesAtTick < 0 || graceCount == 0)
    {
        return false;
    }

    // The place read from the notes next to the direction comes first, except that no position
    // comes before a place after the last grace note of a voice. Then every other place.
    const auto runLength = [&](int inVoice) {
        return static_cast<int>(directionPlacementVoiceGraces(inPasses, inVoice, tick).size());
    };
    const bool isAfterRun = inRead.has_value() && inRead->gracesBefore >= runLength(inRead->voice);
    std::vector<std::optional<api::GraceNotePosition>> candidates;
    if (inRead.has_value() && !isAfterRun)
    {
        candidates.push_back(inRead);
    }
    candidates.push_back(std::nullopt);
    if (isAfterRun)
    {
        candidates.push_back(inRead);
    }
    for (const int voice : inVoices)
    {
        const int length = runLength(voice);
        for (int gracesBefore = 0; length > 0 && gracesBefore <= length; ++gracesBefore)
        {
            candidates.push_back(api::GraceNotePosition{voice, gracesBefore});
        }
    }

    // The rank of each candidate is described with chooseGraceNotePositions in the header. The first
    // of the best wins.
    const auto previous = direction.graceNotePosition;
    std::vector<int> best;
    std::optional<api::GraceNotePosition> chosen = inRead;
    for (const auto &candidate : candidates)
    {
        direction.graceNotePosition = candidate;
        const auto slots = placeDirections(ioDirections, inPasses);
        const auto &slot = slots.at(inIndex);
        const int adjusted =
            static_cast<int>(std::count_if(slots.begin(), slots.end(), [](const DirectionSlot &inSlot) {
                return inSlot.adjustment != GraceNotePositionAdjustment::none;
            }));
        const auto written = directionPlacementWrittenPosition(inPasses, slot, tick);
        const bool isWrittenBeforeGrace = written.has_value() && written->gracesBefore < runLength(written->voice);
        const bool isFoundAgain = candidate.has_value() ? written == candidate : !isWrittenBeforeGrace;
        const bool isFitAtTick =
            isFoundAgain && directionPlacementWrittenGraces(inPasses, slot, tick) == place.gracesAtTick;
        const bool isFitAtTime =
            time == tick || directionPlacementWrittenGraces(inPasses, slot, time) == place.gracesAtTime;
        bool isOrderKept = true;
        for (std::size_t other = 0; other < ioDirections.size() && other < inPlaces.size() && isOrderKept; ++other)
        {
            const int otherOrder = inPlaces.at(other).order;
            if (other == inIndex || otherOrder < 0 || place.order < 0 ||
                directionPlacementTime(ioDirections.at(other)) != time)
            {
                continue;
            }
            const bool isOtherAhead = isDirectionPlacementWrittenAhead(slots.at(other), other, slot, inIndex);
            isOrderKept = (otherOrder < place.order) == isOtherAhead;
        }
        const std::vector<int> rank{adjusted, isFitAtTick ? 0 : 1, isFoundAgain ? 0 : 1, isFitAtTime ? 0 : 1,
                                    isOrderKept ? 0 : 1};
        if (best.empty() || rank < best)
        {
            best = rank;
            chosen = candidate;
        }
    }
    direction.graceNotePosition = chosen;
    return chosen != previous;
}

void chooseGraceNotePositions(api::StaffData &ioStaff, const std::vector<DirectionFilePlace> &inPlaces)
{
    auto &directions = ioStaff.directions;
    const auto passes = makeVoicePasses(ioStaff);
    std::vector<int> voices;
    for (const auto &voice : ioStaff.voices)
    {
        voices.push_back(voice.first);
    }
    std::vector<std::optional<api::GraceNotePosition>> readPositions;
    for (const auto &direction : directions)
    {
        readPositions.push_back(direction.graceNotePosition);
    }

    constexpr int kDirectionPlacementChoiceRounds = 3;
    bool isChanged = true;
    for (int round = 0; round < kDirectionPlacementChoiceRounds && isChanged; ++round)
    {
        isChanged = false;
        for (std::size_t index = 0; index < directions.size() && index < inPlaces.size(); ++index)
        {
            const bool isIndexChanged =
                chooseGraceNotePosition(directions, passes, voices, index, inPlaces, readPositions.at(index));
            isChanged = isChanged || isIndexChanged;
        }
    }
}

} // namespace impl
} // namespace mx
