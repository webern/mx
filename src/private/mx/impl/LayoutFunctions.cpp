// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/LayoutFunctions.h"
#include "mx/api/ScoreData.h"
#include "mx/core/Decimal.h"
#include "mx/core/Lexical.h"
#include "mx/core/NameToken.h"
#include "mx/core/generated/AllMarginsGroup.h"
#include "mx/core/generated/Appearance.h"
#include "mx/core/generated/Defaults.h"
#include "mx/core/generated/Distance.h"
#include "mx/core/generated/DistanceType.h"
#include "mx/core/generated/EmptyFont.h"
#include "mx/core/generated/LayoutGroup.h"
#include "mx/core/generated/LeftRightMarginsGroup.h"
#include "mx/core/generated/LineWidth.h"
#include "mx/core/generated/LineWidthType.h"
#include "mx/core/generated/LyricFont.h"
#include "mx/core/generated/MarginType.h"
#include "mx/core/generated/Millimeters.h"
#include "mx/core/generated/NonNegativeDecimal.h"
#include "mx/core/generated/NoteSize.h"
#include "mx/core/generated/NoteSizeType.h"
#include "mx/core/generated/OtherAppearance.h"
#include "mx/core/generated/PageLayout.h"
#include "mx/core/generated/PageLayoutGroup.h"
#include "mx/core/generated/PageMargins.h"
#include "mx/core/generated/Scaling.h"
#include "mx/core/generated/ScoreHeaderGroup.h"
#include "mx/core/generated/StaffLayout.h"
#include "mx/core/generated/StaffNumber.h"
#include "mx/core/generated/SystemLayout.h"
#include "mx/core/generated/SystemMargins.h"
#include "mx/core/generated/Tenths.h"
#include "mx/impl/FontFunctions.h"

#include <cmath>
#include <limits>
#include <string>

