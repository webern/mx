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
// staff. The same goes for a clef or staff-details change partway through a measure, which sits in
// an <attributes> element. Exporters do not agree on which layout to use, and mx may pick a different
// one than the source did. mx also writes each staff's change in that staff's own part of the
// measure, where a source may write the changes of two staves in one <attributes>.
//
// This walks the expected and the actual documents side by side, measure by measure, and keeps a
// running time position on each side. Some elements may move:
//
// - A <direction>, at the time where it sounds (the position where it is written plus its
//   <offset>).
// - Each <clef> and <staff-details> of an <attributes> that holds nothing else and comes after a
//   <note>, <forward> or <backup> of its measure, at the position where the <attributes> is
//   written. Any other <attributes> stays where it is.
//
// Every other element gets the position where it is written. Where two measures differ only in
// where the movable elements sit and in the <forward> and <backup> elements needed to reach them,
// the expected measure is laid out like the actual one. That takes all of these:
//
// - Every other element compares equal and stays in the same order at the same time.
// - Every movable element finds an equal one on the other side at the same time. Movable elements
//   at the same time keep their order, except that clef and staff-details changes of two different
//   staves may swap.
// - Both measures reach the same furthest position, so the measure keeps its length.
// - A movable element does not move past an element that takes no time at its own time, such as a
//   grace note or a mid-measure <barline>, because which side of it the element is on can matter.
//   For a <direction> with an <offset>, that is the time where it sounds and also the position
//   where it is written on either side.
// - In a part with more than one staff, a direction that moves names its <staff>, and a clef or
//   staff-details change that moves has a number.
//
// Any other difference leaves the expected measure as it was, so the comparison still reports it.
//
// Only the mx::api round-trip harness uses this; the core round-trip compares strictly.
//
// Both documents must already be normalized for comparison (see corert::normalizeForComparison),
// because elements are matched with corert::compareElements. Notes are matched the way
// alignNotationsChildOrder allows, and an accepted measure also gets that alignment.
void alignMovablePlacement(mxpugi::xml_node expected, mxpugi::xml_node actual);

} // namespace apiroundtrip
} // namespace mxtest
