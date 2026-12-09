// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ScoreData.h"
#include "mx/core/generated/PartGroup.h"
#include "mx/core/generated/PartwisePart.h"
#include "mx/core/generated/ScorePart.h"
#include "mx/core/generated/ScorePartwise.h"
#include "mx/impl/Cursor.h"
#include "mx/impl/DiagnosticsContext.h"
#include "mx/impl/SpannerResolver.h"

#include <mutex>
#include <optional>
#include <vector>

namespace mx
{
namespace impl
{
class ScoreWriter
{
  public:
    ScoreWriter(const api::ScoreData &inScoreData, DiagnosticsContext diagnostics = {});

    core::ScorePartwise getScorePartwise() const;

    inline const api::ScoreData &getScoreData() const
    {
        return myScoreData;
    }

    // Where the writers report what they change, default or leave out.
    inline const DiagnosticsContext &getDiagnostics() const
    {
        return myDiagnostics;
    }

    /// Finds the part in ScoreData and returns it. Throws if out-of-range.
    const api::PartData &getPart(int inPartIndex) const;

    /// The <print> layout of one measure of one part. MusicXML treats system and page layout as
    /// belonging to the whole score, and exporters write it in the top part only. So the top part
    /// gets the full LayoutData for the measure, and every other part gets the new-system and
    /// new-page breaks. The staff layout is written in every part, as it was read (per-part staff
    /// layout is #582).
    api::LayoutData getPartLayout(api::MeasureIndex inMeasureIndex, int inPartIndex) const;

    // Get the writers shared spanner resolution state object.
    inline const SpannerResolver &getSpannerResolver() const
    {
        return mySpannerResolver;
    }

  private:
    api::ScoreData myScoreData;
    DiagnosticsContext myDiagnostics;
    SpannerResolver mySpannerResolver;
    mutable std::mutex myMutex;
    mutable core::ScorePartwise myOutScorePartwise;

  private:
    void addScorePart(int partIndex, core::ScorePart scorePart) const;
    bool partGroupStartExists(int partIndex) const;
    bool partGroupStopExists(int partIndex) const;
    std::vector<api::PartGroupData> findPartGroupsByStartIndex(int partIndex) const;
    std::vector<api::PartGroupData> findPartGroupsByStopIndex(int partIndex) const;
    core::PartGroup makePartGroupStart(const api::PartGroupData &apiGrp) const;
    core::PartGroup makePartGroupStop(const api::PartGroupData &apiGrp) const;
};
} // namespace impl
} // namespace mx
