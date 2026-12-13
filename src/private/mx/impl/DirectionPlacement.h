// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/DirectionData.h"
#include "mx/api/StaffData.h"
#include "mx/impl/VoicePass.h"

#include <cstddef>
#include <vector>

// Where MeasureWriter writes each direction of a staff.
//
// A MusicXML file gives a direction its time only by where it stands among the notes. MeasureWriter
// writes a staff as one or more passes. A pass is a run of notes that moves forward through the
// measure with no <backup> inside it, and most passes hold one voice (VoicePass.h has the details).
// A direction has to stand in one of the passes, at a point where that pass's write position is at
// the direction's tick. That place, a pass and a tick for the write position, is the direction's
// slot. Exporters put a direction in the stream of a voice that has a note starting or ending at its
// tick, and mx does the same.
//
// placeDirections chooses the slots one direction at a time, in the order of the directions. A pass
// reaches a tick when none of its notes holds through it. A direction goes to the first pass with a
// note that starts or ends at its tick. If there is not one, it goes to the first pass that reaches
// the tick between notes, before the first note, or after the last. If no pass reaches the tick, a
// direction with an <offset> goes to the end of the staff, after the last note, where a <backup> or
// <forward> can reach any tick. A direction without an <offset> goes to the first pass instead, at
// the last note there that starts before its tick, and DirectionWriter gives it an <offset> that
// reaches the tick. If the first pass does not have such a note, it goes to the end of the staff.
//
// Grace notes do not take up time, so a run of grace notes and the main note after it share a tick.
// A slot also says how many grace groups of its pass at its tick are written before the direction.
// A grace group is a grace note on its own or a grace chord. A direction with a grace note position
// (DirectionData::graceNotePosition) goes to the pass that writes that voice's grace notes, after as
// many of them as the position says, or after the last one when it says more. Any other direction,
// and one whose position names a voice without grace notes at its tick, has its pass chosen as
// above and comes after every grace group of that pass at the tick. When that puts it after the last
// note of its pass, the next pass follows it without a <backup> if that pass starts at the tick, so
// when the next pass starts with grace notes at the tick, the direction goes after them instead.
// That way a direction without a position is never written just before a grace note at its tick.
//
// A direction is never written in an earlier pass than a direction before it that starts or stops
// the same kind of line, because SpannerResolver pairs and numbers lines in the order they are
// written. When one of the two is at the tick of grace notes, that holds only for lines whose
// numbers SpannerResolver can pair: two lines with different explicit numbers can be written in any
// order.
// A direction without a grace note position is also never written in an earlier pass than a
// direction before it at the same tick that has none either, because a reader keeps such directions
// in the order it finds them. When the first choice breaks one of these rules, the direction looks
// again, starting at the latest pass that those earlier directions use, as if it had no grace note
// position. If none of those passes reaches its tick, it goes to the end of the staff. For the same
// reasons, a direction in the same pass and at the same tick as such an earlier direction comes
// after at least as many of the pass's grace groups as that direction does. A grace note position
// that these rules move is reported by MeasureWriter, and so is one it cannot keep for another
// reason.

namespace mx
{
namespace impl
{
// Why a direction is not written at its grace note position (DirectionData::graceNotePosition).
enum class GraceNotePositionAdjustment
{
    // The direction is written at its position, or it does not have one.
    none,
    // The position counts more grace notes than its voice has at the tick, or fewer than none. The
    // direction is written after the last one, or before the first.
    clamped,
    // The position names a voice without grace notes at the tick. The direction is written as if it
    // did not have a position.
    unmatched,
    // A direction before it in the staff's list starts or stops a line that SpannerResolver can pair
    // with one of this direction's lines and is written later, so this one is written after it.
    lineOrder
};

// The place in a staff's stream where one direction is written.
struct DirectionSlot
{
    // The index of the pass that writes the direction. The number of passes means the end of the
    // staff, after its last note, where a <backup> or <forward> can reach any tick.
    std::size_t pass = 0;

    // Where the write position stands when the direction is written. This is the direction's own
    // tick, except for a direction without an <offset> that no pass reaches: it is written at the
    // note that holds through its tick, and DirectionWriter adds an <offset> that reaches the tick.
    int tick = 0;

    // How many grace groups of the pass at tick are written before the direction.
    int graces = 0;

    // Why the direction is not written at its grace note position, if it is not.
    GraceNotePositionAdjustment adjustment = GraceNotePositionAdjustment::none;
};

// Chooses a slot for each of a staff's directions, in their order, as the top of this file
// describes. inPasses are the passes that makeVoicePasses gives the staff.
std::vector<DirectionSlot> placeDirections(const std::vector<api::DirectionData> &inDirections,
                                           const std::vector<VoicePass> &inPasses);

// Where a file has one of the directions of a staff: how many grace groups of the staff come before
// it at its tick, and at its tick plus its <offset>, the time at which it takes effect, and its
// place among the staff's directions in the file. -1 means not known.
struct DirectionFilePlace
{
    int gracesAtTick = -1;
    int gracesAtTime = -1;
    int order = -1;
};

// Decides the grace note position of each direction of a staff that MeasureReader has read, so that
// writing the staff puts each direction where the file has it, as far as the writer can. inPlaces
// holds, for each direction, where the file has it. A direction whose tick has no grace notes is left
// alone. For any other, the candidates are the position MeasureReader read from the notes next to
// it, no position, and every position in each voice with grace notes at its tick, in that order,
// except that no position comes first when the read position is after the last grace note of a
// voice. The candidates are ranked by these, in order:
// - how many directions of the staff the writer cannot write at their positions;
// - whether the direction is written after as many grace groups at its tick as in the file, at a
//   place where a reader finds the same position again;
// - whether a reader finds the same position again;
// - whether it is written after as many grace groups at its tick plus its <offset> as in the file;
// - whether the directions that take effect at the same time are written in the order of the file.
// A choice can depend on the directions after it, so the choices are made again, up to three times,
// until none of them changes.
void chooseGraceNotePositions(api::StaffData &ioStaff, const std::vector<DirectionFilePlace> &inPlaces);

// True when inNote is a grace note that starts a grace group: a grace note on its own, or the first
// note of a grace chord. inPrevious is the note written just before it, or nullptr.
bool isGraceGroupStart(const api::NoteData *inPrevious, const api::NoteData &inNote);

// For each note of the pass, in the order they are written: the number of grace groups at the note's
// tick that come before it, when a direction can be written just before the note, or -1 when it
// cannot, inside a chord. A slot whose graces equals the number is written just before that note.
std::vector<int> directionGracesBeforeNotes(const VoicePass &inPass);
} // namespace impl
} // namespace mx
