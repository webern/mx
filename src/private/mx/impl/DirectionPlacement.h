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
// writes a staff as one or more passes (see VoicePass.h), so a direction has to stand in one of them,
// at a point where that pass's write position is at the direction's tick. Exporters put a direction
// in the stream of a voice that has a note starting or ending at its tick, and mx does the same.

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
    // tick, except for a direction without an <offset> that no pass reaches: it is written before the
    // note that holds through its tick, and DirectionWriter adds an <offset> that reaches the tick.
    int tick = 0;
};

// Chooses a slot for each of a staff's directions, in their order. inPasses are the passes that
// makeVoicePasses gives the staff.
//
// A pass reaches a tick when none of its notes holds through it. A direction goes to the first pass
// with a note that starts or ends at its tick, or else to the first pass that reaches it between
// notes, before the first or after the last. A direction that no pass reaches goes to the end of the
// staff, unless it has no <offset> (see DirectionSlot::tick).
//
// A direction is never written in an earlier pass than a direction before it that starts or stops
// the same kind of line, because SpannerResolver numbers lines in the order of the staff's
// directions, nor than one before it at the same tick, because a reader keeps such directions in
// the order it finds them.
std::vector<DirectionSlot> placeDirections(const std::vector<api::DirectionData> &inDirections,
                                           const std::vector<VoicePass> &inPasses);
} // namespace impl
} // namespace mx
