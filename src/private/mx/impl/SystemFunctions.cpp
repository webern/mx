// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/SystemFunctions.h"
#include "mx/core/generated/AllMarginsGroup.h"
#include "mx/core/generated/LayoutGroup.h"
#include "mx/core/generated/LeftRightMarginsGroup.h"
#include "mx/core/generated/MarginType.h"
#include "mx/core/generated/MusicDataChoice.h"
#include "mx/core/generated/PageLayout.h"
#include "mx/core/generated/PageLayoutGroup.h"
#include "mx/core/generated/PageMargins.h"
#include "mx/core/generated/PartwiseMeasure.h"
#include "mx/core/generated/StaffLayout.h"
#include "mx/core/generated/SystemLayout.h"
#include "mx/core/generated/SystemMargins.h"
#include "mx/core/generated/YesNo.h"

#include <algorithm>
#include <iterator>
#include <set>
#include <tuple>

namespace mx
{
namespace impl
{

bool PrintLayout::isEmpty() const
{
    return !newPage && !newSystem && !keepTogether && !systemLayout.isUsed() && !pageLayout.isUsed() &&
           !pageNumber.has_value() && staffDistances.empty();
}

api::Location systemFunctionsMeasureLocation(int inPartIndex, api::MeasureIndex inMeasureIndex)
{
    api::Location location;
    location.partIndex = inPartIndex;
    location.measureIndex = inMeasureIndex;
    return location;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Writing

// Sets ioEarlier to inLater where inLater has a value. Returns true when both had a value and the
// values differ, so the earlier one is lost.
template <typename T> bool systemFunctionsMergeOptional(std::optional<T> &ioEarlier, const std::optional<T> &inLater)
{
    if (!inLater.has_value())
    {
        return false;
    }
    const bool isConflict = ioEarlier.has_value() && !(*ioEarlier == *inLater);
    ioEarlier = inLater;
    return isConflict;
}

// Applies inLater on top of ioEarlier, for two systems that begin at one measure. Returns the
// names of the settings that both set to different values.
std::vector<std::string> systemFunctionsMergeSystem(api::SystemData &ioEarlier, const api::SystemData &inLater)
{
    std::vector<std::string> conflicts;
    if (systemFunctionsMergeOptional(ioEarlier.layout.margins, inLater.layout.margins))
    {
        conflicts.emplace_back("system margins");
    }
    if (systemFunctionsMergeOptional(ioEarlier.layout.systemDistance, inLater.layout.systemDistance))
    {
        conflicts.emplace_back("system-distance");
    }
    if (systemFunctionsMergeOptional(ioEarlier.layout.topSystemDistance, inLater.layout.topSystemDistance))
    {
        conflicts.emplace_back("top-system-distance");
    }
    for (const auto &[partId, distances] : inLater.staffDistances)
    {
        auto &earlierDistances = ioEarlier.staffDistances[partId];
        for (const auto &[staffIndex, distance] : distances)
        {
            const auto found = earlierDistances.find(staffIndex);
            if (found != earlierDistances.cend() && found->second != distance)
            {
                conflicts.emplace_back("the staff distance of staff index " + std::to_string(staffIndex) +
                                       " of part \"" + partId + "\"");
            }
            earlierDistances[staffIndex] = distance;
        }
    }
    ioEarlier.keepTogether = ioEarlier.keepTogether || inLater.keepTogether;
    return conflicts;
}

// Applies inLater on top of ioEarlier, for two pages that begin at one measure. Returns the names of
// the settings that both set to different values.
std::vector<std::string> systemFunctionsMergePage(api::PageData &ioEarlier, const api::PageData &inLater)
{
    std::vector<std::string> conflicts;
    if (systemFunctionsMergeOptional(ioEarlier.layout.size, inLater.layout.size))
    {
        conflicts.emplace_back("page size");
    }
    if (systemFunctionsMergeOptional(ioEarlier.layout.margins.odd, inLater.layout.margins.odd))
    {
        conflicts.emplace_back("odd page margins");
    }
    if (systemFunctionsMergeOptional(ioEarlier.layout.margins.even, inLater.layout.margins.even))
    {
        conflicts.emplace_back("even page margins");
    }
    if (systemFunctionsMergeOptional(ioEarlier.pageNumber, inLater.pageNumber))
    {
        conflicts.emplace_back("page-number");
    }
    return conflicts;
}

// Drops the entries outside the score, sorts the rest by measure and joins the entries that begin at
// one measure, reporting each repair. inWhat is "system" or "page". T is SystemData or PageData.
template <typename T, typename Merge>
std::vector<T> systemFunctionsRepair(std::vector<T> inItems, int inMeasureCount, const std::string &inWhat,
                                     Merge inMerge, const DiagnosticsContext &inDiagnostics)
{
    const auto isOutside = [&](const T &inItem) {
        if (inItem.firstMeasureIndex >= 0 && inItem.firstMeasureIndex < inMeasureCount)
        {
            return false;
        }
        inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData,
                             systemFunctionsMeasureLocation(-1, inItem.firstMeasureIndex),
                             "a " + inWhat + " begins at measure index " + std::to_string(inItem.firstMeasureIndex) +
                                 ", which the score does not have; it is not written");
        return true;
    };
    inItems.erase(std::remove_if(inItems.begin(), inItems.end(), isOutside), inItems.end());

    const auto isEarlier = [](const T &inLeft, const T &inRight) {
        return inLeft.firstMeasureIndex < inRight.firstMeasureIndex;
    };
    if (!std::is_sorted(inItems.cbegin(), inItems.cend(), isEarlier))
    {
        std::stable_sort(inItems.begin(), inItems.end(), isEarlier);
        inDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted, api::Location{},
                             "the " + inWhat + "s are not in measure order; they are written in measure order");
    }

