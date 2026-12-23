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
// A <figured-bass> cannot have an <offset>. MusicXML has another way to place one in the middle of a
// note: several figured basses are written before the note, and each one starts when the <duration>
// of the one before it ends. So when a note does not start at its tick, a direction with a figured bass
// is written with the figured basses whose durations reach its tick, in whichever pass they are. If
// there are not any, it does not take an <offset> but goes to the end of the staff.
//
// Grace notes do not take up time, so a run of grace notes and the main note after it share a tick.
// A slot also says how many grace groups of its pass at its tick are written before the direction.
// A grace group is a grace note on its own or a grace chord. The rules for grace notes, each with
// the test in GraceNotePositionTest.cpp that fails without it:
//
// - A direction with a grace note position (DirectionData::graceNotePosition) goes to the pass that
//   writes that voice's grace notes, before the grace group the position counts to
//   (eachPlaceAmongGraceNotes), or after the last one when it counts them all or more (pastTheRun).
//   A position wins over the order of the list (positionWinsOverListOrder).
// - A position that names a voice without grace notes at its tick is treated as absent
//   (voiceWithoutGraceNotesIsAbsent).
// - A direction without a position comes after every grace group of its pass at the tick, just
//   before the main note (withoutPositionGoesAfterGraceNotes).
// - Of the passes with a note at its tick, it takes the first without grace notes there, so it is
//   not written next to grace notes it does not stand with in the file
//   (spannerStartsBeforeGraceNoteAfterOtherVoice). On a staff without grace notes at the tick, that is
//   the first pass with a note there.
// - When it is written after the last note of its pass, the next pass follows without a <backup>
//   if that pass starts at the tick. When the next pass starts with grace notes at the tick, the
//   direction goes after them, so it is never written just before a grace note at its tick
//   (withoutPositionNotBeforeNextVoiceGraceNotes).
//
// The order of the list holds in two cases. A spanner is a mark drawn from one note to a later one:
// a wedge (hairpin), an octave shift, a bracket, dashes, or a pedal marking. SpannerResolver pairs
// and numbers spanners in the order they are written, so a direction is never written in an earlier
// pass than one before it that starts or stops a spanner of the same kind
// (spannerOrderWinsOverPosition). When one of the two is at a tick with grace notes, two spanners
// with different explicit numbers never pair, so they can be written in any order
// (spannersWithOtherNumbersKeepTheirPlaces). A staff without grace notes keeps every spanner of a
// kind in list order. And a reader keeps directions at one tick in the order it
// finds them, so a direction without a grace note position is never written in an earlier pass
// than one before it at the same tick that has none either.
//
// When the first choice breaks one of these rules, the direction looks again, starting at the
// latest pass that those earlier directions use, as if it had no grace note position. If none of
// those passes reaches its tick, it goes to the end of the staff. For the same reasons, a direction
// in the same pass and at the same tick as such an earlier direction comes after at least as many
// of the pass's grace groups as that direction does. A grace note position that these rules move is
// reported by MeasureWriter, and so is one it cannot keep for another reason.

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
    // A direction before it in the staff's list starts or stops a spanner that SpannerResolver can
    // pair with one of this direction's spanner starts or stops and is written later, so this one is
    // written after it.
    spannerOrder
};

// The place in a staff's stream where one direction is written.
struct DirectionSlot
{
    // The index of the pass that writes the direction. The number of passes means the end of the
    // staff, after its last note, where a <backup> or <forward> can reach any tick.
    std::size_t pass = 0;

    // Where the write position stands when the direction is written. This is the direction's own
    // tick, except for a direction without an <offset> that no pass reaches: it is written at the
    // note that holds through its tick, and DirectionWriter adds an <offset> that reaches the tick. A
    // figured bass is only written there when the durations of the ones before it reach the tick.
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

// True when the direction has a figured bass that is written. One without figures is not.
bool isFiguredBassWritten(const api::DirectionData &inDirection);

// The durations of the figured basses that the direction writes, added up.
int figuredBassTicks(const api::DirectionData &inDirection);

// True when inNote is a grace note that starts a grace group: a grace note on its own, or the first
// note of a grace chord. inPrevious is the note written just before it, or nullptr.
bool isGraceGroupStart(const api::NoteData *inPrevious, const api::NoteData &inNote);

// For each note of the pass, in the order they are written: the number of grace groups at the note's
// tick that come before it, when a direction can be written just before the note, or -1 when it
// cannot, inside a chord. A slot whose graces equals the number is written just before that note.
std::vector<int> directionGracesBeforeNotes(const VoicePass &inPass);
} // namespace impl
} // namespace mx
