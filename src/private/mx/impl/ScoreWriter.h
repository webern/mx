// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ScoreData.h"
#include "mx/core/Pack.h"
#include "mx/core/generated/PartGroup.h"
#include "mx/core/generated/PartwisePart.h"
#include "mx/core/generated/ScorePart.h"
#include "mx/core/generated/ScorePartwise.h"
#include "mx/impl/Cursor.h"
#include "mx/impl/DiagnosticsContext.h"
#include "mx/impl/SpannerResolver.h"
#include "mx/impl/SystemFunctions.h"

#include <mutex>
#include <optional>
#include <vector>

namespace mx
{
namespace impl
{
// A core score and the context whose arena its blocks are in.
struct BuiltScore
{
    core::ScorePartwise score;
    core::PackContext context;
};

class ScoreWriter
{
  public:
    ScoreWriter(api::ScoreData inScoreData, DiagnosticsContext diagnostics = {});

    // Builds the core score. Each call builds it again from the start, with a context of its own.
    // The score keeps its arena alive by itself. To keep its blocks in that arena when it goes into
    // a core::Document, give the document the context too:
    //
    //     BuiltScore built = writer.buildScore();
    //     core::Document document{std::move(built.score), std::move(built.context)};
    BuiltScore buildScore() const;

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

    /// The <print> layout of one measure of one part, from ScoreData::systems and ScoreData::pages.
    /// Every part gets the breaks and the staff distances of its own staves. Only the top part gets
    /// the system layout, page layout and page number. See PrintLayouts.
    PrintLayout getPartLayout(api::MeasureIndex inMeasureIndex, int inPartIndex) const;

    // Get the writers shared spanner resolution state object.
    inline const SpannerResolver &getSpannerResolver() const
    {
        return mySpannerResolver;
    }

  private:
    // The writers that build core elements for the score. See getPackContext.
    friend class MeasureWriter;
    friend class NotationsWriter;
    friend class NoteWriter;
    friend class PartWriter;

    // The context that the writers build core elements with. Every core element that a writer makes
    // has to be constructed with it, as in `core::Note note{context};`. See "Building core
    // elements" in AGENTS.md.
    inline core::PackContext &getPackContext() const
    {
        return myPackContext;
    }

    api::ScoreData myScoreData;
    DiagnosticsContext myDiagnostics;
    SpannerResolver mySpannerResolver;
    PrintLayouts myPrintLayouts;
    mutable std::mutex myMutex;
    // The arena of the score being built. It is mutable because the writers build with it from
    // const functions.
    mutable core::PackContext myPackContext;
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