namespace mx
{
namespace impl
{

core::Tenths toTenths(double value, const DiagnosticsContext &diagnostics, const api::Location &location,
                      const char *name)
{
    // MusicXML tenths may be negative, so any finite value is written as given. NaN and infinity
    // have no decimal spelling and are written as 0.
    if (std::isfinite(value))
    {
        return core::Tenths{core::Decimal{value}};
    }

    diagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted, location,
                       std::string{name} + " is not a finite number; using 0");
    return core::Tenths{core::Decimal{0.0}};
}

static std::vector<core::PageMargins> createPageMargins(const api::PageMarginsData &inPageMargins,
                                                        const DiagnosticsContext &diagnostics,
                                                        const api::Location &location, core::PackContext &packContext)
{
    std::vector<core::PageMargins> out;
    if (!inPageMargins.isUsed())
    {
        return out;
    }

    const bool areEvenOddSame = inPageMargins.same();

    if (inPageMargins.odd)
    {
        core::PageMargins m{packContext};
        m.setType(areEvenOddSame ? core::MarginType::both() : core::MarginType::odd());
        core::AllMarginsGroup allMargins{packContext};
        core::LeftRightMarginsGroup lrm{packContext};
        lrm.setLeftMargin(toTenths(inPageMargins.odd->left, diagnostics, location, "left-margin"));
        lrm.setRightMargin(toTenths(inPageMargins.odd->right, diagnostics, location, "right-margin"));
        allMargins.setLeftRightMargins(std::move(lrm));
        allMargins.setTopMargin(toTenths(inPageMargins.odd->top, diagnostics, location, "top-margin"));
        allMargins.setBottomMargin(toTenths(inPageMargins.odd->bottom, diagnostics, location, "bottom-margin"));
        m.setAllMargins(std::move(allMargins));
        out.push_back(std::move(m));
    }

    if (inPageMargins.even && !areEvenOddSame)
    {
        core::PageMargins m{packContext};
        m.setType(core::MarginType::even());
        core::AllMarginsGroup allMargins{packContext};
        core::LeftRightMarginsGroup lrm{packContext};
        lrm.setLeftMargin(toTenths(inPageMargins.even->left, diagnostics, location, "left-margin"));
        lrm.setRightMargin(toTenths(inPageMargins.even->right, diagnostics, location, "right-margin"));
        allMargins.setLeftRightMargins(std::move(lrm));
        allMargins.setTopMargin(toTenths(inPageMargins.even->top, diagnostics, location, "top-margin"));
        allMargins.setBottomMargin(toTenths(inPageMargins.even->bottom, diagnostics, location, "bottom-margin"));
        m.setAllMargins(std::move(allMargins));
        out.push_back(std::move(m));
    }

    return out;
}

core::PageLayout createPageLayout(const api::PageLayoutData &inPageLayout, const DiagnosticsContext &diagnostics,
                                  const api::Location &location, core::PackContext &packContext)
{
    core::PageLayout outPageLayout{packContext};

    if (inPageLayout.size)
    {
        core::PageLayoutGroup group{packContext};
        group.setPageHeight(toTenths(inPageLayout.size->height, diagnostics, location, "page-height"));
        group.setPageWidth(toTenths(inPageLayout.size->width, diagnostics, location, "page-width"));
        outPageLayout.setGroup(std::move(group));
    }

    auto marginsVec = createPageMargins(inPageLayout.margins, diagnostics, location, packContext);
    for (auto &m : marginsVec)
    {
        (void)outPageLayout.addPageMargins(std::move(m));
    }

    return outPageLayout;
}

void addDefaultsData(const api::DefaultsData &inDefaults, core::ScoreHeaderGroup &outScoreHeaderGroup,
                     const DiagnosticsContext &diagnostics, core::PackContext &packContext)
{
    addScaling(inDefaults, outScoreHeaderGroup, diagnostics, packContext);
    addPageLayout(inDefaults.pageLayout, outScoreHeaderGroup, diagnostics, packContext);
    addSystemMargins(inDefaults, outScoreHeaderGroup, diagnostics, packContext);
    addStaffLayout(inDefaults, outScoreHeaderGroup, diagnostics, packContext);
    addAppearance(inDefaults, outScoreHeaderGroup, diagnostics, packContext);
    addDefaultsFonts(inDefaults, outScoreHeaderGroup, packContext);
}

void addDefaultsFonts(const api::DefaultsData &inDefaults, core::ScoreHeaderGroup &outScoreHeaderGroup,
                      core::PackContext &packContext)
{
    if (!inDefaults.musicFont.has_value() && !inDefaults.wordFont.has_value() && inDefaults.lyricFonts.empty())
    {
        return;
    }

    auto defaults = outScoreHeaderGroup.defaults().value_or(core::Defaults{packContext});

    if (inDefaults.musicFont.has_value())
    {
        core::EmptyFont musicFont{packContext};
        setAttributesFromFontData(*inDefaults.musicFont, musicFont);
        defaults.setMusicFont(std::move(musicFont));
    }

    if (inDefaults.wordFont.has_value())
    {
        core::EmptyFont wordFont{packContext};
        setAttributesFromFontData(*inDefaults.wordFont, wordFont);
        defaults.setWordFont(std::move(wordFont));
    }

    if (!inDefaults.lyricFonts.empty())
    {
        std::vector<core::LyricFont> lyricFonts;
        for (const auto &lf : inDefaults.lyricFonts)
        {
            core::LyricFont coreLyricFont{packContext};
            if (!lf.number.empty())
            {
                coreLyricFont.setNumber(core::NameToken{lf.number});
            }
            if (!lf.name.empty())
            {
                coreLyricFont.setName(lf.name);
            }
            setAttributesFromFontData(lf.font, coreLyricFont);
            lyricFonts.emplace_back(std::move(coreLyricFont));
        }
        defaults.setLyricFont(std::move(lyricFonts));
    }

    outScoreHeaderGroup.setDefaults(std::move(defaults));
}

void addScaling(const api::DefaultsData &inDefaults, core::ScoreHeaderGroup &outScoreHeaderGroup,
                const DiagnosticsContext &diagnostics, core::PackContext &packContext)
{
    if (inDefaults.scalingMillimeters <= 0 && inDefaults.scalingTenths <= 0)
    {
        return;
    }

    if (inDefaults.scalingMillimeters <= 0 || inDefaults.scalingTenths <= 0)
    {
        diagnostics.report(api::Severity::warning, api::DiagnosticCode::missingValueDefaulted, api::Location{},
                           inDefaults.scalingMillimeters <= 0 ? "scaling millimeters are unspecified; using 0"
                                                              : "scaling tenths are unspecified; using 0");
    }

    auto defaults = outScoreHeaderGroup.defaults().value_or(core::Defaults{packContext});
    core::Scaling scaling{packContext};

    core::Millimeters mm;
    mm.setValue(core::Decimal{inDefaults.scalingMillimeters > 0 ? inDefaults.scalingMillimeters : 0.0});
    scaling.setMillimeters(mm);

    core::Tenths t;
    t.setValue(core::Decimal{inDefaults.scalingTenths > 0 ? inDefaults.scalingTenths : 0.0});
    scaling.setTenths(t);

    defaults.setScaling(std::move(scaling));
    outScoreHeaderGroup.setDefaults(std::move(defaults));
}

void addPageLayout(const api::PageLayoutData &inPageLayout, core::ScoreHeaderGroup &outScoreHeaderGroup,
                   const DiagnosticsContext &diagnostics, core::PackContext &packContext)
{
    if (!inPageLayout.isUsed())
    {
        return;
    }

    auto defaults = outScoreHeaderGroup.defaults().value_or(core::Defaults{packContext});
    auto layout = defaults.layout();
    layout.setPageLayout(createPageLayout(inPageLayout, diagnostics, api::Location{}, packContext));
    defaults.setLayout(std::move(layout));
    outScoreHeaderGroup.setDefaults(std::move(defaults));
}

void addSystemMargins(const api::DefaultsData &inDefaults, core::ScoreHeaderGroup &outScoreHeaderGroup,
                      const DiagnosticsContext &diagnostics, core::PackContext &packContext)
{
    bool needsDefaults = false;
    auto defaults = outScoreHeaderGroup.defaults().value_or(core::Defaults{packContext});
    auto layout = defaults.layout();
    auto systemLayout = layout.systemLayout().value_or(core::SystemLayout{packContext});

    if (inDefaults.systemLayout.systemDistance)
    {
        systemLayout.setSystemDistance(
            toTenths(inDefaults.systemLayout.systemDistance.value(), diagnostics, api::Location{}, "system-distance"));
        needsDefaults = true;
    }

    if (inDefaults.systemLayout.topSystemDistance)
    {
        systemLayout.setTopSystemDistance(toTenths(inDefaults.systemLayout.topSystemDistance.value(), diagnostics,
                                                   api::Location{}, "top-system-distance"));
        needsDefaults = true;
    }

    if (inDefaults.systemLayout.margins)
    {
        const auto &margins = inDefaults.systemLayout.margins.value();
        core::SystemMargins sm{packContext};
        core::LeftRightMarginsGroup lrm{packContext};
        lrm.setLeftMargin(toTenths(margins.left, diagnostics, api::Location{}, "left-margin"));
        lrm.setRightMargin(toTenths(margins.right, diagnostics, api::Location{}, "right-margin"));
        sm.setLeftRightMargins(std::move(lrm));
        systemLayout.setSystemMargins(std::move(sm));
        needsDefaults = true;
    }

    if (needsDefaults)
    {
        layout.setSystemLayout(std::move(systemLayout));
        defaults.setLayout(std::move(layout));
        outScoreHeaderGroup.setDefaults(std::move(defaults));
    }
}

void addStaffLayout(const api::DefaultsData &inDefaults, core::ScoreHeaderGroup &outScoreHeaderGroup,
                    const DiagnosticsContext &diagnostics, core::PackContext &packContext)
{
    if (inDefaults.staffDistances.empty())
    {
        return;
    }

    auto defaults = outScoreHeaderGroup.defaults().value_or(core::Defaults{packContext});
    auto layout = defaults.layout();

    for (const auto &[staffIndex, staffDistance] : inDefaults.staffDistances)
    {
        // A key that is not a zero-based staff index has no staff number to write. Clamping it to
        // staff 1 could write a second staff 1 entry, and the largest int has no staff number.
        if (staffIndex < 0 || staffIndex == std::numeric_limits<int>::max())
        {
            diagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, api::Location{},
                               "staffDistances key " + std::to_string(staffIndex) +
                                   " is not a staff index; its staff-distance is not written");
            continue;
        }

        core::StaffLayout staffLayout{packContext};
        staffLayout.setNumber(core::StaffNumber{staffIndex + 1});
        staffLayout.setStaffDistance(toTenths(staffDistance, diagnostics, api::Location{}, "staff-distance"));
        layout.addStaffLayout(std::move(staffLayout));
    }

