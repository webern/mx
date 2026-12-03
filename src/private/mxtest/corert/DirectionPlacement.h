// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mxpugi/mxpugi.hpp"

namespace mxtest
{
namespace corert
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
// For that, every other element must compare equal and stay in the same order at the same time,
// and every direction must find an equal direction on the other side at the same time. Directions
// at the same time keep their order. Any other difference is left alone, so the comparison still
// reports it.
//
// Both documents must already be normalized for comparison (see normalizeForComparison), because
// elements are matched with compareElements. Notes are matched after alignNotationsChildOrder.
void alignDirectionPlacement(mxpugi::xml_node expected, mxpugi::xml_node actual);

} // namespace corert
} // namespace mxtest
