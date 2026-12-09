// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ScoreData.h"
#include "mx/core/generated/PartwisePart.h"
#include "mx/core/generated/Print.h"
#include "mx/impl/DiagnosticsContext.h"

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// Translation between ScoreData::systems and ScoreData::pages and the <print> elements of MusicXML.
//
// MusicXML does not have a system or page element. A system or page begins at a measure whose
// <print> has new-system="yes" or new-page="yes", and that <print> also holds the layout changes for
// that one system or page. The system layout, page layout and page number are written in the top
// part. Each part writes the <staff-layout> elements of its own staves. The breaks are written in
// every part.

namespace mx
{
namespace impl
{

// The part of one measure's <print> that comes from the systems and pages of the score.
struct PrintLayout
{
    // new-page="yes". A new page also begins a new system, so new-system is not written with it.
    bool newPage = false;

    // new-system="yes".
    bool newSystem = false;

    // new-system="no", on the measures after the first of a system that keeps together.
    bool keepTogether = false;

    // The <system-layout>, <page-layout> and page-number, which only the top part writes.
    api::SystemLayoutData systemLayout;
    api::PageLayoutData pageLayout;
    std::optional<std::string> pageNumber;

    // This part's <staff-layout> elements: a zero-based staff index to its staff distance.
    std::map<int, double> staffDistances;

    bool isEmpty() const;
};

// The <print> layout of every measure of every part that has one, which ScoreWriter makes once.
class PrintLayouts
{
  public:
    PrintLayouts() = default;

    // Repairs the systems and pages of inScore and lays them out by measure and part. Each repair is
    // reported: entries out of measure order are sorted, entries that begin at one measure are
    // joined, and entries outside the score, part IDs that no part has and staff indexes that a
    // part does not have are dropped. A page that does not begin at a listed system is written as
    // given and reported.
    PrintLayouts(const api::ScoreData &inScore, const DiagnosticsContext &inDiagnostics);

    // The <print> layout of one measure of one part. It is empty when the measure does not have one.
    PrintLayout find(api::MeasureIndex inMeasureIndex, int inPartIndex) const;

  private:
    // The layout of each measure in the top part, without staff distances.
    std::map<api::MeasureIndex, PrintLayout> myScoreLayouts;

    // The staff distances of each part, by part index and measure index.
    std::map<std::pair<int, api::MeasureIndex>, std::map<int, double>> myStaffDistances;
};

// Reads ScoreData::systems and ScoreData::pages from the <print> elements of the parts.
// inPartwiseParts holds the MusicXML part of each entry of ioScore.parts, in the same order, and
// ioScore.parts must already be read. The breaks come from the top part, and a lower part whose
// breaks differ is reported. The system layout, page layout and page number of a measure come from
// the first part that has them, because a program may leave them out of a hidden top part, and a
// part that disagrees is reported. Each part gives its own staff distances.
void readSystemsAndPages(const std::vector<const core::PartwisePart *> &inPartwiseParts, api::ScoreData &ioScore,
                         const DiagnosticsContext &inDiagnostics);

} // namespace impl
} // namespace mx