    defaults.setLayout(std::move(layout));
    outScoreHeaderGroup.setDefaults(std::move(defaults));
}

void addAppearance(const api::DefaultsData &inDefaults, core::ScoreHeaderGroup &outScoreHeaderGroup,
                   const DiagnosticsContext &diagnostics, core::PackContext &packContext)
{
    if (inDefaults.appearance.empty())
    {
        return;
    }

    auto defaults = outScoreHeaderGroup.defaults().value_or(core::Defaults{packContext});
    auto appearance = defaults.appearance().value_or(core::Appearance{packContext});

    for (const auto &appearanceData : inDefaults.appearance)
    {
        if (appearanceData.text.has_value() && appearanceData.appearanceType != api::AppearanceType::OtherAppearance)
        {
            diagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, api::Location{},
                               "the text of appearance \"" + appearanceData.appearanceSubType +
                                   "\" is not written; only an other-appearance can have text");
        }

        if (appearanceData.appearanceType == api::AppearanceType::LineWidth)
        {
            core::LineWidth lw{packContext};
            lw.setType(core::LineWidthType{appearanceData.appearanceSubType});
            lw.setValue(toTenths(appearanceData.value, diagnostics, api::Location{}, "line-width"));
            appearance.addLineWidth(std::move(lw));
        }
        else if (appearanceData.appearanceType == api::AppearanceType::NoteSize)
        {
            core::NoteSize ns{packContext};
            ns.setType(core::NoteSizeType::parse(appearanceData.appearanceSubType));
            const core::NonNegativeDecimal noteSize{core::Decimal{appearanceData.value}};
            reportAdjusted(diagnostics, api::Location{}, "note-size", appearanceData.value, noteSize.value().value());
            ns.setValue(noteSize);
            appearance.addNoteSize(std::move(ns));
        }
        else if (appearanceData.appearanceType == api::AppearanceType::Distance)
        {
            core::Distance di{packContext};
            di.setType(core::DistanceType{appearanceData.appearanceSubType});
            di.setValue(toTenths(appearanceData.value, diagnostics, api::Location{}, "distance"));
            appearance.addDistance(std::move(di));
        }
        else if (appearanceData.appearanceType == api::AppearanceType::OtherAppearance)
        {
            if (appearanceData.text.has_value() && appearanceData.value != 0.0)
            {
                diagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, api::Location{},
                                   "the value of other-appearance \"" + appearanceData.appearanceSubType +
                                       "\" is not written; its text is written instead");
            }

            core::OtherAppearance oa{packContext};
            oa.setType(appearanceData.appearanceSubType);
            oa.setValue(appearanceData.text.has_value() ? *appearanceData.text
                                                        : core::formatDouble(appearanceData.value));
            appearance.addOtherAppearance(std::move(oa));
        }
    }

    defaults.setAppearance(std::move(appearance));
    outScoreHeaderGroup.setDefaults(std::move(defaults));
}

