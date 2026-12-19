// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/core/generated/ScorePartwise.h"
#include "mx/core/generated/ScoreTimewise.h"
#include "mx/impl/DiagnosticsContext.h"

namespace mx
{
namespace core
{
class PackContext;
} // namespace core

namespace impl
{

// The timewise <-> partwise pivot: a regroup of parts-of-measures
// <-> measures-of-parts plus header. Its only consumer is the api boundary (MusicXml).
// Under value semantics the old shallow copies become real copies --
// strictly safer, behavior-identical for this use.

// Both build their result with packContext. The result keeps the arena alive by itself. To keep its
// blocks in the arena when it goes into a core::Document, give the document packContext too.

// Converts a 'score-partwise' to 'score-timewise'.
core::ScoreTimewise partwiseTimewise(const core::ScorePartwise &inScore, const DiagnosticsContext &diagnostics,
                                     core::PackContext &packContext);

// Converts a 'score-timewise' to 'score-partwise'.
core::ScorePartwise timewisePartwise(const core::ScoreTimewise &inScore, const DiagnosticsContext &diagnostics,
                                     core::PackContext &packContext);

} // namespace impl
} // namespace mx
