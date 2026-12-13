// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/DirectionData.h"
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
// Grace notes do not take up time, so a run of grace notes and the main note after it share a tick,
// and a direction belongs to the next note written after it. A slot also says how many grace groups
// of its pass at its tick come before the direction. A grace group is a grace note on its own or a
// grace chord. A direction that names a grace note (DirectionData::beforeGraceNote) goes to the pass
// that writes that voice's grace notes, just before the one it names. Any other direction comes
// after every grace note at its tick: the search above starts at the last pass with grace notes at
// the tick, and the direction comes after that pass's grace notes. A name that does not match a
// grace note of the staff is ignored.
//
// A direction is never written in an earlier pass than a direction before it that starts or stops
// the same kind of line, because SpannerResolver numbers lines in the order of the staff's
// directions. Nor is it written in an earlier pass than a direction before it at the same tick,
// because a reader keeps such directions in the order it finds them. When the first choice breaks
// one of these rules, the direction looks again, starting at the latest pass that those earlier
// directions use, and the grace note it names is ignored if its pass is earlier. If none of those
// passes reaches its tick, it goes to the end of the staff. For the same reasons, a direction in the
// same pass and at the same tick as such an earlier direction comes after at least as many of the
// pass's grace notes as that direction does.

namespace mx
{
namespace impl
{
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
};

// Chooses a slot for each of a staff's directions, in their order, as the top of this file
// describes. inPasses are the passes that makeVoicePasses gives the staff.
std::vector<DirectionSlot> placeDirections(const std::vector<api::DirectionData> &inDirections,
                                           const std::vector<VoicePass> &inPasses);

// True when inNote is a grace note that starts a grace group: a grace note on its own, or the first
// note of a grace chord. inPrevious is the note written just before it, or nullptr.
bool isGraceGroupStart(const api::NoteData *inPrevious, const api::NoteData &inNote);

// For each note of the pass, in the order they are written: the number of grace groups at the note's
// tick that come before it, when a direction can be written just before the note, or -1 when it
// cannot, inside a chord. A slot whose graces equals the number is written just before that note.
std::vector<int> directionGracesBeforeNotes(const VoicePass &inPass);
} // namespace impl
} // namespace mx
