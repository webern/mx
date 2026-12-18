// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/DefaultsData.h"
#include "mx/core/generated/PageLayout.h"
#include "mx/core/generated/ScoreHeaderGroup.h"
#include "mx/core/generated/Tenths.h"
#include "mx/impl/DiagnosticsContext.h"

namespace mx
{
namespace core
{
class PackContext;
} // namespace core

namespace impl
{
// A layout distance in tenths, for <defaults> and <print> alike. MusicXML tenths may be negative,
// so any finite value is written as given. NaN and infinity have no decimal spelling, so they are
// written as 0 and reported as valueAdjusted. The name of the element is used in the report.
core::Tenths toTenths(double value, const DiagnosticsContext &diagnostics, const api::Location &location,
                      const char *name);

// The page size and margins of a <page-layout>, for <defaults> and <print> alike.
core::PageLayout createPageLayout(const api::PageLayoutData &inPageLayout, const DiagnosticsContext &diagnostics,
                                  const api::Location &location, core::PackContext &packContext);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// api::DefaultsData -> core::ScoreHeaderGroup
void addDefaultsData(const api::DefaultsData &inDefaults, core::ScoreHeaderGroup &outScoreHeaderGroup,
                     const DiagnosticsContext &diagnostics, core::PackContext &packContext);
void addScaling(const api::DefaultsData &inDefaults, core::ScoreHeaderGroup &outScoreHeaderGroup,
                const DiagnosticsContext &diagnostics, core::PackContext &packContext);
void addPageLayout(const api::PageLayoutData &inPageLayout, core::ScoreHeaderGroup &outScoreHeaderGroup,
                   const DiagnosticsContext &diagnostics, core::PackContext &packContext);
void addSystemMargins(const api::DefaultsData &inDefaults, core::ScoreHeaderGroup &outScoreHeaderGroup,
                      const DiagnosticsContext &diagnostics, core::PackContext &packContext);
void addStaffLayout(const api::DefaultsData &inDefaults, core::ScoreHeaderGroup &outScoreHeaderGroup,
                    const DiagnosticsContext &diagnostics, core::PackContext &packContext);
void addAppearance(const api::DefaultsData &inDefaults, core::ScoreHeaderGroup &outScoreHeaderGroup,
                   const DiagnosticsContext &diagnostics, core::PackContext &packContext);
void addDefaultsFonts(const api::DefaultsData &inDefaults, core::ScoreHeaderGroup &outScoreHeaderGroup,
                      core::PackContext &packContext);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// core::ScoreHeaderGroup -> api::DefaultsData
api::DefaultsData createDefaults(const core::ScoreHeaderGroup &inScoreHeaderGroup,
                                 const DiagnosticsContext &diagnostics);
void addScaling(const core::ScoreHeaderGroup &inScoreHeaderGroup, api::DefaultsData &outDefaults);
void addPageMargins(const core::ScoreHeaderGroup &inScoreHeaderGroup, api::DefaultsData &outDefaults);
void addSystemMargins(const core::ScoreHeaderGroup &inScoreHeaderGroup, api::DefaultsData &outDefaults);
void addStaffLayout(const core::ScoreHeaderGroup &inScoreHeaderGroup, api::DefaultsData &outDefaults,
                    const DiagnosticsContext &diagnostics);
void addAppearance(const core::ScoreHeaderGroup &inScoreHeaderGroup, api::DefaultsData &outDefaults,
                   const DiagnosticsContext &diagnostics);
void addDefaultsFonts(const core::ScoreHeaderGroup &inScoreHeaderGroup, api::DefaultsData &outDefaults);
} // namespace impl
} // namespace mx