api::DefaultsData createDefaults(const core::ScoreHeaderGroup &inScoreHeaderGroup,
                                 const DiagnosticsContext &diagnostics)
{
    api::DefaultsData defaults;
    addScaling(inScoreHeaderGroup, defaults);
    addPageMargins(inScoreHeaderGroup, defaults);
    addSystemMargins(inScoreHeaderGroup, defaults);
    addStaffLayout(inScoreHeaderGroup, defaults, diagnostics);
    addAppearance(inScoreHeaderGroup, defaults);
    addDefaultsFonts(inScoreHeaderGroup, defaults);
    return defaults;
}

void addDefaultsFonts(const core::ScoreHeaderGroup &inScoreHeaderGroup, api::DefaultsData &outDefaults)
{
    outDefaults.musicFont = std::nullopt;
    outDefaults.wordFont = std::nullopt;
    outDefaults.lyricFonts.clear();

    if (!inScoreHeaderGroup.defaults().has_value())
    {
        return;
    }

    const auto &defaults = *inScoreHeaderGroup.defaults();

    if (defaults.musicFont().has_value())
    {
        outDefaults.musicFont = getFontData(*defaults.musicFont());
    }

    if (defaults.wordFont().has_value())
    {
        outDefaults.wordFont = getFontData(*defaults.wordFont());
    }

    for (const auto &lf : defaults.lyricFont())
    {
        api::LyricFontData data{};
        if (lf.number().has_value())
        {
            data.number = lf.number()->value();
        }
        if (lf.name().has_value())
        {
            data.name = *lf.name();
        }
        data.font = getFontData(lf);
        outDefaults.lyricFonts.emplace_back(std::move(data));
    }
}

