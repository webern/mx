// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mxpugi/mxpugi.hpp"

namespace mxtest
{
namespace apiroundtrip
{

// The schema puts the editorial <footnote> and <level> first in <notations>, then an unbounded
// choice of everything else, so most of the order after them is convention. Two exceptions carry
// meaning: when one note holds two ends of the same spanner (the same element name and the same
// number), stop then start is a chain, one spanner ending where the next begins, while start then
// stop is one spanner that begins and ends on that note. The order between different kinds, or
// between different numbers of one kind, means nothing.
//
// This walks the expected and the actual documents side by side. Where a <notations> on the
// expected side holds the same children as its counterpart on the actual side, only in another
// order, and the new order keeps the relative order of every element name and number pair, the
// expected children are rearranged into the actual order. Leading <footnote> and <level> children
// stay where they are. Any other difference is left alone, so the comparison still reports it.
//
// Only the mx::api round-trip harness uses this; the core round-trip compares strictly.
//
// Both documents must already be normalized for comparison (see corert::normalizeForComparison),
// because children are matched with corert::compareElements.
void alignNotationsChildOrder(mxpugi::xml_node expected, mxpugi::xml_node actual);

} // namespace apiroundtrip
} // namespace mxtest
