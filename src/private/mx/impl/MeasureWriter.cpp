// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/MeasureWriter.h"
#include "mx/core/Decimal.h"
#include "mx/core/generated/AllMarginsGroup.h"
#include "mx/core/generated/Backup.h"
#include "mx/core/generated/BackwardForward.h"
#include "mx/core/generated/BarStyleColor.h"
#include "mx/core/generated/Barline.h"
#include "mx/core/generated/Ending.h"
#include "mx/core/generated/EndingNumber.h"
#include "mx/core/generated/Forward.h"
#include "mx/core/generated/LayoutGroup.h"
#include "mx/core/generated/LeftRightMarginsGroup.h"
#include "mx/core/generated/MarginType.h"
#include "mx/core/generated/MeasureNumbering.h"
#include "mx/core/generated/MeasureText.h"
#include "mx/core/generated/MusicDataChoice.h"
#include "mx/core/generated/NonNegativeInteger.h"
#include "mx/core/generated/PageLayout.h"
#include "mx/core/generated/PageLayoutGroup.h"
#include "mx/core/generated/PageMargins.h"
#include "mx/core/generated/PartwiseMeasure.h"
#include "mx/core/generated/PositiveDivisions.h"
#include "mx/core/generated/Print.h"
#include "mx/core/generated/Repeat.h"
#include "mx/core/generated/RightLeftMiddle.h"
#include "mx/core/generated/StaffLayout.h"
#include "mx/core/generated/StaffNumber.h"
#include "mx/core/generated/SystemLayout.h"
#include "mx/core/generated/SystemMargins.h"
#include "mx/core/generated/Tenths.h"
#include "mx/core/generated/Winged.h"
#include "mx/core/generated/YesNo.h"
#include "mx/impl/Converter.h"
#include "mx/impl/DirectionWriter.h"
#include "mx/impl/EditorialFunctions.h"
#include "mx/impl/IdFunctions.h"
#include "mx/impl/LayoutFunctions.h"
#include "mx/impl/NameDisplayFunctions.h"
#include "mx/impl/NoteWriter.h"
#include "mx/impl/PositionFunctions.h"
#include "mx/impl/ScoreWriter.h"
#include "mx/impl/VoicePass.h"
#include "mx/utility/Throw.h"

#include <algorithm>
#include <iterator>
#include <limits>
#include <set>
#include <string>

