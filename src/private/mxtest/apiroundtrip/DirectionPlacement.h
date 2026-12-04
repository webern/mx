// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mxpugi/mxpugi.hpp"

namespace mxtest
{
namespace apiroundtrip
{

// When a staff has more than one voice, a <direction> can be written after any voice whose notes
// reach the point where it belongs, or after an earlier voice with a <forward> to get there.
// MusicXML gives these layouts the same meaning: the direction sounds at the same time, on the same
// staff. Exporters do not agree on which layout to use, and mx may pick a different one than the
// source did.
//
// This walks the expected and the actual documents side by side, measure by measure, and keeps a
// running time position on each side. Every <direction> gets the time where it sounds (the position
// where it is written plus its <offset>) and every other element gets the position where it is
// written. Where two measures differ only in where the directions sit and in the <forward> and
// <backup> elements needed to reach them, the expected measure is laid out like the actual one.
// That takes all of these:
//
// - Every other element compares equal and stays in the same order at the same time.
// - Every direction finds an equal direction on the other side at the same time. Directions at the
//   same time keep their order.
// - Both measures reach the same furthest position, so the measure keeps its length.
// - A direction does not move past an element that takes no time at its own time, such as a grace
//   note or a mid-measure <barline>, because which side of it the direction is on can matter.
// - In a part with more than one staff, a direction that moves names its <staff>.
//
// Any other difference leaves the expected measure as it was, so the comparison still reports it.
//
// Only the mx::api round-trip harness uses this; the core round-trip compares strictly.
//
// Both documents must already be normalized for comparison (see corert::normalizeForComparison),
// because elements are matched with corert::compareElements. Notes are matched the way
// alignNotationsChildOrder allows, and an accepted measure also gets that alignment.
void alignDirectionPlacement(mxpugi::xml_node expected, mxpugi::xml_node actual);

} // namespace apiroundtrip
} // namespace mxtest
