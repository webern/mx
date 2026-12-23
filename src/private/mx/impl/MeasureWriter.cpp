// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/MeasureWriter.h"
#include "mx/core/Decimal.h"
#include "mx/core/generated/Backup.h"
#include "mx/core/generated/BackwardForward.h"
#include "mx/core/generated/BarStyleColor.h"
#include "mx/core/generated/Barline.h"
#include "mx/core/generated/EditorialGroup.h"
#include "mx/core/generated/Ending.h"
#include "mx/core/generated/EndingNumber.h"
#include "mx/core/generated/Forward.h"
#include "mx/core/generated/LayoutGroup.h"
#include "mx/core/generated/LeftRightMarginsGroup.h"
#include "mx/core/generated/MeasureNumbering.h"
#include "mx/core/generated/MeasureText.h"
#include "mx/core/generated/MusicDataChoice.h"
#include "mx/core/generated/NameDisplay.h"
#include "mx/core/generated/NonNegativeInteger.h"
#include "mx/core/generated/PageLayout.h"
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
#include "mx/impl/DirectionPlacement.h"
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
#include <cassert>
#include <iterator>
#include <limits>
#include <optional>
#include <set>
#include <string>

namespace mx
{
namespace impl
{
MeasureWriter::MeasureWriter(const api::MeasureData &inMeasureData, const api::MeasureData *inPreviousMeasureData,
                             const MeasureCursor &inCursor, const ScoreWriter &inScoreWriter)
    : myMeasureData{inMeasureData}, myPreviousMeasureData{inPreviousMeasureData}, myOutMeasure{},
      myPreviousCursor{inCursor}, myScoreWriter{inScoreWriter}, myPackContext{inScoreWriter.getPackContext()},
      myPropertiesWriter{nullptr}, myConverter{}, myBarlinesIter{inMeasureData.barlines.cbegin()},
      myBarlinesEnd{inMeasureData.barlines.cend()}, myMeasureKeysIter{inMeasureData.keys.cbegin()},
      myMeasureKeysEnd{inMeasureData.keys.cend()}, myMeasureTransposeIter{inMeasureData.transpositions.cbegin()},
      myMeasureTransposeEnd{inMeasureData.transpositions.cend()}, myMeasureForPartIter{inMeasureData.forParts.cbegin()},
      myMeasureForPartEnd{inMeasureData.forParts.cend()}, myCursorState{inCursor}, myMeasureStyleWrites{},
      myMeasureStyleIter{myMeasureStyleWrites.cend()}
{
}

core::PartwiseMeasure MeasureWriter::getPartwiseMeasure()
{
    myOutMeasure = core::PartwiseMeasure{myPackContext};
    myPropertiesWriter = std::unique_ptr<PropertiesWriter>{new PropertiesWriter{
        myOutMeasure, myPackContext, myScoreWriter.getDiagnostics(), measureOnlyLocation(myCursorState.getCursor())}};
    auto cursor = myCursorState.getCursor();
    cursor.reset();
    myCursorState = CursorState{cursor};
    myBarlinesIter = myMeasureData.barlines.cbegin();
    myBarlinesEnd = myMeasureData.barlines.cend();
    myIsBarlineWritten.assign(myMeasureData.barlines.size(), false);
    myMeasureKeysIter = myMeasureData.keys.cbegin();
    myMeasureTransposeIter = myMeasureData.transpositions.cbegin();
    myMeasureForPartIter = myMeasureData.forParts.cbegin();
    myMeasureStyleWrites = makeMeasureStyleWrites(
        myPreviousMeasureData, myMeasureData, myCursorState.getCursor().getNumStaves(), myScoreWriter.getDiagnostics(),
        measureOnlyLocation(myCursorState.getCursor()), myPackContext);
    myMeasureStyleIter = myMeasureStyleWrites.cbegin();

    const int endTick = measureEndTick(myMeasureData);
    myStaffAttributesChanges.clear();
    for (const auto &staff : myMeasureData.staves)
    {
        auto location = measureOnlyLocation(myCursorState.getCursor());
        location.staffIndex = static_cast<int>(myStaffAttributesChanges.size());
        myStaffAttributesChanges.push_back(
            makeStaffAttributesChanges(staff, endTick, myScoreWriter.getDiagnostics(), std::move(location)));
    }

    writeMeasureGlobals();
    writeStaves();

    for (; myMeasureKeysIter != myMeasureKeysEnd; ++myMeasureKeysIter)
    {
        auto location = measureOnlyLocation(myCursorState.getCursor());
        location.tickTimePosition = myMeasureKeysIter->tickTimePosition;
        myScoreWriter.getDiagnostics().report(api::Severity::error, api::DiagnosticCode::droppedData,
                                              std::move(location), "a key in the middle of the measure is not written");
    }
    myPropertiesWriter->flushBuffer();
    writeUnreachedMiddleBarlines();
    writeBarlines(api::TICK_TIME_INFINITY);
    myPropertiesWriter = nullptr;
    // Every call starts with a new myOutMeasure, so the finished one can be moved out.
    return std::move(myOutMeasure);
}

void MeasureWriter::reportMidMeasureKeyStaff() const
{
    if (myMeasureKeysIter->staffIndex >= 0)
    {
        auto location = measureOnlyLocation(myCursorState.getCursor());
        location.tickTimePosition = myMeasureKeysIter->tickTimePosition;
        myScoreWriter.getDiagnostics().report(api::Severity::warning, api::DiagnosticCode::valueAdjusted,
                                              std::move(location),
                                              "a key for staff " + std::to_string(myMeasureKeysIter->staffIndex + 1) +
                                                  " in the middle of the measure is written for all staves");
    }
}

void MeasureWriter::reportGraceNotePositionAdjustments(const api::StaffData &inStaff,
                                                       const std::vector<DirectionSlot> &inSlots) const
{
    for (std::size_t index = 0; index < inSlots.size(); ++index)
    {
        const auto adjustment = inSlots.at(index).adjustment;
        if (adjustment == GraceNotePositionAdjustment::none)
        {
            continue;
        }
        const auto &direction = inStaff.directions.at(index);
        auto location = measureLocation(myCursorState.getCursor());
        location.staffIndex = myCursorState.getCursor().staffIndex;
        location.tickTimePosition = direction.tickTimePosition;
        std::string message;
        switch (adjustment)
        {
        case GraceNotePositionAdjustment::clamped:
            message = "a direction's grace note position counts " +
                      std::to_string(direction.graceNotePosition->gracesBefore) +
                      " grace notes before it, more than its voice has or fewer than none; it is written at the "
                      "nearest place its voice has";
            break;
        case GraceNotePositionAdjustment::unmatched:
            message = "a direction's grace note position names a voice without grace notes at its tick; it is "
                      "written as if it did not have a grace note position";
            break;
        case GraceNotePositionAdjustment::spannerOrder:
            message = "a direction is written after its grace note position, because a direction before it in "
                      "the list starts or stops a spanner of the same kind and number and is written later";
            break;
        case GraceNotePositionAdjustment::none:
            break;
        }
        myScoreWriter.getDiagnostics().report(api::Severity::warning, api::DiagnosticCode::valueAdjusted,
                                              std::move(location), std::move(message));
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
        myOutMeasure.setNumber(std::to_string(myCursorState.getCursor().measureIndex + 1));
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

    impl::setId(myMeasureData.id, myOutMeasure, myScoreWriter.getDiagnostics(),
                cursorLocation(myCursorState.getCursor()));

    Converter converter;

    if (myMeasureData.implicit != api::Bool::unspecified)
    {
        myOutMeasure.setImplicit(converter.convert(myMeasureData.implicit));
    }

    writePrintLayout();

    if (myMeasureData.measureNumbering != api::MeasureNumbering::unspecified)
    {
        writeMeasureNumbering();
    }

    if (myMeasureData.partNameDisplay.has_value() || myMeasureData.partAbbreviationDisplay.has_value())
    {
        writePartNameDisplays();
    }

    if (myMeasureData.printId.has_value())
    {
        writePrintId();
    }

    // MusicXML puts the <print> first in a measure, then a left barline, then <attributes>. The
    // <print> was just added above and the <attributes> are buffered until later, so the left
    // barlines go here.
    writeBarlines(0);

    if (myCursorState.getCursor().isFirstMeasureInPart)
    {
        // A score with no time resolution (ticksPerQuarter <= 0: the source declared no
        // <divisions> and contains no durations) must not have one invented for it; writing
        // 0 here would be clamped to a bogus positive value by core::PositiveDivisions.
        if (myCursorState.getCursor().getGlobalTicksPerQuarter() > 0)
        {
            myPropertiesWriter->writeDivisions(myCursorState.getCursor().getGlobalTicksPerQuarter());
        }

        // <staves> is needed only when the part has more than one staff. Use the cursor's
        // part-wide staff count here, not this measure's own staff count: PartReader gives every
        // measure of the part the same (maximum) staff count on read, so the very first measure
        // must declare that same maximum even when its own staff count is lower (issue #442).
        // PartData::writeSingleStaffCount adds the redundant <staves>1</staves> back for a source
        // that spelled it out.
        const bool isStaffCountRequested =
            myScoreWriter.getPart(myCursorState.getCursor().partIndex).writeSingleStaffCount;
        if (myCursorState.getCursor().getNumStaves() > 1 || isStaffCountRequested)
        {
            myPropertiesWriter->writeNumStaves(myCursorState.getCursor().getNumStaves());
        }
    }

    if (myMeasureData.partSymbol.has_value())
    {
        myPropertiesWriter->writePartSymbol(*myMeasureData.partSymbol);
    }

    if (myMeasureData.multiMeasureRest.has_value())
    {
        myPropertiesWriter->writeMultipleRest(*myMeasureData.multiMeasureRest,
                                              myCursorState.getCursor().getNumStaves());
    }

    // The measure styles that change at the opening barline, on every staff. The ones that change
    // later are written by each staff's pass.
    std::vector<MeasureStyleWrite> laterMeasureStyles;
    for (auto &write : myMeasureStyleWrites)
    {
        if (write.tickTimePosition <= 0)
        {
            myPropertiesWriter->writeMeasureStyle(std::move(write.style));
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
    const int staffIndex = myCursorState.getCursor().staffIndex;
    while (myMeasureStyleIter != myMeasureStyleWrites.cend() && myMeasureStyleIter->staffIndex == staffIndex &&
           myMeasureStyleIter->tickTimePosition <= inTickTimePosition)
    {
        myPropertiesWriter->writeMeasureStyle(myMeasureStyleIter->style);
        ++myMeasureStyleIter;
    }
}

void MeasureWriter::writePrintLayout()
{
    const auto &cursor = myCursorState.getCursor();
    const auto layout = myScoreWriter.getPartLayout(cursor.measureIndex, cursor.partIndex);
    if (layout.isEmpty())
    {
        return;
    }

    const auto &diagnostics = myScoreWriter.getDiagnostics();
    const auto location = measureOnlyLocation(cursor);
    core::Print outPrint{myPackContext};

    if (layout.newPage)
    {
        outPrint.setNewPage(core::YesNo::yes());
    }
    else if (layout.newSystem)
    {
        outPrint.setNewSystem(core::YesNo::yes());
    }
    else if (layout.keepTogether)
    {
        outPrint.setNewSystem(core::YesNo::no());
    }

    if (layout.pageNumber)
    {
        outPrint.setPageNumber(*layout.pageNumber);
    }

    auto outLayoutGroup = outPrint.layout();
    if (layout.pageLayout.isUsed())
    {
        outLayoutGroup.setPageLayout(createPageLayout(layout.pageLayout, diagnostics, location, myPackContext));
    }

    const auto &inSystemLayout = layout.systemLayout;
    if (inSystemLayout.isUsed())
    {
        core::SystemLayout outSystemLayout{myPackContext};
        if (inSystemLayout.margins)
        {
            const auto &inMargins = inSystemLayout.margins.value();
            core::LeftRightMarginsGroup lrm{myPackContext};
            lrm.setLeftMargin(toTenths(inMargins.left, diagnostics, location, "left-margin"));
            lrm.setRightMargin(toTenths(inMargins.right, diagnostics, location, "right-margin"));
            core::SystemMargins sysMargins{myPackContext};
            sysMargins.setLeftRightMargins(std::move(lrm));
            outSystemLayout.setSystemMargins(std::move(sysMargins));
        }
        if (inSystemLayout.topSystemDistance)
        {
            outSystemLayout.setTopSystemDistance(
                toTenths(inSystemLayout.topSystemDistance.value(), diagnostics, location, "top-system-distance"));
        }
        if (inSystemLayout.systemDistance)
        {
            outSystemLayout.setSystemDistance(
                toTenths(inSystemLayout.systemDistance.value(), diagnostics, location, "system-distance"));
        }
        outLayoutGroup.setSystemLayout(std::move(outSystemLayout));
    }

    for (const auto &[staffIndex, staffDistance] : layout.staffDistances)
    {
        core::StaffLayout outStaffLayout{myPackContext};
        outStaffLayout.setNumber(core::StaffNumber{staffIndex + 1});
        outStaffLayout.setStaffDistance(toTenths(staffDistance, diagnostics, location, "staff-distance"));
        outLayoutGroup.addStaffLayout(std::move(outStaffLayout));
    }
    outPrint.setLayout(std::move(outLayoutGroup));

    // The layout is the first part of the <print> to be written, so the measure does not have one yet.
    myOutMeasure.addMusicData(core::MusicDataChoice::print(std::move(outPrint)));
}

void MeasureWriter::editPrint(const std::function<void(core::Print &)> &inEdit)
{
    const auto existingData = myOutMeasure.musicData();
    std::vector<core::MusicDataChoice> newData{existingData.begin(), existingData.end()};
    const auto found = std::find_if(newData.begin(), newData.end(), [](const auto &mdc) { return mdc.isPrint(); });
    if (found == newData.end())
    {
        core::Print outPrint{myPackContext};
        inEdit(outPrint);
        myOutMeasure.addMusicData(core::MusicDataChoice::print(std::move(outPrint)));
        return;
    }

    auto outPrint = found->asPrint();
    inEdit(outPrint);
    *found = core::MusicDataChoice::print(std::move(outPrint));
    myOutMeasure.setMusicData(std::move(newData));
}

void MeasureWriter::writeMeasureNumbering()
{
    core::MeasureNumbering outMeasureNumbering{myPackContext};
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
        reportAdjusted(myScoreWriter.getDiagnostics(), measureOnlyLocation(myCursorState.getCursor()),
                       "measure-numbering staff", *myMeasureData.measureNumberingStaffIndex + 1, staffNumber.value());
        outMeasureNumbering.setStaff(staffNumber);
    }

    editPrint([&](core::Print &outPrint) { outPrint.setMeasureNumbering(std::move(outMeasureNumbering)); });
}

void MeasureWriter::writePartNameDisplays()
{
    const auto &diagnostics = myScoreWriter.getDiagnostics();
    const auto location = measureOnlyLocation(myCursorState.getCursor());
    editPrint([&](core::Print &outPrint) {
        if (myMeasureData.partNameDisplay.has_value())
        {
            outPrint.setPartNameDisplay(
                makeNameDisplay(*myMeasureData.partNameDisplay, diagnostics, location, myPackContext));
        }

        if (myMeasureData.partAbbreviationDisplay.has_value())
        {
            outPrint.setPartAbbreviationDisplay(
                makeNameDisplay(*myMeasureData.partAbbreviationDisplay, diagnostics, location, myPackContext));
        }
    });
}

void MeasureWriter::writePrintId()
{
    const auto &diagnostics = myScoreWriter.getDiagnostics();
    const auto location = measureOnlyLocation(myCursorState.getCursor());
    editPrint([&](core::Print &outPrint) { impl::setId(myMeasureData.printId, outPrint, diagnostics, location); });
}

void MeasureWriter::writeStaves()
{
    myCursorState.resetCursorForStaffIterations();
    myPreviousCursor = myCursorState.getCursor();
    for (const auto &staff : myMeasureData.staves)
    {
        writeVoices(staff);
        myCursorState.nextStaff();
    }
}

void MeasureWriter::writeVoices(const api::StaffData &inStaff)
{
    const int numVoices = static_cast<int>(inStaff.voices.size());
    const int staffIndex = myCursorState.getCursor().staffIndex;

    // A figured bass at the end of the staff before this one does not delay the first one here.
    if (myFiguredBassTicks > 0)
    {
        myPropertiesWriter->flushBuffer();
        separateFiguredBasses();
    }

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

    // Each direction is written by one pass, or after the staff's last note; see DirectionPlacement.h.
    // The last list is for the end of the staff. Each list is in the order it is written.
    const auto passes = makeVoicePasses(inStaff);
    const auto slots = placeDirections(inStaff.directions, passes);
    reportGraceNotePositionAdjustments(inStaff, slots);
    std::vector<std::vector<SlottedDirection>> passDirections(passes.size() + 1);
    for (std::size_t index = 0; index < slots.size(); ++index)
    {
        const auto &slot = slots.at(index);
        passDirections.at(slot.pass).push_back(SlottedDirection{slot.tick, slot.graces, &inStaff.directions.at(index)});
    }
    for (auto &directions : passDirections)
    {
        std::stable_sort(
            directions.begin(), directions.end(), [](const SlottedDirection &inLeft, const SlottedDirection &inRight) {
                return inLeft.tick < inRight.tick || (inLeft.tick == inRight.tick && inLeft.graces < inRight.graces);
            });
    }

    for (std::size_t passIndex = 0; passIndex < passes.size(); ++passIndex)
    {
        const auto &pass = passes.at(passIndex);
        const auto &directions = passDirections.at(passIndex);
        auto directionIter = directions.cbegin();
        const auto directionEnd = directions.cend();
        forgetVoiceTextsBeforeBackup();
        const bool isVoiceTextRepeated =
            std::any_of(pass.voices.cbegin(), pass.voices.cend(), [&](const VoicePassVoiceIter &voice) {
                return voiceTextsSinceBackup.count(voicePassVoiceText(voice)) > 0;
            });

        if (isVoiceTextRepeated)
        {
            backupForRepeatedVoiceName(
                pass.notes(), directionIter == directionEnd ? std::nullopt : std::optional<int>{directionIter->tick});
        }

        bool isFirstNote = true;
        int currentChordTickPosition = -1;
        int previousChordTickPosition = -2;
        bool previousChordNoteWasGrace = false;
        myCursorState.setVoiceIndex(pass.voices.front()->first);
        const auto &notes = pass.notes();
        const auto gracesBeforeNotes = directionGracesBeforeNotes(pass);
        auto noteIter = notes.cbegin();
        auto noteEnd = notes.cend();

        for (; noteIter != noteEnd; ++noteIter)
        {
            bool isStartOfChord = false;
            const auto &written = pass.written.at(static_cast<size_t>(noteIter - notes.cbegin()));
            const auto &voice = *written.voice;
            const auto &apiNote = *written.note;

            if (voice.first != myCursorState.getCursor().voiceIndex)
            {
                myCursorState.setVoiceIndex(voice.first);
            }

            myCursorState.setChord(noteIter->isChord);

            // Middle barlines are checked before this note's <backup> or <forward>, so that one at the
            // end of a voice stays ahead of the <backup> into the next voice, and again after it, for
            // one that follows a <forward>.
            writeMidMeasureBarlines();

            // Changes go before the first note at a tick. Directions go before the first note at a
            // tick, or after some of the grace notes there as their slots say, never between the notes
            // of a chord.
            const bool isFirstAtTick =
                noteIter == notes.cbegin() || std::prev(noteIter)->tickTimePosition != apiNote.tickTimePosition;
            const int gracesBefore = gracesBeforeNotes.at(static_cast<std::size_t>(noteIter - notes.cbegin()));

            // Directions and changes in the gap before this note, where no note of the pass sounds,
            // are written at their ticks: a <forward> to each, then the note's own <forward> covers the
            // rest. A <forward> does not split a voice. A <backup> would, so the write position only
            // goes back to a direction when the note needs a <backup> anyway.
            if (apiNote.tickTimePosition >= 0 && isFirstAtTick)
            {
                const bool isBackupHere = isFirstNote || apiNote.tickTimePosition < cursor().tickTimePosition;
                if (isBackupHere && directionIter != directionEnd && directionIter->tick < cursor().tickTimePosition &&
                    directionIter->tick <= apiNote.tickTimePosition)
                {
                    moveTo(directionIter->tick);
                }

                std::size_t changeIndex = 0;
                while (true)
                {
                    while (changeIndex < changes.size() &&
                           (isChangeWritten.at(changeIndex) ||
                            changes.at(changeIndex).tickTimePosition < cursor().tickTimePosition))
                    {
                        ++changeIndex;
                    }
                    const bool isChange = changeIndex < changes.size() &&
                                          changes.at(changeIndex).tickTimePosition < apiNote.tickTimePosition;
                    const bool isDirection =
                        directionIter != directionEnd && directionIter->tick < apiNote.tickTimePosition;
                    if (!isChange && !isDirection)
                    {
                        break;
                    }

                    myPropertiesWriter->flushBuffer();
                    if (isChange && (!isDirection || changes.at(changeIndex).tickTimePosition <= directionIter->tick))
                    {
                        moveForwardTo(changes.at(changeIndex).tickTimePosition);
                        writeStaffAttributesChange(changes.at(changeIndex), staffIndex);
                        myPropertiesWriter->flushBuffer();
                        isChangeWritten.at(changeIndex) = true;
                        continue;
                    }

                    moveForwardTo(directionIter->tick);
                    addDirection(*directionIter);
                    ++directionIter;
                }
            }

            writeForwardOrBackupIfNeeded(apiNote);
            writeMidMeasureBarlines();

            if (noteIter->isChord)
            {
                currentChordTickPosition = myCursorState.getCursor().tickTimePosition;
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
                if (myMeasureKeysIter->tickTimePosition <= myCursorState.getCursor().tickTimePosition)
                {
                    reportMidMeasureKeyStaff();
                    myPropertiesWriter->writeKey(api::INDEX_UNSPECIFIED, *myMeasureKeysIter);
                    ++myMeasureKeysIter;
                }
            }

            while (myMeasureTransposeIter != myMeasureTransposeEnd &&
                   myMeasureTransposeIter->tickTimePosition <= myCursorState.getCursor().tickTimePosition)
            {
                myPropertiesWriter->writeTranspose(myMeasureTransposeIter->staffIndex, *myMeasureTransposeIter);
                ++myMeasureTransposeIter;
            }

            while (myMeasureForPartIter != myMeasureForPartEnd &&
                   myMeasureForPartIter->tickTimePosition <= myCursorState.getCursor().tickTimePosition)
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

            writeMeasureStyles(myCursorState.getCursor().tickTimePosition);

            for (; staffKeyIter != staffKeyEnd &&
                   staffKeyIter->tickTimePosition <= myCursorState.getCursor().tickTimePosition;
                 ++staffKeyIter)
            {
                myPropertiesWriter->writeKey(myCursorState.getCursor().staffIndex, *staffKeyIter);
            }

            myPropertiesWriter->flushBuffer();
            if (apiNote.tickTimePosition >= 0 && gracesBefore >= 0)
            {
                for (; directionIter != directionEnd &&
                       (directionIter->tick < cursor().tickTimePosition ||
                        (directionIter->tick == cursor().tickTimePosition && directionIter->graces <= gracesBefore));
                     ++directionIter)
                {
                    addDirection(*directionIter);
                }
            }

            forgetVoiceTextsBeforeBackup();
            voiceTextsSinceBackup.insert(voicePassVoiceText(written.voice));

            NoteWriter writer{
                apiNote,   myCursorState.getCursor(), myScoreWriter, myPreviousCursor.isChordActive, voice.second.notes,
                numVoices, voice.second.label};
            myOutMeasure.addMusicData(core::MusicDataChoice::note(writer.getNote(isStartOfChord)));
            advanceCursorIfNeeded(apiNote, noteIter, noteEnd);
            if (!apiNote.isGrace)
            {
                myFiguredBassTicks = 0;
            }
            myPreviousCursor = myCursorState.getCursor();
            isFirstNote = false;

        } // foreach note

        // Directions after the pass's last note, reached with a <forward>.
        for (; directionIter != directionEnd; ++directionIter)
        {
            moveTo(directionIter->tick);
            addDirection(*directionIter);
        }

    } // foreach pass

    bool areMeasureKeysRemaining = myMeasureKeysIter != myMeasureKeysEnd;
    bool areStaffKeysRemaining = staffKeyIter != staffKeyEnd;
    bool areMeasureTransposesRemaining = myMeasureTransposeIter != myMeasureTransposeEnd;
    bool areMeasureForPartsRemaining = myMeasureForPartIter != myMeasureForPartEnd;
    bool areMeasureStylesRemaining = myMeasureStyleIter != myMeasureStyleWrites.cend() &&
                                     myMeasureStyleIter->staffIndex == myCursorState.getCursor().staffIndex;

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
            myPropertiesWriter->writeKey(myCursorState.getCursor().staffIndex, *staffKeyIter);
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

    const int staffEndTick = cursor().tickTimePosition;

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
        moveTo(changes.at(changeIndex).tickTimePosition);
        writeStaffAttributesChange(changes.at(changeIndex), staffIndex);
    }
    myPropertiesWriter->flushBuffer();
    writeDirectionsAtStaffEnd(passDirections.back(), staffEndTick);

} // func writeVoices

void MeasureWriter::writeForwardOrBackupIfNeeded(const api::NoteData &currentNote)
{
    myPropertiesWriter->flushBuffer();

    if (currentNote.tickTimePosition < 0)
    {
        return;
    }

    const int timeDifference = currentNote.tickTimePosition - myCursorState.getCursor().tickTimePosition;
    if (timeDifference < 0)
    {
        backup(-1 * timeDifference);
    }
    else if (timeDifference > 0)
    {
        moveForwardTo(currentNote.tickTimePosition);
    }
}

void MeasureWriter::backup(const int inTicks)
{
    // ensure we don't go below zero

    const auto currentTime = myCursorState.getCursor().tickTimePosition;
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

    core::Backup b{myPackContext};
    b.setDuration(core::PositiveDivisions{core::Decimal{static_cast<double>(safeTickAmount)}});
    myOutMeasure.addMusicData(core::MusicDataChoice::backup(std::move(b)));
    myCursorState.advanceTickTimePosition(-1 * safeTickAmount);
    ++myBackupCount;
    myFiguredBassTicks = 0;
}

void MeasureWriter::forward(const int ticks)
{
    core::Forward f{myPackContext};
    f.setDuration(core::PositiveDivisions{core::Decimal{static_cast<double>(ticks)}});
    myOutMeasure.addMusicData(core::MusicDataChoice::forward(std::move(f)));
    myCursorState.advanceTickTimePosition(ticks);
    myFiguredBassTicks = 0;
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
        const auto curTime = std::max(myCursorState.getCursor().tickTimePosition, 0);
        // a grace note carries no <duration> on the wire, so it must not advance the
        // cursor even if the api struct's durationTimeTicks was left at its default (#312)
        const auto duration = currentNote.isGrace ? 0 : std::max(currentNote.durationData.durationTimeTicks, 0);
        const auto newTime = curTime + duration;
        myCursorState.setTime(newTime);
        myPreviousCursor = myCursorState.getCursor();
    }
}

void MeasureWriter::backupForRepeatedVoiceName(const std::vector<api::NoteData> &inNotes,
                                               std::optional<int> inFirstDirectionTick)
{
    // A reader puts the notes of a staff that have one <voice> text into one voice unless a <backup>
    // lies between them. A pass that starts where the stream already is, or later, would follow the
    // voice of the same name without one, and the two voices would read back as one. So the pass
    // backs up to the start of the measure and moves forward again to its first note, or to a
    // direction that comes before it.
    if (inNotes.empty() || inNotes.front().tickTimePosition < 0)
    {
        return;
    }

    int target = inNotes.front().tickTimePosition;
    if (inFirstDirectionTick.has_value())
    {
        target = std::min(target, *inFirstDirectionTick);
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
        moveForwardTo(target);
    }
}

void MeasureWriter::moveTo(int inTick)
{
    if (inTick == cursor().tickTimePosition)
    {
        return;
    }

    // A middle barline the write position has already reached goes ahead of the move.
    writeMidMeasureBarlines();
    if (myPropertiesWriter)
    {
        myPropertiesWriter->flushBuffer();
    }

    if (inTick < cursor().tickTimePosition)
    {
        backup(cursor().tickTimePosition - inTick);
        return;
    }

    moveForwardTo(inTick);
}

void MeasureWriter::moveForwardTo(int inTick)
{
    // A middle barline on the way stops the <forward>, so that it is read back at its own tick and
    // not at inTick.
    writeMidMeasureBarlines();
    while (true)
    {
        std::optional<int> barlineTick;
        for (auto barline = myBarlinesIter; barline != myBarlinesEnd; ++barline)
        {
            const int tick = barline->tickTimePosition;
            const auto index = static_cast<std::size_t>(barline - myMeasureData.barlines.cbegin());
            if (barline->location != api::HorizontalAlignment::center)
            {
                break;
            }
            if (!myIsBarlineWritten.at(index) && tick > cursor().tickTimePosition && tick <= inTick &&
                (!barlineTick.has_value() || tick < *barlineTick))
            {
                barlineTick = tick;
            }
        }

        if (!barlineTick.has_value())
        {
            break;
        }

        forward(*barlineTick - cursor().tickTimePosition);
        writeMidMeasureBarlines();
    }

    const int rest = inTick - cursor().tickTimePosition;
    if (rest > 0)
    {
        forward(rest);
    }
}

void MeasureWriter::writeDirectionsAtStaffEnd(const std::vector<SlottedDirection> &inDirections, int inStaffEndTick)
{
    if (inDirections.empty())
    {
        return;
    }

    for (const auto &direction : inDirections)
    {
        moveTo(direction.tick);
        if (myFiguredBassTicks > 0 && isFiguredBassWritten(*direction.direction))
        {
            separateFiguredBasses();
        }
        addDirection(direction);
    }

    // The next staff expects to start where this one ended, and the measure should not end partway
    // through.
    if (cursor().tickTimePosition < inStaffEndTick)
    {
        moveTo(inStaffEndTick);
    }
}

void MeasureWriter::addDirection(const SlottedDirection &inDirection)
{
    // placeDirections chose this spot by simulating where the write position stands. If the writer
    // stops matching that simulation, directions would quietly move in time, so catch it in tests.
    assert(cursor().tickTimePosition == inDirection.tick);
    const auto &inDirectionData = *inDirection.direction;
    if (myPropertiesWriter)
    {
        myPropertiesWriter->flushBuffer();
    }

    DirectionWriter directionWriter{inDirectionData, myCursorState.getCursor(), myScoreWriter.getSpannerResolver(),
                                    myPackContext, myScoreWriter.getDiagnostics()};
    auto mdcSet = directionWriter.getDirectionLikeThings();
    for (auto &mdc : mdcSet)
    {
        myOutMeasure.addMusicData(std::move(mdc));
    }
    countFiguredBassTicks(inDirectionData);
}

void MeasureWriter::separateFiguredBasses()
{
    if (cursor().tickTimePosition > 0)
    {
        backup(1);
        forward(1);
    }
    else
    {
        forward(1);
        backup(1);
    }
}

void MeasureWriter::countFiguredBassTicks(const api::DirectionData &inDirection)
{
    for (const auto &figuredBass : inDirection.figuredBasses)
    {
        if (figuredBass.figures.empty())
        {
            continue;
        }

        const int tick = std::max(inDirection.tickTimePosition, 0);
        const int writtenTick = cursor().tickTimePosition + myFiguredBassTicks;
        if (writtenTick != tick)
        {
            auto location = cursorLocation(cursor());
            location.voiceIndex = -1;
            location.tickTimePosition = tick;
            myScoreWriter.getDiagnostics().report(
                api::Severity::warning, api::DiagnosticCode::valueAdjusted, location,
                "a figured bass cannot be written at its tick, because it follows one with a duration; it starts at "
                "tick " +
                    std::to_string(writtenTick));
        }
        myFiguredBassTicks += std::max(figuredBass.durationTimeTicks, 0);
    }
}

void MeasureWriter::writeBarlines(int tickTimePosition)
{
    for (; myBarlinesIter != myBarlinesEnd && myBarlinesIter->tickTimePosition <= tickTimePosition; ++myBarlinesIter)
    {
        const auto index = static_cast<std::size_t>(myBarlinesIter - myMeasureData.barlines.cbegin());
        if (!myIsBarlineWritten.at(index))
        {
            writeBarline(*myBarlinesIter);
            myIsBarlineWritten.at(index) = true;
        }
    }
}

void MeasureWriter::writeMidMeasureBarlines()
{
    // A reader places a middle barline where the write position stands, so one is only written when
    // the write position is exactly at its tick. One that a note goes past waits for a later pass, or
    // for writeUnreachedMiddleBarlines.
    for (auto barline = myBarlinesIter;
         barline != myBarlinesEnd && barline->location == api::HorizontalAlignment::center; ++barline)
    {
        const auto index = static_cast<std::size_t>(barline - myMeasureData.barlines.cbegin());
        if (!myIsBarlineWritten.at(index) && barline->tickTimePosition == cursor().tickTimePosition)
        {
            writeBarline(*barline);
            myIsBarlineWritten.at(index) = true;
        }
    }
}

void MeasureWriter::writeUnreachedMiddleBarlines()
{
    // No note of the measure follows, so a <backup> here does not split a voice. Only the right
    // barline comes after these, and a reader does not place it by the write position, so the write
    // position does not need to go back to the end of the measure.
    for (auto barline = myBarlinesIter;
         barline != myBarlinesEnd && barline->location == api::HorizontalAlignment::center; ++barline)
    {
        const auto index = static_cast<std::size_t>(barline - myMeasureData.barlines.cbegin());
        if (!myIsBarlineWritten.at(index))
        {
            moveTo(std::max(0, barline->tickTimePosition));
            writeMidMeasureBarlines();
        }
    }
}

void MeasureWriter::writeBarline(const api::BarlineData &barline)
{
    core::Barline barlineElement{myPackContext};

    if (barline.barlineType != api::BarlineType::unspecified && barline.barlineType != api::BarlineType::unsupported)
    {
        core::BarStyleColor bsc{myPackContext};
        bsc.setValue(myConverter.convert(barline.barlineType));
        barlineElement.setBarStyle(std::move(bsc));
    }

    if (barline.ending.has_value())
    {
        const auto &endingData = *barline.ending;
        core::Ending ending{myPackContext};
        ending.setType(myConverter.convert(endingData.type));

        // number is a required attribute; an empty list serializes as number="", which is
        // MusicXML's blank ending.
        for (const int number : endingData.numbers)
        {
            reportAdjusted(myScoreWriter.getDiagnostics(), measureOnlyLocation(myCursorState.getCursor()),
                           "ending number", number, std::max(number, 1));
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
                api::Severity::error, api::DiagnosticCode::droppedData, measureOnlyLocation(myCursorState.getCursor()),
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

        barlineElement.setEnding(std::move(ending));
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
        core::Repeat repeatElement{myPackContext};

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

        barlineElement.setRepeat(std::move(repeatElement));
    }

    impl::setId(barline.id, barlineElement, myScoreWriter.getDiagnostics(), cursorLocation(myCursorState.getCursor()));
    auto barlineEditorial = barlineElement.editorial();
    impl::setEditorial(barline.level, barline.footnote, barlineEditorial);
    barlineElement.setEditorial(std::move(barlineEditorial));
    myOutMeasure.addMusicData(core::MusicDataChoice::barline(std::move(barlineElement)));
}

} // namespace impl
} // namespace mx