    std::vector<T> merged;
    for (const auto &item : inItems)
    {
        if (merged.empty() || merged.back().firstMeasureIndex != item.firstMeasureIndex)
        {
            merged.push_back(item);
            continue;
        }
        const auto measureIndex = item.firstMeasureIndex;
        const auto location = systemFunctionsMeasureLocation(-1, measureIndex);
        inDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted, location,
                             "two " + inWhat + "s begin at measure index " + std::to_string(measureIndex) +
                                 "; they are written as one");
        for (const auto &name : inMerge(merged.back(), item))
        {
            inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, location,
                                 "two " + inWhat + "s at measure index " + std::to_string(measureIndex) +
                                     " both set " + name + "; the later value is written");
        }
    }
    return merged;
}

PrintLayouts::PrintLayouts(const api::ScoreData &inScore, const DiagnosticsContext &inDiagnostics)
{
    const int measureCount = inScore.getNumMeasures();
    const auto systems =
        systemFunctionsRepair(inScore.systems, measureCount, "system", systemFunctionsMergeSystem, inDiagnostics);
    const auto pages =
        systemFunctionsRepair(inScore.pages, measureCount, "page", systemFunctionsMergePage, inDiagnostics);

    std::set<api::MeasureIndex> systemStarts;
    for (const auto &system : systems)
    {
        systemStarts.insert(system.firstMeasureIndex);
    }

    // A keep-together run ends where the next system or page begins.
    std::set<api::MeasureIndex> breaks = systemStarts;
    for (const auto &page : pages)
    {
        breaks.insert(page.firstMeasureIndex);
    }

    for (const auto &system : systems)
    {
        const auto first = system.firstMeasureIndex;
        auto &layout = myScoreLayouts[first];
        layout.newSystem = first > 0;
        layout.systemLayout = system.layout;
        if (system.keepTogether)
        {
            const auto next = breaks.upper_bound(first);
            const auto end = next == breaks.cend() ? measureCount : *next;
            for (auto measureIndex = first + 1; measureIndex < end; ++measureIndex)
            {
                myScoreLayouts[measureIndex].keepTogether = true;
            }
        }
    }

    for (const auto &page : pages)
    {
        const auto first = page.firstMeasureIndex;
        if (first > 0 && systemStarts.count(first) == 0)
        {
            inDiagnostics.report(api::Severity::warning, api::DiagnosticCode::specConflict,
                                 systemFunctionsMeasureLocation(-1, first),
                                 "the page at measure index " + std::to_string(first) +
                                     " does not begin with a listed system; it also begins a system, which uses the "
                                     "defaults");
        }
        auto &layout = myScoreLayouts[first];
        layout.newPage = first > 0;
        layout.pageLayout = page.layout;
        layout.pageNumber = page.pageNumber;
    }

    // A part ID finds the first part that has it.
    std::map<std::string, int> partIndexes;
    std::set<std::string> sharedIds;
    for (int partIndex = 0; partIndex < static_cast<int>(inScore.parts.size()); ++partIndex)
    {
        const auto &id = inScore.parts[static_cast<size_t>(partIndex)].uniqueId;
        if (!partIndexes.emplace(id, partIndex).second)
        {
            sharedIds.insert(id);
        }
    }

    std::set<std::string> reportedSharedIds;
    for (const auto &system : systems)
    {
        const auto first = system.firstMeasureIndex;
        for (const auto &[partId, distances] : system.staffDistances)
        {
            const auto found = partIndexes.find(partId);
            if (found == partIndexes.cend())
            {
                inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData,
                                     systemFunctionsMeasureLocation(-1, first),
                                     "the staff distances of the system at measure index " + std::to_string(first) +
                                         " name part \"" + partId + "\", which no part has; they are not written");
                continue;
            }
            const int partIndex = found->second;
            if (sharedIds.count(partId) > 0 && reportedSharedIds.insert(partId).second)
            {
                inDiagnostics.report(api::Severity::warning, api::DiagnosticCode::duplicateId,
                                     systemFunctionsMeasureLocation(partIndex, first),
                                     "more than one part has the ID \"" + partId +
                                         "\"; its staff distances are written in the first of them");
            }
            const auto &part = inScore.parts[static_cast<size_t>(partIndex)];
            const auto staffCount =
                first < static_cast<int>(part.measures.size())
                    ? static_cast<int>(part.measures[static_cast<size_t>(first)].staves.size())
                    : 0;
            for (const auto &[staffIndex, distance] : distances)
            {
                if (staffIndex < 0 || staffIndex >= staffCount)
                {
                    auto location = systemFunctionsMeasureLocation(partIndex, first);
                    location.staffIndex = staffIndex;
                    inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, std::move(location),
                                         "part \"" + partId + "\" does not have staff index " +
                                             std::to_string(staffIndex) + " at measure index " +
                                             std::to_string(first) + "; its staff distance is not written");
                    continue;
                }
                myStaffDistances[{partIndex, first}][staffIndex] = distance;
            }
        }
    }
}

