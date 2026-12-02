// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/NameDisplayData.h"
#include "mx/api/PositionData.h"
#include "mx/api/PrintData.h"
#include "mx/impl/DiagnosticsContext.h"

#include <string>
#include <vector>

namespace mx
{
namespace core
{
class NameDisplay;
}
} // namespace mx

namespace mx
{
namespace impl
{
// Best-effort plain-text extraction from a MusicXML name-display element
// (<part-name-display>, <group-name-display>, etc.): the concatenated
// <display-text> runs, with <accidental-text> rendered as "b"/"#".
std::string extractDisplayText(const core::NameDisplay &nameDisplay);

// The api splits a name-display into a head and its continuations. The head is
// the first run when that run is a <display-text>; it becomes the api's plain
// text field and its formatting. Every other run, in order, is a continuation
// (api::NameDisplaySegment). A display that starts with <accidental-text> has
// an empty head.

// The text of the head run, or an empty string when there is no head.
std::string extractDisplayHeadText(const core::NameDisplay &nameDisplay);

// Reads the formatting (font, color, and print-style position attributes) of
// the head run. Leaves the outputs untouched when there is no head.
void extractDisplayFormatting(const core::NameDisplay &nameDisplay, api::PrintData &outPrintData,
                              api::PositionData &outPositionData);

// The runs after the head, as api segments.
std::vector<api::NameDisplaySegment> extractDisplayContinuations(const core::NameDisplay &nameDisplay);

// Build a minimal name-display carrying a single, unformatted <display-text>
// run. The inverse of extractDisplayText for plain-text display names.
core::NameDisplay makeNameDisplay(const std::string &text);

// As makeNameDisplay(text), but also applies the given formatting to the
// <display-text> run. This is how mx emits name formatting at the modern,
// non-deprecated *-display location instead of on the deprecated <part-name>
// attributes (see api/PartData.h for the full rationale).
core::NameDisplay makeNameDisplay(const std::string &text, const api::PrintData &printData,
                                  const api::PositionData &positionData);

// As above, followed by one run per continuation. The head run is left out
// when its text is empty, its formatting is the default, and there are
// continuations, so a name that starts with an accidental does not begin with
// an empty <display-text>. An accidental smufl name that is not a SMuFL
// accidental glyph is not written and is reported to diagnostics.
core::NameDisplay makeNameDisplay(const std::string &text, const api::PrintData &printData,
                                  const api::PositionData &positionData,
                                  const std::vector<api::NameDisplaySegment> &continuations,
                                  const DiagnosticsContext &diagnostics, const api::Location &location);

// core -> api: a name-display as text and formatting, with the element's print-object attribute
// read into printData.printObject.
api::NameDisplayData readNameDisplayData(const core::NameDisplay &nameDisplay);

// api -> core: the inverse of readNameDisplayData.
core::NameDisplay makeNameDisplay(const api::NameDisplayData &nameDisplayData, const DiagnosticsContext &diagnostics,
                                  const api::Location &location);
} // namespace impl
} // namespace mx