namespace mx
{
namespace impl
{
MeasureWriter::MeasureWriter(const api::MeasureData &inMeasureData, const api::MeasureData *inPreviousMeasureData,
                             const MeasureCursor &inCursor, const ScoreWriter &inScoreWriter)
    : myMeasureData{inMeasureData}, myPreviousMeasureData{inPreviousMeasureData}, myOutMeasure{},
      myPreviousCursor{inCursor}, myScoreWriter{inScoreWriter}, myPropertiesWriter{nullptr}, myConverter{},
      myBarlinesIter{inMeasureData.barlines.cbegin()}, myBarlinesEnd{inMeasureData.barlines.cend()},
      myMeasureKeysIter{inMeasureData.keys.cbegin()}, myMeasureKeysEnd{inMeasureData.keys.cend()},
      myMeasureTransposeIter{inMeasureData.transpositions.cbegin()},
      myMeasureTransposeEnd{inMeasureData.transpositions.cend()}, myMeasureForPartIter{inMeasureData.forParts.cbegin()},
      myMeasureForPartEnd{inMeasureData.forParts.cend()}, myHistory{inCursor}, myMeasureStyleWrites{},
      myMeasureStyleIter{myMeasureStyleWrites.cend()}
{
}

core::PartwiseMeasure MeasureWriter::getPartwiseMeasure()
{
    myOutMeasure = core::PartwiseMeasure{};
    myPropertiesWriter = std::unique_ptr<PropertiesWriter>{
        new PropertiesWriter{myOutMeasure, myScoreWriter.getDiagnostics(), measureOnlyLocation(myHistory.getCursor())}};
    auto cursor = myHistory.getCursor();
    cursor.reset();
    myHistory = History{cursor};
    myBarlinesIter = myMeasureData.barlines.cbegin();
    myBarlinesEnd = myMeasureData.barlines.cend();
    myMeasureKeysIter = myMeasureData.keys.cbegin();
    myMeasureTransposeIter = myMeasureData.transpositions.cbegin();
    myMeasureForPartIter = myMeasureData.forParts.cbegin();
    myMeasureStyleWrites =
        makeMeasureStyleWrites(myPreviousMeasureData, myMeasureData, myHistory.getCursor().getNumStaves(),
                               myScoreWriter.getDiagnostics(), measureOnlyLocation(myHistory.getCursor()));
    myMeasureStyleIter = myMeasureStyleWrites.cbegin();

    const int endTick = measureEndTick(myMeasureData);
    myStaffAttributesChanges.clear();
    for (const auto &staff : myMeasureData.staves)
    {
        auto location = measureOnlyLocation(myHistory.getCursor());
        location.staffIndex = static_cast<int>(myStaffAttributesChanges.size());
        myStaffAttributesChanges.push_back(
            makeStaffAttributesChanges(staff, endTick, myScoreWriter.getDiagnostics(), std::move(location)));
    }

    writeMeasureGlobals();
    writeStaves();

    for (; myMeasureKeysIter != myMeasureKeysEnd; ++myMeasureKeysIter)
    {
        auto location = measureOnlyLocation(myHistory.getCursor());
        location.tickTimePosition = myMeasureKeysIter->tickTimePosition;
        myScoreWriter.getDiagnostics().report(api::Severity::error, api::DiagnosticCode::droppedData,
                                              std::move(location), "a key in the middle of the measure is not written");
    }
    myPropertiesWriter->flushBuffer();
    writeBarlines(api::TICK_TIME_INFINITY);
    myPropertiesWriter = nullptr;
    return myOutMeasure;
}

void MeasureWriter::reportMidMeasureKeyStaff() const
{
    if (myMeasureKeysIter->staffIndex >= 0)
    {
        auto location = measureOnlyLocation(myHistory.getCursor());
        location.tickTimePosition = myMeasureKeysIter->tickTimePosition;
        myScoreWriter.getDiagnostics().report(api::Severity::warning, api::DiagnosticCode::valueAdjusted,
                                              std::move(location),
                                              "a key for staff " + std::to_string(myMeasureKeysIter->staffIndex + 1) +
                                                  " in the middle of the measure is written for all staves");
    }
}

void MeasureWriter::writeMeasureGlobals()
{
    if (myMeasureData.number.size() > 0)
    {
        myOutMeasure.setNumber(myMeasureData.number);
    }
    else
    {
        myOutMeasure.setNumber(std::to_string(myHistory.getCursor().measureIndex + 1));
    }

    // <measure text=""> is not legal MusicXML; an empty displayedNumber means "no override".
    if (myMeasureData.displayedNumber.has_value() && !myMeasureData.displayedNumber->empty())
    {
        myOutMeasure.setText(core::MeasureText{*myMeasureData.displayedNumber});
    }

    if (myMeasureData.width >= 0.0)
    {
        myOutMeasure.setWidth(core::Tenths{core::Decimal{static_cast<double>(myMeasureData.width)}});
    }

    impl::setId(myMeasureData.id, myOutMeasure, myScoreWriter.getDiagnostics(), cursorLocation(myHistory.getCursor()));

    Converter converter;

    if (myMeasureData.implicit != api::Bool::unspecified)
    {
        myOutMeasure.setImplicit(converter.convert(myMeasureData.implicit));
    }

    const auto layout =
        myScoreWriter.getPartLayout(myHistory.getCursor().measureIndex, myHistory.getCursor().partIndex);
    if (layout.system.isUsed())
    {
        writeSystemInfo(layout.system);
    }

    if (layout.page.isUsed())
    {
        writePageInfo(layout.page);
    }

    writeStaffLayouts();

    if (myMeasureData.measureNumbering != api::MeasureNumbering::unspecified)
    {
        writeMeasureNumbering();
    }

    if (myMeasureData.partNameDisplay.has_value() || myMeasureData.partAbbreviationDisplay.has_value())
    {
        writePartNameDisplays();
    }

    // MusicXML puts the <print> first in a measure, then a left barline, then <attributes>. The
    // <print> was just added above and the <attributes> are buffered until later, so the left
    // barlines go here.
    writeBarlines(0);

    if (myHistory.getCursor().isFirstMeasureInPart)
    {
        // A score with no time resolution (ticksPerQuarter <= 0: the source declared no
        // <divisions> and contains no durations) must not have one invented for it; writing
        // 0 here would be clamped to a bogus positive value by core::PositiveDivisions.
        if (myHistory.getCursor().getGlobalTicksPerQuarter() > 0)
        {
            myPropertiesWriter->writeDivisions(myHistory.getCursor().getGlobalTicksPerQuarter());
        }

        // <staves> is needed only when the part has more than one staff. Use the cursor's
        // part-wide staff count here, not this measure's own staff count: PartReader gives every
        // measure of the part the same (maximum) staff count on read, so the very first measure
        // must declare that same maximum even when its own staff count is lower (issue #442).
        // PartData::writeSingleStaffCount adds the redundant <staves>1</staves> back for a source
        // that spelled it out.
        const bool isStaffCountRequested = myScoreWriter.getPart(myHistory.getCursor().partIndex).writeSingleStaffCount;
        if (myHistory.getCursor().getNumStaves() > 1 || isStaffCountRequested)
        {
            myPropertiesWriter->writeNumStaves(myHistory.getCursor().getNumStaves());
        }
    }

    if (myMeasureData.partSymbol.has_value())
    {
        myPropertiesWriter->writePartSymbol(*myMeasureData.partSymbol);
    }

    if (myMeasureData.multiMeasureRest > 0)
    {
        myPropertiesWriter->writeMultipleRest(myMeasureData.multiMeasureRest, myMeasureData.multiMeasureRestUseSymbols,
                                              myMeasureData.multiMeasureRestStaffIndex,
                                              myMeasureData.multiMeasureRestFontData,
                                              myMeasureData.multiMeasureRestColor);
    }

    // The measure styles that change at the opening barline, on every staff. The ones that change
    // later are written by each staff's pass.
    std::vector<MeasureStyleWrite> laterMeasureStyles;
    for (auto &write : myMeasureStyleWrites)
    {
        if (write.tickTimePosition <= 0)
        {
            myPropertiesWriter->writeMeasureStyle(write.style);
        }
        else
        {
            laterMeasureStyles.push_back(std::move(write));
        }
    }
    myMeasureStyleWrites = std::move(laterMeasureStyles);
    myMeasureStyleIter = myMeasureStyleWrites.cbegin();

    if (!myMeasureData.timeSignature.isImplicit)
    {
        myPropertiesWriter->writeTime(myMeasureData.timeSignature, api::INDEX_UNSPECIFIED);
    }

    for (const auto &[staffIndex, staffTimeSignature] : myMeasureData.staffTimeSignatures)
    {
        if (!staffTimeSignature.isImplicit)
        {
            myPropertiesWriter->writeTime(staffTimeSignature, staffIndex);
        }
    }

    // The clef and staff-details changes at the opening barline, on every staff. The ones that
    // change later are written by each staff's pass.
    for (std::size_t staffIndex = 0; staffIndex < myStaffAttributesChanges.size(); ++staffIndex)
    {
        const auto &changes = myStaffAttributesChanges.at(staffIndex);
        if (!changes.empty() && changes.front().tickTimePosition == 0)
        {
            writeStaffAttributesChange(changes.front(), static_cast<int>(staffIndex));
        }
    }

    while (myMeasureKeysIter != myMeasureKeysEnd && myMeasureKeysIter->tickTimePosition == 0)
    {
        myPropertiesWriter->writeKey(myMeasureKeysIter->staffIndex, *myMeasureKeysIter);
        ++myMeasureKeysIter;
    }

    while (myMeasureTransposeIter != myMeasureTransposeEnd && myMeasureTransposeIter->tickTimePosition == 0)
    {
        myPropertiesWriter->writeTranspose(myMeasureTransposeIter->staffIndex, *myMeasureTransposeIter);
        ++myMeasureTransposeIter;
    }

    while (myMeasureForPartIter != myMeasureForPartEnd && myMeasureForPartIter->tickTimePosition == 0)
    {
        myPropertiesWriter->writeForPart(*myMeasureForPartIter);
        ++myMeasureForPartIter;
    }

    // The transpose element goes into the measures, but for convenience we have added it to
    // the mx::api::PartData struct since the most typical use case is to add it as part of
    // an instrument/part definition. This fallback only runs when this measure has no explicit
    // transpositions of its own, so old hand-authored ScoreData using only the old field keeps
    // working.
    if (myMeasureData.transpositions.empty() && cursor().measureIndex == 0 && cursor().tickTimePosition == 0)
    {
        const auto &part = this->myScoreWriter.getPart(cursor().partIndex);
        if (part.transposition && part.transposition->isUsed())
        {
            myPropertiesWriter->writeTranspose(api::INDEX_UNSPECIFIED, part.transposition.value());
        }
    }
}

void MeasureWriter::writeStaffAttributesChange(const StaffAttributesChange &inChange, int inStaffIndex)
{
    for (const auto &clef : inChange.clefs)
    {
        myPropertiesWriter->writeClef(clefStaffIndex(inStaffIndex), clef);
    }

    if (inChange.staffDetails.has_value())
    {
        // Like a clef, a staff-details carries a staff number only in a part with more than one staff.
        myPropertiesWriter->writeStaffDetails(clefStaffIndex(inStaffIndex), *inChange.staffDetails);
    }
}

void MeasureWriter::writeMeasureStyles(int inTickTimePosition)
{
    const int staffIndex = myHistory.getCursor().staffIndex;
    while (myMeasureStyleIter != myMeasureStyleWrites.cend() && myMeasureStyleIter->staffIndex == staffIndex &&
           myMeasureStyleIter->tickTimePosition <= inTickTimePosition)
    {
        myPropertiesWriter->writeMeasureStyle(myMeasureStyleIter->style);
        ++myMeasureStyleIter;
    }
}

void MeasureWriter::writeSystemInfo(const api::SystemData &inSystemData)
{
    core::Print outPrint{};
    myHistory.log("writePrint");

    if (isSpecified(inSystemData.newSystem))
    {
        outPrint.setNewSystem(inSystemData.newSystem == api::Bool::yes ? core::YesNo::yes() : core::YesNo::no());
    }

    if (inSystemData.layout.isUsed())
    {
        const auto &inSystemLayout = inSystemData.layout;
        auto outSystemLayout = outPrint.layout().systemLayout().value_or(core::SystemLayout{});
        auto outLayoutGroup = outPrint.layout();
        bool needsSystemLayout = false;

        if (inSystemLayout.margins)
        {
            const auto &inMargins = inSystemLayout.margins.value();
            core::LeftRightMarginsGroup lrm;
            lrm.setLeftMargin(core::Tenths{core::Decimal{static_cast<double>(inMargins.left)}});
            lrm.setRightMargin(core::Tenths{core::Decimal{static_cast<double>(inMargins.right)}});
            core::SystemMargins sysMargins;
            sysMargins.setLeftRightMargins(lrm);
            outSystemLayout.setSystemMargins(sysMargins);
            needsSystemLayout = true;
        }

        if (inSystemLayout.topSystemDistance)
        {
            outSystemLayout.setTopSystemDistance(
                core::Tenths{core::Decimal{static_cast<double>(inSystemLayout.topSystemDistance.value())}});
            needsSystemLayout = true;
        }

        if (inSystemLayout.systemDistance)
        {
            outSystemLayout.setSystemDistance(
                core::Tenths{core::Decimal{static_cast<double>(inSystemLayout.systemDistance.value())}});
            needsSystemLayout = true;
        }

        if (needsSystemLayout)
        {
            outLayoutGroup.setSystemLayout(outSystemLayout);
            outPrint.setLayout(outLayoutGroup);
        }
    }

    myOutMeasure.addMusicData(core::MusicDataChoice::print(outPrint));
}

void MeasureWriter::writePageInfo(const api::PageData &inPageData)
{
    // since a print object may have been added by writeSystemInfo, we don't want to add another one. we will
    // search for a print object and use it if we find it, otherwise we will add a new one.
    // In the new value-based API we have to find the index of an existing print MusicDataChoice.
    const auto existingData = myOutMeasure.musicData();
    int printIndex = -1;
    int idx = 0;
    for (const auto &mdc : existingData)
    {
        if (mdc.isPrint())
        {
            printIndex = idx;
            break;
        }
        ++idx;
    }

    core::Print outPrint{};
    if (printIndex >= 0)
    {
        outPrint = existingData[printIndex].asPrint();
    }

    if (isSpecified(inPageData.newPage))
    {
        outPrint.setNewPage(inPageData.newPage == api::Bool::yes ? core::YesNo::yes() : core::YesNo::no());
    }

    if (inPageData.pageLayoutData.isUsed())
    {
        // createPageLayout is static in LayoutFunctions.cpp — replicate inline
        const auto &inPageLayout = inPageData.pageLayoutData;
        auto outLayoutGroup = outPrint.layout();
        // We need to build a PageLayout — defer to addPageLayout helper via a
        // temporary ScoreHeaderGroup, but that's complex. Instead, build inline.
        // The LayoutFunctions.cpp createPageLayout is static, so we inline it here.
        // The logic mirrors the function in LayoutFunctions.cpp.
        core::PageLayout outPageLayout{};

        if (inPageLayout.size)
        {
            core::PageLayoutGroup group;
            group.setPageHeight(core::Tenths{core::Decimal{static_cast<double>(inPageLayout.size->height)}});
            group.setPageWidth(core::Tenths{core::Decimal{static_cast<double>(inPageLayout.size->width)}});
            outPageLayout.setGroup(group);
        }

        // page margins
        const auto &inPageMargins = inPageLayout.margins;
        if (inPageMargins.isUsed())
        {
            const bool areEvenOddSame = inPageMargins.same();

            if (inPageMargins.odd)
            {
                core::PageMargins m;
                m.setType(areEvenOddSame ? core::MarginType::both() : core::MarginType::odd());
                core::AllMarginsGroup allMargins;
                core::LeftRightMarginsGroup lrm;
                lrm.setLeftMargin(core::Tenths{core::Decimal{static_cast<double>(inPageMargins.odd->left)}});
                lrm.setRightMargin(core::Tenths{core::Decimal{static_cast<double>(inPageMargins.odd->right)}});
                allMargins.setLeftRightMargins(lrm);
                allMargins.setTopMargin(core::Tenths{core::Decimal{static_cast<double>(inPageMargins.odd->top)}});
                allMargins.setBottomMargin(core::Tenths{core::Decimal{static_cast<double>(inPageMargins.odd->bottom)}});
                m.setAllMargins(allMargins);
                (void)outPageLayout.addPageMargins(std::move(m));
            }

            if (inPageMargins.even && !areEvenOddSame)
            {
                core::PageMargins m;
                m.setType(core::MarginType::even());
                core::AllMarginsGroup allMargins;
                core::LeftRightMarginsGroup lrm;
                lrm.setLeftMargin(core::Tenths{core::Decimal{static_cast<double>(inPageMargins.even->left)}});
                lrm.setRightMargin(core::Tenths{core::Decimal{static_cast<double>(inPageMargins.even->right)}});
                allMargins.setLeftRightMargins(lrm);
                allMargins.setTopMargin(core::Tenths{core::Decimal{static_cast<double>(inPageMargins.even->top)}});
                allMargins.setBottomMargin(
                    core::Tenths{core::Decimal{static_cast<double>(inPageMargins.even->bottom)}});
                m.setAllMargins(allMargins);
                (void)outPageLayout.addPageMargins(std::move(m));
            }
        }

        outLayoutGroup.setPageLayout(outPageLayout);
        outPrint.setLayout(outLayoutGroup);
    }

    if (inPageData.pageNumber)
    {
        outPrint.setPageNumber(*inPageData.pageNumber);
    }

    if (printIndex >= 0)
    {
        // Replace the existing print entry. We need to rebuild musicData.
        std::vector<core::MusicDataChoice> newData;
        newData.reserve(existingData.size());
        int i = 0;
        for (const auto &mdc : existingData)
        {
            if (i == printIndex)
            {
                newData.push_back(core::MusicDataChoice::print(outPrint));
            }
            else
            {
                newData.push_back(mdc);
            }
            ++i;
        }
        myOutMeasure.setMusicData(std::move(newData));
    }
    else
    {
        myOutMeasure.addMusicData(core::MusicDataChoice::print(outPrint));
    }
}

void MeasureWriter::writeStaffLayouts()
{
    const auto &staves = myMeasureData.staves;
    const auto hasStaffDistance = [](const api::StaffData &staff) { return staff.staffDistance.has_value(); };
    if (std::none_of(staves.cbegin(), staves.cend(), hasStaffDistance))
    {
        return;
    }

    // Same find-or-create <print> merge pattern as writePageInfo(): the staff layout shares the
    // <print> element with any system or page layout already written for this measure.
    const auto existingData = myOutMeasure.musicData();
    int printIndex = -1;
    int idx = 0;
    for (const auto &mdc : existingData)
    {
        if (mdc.isPrint())
        {
            printIndex = idx;
            break;
        }
        ++idx;
    }

    core::Print outPrint{};
    if (printIndex >= 0)
    {
        outPrint = existingData[printIndex].asPrint();
    }

    auto outLayoutGroup = outPrint.layout();
    for (size_t staffIndex = 0; staffIndex < staves.size(); ++staffIndex)
    {
        const auto &staffDistance = staves[staffIndex].staffDistance;
        if (!staffDistance.has_value())
        {
            continue;
        }

        core::StaffLayout outStaffLayout{};
        outStaffLayout.setNumber(core::StaffNumber{static_cast<int>(staffIndex) + 1});
        outStaffLayout.setStaffDistance(core::Tenths{core::Decimal{*staffDistance}});
        outLayoutGroup.addStaffLayout(std::move(outStaffLayout));
    }
    outPrint.setLayout(std::move(outLayoutGroup));

    if (printIndex >= 0)
    {
        std::vector<core::MusicDataChoice> newData;
        newData.reserve(existingData.size());
        int i = 0;
        for (const auto &mdc : existingData)
        {
            newData.push_back(i == printIndex ? core::MusicDataChoice::print(outPrint) : mdc);
            ++i;
        }
        myOutMeasure.setMusicData(std::move(newData));
    }
    else
    {
        myOutMeasure.addMusicData(core::MusicDataChoice::print(outPrint));
    }
}

void MeasureWriter::writeMeasureNumbering()
{
    // Same find-or-create <print> merge pattern as writePageInfo(): measure-numbering shares
    // the <print> element with any system/page layout already written for this measure.
    const auto existingData = myOutMeasure.musicData();
    int printIndex = -1;
    int idx = 0;
    for (const auto &mdc : existingData)
    {
        if (mdc.isPrint())
        {
            printIndex = idx;
            break;
        }
        ++idx;
    }

    core::Print outPrint{};
    if (printIndex >= 0)
    {
        outPrint = existingData[printIndex].asPrint();
    }

    core::MeasureNumbering outMeasureNumbering{};
    outMeasureNumbering.setValue(myConverter.convertMeasureNumbering(myMeasureData.measureNumbering));

    if (myMeasureData.measureNumberingMultipleRestAlways != api::Bool::unspecified)
    {
        outMeasureNumbering.setMultipleRestAlways(
            myConverter.convert(myMeasureData.measureNumberingMultipleRestAlways));
    }

    if (myMeasureData.measureNumberingMultipleRestRange != api::Bool::unspecified)
    {
        outMeasureNumbering.setMultipleRestRange(myConverter.convert(myMeasureData.measureNumberingMultipleRestRange));
    }

    if (myMeasureData.measureNumberingSystemRelation != api::SystemRelation::unspecified)
    {
        outMeasureNumbering.setSystem(myConverter.convertSystemRelation(myMeasureData.measureNumberingSystemRelation));
    }

    if (myMeasureData.measureNumberingStaffIndex.has_value())
    {
        // the api index is zero-based; core staff numbers are one-based.
        const core::StaffNumber staffNumber{*myMeasureData.measureNumberingStaffIndex + 1};
        reportAdjusted(myScoreWriter.getDiagnostics(), measureOnlyLocation(myHistory.getCursor()),
                       "measure-numbering staff", *myMeasureData.measureNumberingStaffIndex + 1, staffNumber.value());
        outMeasureNumbering.setStaff(staffNumber);
    }

    outPrint.setMeasureNumbering(std::move(outMeasureNumbering));

    if (printIndex >= 0)
    {
        std::vector<core::MusicDataChoice> newData;
        newData.reserve(existingData.size());
        int i = 0;
        for (const auto &mdc : existingData)
        {
            newData.push_back(i == printIndex ? core::MusicDataChoice::print(outPrint) : mdc);
            ++i;
        }
        myOutMeasure.setMusicData(std::move(newData));
    }
    else
    {
        myOutMeasure.addMusicData(core::MusicDataChoice::print(outPrint));
    }
}

void MeasureWriter::writePartNameDisplays()
{
    // Same find-or-create <print> merge pattern as writeMeasureNumbering().
    const auto existingData = myOutMeasure.musicData();
    int printIndex = -1;
    int idx = 0;
    for (const auto &mdc : existingData)
    {
        if (mdc.isPrint())
        {
            printIndex = idx;
            break;
        }
        ++idx;
    }

    core::Print outPrint{};
    if (printIndex >= 0)
    {
        outPrint = existingData[printIndex].asPrint();
    }

    if (myMeasureData.partNameDisplay.has_value())
    {
        outPrint.setPartNameDisplay(makeNameDisplay(*myMeasureData.partNameDisplay, myScoreWriter.getDiagnostics(),
                                                    measureOnlyLocation(myHistory.getCursor())));
    }

    if (myMeasureData.partAbbreviationDisplay.has_value())
    {
        outPrint.setPartAbbreviationDisplay(makeNameDisplay(*myMeasureData.partAbbreviationDisplay,
                                                            myScoreWriter.getDiagnostics(),
                                                            measureOnlyLocation(myHistory.getCursor())));
    }

    if (printIndex >= 0)
    {
        std::vector<core::MusicDataChoice> newData;
        newData.reserve(existingData.size());
        int i = 0;
        for (const auto &mdc : existingData)
        {
            newData.push_back(i == printIndex ? core::MusicDataChoice::print(outPrint) : mdc);
            ++i;
        }
        myOutMeasure.setMusicData(std::move(newData));
    }
    else
    {
        myOutMeasure.addMusicData(core::MusicDataChoice::print(outPrint));
    }
}

void MeasureWriter::writeStaves()
{
    myHistory.resetCursorFofStaffIterations();
    myPreviousCursor = myHistory.getCursor();
    for (const auto &staff : myMeasureData.staves)
    {
        writeVoices(staff);
        myHistory.nextStaff();
    }
}

void MeasureWriter::writeVoices(const api::StaffData &inStaff)
{
    const int numVoices = static_cast<int>(inStaff.voices.size());
    const int staffIndex = myHistory.getCursor().staffIndex;

    // The staff's clef and staff-details changes, in tick order, and which of them are written. A
    // change is written at a note start or in a gap of the first pass that reaches its tick, so a
    // change held under notes does not hold back a later one; the reader puts them in tick order
    // again. A change at tick 0 was written with the measure-start attributes.
    const auto &changes = myStaffAttributesChanges.at(static_cast<std::size_t>(staffIndex));
    std::vector<bool> isChangeWritten(changes.size(), false);
    if (!changes.empty() && changes.front().tickTimePosition == 0)
    {
        isChangeWritten.front() = true;
    }
    auto staffKeyIter = inStaff.keys.cbegin();
    auto staffKeyEnd = inStaff.keys.cend();
    auto directionIter = inStaff.directions.cbegin();
    auto directionEnd = inStaff.directions.cend();

    // The <voice> texts written on this staff since the last <backup>, and the number of backups when
    // that started.
    std::set<std::string> voiceTextsSinceBackup;
    int backupCountForVoiceTexts = myBackupCount;
    const auto forgetVoiceTextsBeforeBackup = [&]() {
        if (backupCountForVoiceTexts != myBackupCount)
        {
            voiceTextsSinceBackup.clear();
            backupCountForVoiceTexts = myBackupCount;
        }
    };

    // Set when the staff's next direction waits for a later pass; see isNextDirectionForLaterPass.
    bool isDirectionWaiting = false;
    const auto passes = makeVoicePasses(inStaff);
    for (auto passIter = passes.cbegin(); passIter != passes.cend(); ++passIter)
    {
        const auto &pass = *passIter;
        forgetVoiceTextsBeforeBackup();
        const bool isVoiceTextRepeated =
            std::any_of(pass.voices.cbegin(), pass.voices.cend(), [&](const VoicePassVoiceIter &voice) {
                return voiceTextsSinceBackup.count(voicePassVoiceText(voice)) > 0;
            });

        if (isVoiceTextRepeated)
        {
            backupForRepeatedVoiceName(pass.notes(), directionIter, directionEnd);
        }

        bool isFirstNote = true;
        int currentChordTickPosition = -1;
        int previousChordTickPosition = -2;
        bool previousChordNoteWasGrace = false;
        myHistory.setVoiceIndex(pass.voices.front()->first);
        const auto &notes = pass.notes();
        auto noteIter = notes.cbegin();
        auto noteEnd = notes.cend();

        // A waiting direction comes after this pass's first note, so there is nothing to write before
        // it. Here writeDirections would measure from where the previous pass ended, not from this
        // pass's first note, and could write the waiting direction too soon.
        if (directionIter != directionEnd && !isDirectionWaiting)
        {
            backupToLeadingDirection(directionIter, directionEnd, noteIter, noteEnd);
            writeDirections(directionIter, directionEnd, noteIter, std::cbegin(notes), noteEnd);
        }

        for (; noteIter != noteEnd; ++noteIter)
        {
            bool isStartOfChord = false;
            const auto &written = pass.written.at(static_cast<size_t>(noteIter - notes.cbegin()));
            const auto &voice = *written.voice;
            const auto &apiNote = *written.note;

            if (voice.first != myHistory.getCursor().voiceIndex)
            {
                myHistory.setVoiceIndex(voice.first);
            }

            myHistory.setChord(noteIter->isChord);

            // Middle barlines are checked before this note's <backup> or <forward>, so that one at the
            // end of a voice stays ahead of the <backup> into the next voice, and again after it, for
            // one that follows a <forward>.
            writeMidMeasureBarlines();

            // A change in the gap before this note, where no note of the pass sounds, is written at
            // its tick: a <forward> to the change, then the note's own <forward> covers the rest. A
            // <forward> does not split a voice.
            if (apiNote.tickTimePosition >= 0)
            {
                for (std::size_t changeIndex = 0; changeIndex < changes.size(); ++changeIndex)
                {
                    const int tick = changes.at(changeIndex).tickTimePosition;
                    if (isChangeWritten.at(changeIndex) || tick < cursor().tickTimePosition ||
                        tick >= apiNote.tickTimePosition)
                    {
                        continue;
                    }
                    myPropertiesWriter->flushBuffer();
                    moveForwardTo(tick);
                    writeStaffAttributesChange(changes.at(changeIndex), staffIndex);
                    myPropertiesWriter->flushBuffer();
                    isChangeWritten.at(changeIndex) = true;
                }
            }

            writeForwardOrBackupIfNeeded(apiNote);
            writeMidMeasureBarlines();

            if (noteIter->isChord)
            {
                currentChordTickPosition = myHistory.getCursor().tickTimePosition;
                if (isFirstNote)
                {
                    isStartOfChord = true;
                }
                else if (currentChordTickPosition != previousChordTickPosition)
                {
                    isStartOfChord = true;
                }
                else if (noteIter->isGrace != previousChordNoteWasGrace)
                {
                    // Grace notes occupy no ticks, so a grace-note chord and the chord it
                    // ornaments share a tick position; the grace/non-grace transition is the
                    // chord boundary.
                    isStartOfChord = true;
                }

                previousChordTickPosition = currentChordTickPosition;
                previousChordNoteWasGrace = noteIter->isGrace;
            }

            if (myMeasureKeysIter != myMeasureKeysEnd)
            {
                if (myMeasureKeysIter->tickTimePosition <= myHistory.getCursor().tickTimePosition)
                {
                    reportMidMeasureKeyStaff();
                    myPropertiesWriter->writeKey(api::INDEX_UNSPECIFIED, *myMeasureKeysIter);
                    ++myMeasureKeysIter;
                }
            }

            while (myMeasureTransposeIter != myMeasureTransposeEnd &&
                   myMeasureTransposeIter->tickTimePosition <= myHistory.getCursor().tickTimePosition)
            {
                myPropertiesWriter->writeTranspose(myMeasureTransposeIter->staffIndex, *myMeasureTransposeIter);
                ++myMeasureTransposeIter;
            }

            while (myMeasureForPartIter != myMeasureForPartEnd &&
                   myMeasureForPartIter->tickTimePosition <= myHistory.getCursor().tickTimePosition)
            {
                myPropertiesWriter->writeForPart(*myMeasureForPartIter);
                ++myMeasureForPartIter;
            }

            // A change at this note's start goes before the note. Chord members and grace notes share
            // the tick, so it goes before the first of them.
            for (std::size_t changeIndex = 0; changeIndex < changes.size(); ++changeIndex)
            {
                if (!isChangeWritten.at(changeIndex) &&
                    changes.at(changeIndex).tickTimePosition == cursor().tickTimePosition)
                {
                    writeStaffAttributesChange(changes.at(changeIndex), staffIndex);
                    isChangeWritten.at(changeIndex) = true;
                }
            }

            writeMeasureStyles(myHistory.getCursor().tickTimePosition);

            for (; staffKeyIter != staffKeyEnd &&
                   staffKeyIter->tickTimePosition <= myHistory.getCursor().tickTimePosition;
                 ++staffKeyIter)
            {
                myPropertiesWriter->writeKey(myHistory.getCursor().staffIndex, *staffKeyIter);
            }

            myPropertiesWriter->flushBuffer();
            writeDirections(directionIter, directionEnd, noteIter, std::cbegin(notes), noteEnd);

            forgetVoiceTextsBeforeBackup();
            voiceTextsSinceBackup.insert(voicePassVoiceText(written.voice));

            NoteWriter writer{
                apiNote,   myHistory.getCursor(), myScoreWriter, myPreviousCursor.isChordActive, voice.second.notes,
                numVoices, voice.second.label};
            myOutMeasure.addMusicData(core::MusicDataChoice::note(writer.getNote(isStartOfChord)));
            myHistory.log("addNote cursorTime " + std::to_string(myHistory.getCursor().tickTimePosition) +
                          ", noteTime " + std::to_string(apiNote.tickTimePosition));
            advanceCursorIfNeeded(apiNote, noteIter, noteEnd);
            myPreviousCursor = myHistory.getCursor();
            isFirstNote = false;

        } // foreach note

        isDirectionWaiting =
            isNextDirectionForLaterPass(directionIter, directionEnd, std::next(passIter), passes.cend());
        if (!isDirectionWaiting)
        {
            writeDirections(directionIter, directionEnd, std::cend(notes), std::cbegin(notes), std::cend(notes));
        }

    } // foreach pass

    std::vector<api::NoteData> fakeEmptyNoteVector;
    const auto iterBegin = std::cbegin(fakeEmptyNoteVector);
    const auto iterEnd = std::cend(fakeEmptyNoteVector);
    writeDirections(directionIter, directionEnd, iterEnd, iterBegin, iterEnd);

    bool areMeasureKeysRemaining = myMeasureKeysIter != myMeasureKeysEnd;
    bool areStaffKeysRemaining = staffKeyIter != staffKeyEnd;
    bool areMeasureTransposesRemaining = myMeasureTransposeIter != myMeasureTransposeEnd;
    bool areMeasureForPartsRemaining = myMeasureForPartIter != myMeasureForPartEnd;
    bool areMeasureStylesRemaining = myMeasureStyleIter != myMeasureStyleWrites.cend() &&
                                     myMeasureStyleIter->staffIndex == myHistory.getCursor().staffIndex;

    if (areMeasureKeysRemaining || areStaffKeysRemaining || areMeasureTransposesRemaining ||
        areMeasureForPartsRemaining || areMeasureStylesRemaining)
    {
        if (myMeasureKeysIter != myMeasureKeysEnd)
        {
            if (myMeasureKeysIter->tickTimePosition)
            {
                reportMidMeasureKeyStaff();
                myPropertiesWriter->writeKey(api::INDEX_UNSPECIFIED, *myMeasureKeysIter);
                ++myMeasureKeysIter;
            }
        }

        for (; staffKeyIter != staffKeyEnd; ++staffKeyIter)
        {
            myPropertiesWriter->writeKey(myHistory.getCursor().staffIndex, *staffKeyIter);
        }

        for (; myMeasureTransposeIter != myMeasureTransposeEnd; ++myMeasureTransposeIter)
        {
            myPropertiesWriter->writeTranspose(myMeasureTransposeIter->staffIndex, *myMeasureTransposeIter);
        }

        for (; myMeasureForPartIter != myMeasureForPartEnd; ++myMeasureForPartIter)
        {
            myPropertiesWriter->writeForPart(*myMeasureForPartIter);
        }

        writeMeasureStyles(std::numeric_limits<int>::max());
    }

    // The tail: changes that no pass could write at a note start or in a gap, because a note of
    // every pass holds through their ticks. They are written after the staff's last note, with a
    // <backup> or <forward> to each tick. A <backup> here does not split a voice, because no note of
    // the staff follows it. The first one shares the pending <attributes> when it is at the write
    // position.
    for (std::size_t changeIndex = 0; changeIndex < changes.size(); ++changeIndex)
    {
        if (isChangeWritten.at(changeIndex))
        {
            continue;
        }
        const int tick = changes.at(changeIndex).tickTimePosition;
        if (tick != cursor().tickTimePosition)
        {
            writeMidMeasureBarlines();
            myPropertiesWriter->flushBuffer();
            if (tick < cursor().tickTimePosition)
            {
                backup(cursor().tickTimePosition - tick);
            }
            else
            {
                moveForwardTo(tick);
            }
        }
        writeStaffAttributesChange(changes.at(changeIndex), staffIndex);
    }
    myPropertiesWriter->flushBuffer();

} // func writeVoices

void MeasureWriter::writeForwardOrBackupIfNeeded(const api::NoteData &currentNote)
{
    myPropertiesWriter->flushBuffer();

    if (currentNote.tickTimePosition < 0)
    {
        return;
    }

    const int timeDifference = currentNote.tickTimePosition - myHistory.getCursor().tickTimePosition;
    if (timeDifference < 0)
    {
        backup(-1 * timeDifference);
    }
    else if (timeDifference > 0)
    {
        forward(timeDifference);
    }
}

void MeasureWriter::backup(const int inTicks)
{
    // ensure we don't go below zero

    const auto currentTime = myHistory.getCursor().tickTimePosition;
    MX_ASSERT(currentTime >= 0);
    const auto proposedNewTime = currentTime - inTicks;
    int safeTickAmount = inTicks;

    if (proposedNewTime < 0)
    {
        safeTickAmount += proposedNewTime;
    }

    MX_ASSERT(safeTickAmount >= 0);

    if (safeTickAmount == 0)
    {
        return;
    }

    core::Backup b{};
    b.setDuration(core::PositiveDivisions{core::Decimal{static_cast<double>(safeTickAmount)}});
    myOutMeasure.addMusicData(core::MusicDataChoice::backup(b));
    myHistory.advanceTickTimePosition(-1 * safeTickAmount, "write backup");
    ++myBackupCount;
}

void MeasureWriter::forward(const int ticks)
{
    core::Forward f{};
    f.setDuration(core::PositiveDivisions{core::Decimal{static_cast<double>(ticks)}});
    myOutMeasure.addMusicData(core::MusicDataChoice::forward(f));
    myHistory.advanceTickTimePosition(ticks, "write forward");
}

bool MeasureWriter::isAdvanceNeeded(const api::NoteData &currentNote, const NoteIter &inIter, const NoteIter &inEnd)
{
    if (currentNote.isChord)
    {
        auto nextNoteIter = inIter + 1;
        if (nextNoteIter == inEnd)
        {
            return true;
        }
        else
        {
            const auto nextNoteTime = nextNoteIter->tickTimePosition;
            if (nextNoteTime != currentNote.tickTimePosition)
            {
                return true;
            }
            else
            {
                return false;
            }
        }
    }
    return true;
}

void MeasureWriter::advanceCursorIfNeeded(const api::NoteData &currentNote, const NoteIter &inIter,
                                          const NoteIter &inEnd)
{
    if (isAdvanceNeeded(currentNote, inIter, inEnd))
    {
        const auto curTime = std::max(myHistory.getCursor().tickTimePosition, 0);
        // a grace note carries no <duration> on the wire, so it must not advance the
        // cursor even if the api struct's durationTimeTicks was left at its default (#312)
        const auto duration = currentNote.isGrace ? 0 : std::max(currentNote.durationData.durationTimeTicks, 0);
        const auto newTime = curTime + duration;
        myHistory.setTime(newTime, "advance cursor");
        myPreviousCursor = myHistory.getCursor();
    }
    else
    {
        myHistory.log("no advance");
    }
}

void MeasureWriter::backupForRepeatedVoiceName(const std::vector<api::NoteData> &inNotes, const dIter &directionIter,
                                               const dIter &directionEnd)
{
    // A reader puts the notes of a staff that have one <voice> text into one voice unless a <backup>
    // lies between them. A pass that starts where the stream already is, or later, would follow the
    // voice of the same name without one, and the two voices would read back as one. So the pass
    // backs up to the start of the measure and moves forward again to its first note, or to a
    // direction that comes before it. A direction that waits for a later pass (see
    // isNextDirectionForLaterPass) always comes after that pass's first note, so it does not change
    // where the pass starts.
    if (inNotes.empty() || inNotes.front().tickTimePosition < 0)
    {
        return;
    }

    int target = inNotes.front().tickTimePosition;
    if (directionIter != directionEnd)
    {
        target = std::min(target, std::max(0, directionIter->tickTimePosition));
    }

    // a pass that starts earlier than the stream backs up to its start anyway
    if (target < cursor().tickTimePosition)
    {
        return;
    }

    if (cursor().tickTimePosition == 0)
    {
        // The voice of the same name takes up no time, for example when it holds only grace notes, so
        // there is nothing to back up over.
        myScoreWriter.getDiagnostics().report(
            api::Severity::warning, api::DiagnosticCode::droppedData, cursorLocation(cursor()),
            "a voice shares its <voice> text with another voice of the staff that takes up no time, so "
            "the two are written as one voice");
        return;
    }

    // A middle barline at the end of the previous pass stays ahead of this <backup>.
    writeMidMeasureBarlines();
    myPropertiesWriter->flushBuffer();
    backup(cursor().tickTimePosition);

    if (target > 0)
    {
        forward(target);
    }
}

void MeasureWriter::backupToLeadingDirection(const dIter &directionIter, const dIter &directionEnd,
                                             const NoteIter &firstNote, const NoteIter &notesEnd)
{
    // A staff starts writing where the previous staff ended. When the staff's first direction comes
    // no later than its first note, the <backup> into the staff goes to the direction, so that the
    // direction follows the <backup> as it does in a MusicXML file. Without this, DirectionWriter
    // would write the direction where the previous staff ended and add an <offset> to reach its tick.
    //
    // A direction later than the first note is left to the note loop, which backs up to the note
    // first. A direction exactly where the previous staff ended is written there, ahead of the
    // <backup>, since it may just as well belong to the end of that staff.
    if (directionIter == directionEnd || firstNote == notesEnd || firstNote->tickTimePosition < 0)
    {
        return;
    }

    const int directionTick = std::max(0, directionIter->tickTimePosition);
    const int gap = cursor().tickTimePosition - directionTick;
    if (gap <= 0 || directionTick > firstNote->tickTimePosition)
    {
        return;
    }

    // A middle barline at the end of the previous staff stays ahead of this <backup>.
    writeMidMeasureBarlines();
    myPropertiesWriter->flushBuffer();
    backup(gap);
}

bool MeasureWriter::isNextDirectionForLaterPass(const dIter &directionIter, const dIter &directionEnd,
                                                VoicePassIter inLaterPass, VoicePassIter inPassesEnd) const
{
    // At the end of a pass, the staff's directions that are still to be written usually come at or
    // after the write position. If the next one is later, it can be written here only after a <forward>,
    // or with an <offset> that reaches its tick. A later voice whose notes end exactly at the
    // direction's tick reaches it with neither, so the direction, and the ones after it, wait for
    // that voice. Many exporters lay a measure out this way.
    //
    // The first later pass with a note that gets as far as the direction would write it, so it is
    // the only candidate. No note of it may go past the direction's tick, or the pass would write the
    // direction before that note, away from its tick, and its last note must end at the tick. A pass
    // whose notes all end before the direction does not write it, and asks the same question at its
    // own end.
    //
    // A middle barline between here and the direction is written at its own tick by the <forward>
    // that reaches the direction here. If the direction waited, the barline would be written later,
    // at the wrong tick.
    if (directionIter == directionEnd)
    {
        return false;
    }

    const int directionTick = directionIter->tickTimePosition;
    if (directionTick <= cursor().tickTimePosition)
    {
        return false;
    }

    const int cursorTick = cursor().tickTimePosition;
    const bool isBarlineOnTheWay = std::any_of(myBarlinesIter, myBarlinesEnd, [&](const api::BarlineData &inBarline) {
        return inBarline.location == api::HorizontalAlignment::center && inBarline.tickTimePosition > cursorTick &&
               inBarline.tickTimePosition <= directionTick;
    });
    if (isBarlineOnTheWay)
    {
        return false;
    }

    const auto noteEnd = [](const api::NoteData &inNote) {
        const int ticks = inNote.isGrace ? 0 : std::max(inNote.durationData.durationTimeTicks, 0);
        return inNote.tickTimePosition + ticks;
    };

    for (; inLaterPass != inPassesEnd; ++inLaterPass)
    {
        const auto &notes = inLaterPass->notes();
        const bool isNegativeTick = std::any_of(
            notes.cbegin(), notes.cend(), [](const api::NoteData &inNote) { return inNote.tickTimePosition < 0; });
        if (notes.empty() || isNegativeTick)
        {
            return false;
        }

        const bool isBeforeDirection = std::all_of(
            notes.cbegin(), notes.cend(), [&](const api::NoteData &inNote) { return noteEnd(inNote) < directionTick; });
        if (isBeforeDirection)
        {
            continue;
        }

        const bool isNotPastDirection = std::all_of(notes.cbegin(), notes.cend(), [&](const api::NoteData &inNote) {
            return noteEnd(inNote) <= directionTick;
        });
        return isNotPastDirection && noteEnd(notes.back()) == directionTick &&
               notes.front().tickTimePosition < directionTick;
    }

    return false;
}

void MeasureWriter::writeDirections(dIter &directionIter, const dIter &directionEnd, const NoteIter &inNoteIter,
                                    const NoteIter &inNotesBegin, const NoteIter &inNotesEnd)
{
    if (directionIter == directionEnd)
    {
        return;
    }

    const bool isNotesEnd = inNoteIter == inNotesEnd;
    const std::optional<int> nextNoteTick =
        isNotesEnd ? std::nullopt : std::optional<int>{inNoteIter->tickTimePosition};
    const bool isLastNote = isNotesEnd || (inNoteIter + 1 == inNotesEnd);
    const bool isFirstNote = !isLastNote && !isNotesEnd && (inNoteIter == inNotesBegin);
    const bool isOnlyNote = inNoteIter == inNotesBegin && isLastNote;
    const auto previousNote = (isFirstNote || isOnlyNote) ? inNotesEnd : (inNoteIter - 1);
    const auto nextNote = (isLastNote || isNotesEnd) ? inNotesEnd : (inNoteIter + 1);
    const bool isTickTimeSameAsPreviousNote = (isFirstNote || isOnlyNote || isNotesEnd)
                                                  ? false
                                                  : (inNoteIter->tickTimePosition == previousNote->tickTimePosition);
    const bool isIndependentNote = !isTickTimeSameAsPreviousNote;

    if (isFirstNote)
    {
        for (; directionIter != directionEnd &&
               directionIter->tickTimePosition <= std::max(0, inNoteIter->tickTimePosition);
             ++directionIter)
        {
            writeDirection(*directionIter, nextNoteTick);
        }

        return;
    }
    else if (isNotesEnd)
    {
        for (; directionIter != directionEnd; ++directionIter)
        {
            writeDirection(*directionIter, nextNoteTick);
        }

        return;
    }
    else
    {
        const bool isLastNoteOfChord =
            !isNotesEnd && !isLastNote &&
            (inNoteIter->isChord && inNoteIter->tickTimePosition != nextNote->tickTimePosition);
        const bool isChord = !isNotesEnd && inNoteIter->isChord;

        if (isChord && !isLastNoteOfChord && !isIndependentNote)
        {
            myHistory.log("note writing any directions because we are in the midst of a chord");
            return;
        }

        const int currentNoteEndTime =
            myHistory.getCursor().tickTimePosition + std::max(0, inNoteIter->durationData.durationTimeTicks);

        for (; directionIter != directionEnd && directionIter->tickTimePosition < currentNoteEndTime; ++directionIter)
        {
            writeDirection(*directionIter, nextNoteTick);
        }

        return;
    }
}

void MeasureWriter::moveToDirection(const api::DirectionData &inDirectionData, std::optional<int> inNextNoteTick)
{
    // A direction with its own <offset> is placed by the write position alone: the <offset> only
    // nudges where it is drawn. So the write position must stand at the direction's tick, or a reader
    // would place the direction wherever the previous note or staff happened to end. A direction
    // without an <offset> is left where it is; DirectionWriter reaches its tick with an <offset>
    // that carries sound.
    //
    // The move must not split a voice. A <forward> may go up to the voice's next note, whose own
    // <forward> covers the rest of the gap. A <backup> is only written when no note of the voice
    // follows, because a reader starts a new voice at every <backup>.
    if (!inDirectionData.offset.has_value())
    {
        return;
    }

    if (inNextNoteTick.has_value() && *inNextNoteTick < 0)
    {
        return;
    }

    const int directionTick = std::max(0, inDirectionData.tickTimePosition);
    const int gap = directionTick - cursor().tickTimePosition;
    const bool isForward = gap > 0 && (!inNextNoteTick.has_value() || directionTick <= *inNextNoteTick);
    const bool isBackup = gap < 0 && !inNextNoteTick.has_value();
    if (!isForward && !isBackup)
    {
        return;
    }

    // A middle barline the write position has already reached goes ahead of the move.
    writeMidMeasureBarlines();
    if (myPropertiesWriter)
    {
        myPropertiesWriter->flushBuffer();
    }

    if (isBackup)
    {
        backup(-gap);
        return;
    }

    moveForwardTo(directionTick);
}

void MeasureWriter::moveForwardTo(int inTick)
{
    // A middle barline on the way stops the <forward>, so that it is read back at its own tick and
    // not at inTick.
    while (myBarlinesIter != myBarlinesEnd && myBarlinesIter->location == api::HorizontalAlignment::center &&
           myBarlinesIter->tickTimePosition <= inTick)
    {
        const int step = myBarlinesIter->tickTimePosition - cursor().tickTimePosition;
        if (step > 0)
        {
            forward(step);
        }

        writeBarline(*myBarlinesIter);
        ++myBarlinesIter;
    }

    const int rest = inTick - cursor().tickTimePosition;
    if (rest > 0)
    {
        forward(rest);
    }
}

void MeasureWriter::writeDirection(const api::DirectionData &inDirectionData, std::optional<int> inNextNoteTick)
{
    moveToDirection(inDirectionData, inNextNoteTick);

    if (myPropertiesWriter)
    {
        myPropertiesWriter->flushBuffer();
    }

    DirectionWriter directionWriter{inDirectionData, myHistory.getCursor(), myScoreWriter.getSpannerResolver(),
                                    myScoreWriter.getDiagnostics()};
    auto mdcSet = directionWriter.getDirectionLikeThings();
    for (const auto &mdc : mdcSet)
    {
        myOutMeasure.addMusicData(mdc);
    }
    myHistory.log("addDirection cursorTime " + std::to_string(myHistory.getCursor().tickTimePosition) +
                  ", directionTime " + std::to_string(inDirectionData.tickTimePosition));
}

void MeasureWriter::writeBarlines(int tickTimePosition)
{
    for (; myBarlinesIter != myBarlinesEnd && myBarlinesIter->tickTimePosition <= tickTimePosition; ++myBarlinesIter)
    {
        writeBarline(*myBarlinesIter);
    }
}

void MeasureWriter::writeMidMeasureBarlines()
{
    while (myBarlinesIter != myBarlinesEnd && myBarlinesIter->location == api::HorizontalAlignment::center &&
           myBarlinesIter->tickTimePosition <= cursor().tickTimePosition)
    {
        writeBarline(*myBarlinesIter);
        ++myBarlinesIter;
    }
}

void MeasureWriter::writeBarline(const api::BarlineData &barline)
{
    core::Barline barlineElement{};

    if (barline.barlineType != api::BarlineType::unspecified && barline.barlineType != api::BarlineType::unsupported)
    {
        core::BarStyleColor bsc{};
        bsc.setValue(myConverter.convert(barline.barlineType));
        barlineElement.setBarStyle(bsc);
    }

    if (barline.ending.has_value())
    {
        const auto &endingData = *barline.ending;
        core::Ending ending{};
        ending.setType(myConverter.convert(endingData.type));

        // number is a required attribute; an empty list serializes as number="", which is
        // MusicXML's blank ending.
        for (const int number : endingData.numbers)
        {
            reportAdjusted(myScoreWriter.getDiagnostics(), measureOnlyLocation(myHistory.getCursor()), "ending number",
                           number, std::max(number, 1));
        }
        ending.setNumber(core::EndingNumber{endingData.numbers});

        // The text is written only when the author supplied one. Left empty, the ending
        // displays its numbers.
        if (!endingData.text.empty())
        {
            ending.setValue(endingData.text);
        }

        // <ending> has the position attributes but not placement, halign or valign, so
        // setAttributesFromPositionData skips those members. Say so rather than drop them quietly.
        setAttributesFromPositionData(endingData.positionData, ending);
        if (endingData.positionData.placement != api::Placement::unspecified ||
            endingData.positionData.horizontalAlignment != api::HorizontalAlignment::unspecified ||
            endingData.positionData.verticalAlignment != api::VerticalAlignment::unspecified)
        {
            myScoreWriter.getDiagnostics().report(
                api::Severity::error, api::DiagnosticCode::droppedData, measureOnlyLocation(myHistory.getCursor()),
                "an ending's placement and alignment are not written; an ending has neither attribute");
        }

        if (endingData.endLength.has_value())
        {
            ending.setEndLength(core::Tenths{core::Decimal{*endingData.endLength}});
        }

        if (endingData.textX.has_value())
        {
            ending.setTextX(core::Tenths{core::Decimal{*endingData.textX}});
        }

        if (endingData.textY.has_value())
        {
            ending.setTextY(core::Tenths{core::Decimal{*endingData.textY}});
        }

        if (endingData.printObject != api::Bool::unspecified)
        {
            ending.setPrintObject(myConverter.convert(endingData.printObject));
        }

        barlineElement.setEnding(ending);
    }

    if (barline.location != api::HorizontalAlignment::unspecified)
    {
        barlineElement.setLocation(myConverter.convertBarlinePlacement(barline.location));
    }
    else if (barline.location == api::HorizontalAlignment::left || barline.tickTimePosition == 0)
    {
        barlineElement.setLocation(myConverter.convertBarlinePlacement(mx::api::HorizontalAlignment::left));
    }
    else
    {
        barlineElement.setLocation(myConverter.convertBarlinePlacement(mx::api::HorizontalAlignment::right));
    }

    if (barline.repeat)
    {
        core::Repeat repeatElement{};

        if (barline.repeatDirection != api::RepeatDirection::unspecified)
        {
            repeatElement.setDirection(myConverter.convert(barline.repeatDirection));
        }
        else if (barline.location == api::HorizontalAlignment::left || barline.tickTimePosition == 0)
        {
            repeatElement.setDirection(mx::core::BackwardForward::forward());
        }
        else
        {
            repeatElement.setDirection(mx::core::BackwardForward::backward());
        }

        if (barline.repeatTimes > 0)
        {
            repeatElement.setTimes(core::NonNegativeInteger{barline.repeatTimes});
        }

        if (barline.repeatAfterJump != api::Bool::unspecified)
        {
            repeatElement.setAfterJump(myConverter.convert(barline.repeatAfterJump));
        }

        if (barline.repeatWinged != api::RepeatWinged::unspecified)
        {
            repeatElement.setWinged(myConverter.convert(barline.repeatWinged));
        }

        barlineElement.setRepeat(repeatElement);
    }

    impl::setId(barline.id, barlineElement, myScoreWriter.getDiagnostics(), cursorLocation(myHistory.getCursor()));
    auto barlineEditorial = barlineElement.editorial();
    impl::setEditorial(barline.level, barline.footnote, barlineEditorial);
    barlineElement.setEditorial(std::move(barlineEditorial));
    myOutMeasure.addMusicData(core::MusicDataChoice::barline(barlineElement));
    myHistory.log("writeBarline");
}

void MeasureWriter::History::advanceTickTimePosition(int amount, std::string reason)
{
    HistoryRecord record;
    record.reason = std::move(reason);
    record.amount = amount;
    record.timeBefore = myCursor.tickTimePosition;
    record.cursorBefore = myCursor;
    myCursor.tickTimePosition += amount;
    record.cursorAfter = myCursor;
    record.timeAfter = myCursor.tickTimePosition;
    historyPush(record);
}
} // namespace impl
} // namespace mx