PrintLayout PrintLayouts::find(api::MeasureIndex inMeasureIndex, int inPartIndex) const
{
    PrintLayout layout;
    const auto scoreLayout = myScoreLayouts.find(inMeasureIndex);
    if (scoreLayout != myScoreLayouts.cend())
    {
        layout = scoreLayout->second;
    }

    // The system layout, page layout and page number belong to the whole score and are written in
    // the top part only.
    if (inPartIndex != 0)
    {
        layout.systemLayout = api::SystemLayoutData{};
        layout.pageLayout = api::PageLayoutData{};
        layout.pageNumber.reset();
    }

    const auto distances = myStaffDistances.find({inPartIndex, inMeasureIndex});
    if (distances != myStaffDistances.cend())
    {
        layout.staffDistances = distances->second;
    }
    return layout;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Reading

api::SystemLayoutData systemFunctionsReadSystemLayout(const core::SystemLayout &inSystemLayout)
{
    api::SystemLayoutData out;
    if (inSystemLayout.systemMargins().has_value())
    {
        const auto &margins = inSystemLayout.systemMargins()->leftRightMargins();
        out.margins = api::LeftRight{margins.leftMargin().value().value(), margins.rightMargin().value().value()};
    }
    if (inSystemLayout.systemDistance().has_value())
    {
        out.systemDistance = inSystemLayout.systemDistance()->value().value();
    }
    if (inSystemLayout.topSystemDistance().has_value())
    {
        out.topSystemDistance = inSystemLayout.topSystemDistance()->value().value();
    }
    return out;
}

api::PageLayoutData systemFunctionsReadPageLayout(const core::PageLayout &inPageLayout)
{
    api::PageLayoutData out;
    if (inPageLayout.group().has_value())
    {
        out.size = api::SizeData{static_cast<double>(inPageLayout.group()->pageHeight().value().value()),
                                 static_cast<double>(inPageLayout.group()->pageWidth().value().value())};
    }
    for (const auto &pageMargins : inPageLayout.pageMargins())
    {
        // In a <print>, the schema says the type attribute is not needed, and margins without it
        // apply to both odd and even pages.
        auto type = core::MarginType::both();
        if (pageMargins.type().has_value())
        {
            type = *pageMargins.type();
        }
        const auto &allMargins = pageMargins.allMargins();
        const double left = allMargins.leftRightMargins().leftMargin().value().value();
        const double right = allMargins.leftRightMargins().rightMargin().value().value();
        const double top = allMargins.topMargin().value().value();
        const double bottom = allMargins.bottomMargin().value().value();
        const api::MarginsData margins{left, right, top, bottom};
        if (type.tag() == core::MarginType::Tag::both || type.tag() == core::MarginType::Tag::odd)
        {
            out.margins.odd = margins;
        }
        if (type.tag() == core::MarginType::Tag::both || type.tag() == core::MarginType::Tag::even)
        {
            out.margins.even = margins;
        }
    }
    return out;
}

// What the <print> elements of one measure of the top part say about systems and pages.
struct SystemFunctionsTopMeasure
{
    bool newSystem = false;
    bool newPage = false;
    bool keepTogether = false;
    std::optional<api::SystemLayoutData> systemLayout;
    std::optional<api::PageLayoutData> pageLayout;
    std::optional<std::string> pageNumber;
};

SystemFunctionsTopMeasure systemFunctionsReadTopMeasure(const core::PartwiseMeasure &inMeasure,
                                                        api::MeasureIndex inMeasureIndex,
                                                        const DiagnosticsContext &inDiagnostics)
{
    SystemFunctionsTopMeasure out;
    const auto location = systemFunctionsMeasureLocation(0, inMeasureIndex);
    for (const auto &mdc : inMeasure.musicData())
    {
        if (!mdc.isPrint())
        {
            continue;
        }
        const auto &print = mdc.asPrint();
        if (print.newSystem().has_value())
        {
            const bool isYes = print.newSystem()->tag() == core::YesNo::Tag::yes;
            out.newSystem = out.newSystem || isYes;
            out.keepTogether = out.keepTogether || !isYes;
        }
        if (print.newPage().has_value())
        {
            if (print.newPage()->tag() == core::YesNo::Tag::yes)
            {
                out.newPage = true;
            }
            else
            {
                inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, location,
                                     "new-page=\"no\" is not read");
            }
        }
        if (print.pageNumber().has_value())
        {
            if (out.pageNumber.has_value())
            {
                inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, location,
                                     "a measure has more than one page-number; only the last is read");
            }
            out.pageNumber = *print.pageNumber();
        }
        const auto &layoutGroup = print.layout();
        if (layoutGroup.systemLayout().has_value())
        {
            if (out.systemLayout.has_value())
            {
                inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, location,
                                     "a measure has more than one print with system layout; only the last is read");
            }
            out.systemLayout = systemFunctionsReadSystemLayout(*layoutGroup.systemLayout());
        }
        if (layoutGroup.pageLayout().has_value())
        {
            if (out.pageLayout.has_value())
            {
                inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, location,
                                     "a measure has more than one print with page layout; only the last is read");
            }
            out.pageLayout = systemFunctionsReadPageLayout(*layoutGroup.pageLayout());
        }
    }
    return out;
}

