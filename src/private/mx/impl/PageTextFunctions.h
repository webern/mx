// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/PageTextData.h"
#include "mx/impl/DiagnosticsContext.h"

namespace mx
{
namespace api
{
class ScoreData;
}

namespace core
{
class PackContext;
class ScoreHeaderGroup;
} // namespace core

namespace impl
{
// Reads all `<credit>` elements from the header into the score's
// pageTextItems (credit-words / no-words credits) and pageImageItems
// (credit-image).
void createCredits(const core::ScoreHeaderGroup &inHeader, api::ScoreData &outScoreData);

// Writes the score's pageTextItems and pageImageItems back out as
// `<credit>` elements on the header.
void createCredits(const api::ScoreData &inScoreData, core::ScoreHeaderGroup &outHeader,
                   const DiagnosticsContext &diagnostics, core::PackContext &packContext);
} // namespace impl
} // namespace mx