void addScaling(const core::ScoreHeaderGroup &inScoreHeaderGroup, api::DefaultsData &outDefaults)
{
    if (inScoreHeaderGroup.defaults().has_value() && inScoreHeaderGroup.defaults()->scaling().has_value())
    {
        const auto &scaling = *inScoreHeaderGroup.defaults()->scaling();
        outDefaults.scalingMillimeters = scaling.millimeters().value().value();
        outDefaults.scalingTenths = scaling.tenths().value().value();
    }
    else
    {
        outDefaults.scalingMillimeters = api::DOUBLE_UNSPECIFIED;
        outDefaults.scalingTenths = api::DOUBLE_UNSPECIFIED;
    }
}

void addPageMargins(const core::ScoreHeaderGroup &inScoreHeaderGroup, api::DefaultsData &outDefaults)
{
    if (!inScoreHeaderGroup.defaults().has_value() || !inScoreHeaderGroup.defaults()->layout().pageLayout().has_value())
    {
        return;
    }

    const auto &pageLayout = *inScoreHeaderGroup.defaults()->layout().pageLayout();

    if (pageLayout.group().has_value())
    {
        outDefaults.pageLayout.size = api::SizeData{pageLayout.group()->pageHeight().value().value(),
                                                    pageLayout.group()->pageWidth().value().value()};
    }

    for (const auto &m : pageLayout.pageMargins())
    {
        const auto &allMargins = m.allMargins();
        const auto &lrm = allMargins.leftRightMargins();
        api::MarginsData md{lrm.leftMargin().value().value(), lrm.rightMargin().value().value(),
                            allMargins.topMargin().value().value(), allMargins.bottomMargin().value().value()};

        const bool hasBoth = !m.type().has_value() || *m.type() == core::MarginType::both();

        if (hasBoth || *m.type() == core::MarginType::odd())
        {
            outDefaults.pageLayout.margins.odd = md;
        }

        if (hasBoth || *m.type() == core::MarginType::even())
        {
            outDefaults.pageLayout.margins.even = md;
        }
    }
}