// The index in inSystems of the system that begins at inMeasureIndex, or -1.
int systemFunctionsFindSystem(const std::vector<api::SystemData> &inSystems, api::MeasureIndex inMeasureIndex)
{
    const auto isBefore = [](const api::SystemData &inSystem, api::MeasureIndex inIndex) {
        return inSystem.firstMeasureIndex < inIndex;
    };
    const auto found = std::lower_bound(inSystems.cbegin(), inSystems.cend(), inMeasureIndex, isBefore);
    if (found == inSystems.cend() || found->firstMeasureIndex != inMeasureIndex)
    {
        return -1;
    }
    return static_cast<int>(std::distance(inSystems.cbegin(), found));
}

// Reads the staff distances of one part into the systems. ioReaders remembers which part set each
// value, so that a value set twice is reported.
void systemFunctionsReadStaffDistances(const core::PartwisePart &inPart, int inPartIndex,
                                       const api::PartData &inPartData, std::vector<api::SystemData> &ioSystems,
                                       std::map<std::tuple<int, std::string, int>, int> &ioReaders,
                                       const DiagnosticsContext &inDiagnostics)
{
    const auto &partId = inPartData.uniqueId;
    api::MeasureIndex measureIndex = 0;
    for (const auto &measure : inPart.measure())
    {
        const auto location = systemFunctionsMeasureLocation(inPartIndex, measureIndex);
        const int systemIndex = systemFunctionsFindSystem(ioSystems, measureIndex);
        const int staffCount =
            static_cast<size_t>(measureIndex) < inPartData.measures.size()
                ? static_cast<int>(inPartData.measures[static_cast<size_t>(measureIndex)].staves.size())
                : 0;
        for (const auto &mdc : measure.musicData())
        {
            if (!mdc.isPrint())
            {
                continue;
            }
            for (const auto &staffLayout : mdc.asPrint().layout().staffLayout())
            {
                if (!staffLayout.staffDistance().has_value())
                {
                    continue;
                }

                // A staff-layout without a number applies to staff 1.
                const int staffNumber = staffLayout.number().has_value() ? staffLayout.number()->value() : 1;
                if (systemIndex < 0)
                {
                    inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, location,
                                         "the staff-distance of staff " + std::to_string(staffNumber) +
                                             " is in a measure that does not begin a system; it is not read");
                    continue;
                }
                const int staffIndex = staffNumber - 1;
                if (staffIndex < 0 || staffIndex >= staffCount)
                {
                    inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, location,
                                         "staff-layout number " + std::to_string(staffNumber) +
                                             " is above the part's staff count; its staff-distance is not read");
                    continue;
                }

                const auto key = std::make_tuple(systemIndex, partId, staffIndex);
                const auto reader = ioReaders.find(key);
                if (reader != ioReaders.cend())
                {
                    const auto message =
                        reader->second == inPartIndex
                            ? "a measure has more than one staff-distance for staff " + std::to_string(staffNumber) +
                                  "; only the last is read"
                            : "more than one part has the ID \"" + partId + "\"; the staff-distance of staff " +
                                  std::to_string(staffNumber) + " is read from the last of them";
                    inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, location, message);
                }
                ioReaders[key] = inPartIndex;
                auto &system = ioSystems[static_cast<size_t>(systemIndex)];
                system.staffDistances[partId][staffIndex] = staffLayout.staffDistance()->value().value();
            }
        }
        ++measureIndex;
    }
}

