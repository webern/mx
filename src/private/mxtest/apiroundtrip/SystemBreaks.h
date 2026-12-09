// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mxpugi/mxpugi.hpp"

namespace mxtest
{
namespace apiroundtrip
{

// mx::api lists the systems and pages of a score by the measure where each begins, and mx writes a
// break as one attribute of a <print>. Two spellings of the same breaks are written differently:
//
// - The first measure always begins a system and a page, so new-system="yes" and new-page="yes"
//   there do not change anything, and mx does not write them.
// - A new page always begins a new system, so mx writes new-page="yes" without new-system="yes".
//
// This removes those attributes on the expected side, and removes a <print> that they leave empty.
// Run it after normalizeForComparison(), which strips the whitespace that would keep a <print>
// from looking empty.
//
// Only the mx::api round-trip harness uses this; the core round-trip compares strictly.
void normalizeSystemBreaks(mxpugi::xml_node node);

} // namespace apiroundtrip
} // namespace mxtest