void addSystemMargins(const core::ScoreHeaderGroup &inScoreHeaderGroup, api::DefaultsData &outDefaults)
{
    if (!inScoreHeaderGroup.defaults().has_value() ||
        !inScoreHeaderGroup.defaults()->layout().systemLayout().has_value())
    {
        return;
    }

    const auto &systemLayout = *inScoreHeaderGroup.defaults()->layout().systemLayout();

    if (systemLayout.topSystemDistance().has_value())
    {
        outDefaults.systemLayout.topSystemDistance = systemLayout.topSystemDistance()->value().value();
    }

    if (systemLayout.systemDistance().has_value())
    {
        outDefaults.systemLayout.systemDistance = systemLayout.systemDistance()->value().value();
    }

    if (systemLayout.systemMargins().has_value())
    {
        const auto &lrm = systemLayout.systemMargins()->leftRightMargins();
        outDefaults.systemLayout.margins =
            api::LeftRight{lrm.leftMargin().value().value(), lrm.rightMargin().value().value()};
    }
}

void addStaffLayout(const core::ScoreHeaderGroup &inScoreHeaderGroup, api::DefaultsData &outDefaults,
                    const DiagnosticsContext &diagnostics)
{
    if (!inScoreHeaderGroup.defaults().has_value())
    {
        return;
    }

    // A staff-layout without a number applies to staff 1, the same as in a <print>. When two
    // staff-layouts give a distance for one staff, the last one is kept and the others are reported
    // as dropped. That includes one without a number and one with number="1".
    for (const auto &staffLayout : inScoreHeaderGroup.defaults()->layout().staffLayout())
    {
        if (!staffLayout.staffDistance().has_value())
        {
            continue;
        }
        const int staffNumber = staffLayout.number().has_value() ? staffLayout.number()->value() : 1;
        const int staffIndex = staffNumber - 1;
        if (outDefaults.staffDistances.count(staffIndex) > 0)
        {
            diagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, api::Location{},
                               "defaults have more than one staff-distance for staff " + std::to_string(staffNumber) +
                                   "; only the last is read");
        }
        outDefaults.staffDistances[staffIndex] = staffLayout.staffDistance()->value().value();
    }
}

void addAppearance(const core::ScoreHeaderGroup &inScoreHeaderGroup, api::DefaultsData &outDefaults)
{
    outDefaults.appearance.clear();

    if (!inScoreHeaderGroup.defaults().has_value() || !inScoreHeaderGroup.defaults()->appearance().has_value())
    {
        return;
    }

    const auto &appearance = *inScoreHeaderGroup.defaults()->appearance();

    for (const auto &lw : appearance.lineWidth())
    {
        api::AppearanceData data{};
        data.appearanceType = api::AppearanceType::LineWidth;
        data.appearanceSubType = std::string{lw.type().toString()};
        data.value = lw.value().value().value();
        outDefaults.appearance.emplace_back(std::move(data));
    }

    for (const auto &ns : appearance.noteSize())
    {
        api::AppearanceData data{};
        data.appearanceType = api::AppearanceType::NoteSize;
        data.appearanceSubType = std::string{ns.type().toString()};
        data.value = ns.value().value().value();
        outDefaults.appearance.emplace_back(std::move(data));
    }

    for (const auto &di : appearance.distance())
    {
        api::AppearanceData data{};
        data.appearanceType = api::AppearanceType::Distance;
        data.appearanceSubType = std::string{di.type().toString()};
        data.value = di.value().value().value();
        outDefaults.appearance.emplace_back(std::move(data));
    }

    for (const auto &oa : appearance.otherAppearance())
    {
        api::AppearanceData data{};
        data.appearanceType = api::AppearanceType::OtherAppearance;
        data.appearanceSubType = oa.type();
        // The content is free text in MusicXML. A number goes in value alone, so that changing value
        // changes what is written.
        core::Decimal parsedOtherAppearanceValue{};
        if (core::Decimal::tryParse(oa.value(), parsedOtherAppearanceValue))
        {
            data.value = parsedOtherAppearanceValue.value();
        }
        else
        {
            data.text = std::string{oa.value()};
        }
        outDefaults.appearance.emplace_back(std::move(data));
    }
}
} // namespace impl
} // namespace mx