void readSystemsAndPages(const std::vector<const core::PartwisePart *> &inPartwiseParts, api::ScoreData &ioScore,
                         const DiagnosticsContext &inDiagnostics)
{
    ioScore.systems.clear();
    ioScore.pages.clear();
    if (inPartwiseParts.empty() || inPartwiseParts.size() != ioScore.parts.size())
    {
        return;
    }

    std::vector<SystemFunctionsTopMeasure> topMeasures;
    api::MeasureIndex measureIndex = 0;
    for (const auto &measure : inPartwiseParts.front()->measure())
    {
        topMeasures.push_back(systemFunctionsReadTopMeasure(measure, measureIndex, inDiagnostics));
        ++measureIndex;
    }
    if (topMeasures.empty())
    {
        return;
    }

    // Measure 0 begins the first system and the first page. A break there does not change anything.
    bool hasBreak = false;
    std::vector<api::SystemData> systems;
    std::vector<api::PageData> pages;
    for (api::MeasureIndex m = 0; m < static_cast<int>(topMeasures.size()); ++m)
    {
        const auto &top = topMeasures[static_cast<size_t>(m)];
        const bool isBreak = m > 0 && (top.newSystem || top.newPage);
        hasBreak = hasBreak || isBreak;
        const bool isPageStart = (m > 0 && top.newPage) || (m == 0 && (top.pageLayout || top.pageNumber));
        const auto location = systemFunctionsMeasureLocation(0, m);
        if (m == 0 || isBreak)
        {
            api::SystemData system;
            system.firstMeasureIndex = m;
            if (top.systemLayout.has_value())
            {
                system.layout = *top.systemLayout;
            }
            systems.push_back(std::move(system));
        }
        else if (top.systemLayout.has_value())
        {
            inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, location,
                                 "the system-layout is in a measure that does not begin a system; it is not read");
        }

        if (isPageStart)
        {
            api::PageData page;
            page.firstMeasureIndex = m;
            if (top.pageLayout.has_value())
            {
                page.layout = *top.pageLayout;
            }
            page.pageNumber = top.pageNumber;
            pages.push_back(std::move(page));
        }
        else if (top.pageLayout.has_value() || top.pageNumber.has_value())
        {
            inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, location,
                                 "the page-layout or page-number is in a measure that does not begin a page; it is "
                                 "not read");
        }
    }

    // A system keeps together when every measure after its first has new-system="no".
    for (size_t s = 0; s < systems.size(); ++s)
    {
        const auto first = systems[s].firstMeasureIndex;
        const auto end = s + 1 < systems.size() ? systems[s + 1].firstMeasureIndex
                                                : static_cast<api::MeasureIndex>(topMeasures.size());
        int keepCount = 0;
        for (auto m = first + 1; m < end; ++m)
        {
            keepCount += topMeasures[static_cast<size_t>(m)].keepTogether ? 1 : 0;
        }
        const int laterCount = end - first - 1;
        if (laterCount > 0 && keepCount == laterCount)
        {
            systems[s].keepTogether = true;
        }
        else if (keepCount > 0)
        {
            inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData,
                                 systemFunctionsMeasureLocation(0, first),
                                 "only some measures of the system at measure index " + std::to_string(first) +
                                     " have new-system=\"no\"; they are not read");
        }
        if (topMeasures[static_cast<size_t>(first)].keepTogether)
        {
            inDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData,
                                 systemFunctionsMeasureLocation(0, first),
                                 "new-system=\"no\" is in the first measure of a system; it is not read");
        }
    }

    std::map<std::tuple<int, std::string, int>, int> readers;
    for (size_t p = 0; p < inPartwiseParts.size(); ++p)
    {
        systemFunctionsReadStaffDistances(*inPartwiseParts[p], static_cast<int>(p), ioScore.parts[p], systems, readers,
                                          inDiagnostics);
    }

    const auto isUsed = [](const api::SystemData &inSystem) {
        return inSystem.layout.isUsed() || !inSystem.staffDistances.empty() || inSystem.keepTogether;
    };
    if (!hasBreak && pages.empty() && std::none_of(systems.cbegin(), systems.cend(), isUsed))
    {
        return;
    }
    ioScore.systems = std::move(systems);
    ioScore.pages = std::move(pages);
}

} // namespace impl
} // namespace mx
