// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/MeasureReader.h"
#include "mx/api/ClefData.h"
#include "mx/api/DirectionData.h"
#include "mx/api/KeyData.h"
#include "mx/api/NoteData.h"
#include "mx/core/Lexical.h"
#include "mx/core/generated/AccidentalValue.h"
#include "mx/core/generated/Attributes.h"
#include "mx/core/generated/AttributesChoice.h"
#include "mx/core/generated/Backup.h"
#include "mx/core/generated/BarStyleColor.h"
#include "mx/core/generated/Barline.h"
#include "mx/core/generated/BeamLevel.h"
#include "mx/core/generated/Bookmark.h"
#include "mx/core/generated/Cancel.h"
#include "mx/core/generated/Clef.h"
#include "mx/core/generated/ClefGroup.h"
#include "mx/core/generated/ClefSign.h"
#include "mx/core/generated/Direction.h"
#include "mx/core/generated/Ending.h"
#include "mx/core/generated/EndingNumber.h"
#include "mx/core/generated/Extend.h"
#include "mx/core/generated/Fifths.h"
#include "mx/core/generated/Figure.h"
#include "mx/core/generated/FiguredBass.h"
#include "mx/core/generated/ForPart.h"
#include "mx/core/generated/Forward.h"
#include "mx/core/generated/Grouping.h"
#include "mx/core/generated/Harmony.h"
#include "mx/core/generated/Key.h"
#include "mx/core/generated/KeyAccidental.h"
#include "mx/core/generated/KeyChoice.h"
#include "mx/core/generated/LineDetail.h"
#include "mx/core/generated/Link.h"
#include "mx/core/generated/MeasureNumbering.h"
#include "mx/core/generated/MeasureStyle.h"
#include "mx/core/generated/MeasureStyleChoice.h"
#include "mx/core/generated/MeasureText.h"
#include "mx/core/generated/Mode.h"
#include "mx/core/generated/MultipleRest.h"
#include "mx/core/generated/MusicDataChoice.h"
#include "mx/core/generated/NameDisplay.h"
#include "mx/core/generated/NonNegativeDecimal.h"
#include "mx/core/generated/NonNegativeInteger.h"
#include "mx/core/generated/NonTraditionalKeyGroup.h"
#include "mx/core/generated/Note.h"
#include "mx/core/generated/PartClef.h"
#include "mx/core/generated/PartSymbol.h"
#include "mx/core/generated/PartTranspose.h"
#include "mx/core/generated/PartwiseMeasure.h"
#include "mx/core/generated/PositiveDivisions.h"
#include "mx/core/generated/Print.h"
#include "mx/core/generated/Repeat.h"
#include "mx/core/generated/RightLeftMiddle.h"
#include "mx/core/generated/Semitones.h"
#include "mx/core/generated/Sound.h"
#include "mx/core/generated/StaffDetails.h"
#include "mx/core/generated/StaffDetailsGroup.h"
#include "mx/core/generated/StaffLine.h"
#include "mx/core/generated/StaffLinePosition.h"
#include "mx/core/generated/StaffNumber.h"
#include "mx/core/generated/StaffSize.h"
#include "mx/core/generated/StaffTuning.h"
#include "mx/core/generated/StartStopContinue.h"
#include "mx/core/generated/StartStopDiscontinue.h"
#include "mx/core/generated/Step.h"
#include "mx/core/generated/StyleText.h"
#include "mx/core/generated/Tenths.h"
#include "mx/core/generated/TraditionalKeyGroup.h"
#include "mx/core/generated/Transpose.h"
#include "mx/core/generated/YesNo.h"
#include "mx/impl/Converter.h"
#include "mx/impl/DirectionPlacement.h"
#include "mx/impl/DirectionReader.h"
#include "mx/impl/EditorialFunctions.h"
#include "mx/impl/IdFunctions.h"
#include "mx/impl/NameDisplayFunctions.h"
#include "mx/impl/NoteFunctions.h"
#include "mx/impl/NoteReader.h"
#include "mx/impl/PositionFunctions.h"
#include "mx/impl/PrintFunctions.h"
#include "mx/impl/SoundFunctions.h"
#include "mx/impl/StaffAttributesFunctions.h"
#include "mx/impl/TimeReader.h"
#include "mx/impl/TuningFunctions.h"
#include "mx/utility/Throw.h"
#include "mx/utility/Unused.h"

#include <algorithm>
#include <iterator>
#include <map>
#include <set>
#include <utility>

namespace mx
{
namespace impl
{
// The line a clef sits on when MusicXML leaves <line> out: the usual line for its sign.
static int measureReaderDefaultClefLine(api::ClefSymbol symbol)
{
    switch (symbol)
    {
    case api::ClefSymbol::g:
        return 2;
    case api::ClefSymbol::f:
        return 4;
    case api::ClefSymbol::c:
        return 3;
    case api::ClefSymbol::jianpu:
        return 1;
    case api::ClefSymbol::tab:
        return 1;
    case api::ClefSymbol::percussion:
        return 3;
    default:
        return 3;
    }
}

api::FigureData MeasureReader::parseFigure(const core::Figure &figure)
{
    api::FigureData figureData;

    if (figure.prefix().has_value())
    {
        figureData.prefix = figure.prefix()->value();
    }

    if (figure.figureNumber().has_value())
    {
        figureData.figureNumber = figure.figureNumber()->value();
    }

    if (figure.suffix().has_value())
    {
        figureData.suffix = figure.suffix()->value();
    }

    if (figure.extend().has_value())
    {
        api::FigureExtend extend;
        if (figure.extend()->type().has_value())
        {
            switch (figure.extend()->type()->tag())
            {
            case core::StartStopContinue::Tag::start:
                extend.type = api::FigureExtendType::start;
                break;
            case core::StartStopContinue::Tag::continue_:
                extend.type = api::FigureExtendType::continue_;
                break;
            case core::StartStopContinue::Tag::stop:
                extend.type = api::FigureExtendType::stop;
                break;
            }
        }
        figureData.extend = extend;
    }

    figureData.level = getLevel(figure.editorial());
    figureData.footnote = getFootnote(figure.editorial());

    return figureData;
}

int MeasureReader::figuredBassStaffIndex(const MeasureCursor &cursor, const api::MeasureData &measure,
                                         const core::Note *nextNotePtr)
{
    auto staffIndex = cursor.staffIndex;

    if (nextNotePtr)
    {
        staffIndex = NoteReader{*nextNotePtr}.getStaffNumber() - 1;
    }

    if (staffIndex < 0 || staffIndex >= static_cast<int>(measure.staves.size()))
    {
        return 0;
    }

    return staffIndex;
}

MeasureReader::MeasureReader(const core::PartwiseMeasure &inPartwiseMeasureRef, const MeasureCursor &cursor,
                             const MeasureCursor &previousMeasureCursor, DiagnosticsContext diagnostics)
    : myMutex{}, myPartwiseMeasure{inPartwiseMeasureRef}, myConverter{}, myDiagnostics{diagnostics}, myOutMeasureData{},
      myCurrentCursor{cursor}, myPreviousMeasureCursor{previousMeasureCursor}, myCrossStaffHomes{},
      myPreviousNoteBucketStaffIndex{-1}, myVoiceGroups{}, myNextVoiceBucket{0}
{
}

void MeasureReader::addStavesToOutMeasure() const
{
    for (int i = 0; i < myCurrentCursor.getNumStaves(); ++i)
    {
        myOutMeasureData.staves.emplace_back(api::StaffData{});
    }
}

std::pair<api::MeasureData, std::optional<api::TransposeData>> MeasureReader::getMeasureData() const
{
    // lock due to the use of a mutable in const function
    // TODO - that's stupid, remove const designations
    std::lock_guard<std::mutex> lock(myMutex);
    myOutMeasureData = api::MeasureData{};
    myOutMeasureData.number = myPartwiseMeasure.number();
    myOutMeasureData.id = getId(myPartwiseMeasure);

    // if we are parsing the first measure of the part, then we need to return transpose information
    std::optional<api::TransposeData> transpose;

    if (myOutMeasureData.number == std::to_string(myCurrentCursor.measureIndex + 1))
    {
        myOutMeasureData.number = "";
    }

    if (myPartwiseMeasure.text().has_value())
    {
        myOutMeasureData.displayedNumber = myPartwiseMeasure.text()->value();
    }

    if (myPartwiseMeasure.width().has_value())
    {
        myOutMeasureData.width = static_cast<double>(myPartwiseMeasure.width()->value().value());
    }

    if (myPartwiseMeasure.implicit().has_value())
    {
        myOutMeasureData.implicit =
            myPartwiseMeasure.implicit()->tag() == core::YesNo::Tag::yes ? api::Bool::yes : api::Bool::no;
    }

    addStavesToOutMeasure();
    parseTimeSignature();

    myCrossStaffHomes.clear();
    myPreviousNoteBucketStaffIndex = -1;
    myDirectionCountsAtLastNote.assign(myOutMeasureData.staves.size(), 0);
    myDirectionCountsAtLastElement.assign(myOutMeasureData.staves.size(), 0);
    myLastGraceNote.reset();
    myFiguredBassTicks = 0;
    myVoiceGroups.clear();
    myNextVoiceBucket = 0;
    myMeasureStyleEvents.clear();
    scanForCrossStaffHomes();

    const auto mdcSpan = myPartwiseMeasure.musicData();
    auto iter = mdcSpan.begin();
    const auto endIter = mdcSpan.end();

    // True when this element moves the musical position, which a chord cannot straddle.
    const auto isTimelineJump = [this](const core::MusicDataChoice &choice) {
        if (choice.isBackup())
        {
            return myCurrentCursor.convertDurationToGlobalTickScale(choice.asBackup().duration()) != 0;
        }
        if (choice.isForward())
        {
            return myCurrentCursor.convertDurationToGlobalTickScale(choice.asForward().duration()) != 0;
        }
        return false;
    };

    for (; iter != endIter; ++iter)
    {
        const auto &mdc = *iter;
        const auto mdcIndex = static_cast<size_t>(iter - mdcSpan.begin());

        // incredibly, we need to know if the note following this one has a 'chord' tag
        // otherwise we don't know whether or not the current note if part of a chord,
        // which we need to know so that we can choose whether or not to increment the
        // current tick position in myCurrentCursor
        auto peekAheadAtNextNoteIter = iter + 1;

        // A figured bass belongs to the note after it, and there can be other elements between the two.
        //
        // stop at <backup>/<forward>: a note past a timeline jump can't chord with this one.
        // A duration that rounds to zero ticks moves nothing, so it does not separate the two.
        // MusicXML requires a positive duration here, but core repairs a non-positive one to a
        // value so small that it scales to zero ticks, and that note is still at this position.
        while ((mdc.isNote() || mdc.isFiguredBass()) && peekAheadAtNextNoteIter != endIter &&
               !peekAheadAtNextNoteIter->isNote() && !isTimelineJump(*peekAheadAtNextNoteIter))
        {
            ++peekAheadAtNextNoteIter;
        }

        const core::Note *nextNotePtr = nullptr;
        if (peekAheadAtNextNoteIter != endIter && peekAheadAtNextNoteIter->isNote())
        {
            nextNotePtr = &peekAheadAtNextNoteIter->asNote();
        }

        auto maybeTranspose = parseMusicDataChoice(mdc, nextNotePtr, mdcIndex);
        positionDirectionsAfterGraceNote();
        if (myCurrentCursor.isFirstMeasureInPart && maybeTranspose.has_value())
        {
            transpose = maybeTranspose;
        }
    }

    myCurrentCursor.isFirstMeasureInPart = false;

    // A file can write a later clef or direction in one voice's stream and an earlier one after a
    // <backup> into another voice, so they are put in tick order here. Two at one tick keep the order
    // they were written in.
    for (auto &staff : myOutMeasureData.staves)
    {
        std::stable_sort(staff.clefs.begin(), staff.clefs.end(),
                         [](const api::ClefData &inLeft, const api::ClefData &inRight) {
                             return inLeft.tickTimePosition < inRight.tickTimePosition;
                         });
        std::stable_sort(staff.directions.begin(), staff.directions.end(),
                         [](const api::DirectionData &inLeft, const api::DirectionData &inRight) {
                             return inLeft.tickTimePosition < inRight.tickTimePosition;
                         });
    }

    // The same goes for middle barlines, which a file can write in any voice of any staff. They are
    // sorted among themselves, so the left and right barlines keep their places in the list.
    std::vector<api::BarlineData> middleBarlines;
    for (const auto &barline : myOutMeasureData.barlines)
    {
        if (barline.location == api::HorizontalAlignment::center)
        {
            middleBarlines.push_back(barline);
        }
    }
    std::stable_sort(middleBarlines.begin(), middleBarlines.end(),
                     [](const api::BarlineData &inLeft, const api::BarlineData &inRight) {
                         return inLeft.tickTimePosition < inRight.tickTimePosition;
                     });
    auto middleBarline = middleBarlines.begin();
    for (auto &barline : myOutMeasureData.barlines)
    {
        if (barline.location == api::HorizontalAlignment::center)
        {
            barline = *middleBarline;
            ++middleBarline;
        }
    }

    consolidateVoicesForAllStaves();
    applyMeasureStyleEvents(std::move(myMeasureStyleEvents), myOutMeasureData.staves, myCurrentCursor.openMeasureStyles,
                            myDiagnostics, measureOnlyLocation(myCurrentCursor));
    myMeasureStyleEvents.clear();

    // A list that grew one item at a time has room to spare at its end, and the score would keep
    // that room for as long as it lives. The lists of notes and directions are where this adds up,
    // so they are cut to their size here. Keep this after every step that adds a note or a direction.
    for (auto &staff : myOutMeasureData.staves)
    {
        staff.directions.shrink_to_fit();
        for (auto &voicePair : staff.voices)
        {
            voicePair.second.notes.shrink_to_fit();
        }
    }

    return {std::exchange(myOutMeasureData, api::MeasureData{}), std::move(transpose)};
}

const impl::MeasureCursor &MeasureReader::getCursor() const
{
    return myCurrentCursor;
}

void MeasureReader::parseTimeSignature() const
{
    // start from the carried-forward state; anything this measure does not restate stays implicit
    api::TimeChoice timeSignature;
    std::map<int, api::TimeChoice> staffTimeSignatures;

    if (myCurrentCursor.measureIndex > 0)
    {
        timeSignature = myPreviousMeasureCursor.timeSignature;
        staffTimeSignatures = myPreviousMeasureCursor.staffTimeSignatures;
    }

    // A carried-forward time signature is not the <time> element that stated it, so it keeps no id.
    timeSignature.isImplicit = true;
    timeSignature.id.reset();
    for (auto &entry : staffTimeSignatures)
    {
        entry.second.isImplicit = true;
        entry.second.id.reset();
    }

    // the api holds one time signature per measure for all staves and one per staff
    bool isAllStavesTimeFound = false;
    std::set<int> staffTimesFound;

    TimeReader timeReader{myPartwiseMeasure.musicData()};
    for (const auto &found : timeReader.getTimeSignatures()) // isImplicit == false on each
    {
        int staffIndex = found.staffIndex;

        // clamp an out-of-range staff number to "all staves", mirroring the keys pattern
        if (staffIndex != api::INDEX_UNSPECIFIED && staffIndex > myCurrentCursor.getNumStaves() - 1)
        {
            myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted,
                                 measureLocation(myCurrentCursor),
                                 "time signature staff number " + std::to_string(staffIndex + 1) +
                                     " is out of range; applying it to all staves");
            staffIndex = api::INDEX_UNSPECIFIED;
        }

        if (staffIndex == api::INDEX_UNSPECIFIED)
        {
            if (isAllStavesTimeFound)
            {
                myDiagnostics.report(
                    api::Severity::error, api::DiagnosticCode::droppedData, measureLocation(myCurrentCursor),
                    "a measure has more than one time signature for all staves; only the last is read");
            }
            isAllStavesTimeFound = true;

            // a restated unscoped time governs all staves: it supersedes carried-forward per-staff
            // overrides (but not overrides stated explicitly in this same measure)
            timeSignature = found.timeChoice;
            for (auto it = staffTimeSignatures.begin(); it != staffTimeSignatures.end();)
            {
                it = it->second.isImplicit ? staffTimeSignatures.erase(it) : std::next(it);
            }
        }
        else
        {
            if (!staffTimesFound.insert(staffIndex).second)
            {
                myDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData,
                                     measureLocation(myCurrentCursor),
                                     "a measure has more than one time signature for staff " +
                                         std::to_string(staffIndex + 1) + "; only the last is read");
            }
            staffTimeSignatures[staffIndex] = found.timeChoice;
        }
    }

    myOutMeasureData.timeSignature = timeSignature;
    myOutMeasureData.staffTimeSignatures = staffTimeSignatures;
    myCurrentCursor.timeSignature = std::move(timeSignature);
    myCurrentCursor.staffTimeSignatures = std::move(staffTimeSignatures);
}

// see .h file for explanation of the return value
std::optional<api::TransposeData> MeasureReader::parseMusicDataChoice(const core::MusicDataChoice &mdc,
                                                                      const core::Note *nextNotePtr,
                                                                      size_t inMdcIndex) const
{
    // if we are parsing the first measure of the part, then we need to return transpose information
    std::optional<api::TransposeData> transpose;

    if (mdc.isNote())
    {
        myCurrentCursor.isBackupInProgress = false;
        parseNote(mdc.asNote(), nextNotePtr, inMdcIndex);
    }
    else if (mdc.isBackup())
    {
        parseBackup(mdc.asBackup());
    }
    else if (mdc.isForward())
    {
        myCurrentCursor.isBackupInProgress = false;
        parseForward(mdc.asForward());
    }
    else if (mdc.isDirection())
    {
        myCurrentCursor.isBackupInProgress = false;
        parseDirection(mdc.asDirection());
    }
    else if (mdc.isAttributes())
    {
        myCurrentCursor.isBackupInProgress = false;
        transpose = parseAttributes(mdc.asAttributes());
    }
    else if (mdc.isHarmony())
    {
        myCurrentCursor.isBackupInProgress = false;
        parseHarmony(mdc.asHarmony());
    }
    else if (mdc.isFiguredBass())
    {
        myCurrentCursor.isBackupInProgress = false;
        parseFiguredBass(mdc.asFiguredBass(), nextNotePtr);
    }
    else if (mdc.isPrint())
    {
        myCurrentCursor.isBackupInProgress = false;
        parsePrint(mdc.asPrint());
    }
    else if (mdc.isSound())
    {
        myCurrentCursor.isBackupInProgress = false;
        parseSound(mdc.asSound());
    }
    else if (mdc.isBarline())
    {
        myCurrentCursor.isBackupInProgress = false;
        parseBarline(mdc.asBarline());
    }
    else if (mdc.isGrouping())
    {
        myCurrentCursor.isBackupInProgress = false;
        parseGrouping(mdc.asGrouping());
    }
    else if (mdc.isLink())
    {
        myCurrentCursor.isBackupInProgress = false;
        parseLink(mdc.asLink());
    }
    else if (mdc.isBookmark())
    {
        myCurrentCursor.isBackupInProgress = false;
        parseBookmark(mdc.asBookmark());
    }
    // isListening() — not handled, silently skip

    return transpose;
}

void MeasureReader::parseNote(const core::Note &inMxNote, const core::Note *nextNotePtr, size_t inMdcIndex) const
{
    bool isNextNotePartOfAChord = false;

    if (nextNotePtr)
    {
        NoteReader nextNoteReader{*nextNotePtr};
        isNextNotePartOfAChord = nextNoteReader.getIsChord();
    }

    myCurrentCursor.isBackupInProgress = false;
    impl::NoteReader noteReader{inMxNote};
    if (!noteReader.getIsGrace())
    {
        myFiguredBassTicks = 0;
    }

    // mx::core cannot hold a <staff> below 1 (an import clamps it and reports the repair), so the
    // only way to get a negative index here is a note without <staff>; it goes on staff 1.
    int noteDataStaffIndex = noteReader.getStaffNumber() - 1;

    if (noteDataStaffIndex < 0)
    {
        noteDataStaffIndex = 0;
    }

    // cross-staff notation (issue #289): a note whose beam group or chord spans staves is
    // filed into the unit's home staff so the unit stays adjacent in one voice, and the
    // divergent <staff> value is preserved in NoteData::crossStaffIndex. A grace note is filed
    // into the staff of the note it leads into in the same way.
    int bucketStaffIndex = noteDataStaffIndex;

    if (noteReader.getIsChord() && myPreviousNoteBucketStaffIndex >= 0)
    {
        bucketStaffIndex = myPreviousNoteBucketStaffIndex;
    }
    else
    {
        const auto crossStaffHome = myCrossStaffHomes.find(inMdcIndex);
        if (crossStaffHome != myCrossStaffHomes.cend())
        {
            bucketStaffIndex = crossStaffHome->second;
        }
    }

    const bool isBucketSane =
        bucketStaffIndex >= 0 && static_cast<size_t>(bucketStaffIndex) < myOutMeasureData.staves.size();

    if (!isBucketSane)
    {
        bucketStaffIndex = noteDataStaffIndex;
    }

    myCurrentCursor.staffIndex = bucketStaffIndex;

    // the cursor has the note's staff before the note is parsed, so the note's reports carry it
    impl::NoteFunctions noteFunc{inMxNote, myCurrentCursor, myDiagnostics};
    auto noteData = noteFunc.parseNote();

    if (bucketStaffIndex != noteDataStaffIndex)
    {
        noteData.crossStaffIndex = noteDataStaffIndex;
    }

    auto location = measureLocation(myCurrentCursor);
    location.staffIndex = bucketStaffIndex;

    reportBeamRepairs(inMxNote, noteReader, location);
    reportRoundedDuration("note", noteReader.getDurationValue(), location);
    if (const auto makeTime = noteReader.getGraceMakeTime())
    {
        reportRoundedDuration("grace make-time", *makeTime, location);
    }

    bool isThisNotePartOfAChord = noteData.isChord || isNextNotePartOfAChord;
    noteData.isChord = isThisNotePartOfAChord;

    if (!isThisNotePartOfAChord || !isNextNotePartOfAChord)
    {
        advanceTickTimePosition(noteData.durationData.durationTimeTicks);
    }

    MX_ASSERT(bucketStaffIndex >= 0);
    MX_ASSERT(static_cast<size_t>(bucketStaffIndex) < myOutMeasureData.staves.size());
    myPreviousNoteBucketStaffIndex = bucketStaffIndex;
    const int voiceBucket = findVoiceBucket(bucketStaffIndex, noteReader.getIsChord(), noteReader.getVoiceLabel());
    const bool isGrace = noteData.isGrace;
    const int tick = noteData.tickTimePosition;
    const int gracesBefore = isGrace ? countGraceGroupsBefore(noteData, bucketStaffIndex, voiceBucket) : 0;
    positionDirectionsBeforeGraceNote(noteData, bucketStaffIndex, voiceBucket, gracesBefore);
    insertNoteData(std::move(noteData), bucketStaffIndex, voiceBucket, noteReader.getVoiceLabel());
    myLastGraceNote.reset();
    if (isGrace)
    {
        myLastGraceNote = LastGraceNote{bucketStaffIndex, voiceBucket, tick, gracesBefore + 1};
    }
}

// The number of grace groups of the voice bucket inVoice at the note's tick that come before the
// note. A later note of a grace chord belongs to the group its first note started. Only the grace
// notes at the end of the voice are looked at, so the cost is the length of the run.
int MeasureReader::countGraceGroupsBefore(const api::NoteData &inNoteData, int inStaff, int inVoice) const
{
    const auto &staff = myOutMeasureData.staves.at(static_cast<std::size_t>(inStaff));
    const auto voice = staff.voices.find(inVoice);
    if (voice == staff.voices.cend())
    {
        return 0;
    }
    const auto &notes = voice->second.notes;
    auto runStart = notes.cend();
    while (runStart != notes.cbegin() && std::prev(runStart)->isGrace &&
           std::prev(runStart)->tickTimePosition == inNoteData.tickTimePosition)
    {
        --runStart;
    }
    int count = 0;
    for (auto note = runStart; note != notes.cend(); ++note)
    {
        const api::NoteData *previous = note == runStart ? nullptr : &*std::prev(note);
        if (isGraceGroupStart(previous, *note))
        {
            ++count;
        }
    }
    if (runStart != notes.cend() && !isGraceGroupStart(&notes.back(), inNoteData))
    {
        --count;
    }
    return std::max(count, 0);
}

// A direction written just before a grace note at its own tick, on the note's staff, is given the
// place before that grace note: inGracesBefore of the voice's grace groups come before it. This
// takes the place of one that positionDirectionsAfterGraceNote gave it. Any other note leaves the
// directions before it as they are.
void MeasureReader::positionDirectionsBeforeGraceNote(const api::NoteData &inNoteData, int inStaff, int inVoice,
                                                      int inGracesBefore) const
{
    for (std::size_t staffIndex = 0; staffIndex < myOutMeasureData.staves.size(); ++staffIndex)
    {
        auto &directions = myOutMeasureData.staves.at(staffIndex).directions;
        auto &countAtLastNote = myDirectionCountsAtLastNote.at(staffIndex);
        if (inNoteData.isGrace && staffIndex == static_cast<std::size_t>(inStaff))
        {
            for (auto direction = directions.begin() + static_cast<std::ptrdiff_t>(countAtLastNote);
                 direction != directions.end(); ++direction)
            {
                if (direction->tickTimePosition == inNoteData.tickTimePosition)
                {
                    direction->graceNotePosition = api::GraceNotePosition{inVoice, inGracesBefore};
                }
            }
        }
        countAtLastNote = directions.size();
    }
}

// A direction written just after a grace note at its own tick, on the note's staff, is given the
// place after that grace note, unless positionDirectionsBeforeGraceNote finds a grace note after it
// too. A <backup> or a <forward> between them, or a note that is not a grace note, leaves it
// without a place. The voice of a place is a voice bucket until consolidateVoicesForAllStaves
// renumbers the voices and the places with them.
void MeasureReader::positionDirectionsAfterGraceNote() const
{
    for (std::size_t staffIndex = 0; staffIndex < myOutMeasureData.staves.size(); ++staffIndex)
    {
        auto &directions = myOutMeasureData.staves.at(staffIndex).directions;
        auto &countAtLastElement = myDirectionCountsAtLastElement.at(staffIndex);
        if (myLastGraceNote.has_value() && static_cast<std::size_t>(myLastGraceNote->staff) == staffIndex)
        {
            for (auto direction = directions.begin() + static_cast<std::ptrdiff_t>(countAtLastElement);
                 direction != directions.end(); ++direction)
            {
                if (direction->tickTimePosition == myLastGraceNote->tick)
                {
                    direction->graceNotePosition =
                        api::GraceNotePosition{myLastGraceNote->voice, myLastGraceNote->gracesThrough};
                }
            }
        }
        countAtLastElement = directions.size();
    }
}

// A <backup> starts another voice. Between backups, MusicXML can also change voice from one note to
// the next with nothing but the <voice> text, the next note starting where the last one ended.
//
// This returns the voice a note goes into, as its key in the staff's voices map. It looks at the
// notes of the same staff since the last <backup> in the measure, or since the start of the measure
// when there has not been one. Each different <voice> text among those notes gets a voice of its
// own, and the note goes into the voice for its text. For example, three notes labelled 4, 5 and 4
// make two voices: the first and third notes are in one, and the middle note is in the other. When
// those notes name at most one voice (they all have the same text, or none of them has a <voice>),
// they are all one voice. The header calls each of these voices a group. scanForCrossStaffHomes
// splits voices by the same rules, so a change here belongs there too.
//
// Notes with the same text are one voice, even when the program that wrote them meant two. They
// follow one another in time, so they never overlap, and neither stems nor anything else in the
// file says reliably where one voice would end.
int MeasureReader::findVoiceBucket(int staff, bool isChordContinuation, const std::string &voiceText) const
{
    auto &staffGroups = myVoiceGroups[staff];

    if (staffGroups.run != myCurrentCursor.voiceIndex)
    {
        staffGroups = StaffVoiceGroups{};
        staffGroups.run = myCurrentCursor.voiceIndex;
    }

    auto &groups = staffGroups.groups;
    const auto findGroup = [&](auto isMatch) { return std::find_if(groups.begin(), groups.end(), isMatch); };
    auto group = groups.end();

    if (isChordContinuation || voiceText.empty())
    {
        // A <chord/> note sounds with the note before it and so is in its voice, whatever its own
        // <voice> says. A note without a <voice> continues the voice of the note before it.
        group = findGroup([&](const VoiceGroup &g) { return g.bucket == staffGroups.previousNoteBucket; });
    }
    else
    {
        group = findGroup([&](const VoiceGroup &g) { return g.name == voiceText; });

        // While the run's notes so far have not named their voice, this note names it. Otherwise
        // a name the run has not seen yet starts another voice.
        if (group == groups.end() && !(groups.size() == 1 && groups.front().name.empty()))
        {
            groups.push_back(VoiceGroup{voiceText, myNextVoiceBucket});
            ++myNextVoiceBucket;
            group = std::prev(groups.end());
        }
        else if (group == groups.end())
        {
            group = groups.begin();
        }
    }

    if (group == groups.end())
    {
        // the first note of the run
        groups.push_back(VoiceGroup{"", myNextVoiceBucket});
        ++myNextVoiceBucket;
        group = std::prev(groups.end());
    }

    // As with VoiceData::label, the first note that names the voice names it for all of them.
    if (group->name.empty())
    {
        group->name = voiceText;
    }

    staffGroups.previousNoteBucket = group->bucket;
    return group->bucket;
}

// Fills myCrossStaffHomes: the staff that should contain a note, for the notes where that can be
// another staff than the one the note is drawn on.
//
// The notes of a beam group that crosses staves stay together on one staff.
//
// A run of grace notes goes to the staff of its main note when it clearly leads into that note. The
// main note is the next note of the same voice that is not a grace note, and it has to start where the
// grace notes stand. The whole run stays on the staves it is drawn on when:
// - it does not have a main note in the measure, or a rest comes next.
// - one of its grace notes ends the note before it. That is the case when it takes its time from the
//   note before and not from the note after.
// - two grace chords in a row are drawn on different staves. In one voice they would become one
//   chord, because NoteData::isChord does not say where a chord starts.
void MeasureReader::scanForCrossStaffHomes() const
{
    if (myCurrentCursor.getNumStaves() < 2)
    {
        return;
    }

    // an open level-1 beam group in one voice: the musicData indices of its non-chord,
    // non-grace member notes and the set of staves those members name
    struct OpenGroup
    {
        std::vector<size_t> memberIndices;
        std::set<int> staves;
        int beginStaffIndex = 0;
    };

    // One voice since the last <backup>, split by <voice> text the way findVoiceBucket splits
    // them, except that it is not split by staff, because a cross-staff group's notes name
    // different staves. key is unique within the measure.
    struct ScanVoice
    {
        std::string name;
        int key = 0;
    };

    // A grace note or a grace chord: the musicData index of its first note, its voice, the staff its
    // first note is drawn on, and whether it ends the note before it.
    struct ScanGrace
    {
        size_t noteIndex = 0;
        int voiceKey = 0;
        int staffIndex = 0;
        bool isChord = false;
        bool isEndOfPreviousNote = false;
    };

    // A grace note or chord and the note it leads into, with the staff that note names. Indices are
    // musicData indices.
    struct GraceAndMain
    {
        size_t graceIndex = 0;
        size_t mainIndex = 0;
        int mainStaffIndex = 0;
    };

    std::vector<ScanGrace> openGraces;      // the grace notes since time last moved
    std::vector<GraceAndMain> gracesOfMain; // the grace notes that lead into a note

    std::map<int, OpenGroup> openGroups; // key: ScanVoice::key
    std::map<int, int> stickyHomes;      // ScanVoice::key -> the voice's current home staff
    std::vector<ScanVoice> runVoices;    // the voices since the last <backup>
    int previousVoiceKey = -1;           // the voice of the previous note since the last <backup>
    int nextVoiceKey = 0;
    bool isBackupInProgress = false;

    // the voice a note belongs to, following the rules of findVoiceBucket
    const auto findNoteVoice = [&](bool isChordContinuation, const std::string &voiceText) {
        const auto findVoice = [&](auto isMatch) { return std::find_if(runVoices.begin(), runVoices.end(), isMatch); };
        auto voice = runVoices.end();

        if (isChordContinuation || voiceText.empty())
        {
            voice = findVoice([&](const ScanVoice &v) { return v.key == previousVoiceKey; });
        }
        else
        {
            voice = findVoice([&](const ScanVoice &v) { return v.name == voiceText; });

            if (voice == runVoices.end() && runVoices.size() == 1 && runVoices.front().name.empty())
            {
                voice = runVoices.begin();
            }
        }

        if (voice == runVoices.end())
        {
            runVoices.push_back(ScanVoice{voiceText, nextVoiceKey});
            ++nextVoiceKey;
            voice = std::prev(runVoices.end());
        }

        if (voice->name.empty())
        {
            voice->name = voiceText;
        }

        previousVoiceKey = voice->key;
        return voice->key;
    };

    // a properly closed group that names more than one staff is a cross-staff group; its
    // home is the staff the voice was on when the group began (or, when the group is the
    // voice's first sighting, the staff of the group's first note)
    const auto closeGroup = [this, &stickyHomes](int inVoiceKey, const OpenGroup &inGroup) {
        if (inGroup.staves.size() > 1)
        {
            const auto sticky = stickyHomes.find(inVoiceKey);
            const int home = sticky == stickyHomes.cend() ? inGroup.beginStaffIndex : sticky->second;
            for (const auto memberIndex : inGroup.memberIndices)
            {
                myCrossStaffHomes[memberIndex] = home;
            }
            stickyHomes[inVoiceKey] = home;
        }
        else if (!inGroup.staves.empty())
        {
            stickyHomes[inVoiceKey] = *inGroup.staves.cbegin();
        }
    };

    const auto isEndOfPreviousNote = [](const NoteReader &inGrace) {
        return inGrace.getGraceStealTimePrevious().has_value() && !inGrace.getGraceStealTimeFollowing().has_value();
    };

    // whether a run of grace notes clearly leads into the note after it
    const auto isLeadingIn = [](const std::vector<ScanGrace> &inRun) {
        const bool isEnd = std::any_of(inRun.cbegin(), inRun.cend(),
                                       [](const ScanGrace &inGrace) { return inGrace.isEndOfPreviousNote; });
        const auto chordsToJoin =
            std::adjacent_find(inRun.cbegin(), inRun.cend(), [](const ScanGrace &inLeft, const ScanGrace &inRight) {
                return inLeft.isChord && inRight.isChord && inLeft.staffIndex != inRight.staffIndex;
            });
        return !isEnd && chordsToJoin == inRun.cend();
    };

    const auto mdcSpan = myPartwiseMeasure.musicData();

    for (size_t mdcIndex = 0; mdcIndex < mdcSpan.size(); ++mdcIndex)
    {
        const auto &mdc = mdcSpan[mdcIndex];

        // a grace note leads into a note that starts where the grace note stands
        if (mdc.isBackup() || mdc.isForward())
        {
            openGraces.clear();
        }

        if (mdc.isBackup())
        {
            // mirror parseBackup's rule: a run of <backup>s starts the voices over once
            if (!isBackupInProgress)
            {
                runVoices.clear();
                previousVoiceKey = -1;
            }
            isBackupInProgress = true;
            continue;
        }

        if (mdc.isListening())
        {
            // mirror parseMusicDataChoice, which skips listening without touching the
            // backup-in-progress flag
            continue;
        }

        // A <forward> does not end an open beam group: a beam can span a rest, and the rest can be
        // written as a <forward>.
        if (!mdc.isNote())
        {
            isBackupInProgress = false;
            continue;
        }

        isBackupInProgress = false;
        const NoteReader reader{mdc.asNote()};
        const int voiceKey = findNoteVoice(reader.getIsChord(), reader.getVoiceLabel());

        if (reader.getIsChord())
        {
            // <chord> members follow the bucket of the note they chord with (decided in parseNote)
            if (reader.getIsGrace() && !openGraces.empty())
            {
                auto &grace = openGraces.back();
                grace.isChord = true;
                grace.isEndOfPreviousNote = grace.isEndOfPreviousNote || isEndOfPreviousNote(reader);
            }
            continue;
        }

        int wireStaffIndex = reader.getStaffNumber() - 1;

        if (wireStaffIndex < 0)
        {
            wireStaffIndex = 0;
        }

        if (reader.getIsGrace())
        {
            // grace notes beam among themselves, so they are not part of a beam group here
            openGraces.push_back(ScanGrace{mdcIndex, voiceKey, wireStaffIndex, false, isEndOfPreviousNote(reader)});
            continue;
        }

        // The note takes the grace notes of its voice. It also moves time on, so grace notes of
        // another voice that are still open here do not lead into a note.
        std::erase_if(openGraces, [&](const ScanGrace &inGrace) { return inGrace.voiceKey != voiceKey; });
        if (!reader.getIsRest() && isLeadingIn(openGraces))
        {
            for (const auto &grace : openGraces)
            {
                gracesOfMain.push_back(GraceAndMain{grace.noteIndex, mdcIndex, wireStaffIndex});
            }
        }
        openGraces.clear();

        const auto &coreBeams = reader.getBeams();
        const auto beamOne =
            coreBeams.empty() ? api::Beam::unspecified : myConverter.convert(coreBeams.front().value());

        if (beamOne == api::Beam::begin)
        {
            OpenGroup group;
            group.beginStaffIndex = wireStaffIndex;
            group.memberIndices.push_back(mdcIndex);
            group.staves.insert(wireStaffIndex);
            openGroups[voiceKey] = std::move(group);
            continue;
        }

        const auto openGroupIter = openGroups.find(voiceKey);
        const bool continuesGroup =
            (beamOne == api::Beam::extend || beamOne == api::Beam::end) && openGroupIter != openGroups.cend();

        if (continuesGroup)
        {
            openGroupIter->second.memberIndices.push_back(mdcIndex);
            openGroupIter->second.staves.insert(wireStaffIndex);

            if (beamOne == api::Beam::end)
            {
                closeGroup(voiceKey, openGroupIter->second);
                openGroups.erase(openGroupIter);
            }
            continue;
        }

        // an unbeamed note (or an orphan or hooked level-1 beam value) interrupts any open
        // group and moves the voice's home to its own staff
        openGroups.erase(voiceKey);
        stickyHomes[voiceKey] = wireStaffIndex;
    }

    // The home of a main note in a cross-staff beam group is known only when the group closes, so
    // the grace notes get theirs last.
    for (const auto &grace : gracesOfMain)
    {
        const auto mainHome = myCrossStaffHomes.find(grace.mainIndex);
        myCrossStaffHomes[grace.graceIndex] =
            mainHome == myCrossStaffHomes.cend() ? grace.mainStaffIndex : mainHome->second;
    }
}

void MeasureReader::parseBackup(const core::Backup &inMxBackup) const
{
    if (!(myCurrentCursor.isBackupInProgress))
    {
        ++myCurrentCursor.voiceIndex;
    }

    myCurrentCursor.isBackupInProgress = true;
    myFiguredBassTicks = 0;

    // a chord cannot straddle a timeline jump
    myPreviousNoteBucketStaffIndex = -1;
    myLastGraceNote.reset();
    reportRoundedDuration("backup", static_cast<double>(inMxBackup.duration().value().value()),
                          measureLocation(myCurrentCursor));
    const int backupAmount = myCurrentCursor.convertDurationToGlobalTickScale(inMxBackup.duration());
    advanceTickTimePosition(-1 * backupAmount);

    if (myCurrentCursor.tickTimePosition < 0)
    {
        auto problemAmount = myCurrentCursor.tickTimePosition * -1;
        advanceTickTimePosition(problemAmount);
        myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted,
                             measureLocation(myCurrentCursor),
                             "backup moves before the start of the measure; using the measure start");
    }
}

void MeasureReader::parseForward(const core::Forward &inMxForward) const
{
    // <forward>/<backup> are pure wire cursor mechanics with no api home (design principle:
    // store absolute tick positions, not running state), so their own optional <voice>/<staff>
    // children are deliberately not read here either. The writer regenerates whatever
    // <forward>/<backup> the tick math requires; it never has one to carry a voice/staff value
    // forward from, so a source's <forward>/<backup> voice/staff is expected to not round-trip.
    myFiguredBassTicks = 0;

    // a chord cannot straddle a timeline jump
    myPreviousNoteBucketStaffIndex = -1;
    myLastGraceNote.reset();
    reportRoundedDuration("forward", static_cast<double>(inMxForward.duration().value().value()),
                          measureLocation(myCurrentCursor));
    const int forwardAmount = myCurrentCursor.convertDurationToGlobalTickScale(inMxForward.duration());
    advanceTickTimePosition(forwardAmount);
}

void MeasureReader::parseDirection(const core::Direction &inDirection) const
{
    DirectionReader reader{inDirection, myCurrentCursor, myDiagnostics};
    auto directionData = reader.getDirectionData();

    // make an adjustment if the directionData refers to a non-existent staff
    size_t staffIndex = 0;
    bool isStaffIndexSpecified = inDirection.staff().has_value();
    bool isStaffIndexInsane = false;

    if (isStaffIndexSpecified)
    {
        staffIndex = static_cast<size_t>(inDirection.staff()->value() - 1);
    }

    isStaffIndexInsane = staffIndex >= myOutMeasureData.staves.size();

    if (isStaffIndexSpecified && isStaffIndexInsane)
    {
        myDiagnostics.report(
            api::Severity::warning, api::DiagnosticCode::valueAdjusted, measureLocation(myCurrentCursor),
            "direction staff number " + inDirection.staff()->toString() + " is out of range; using staff 1");
    }

    if (!isStaffIndexSpecified || isStaffIndexInsane)
    {
        staffIndex = 0;
        directionData.isStaffValueSpecified = false;
    }
    else
    {
        directionData.isStaffValueSpecified = true;
    }

    // in-case we made a mistake in the code above which calculates the staffIndex
    // make a final check to see if the staffIndex is in-bounds - throw if stupid
    MX_ASSERT(staffIndex < myOutMeasureData.staves.size());
    auto &staff = myOutMeasureData.staves.at(staffIndex);
    staff.directions.emplace_back(std::move(directionData));
}

std::optional<api::TransposeData> MeasureReader::parseAttributes(const core::Attributes &inMxAttributes) const
{
    // if we are parsing the first measure of the part, then we need to return transpose information
    std::optional<api::TransposeData> transpose;

    if (inMxAttributes.divisions().has_value())
    {
        const auto newDivisionsValueDecimal = static_cast<double>(inMxAttributes.divisions()->value().value());

        // divisions that round to 0 read as 1 rather than dividing durations by 0
        const int ticksPerQuarter = std::max(static_cast<int>(std::ceil(newDivisionsValueDecimal - 0.5)), 1);

        if (static_cast<double>(ticksPerQuarter) != newDivisionsValueDecimal)
        {
            myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted,
                                 measureLocation(myCurrentCursor),
                                 "divisions " + core::formatDouble(newDivisionsValueDecimal) + " rounded to " +
                                     std::to_string(ticksPerQuarter));
        }

        myCurrentCursor.ticksPerQuarter = ticksPerQuarter;
    }

    // TODO - continue work on measure numbering and style etc
    for (const auto &measureStyle : inMxAttributes.measureStyle())
    {
        int staffIndex = api::INDEX_UNSPECIFIED;
        if (measureStyle.number().has_value())
        {
            staffIndex = measureStyle.number()->value() - 1;
        }

        if (!measureStyle.choice().isMultipleRest())
        {
            myMeasureStyleEvents.push_back(MeasureStyleEvent{myCurrentCursor.tickTimePosition, staffIndex,
                                                             measureStyle.choice(),
                                                             readMeasureStyleFormatting(measureStyle)});
            continue;
        }

        std::optional<int> restStaffIndex;
        if (staffIndex >= myCurrentCursor.getNumStaves())
        {
            myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted,
                                 measureLocation(myCurrentCursor),
                                 "multiple-rest staff number " + std::to_string(staffIndex + 1) +
                                     " is out of range; applying it to all staves");
        }
        else if (staffIndex >= 0)
        {
            restStaffIndex = staffIndex;
        }

        // MeasureData holds one multiple rest, for one staff or for all of them. A second one that
        // names other staves replaces the first.
        auto &rest = myOutMeasureData.multiMeasureRest;
        if (rest.has_value() && rest->staffIndex != restStaffIndex)
        {
            const auto describeStaff = [](const std::optional<int> &index) {
                return index.has_value() ? "staff " + std::to_string(*index + 1) : std::string{"every staff"};
            };
            myDiagnostics.report(
                api::Severity::warning, api::DiagnosticCode::droppedData, measureLocation(myCurrentCursor),
                "the multiple rest for " + describeStaff(rest->staffIndex) + " is not read; the multiple rest for " +
                    describeStaff(restStaffIndex) + " replaces it");
        }

        // The count is at least 1: mx::core raises a lower count to 1 when it parses the file.
        const auto &mr = measureStyle.choice().asMultipleRest();
        auto restFormatting = readMeasureStyleFormatting(measureStyle);
        api::MultiMeasureRestData restData;
        restData.measures = mr.value().value();
        restData.staffIndex = restStaffIndex;
        restData.fontData = std::move(restFormatting.fontData);
        restData.color = std::move(restFormatting.color);
        restData.id = getId(measureStyle);
        if (mr.useSymbols().has_value())
        {
            restData.useSymbols = mr.useSymbols()->tag() == core::YesNo::Tag::yes ? api::Bool::yes : api::Bool::no;
        }
        rest = std::move(restData);
    }

    for (const auto &key : inMxAttributes.key())
    {
        const auto &keyChoiceObj = key.choice();
        const auto keyType = keyChoiceObj.kind();

        if (keyType == core::KeyChoice::Kind::nonTraditionalKey)
        {
            api::KeyData keyData;
            const auto nonTraditionalKeyParts = keyChoiceObj.asNonTraditionalKey();
            for (const auto &nonTraditionalKeyPart : nonTraditionalKeyParts)
            {
                api::KeyComponent keyComponent{};

                // A key-accidental of other is not supported and is read as none.
                if (nonTraditionalKeyPart.keyAccidental().has_value() &&
                    nonTraditionalKeyPart.keyAccidental()->value() != core::AccidentalValue::other())
                {
                    keyComponent.accidental = myConverter.convert(nonTraditionalKeyPart.keyAccidental()->value());
                }

                const auto alter = nonTraditionalKeyPart.keyAlter().value().value();
                if (alter != 0.0)
                {
                    const auto semitoneAndCents = Converter::convertToSemitonesAndCents(alter);
                    keyComponent.alter = semitoneAndCents.first;
                    keyComponent.cents = semitoneAndCents.second;
                }

                keyComponent.step = myConverter.convert(nonTraditionalKeyPart.keyStep());
                keyData.nonTraditional.emplace_back(keyComponent);
            }

            if (key.printObject().has_value())
            {
                keyData.printObject = myConverter.convert(*key.printObject());
            }
            keyData.id = getId(key);
            myOutMeasureData.keys.emplace_back(std::move(keyData));
            continue;
        }

        api::KeyData keyData;
        // TODO - do position attributes
        const auto &traditionalKey = keyChoiceObj.asTraditionalKey();

        if (key.number().has_value())
        {
            keyData.staffIndex = key.number()->value() - 1;
            if (keyData.staffIndex > myCurrentCursor.getNumStaves() - 1)
            {
                myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted,
                                     measureLocation(myCurrentCursor),
                                     "key staff number " + std::to_string(keyData.staffIndex + 1) +
                                         " is out of range; applying it to all staves");
                keyData.staffIndex = api::INDEX_UNSPECIFIED;
            }
        }

        keyData.fifths = traditionalKey.fifths().value();
        if (traditionalKey.cancel().has_value())
        {
            keyData.cancel = traditionalKey.cancel()->value().value();
            if (traditionalKey.cancel()->location().has_value())
            {
                keyData.cancelLocation = myConverter.convert(*traditionalKey.cancel()->location());
            }
        }

        if (traditionalKey.mode().has_value())
        {
            keyData.mode = myConverter.convert(*traditionalKey.mode());
        }
        keyData.tickTimePosition = myCurrentCursor.tickTimePosition;
        if (key.printObject().has_value())
        {
            keyData.printObject = myConverter.convert(*key.printObject());
        }
        keyData.id = getId(key);

        myOutMeasureData.keys.emplace_back(std::move(keyData));
    }
    importStaffDetails(inMxAttributes);
    importClefs(inMxAttributes.clef());

    if (inMxAttributes.partSymbol().has_value())
    {
        const auto &ps = *inMxAttributes.partSymbol();
        api::PartSymbolData psData;
        psData.value = myConverter.convert(ps.value());
        if (ps.topStaff().has_value())
        {
            psData.topStaff = ps.topStaff()->value();
        }
        if (ps.bottomStaff().has_value())
        {
            psData.bottomStaff = ps.bottomStaff()->value();
        }
        myOutMeasureData.partSymbol = psData;
    }

    if (inMxAttributes.choice().isTranspose() && !inMxAttributes.choice().asTranspose().empty())
    {
        const auto transposeVec = inMxAttributes.choice().asTranspose();

        // The very first transpose at measure 0/tick 0 is (still, unconditionally) treated as a
        // property of the part rather than the measure. This selection logic is unchanged.
        if (myCurrentCursor.measureIndex == 0 && myCurrentCursor.tickTimePosition == 0)
        {
            const auto &coreTranspose = transposeVec.front();
            transpose = Converter::convertToTransposeData(coreTranspose);
        }

        // Additionally and independently, every <transpose> element found anywhere is recorded
        // onto the measure's transpositions list.
        for (const auto &coreTranspose : transposeVec)
        {
            auto transposeData = Converter::convertToTransposeData(coreTranspose);

            if (coreTranspose.number().has_value())
            {
                transposeData.staffIndex = coreTranspose.number()->value() - 1;
                if (transposeData.staffIndex > myCurrentCursor.getNumStaves() - 1)
                {
                    myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted,
                                         measureLocation(myCurrentCursor),
                                         "transpose staff number " + std::to_string(transposeData.staffIndex + 1) +
                                             " is out of range; applying it to all staves");
                    transposeData.staffIndex = api::INDEX_UNSPECIFIED;
                }
            }

            transposeData.tickTimePosition = myCurrentCursor.tickTimePosition;
            transposeData.id = getId(coreTranspose);
            myOutMeasureData.transpositions.emplace_back(std::move(transposeData));
        }
    }

    if (inMxAttributes.choice().isForPart())
    {
        for (const auto &coreForPart : inMxAttributes.choice().asForPart())
        {
            importForPart(coreForPart);
        }
    }
    return transpose;
}

void MeasureReader::importForPart(const core::ForPart &inForPart) const
{
    const auto interval = Converter::convertToTransposeData(inForPart.partTranspose().transpose());
    api::ForPartData forPartData;
    forPartData.chromatic = interval.chromatic;
    forPartData.diatonic = interval.diatonic;

    if (inForPart.partClef().has_value())
    {
        const auto &clefGroup = inForPart.partClef()->clef();
        api::PartClefData partClefData;
        partClefData.symbol = myConverter.convert(clefGroup.sign());
        partClefData.line = clefGroup.line().has_value() ? clefGroup.line()->value()
                                                         : measureReaderDefaultClefLine(partClefData.symbol);
        partClefData.octaveChange = clefGroup.clefOctaveChange().value_or(api::DEFAULT_CLEF_OCTAVE_CHANGE);
        forPartData.partClef = partClefData;
    }

    if (inForPart.number().has_value())
    {
        forPartData.staffIndex = inForPart.number()->value() - 1;
        if (forPartData.staffIndex > myCurrentCursor.getNumStaves() - 1)
        {
            myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted,
                                 measureLocation(myCurrentCursor),
                                 "for-part staff number " + std::to_string(forPartData.staffIndex + 1) +
                                     " is out of range; applying it to all staves");
            forPartData.staffIndex = api::INDEX_UNSPECIFIED;
        }
    }

    forPartData.tickTimePosition = myCurrentCursor.tickTimePosition;
    forPartData.id = getId(inForPart);
    myOutMeasureData.forParts.emplace_back(std::move(forPartData));
}

void MeasureReader::parseHarmony(const core::Harmony &inHarmony) const
{
    DirectionReader reader{inHarmony, myCurrentCursor, myDiagnostics};
    auto directionData = reader.getDirectionData();

    // make an adjustment if the directionData refers to a non-existent staff
    size_t staffIndex = 0;
    bool isStaffIndexSpecified = inHarmony.staff().has_value();
    bool isStaffIndexInsane = false;

    if (isStaffIndexSpecified)
    {
        staffIndex = static_cast<size_t>(inHarmony.staff()->value() - 1);
    }

    isStaffIndexInsane = staffIndex >= myOutMeasureData.staves.size();

    if (isStaffIndexSpecified && isStaffIndexInsane)
    {
        myDiagnostics.report(
            api::Severity::warning, api::DiagnosticCode::valueAdjusted, measureLocation(myCurrentCursor),
            "harmony staff number " + inHarmony.staff()->toString() + " is out of range; using staff 1");
    }

    if (!isStaffIndexSpecified || isStaffIndexInsane)
    {
        staffIndex = 0;
        directionData.isStaffValueSpecified = false;
    }
    else
    {
        directionData.isStaffValueSpecified = true;
    }

    MX_ASSERT(staffIndex < myOutMeasureData.staves.size());
    auto &staff = myOutMeasureData.staves.at(staffIndex);
    staff.directions.emplace_back(std::move(directionData));
}

void MeasureReader::parseFiguredBass(const core::FiguredBass &inMxFiguredBass, const core::Note *nextNotePtr) const
{
    if (myOutMeasureData.staves.empty())
    {
        return;
    }

    api::FiguredBassData figuredBass;

    for (const auto &figure : inMxFiguredBass.figure())
    {
        figuredBass.figures.emplace_back(parseFigure(figure));
    }

    if (inMxFiguredBass.parentheses().has_value())
    {
        figuredBass.parentheses =
            inMxFiguredBass.parentheses()->tag() == core::YesNo::Tag::yes ? api::Bool::yes : api::Bool::no;
    }

    if (inMxFiguredBass.duration().has_value())
    {
        reportRoundedDuration("figured-bass", static_cast<double>(inMxFiguredBass.duration()->value().value()),
                              measureLocation(myCurrentCursor));
        figuredBass.durationTimeTicks = myCurrentCursor.convertDurationToGlobalTickScale(*inMxFiguredBass.duration());
    }

    figuredBass.id = getId(inMxFiguredBass);
    figuredBass.positionData = impl::getPositionData(inMxFiguredBass);
    figuredBass.printData = impl::getPrintData(inMxFiguredBass);
    figuredBass.level = impl::getLevel(inMxFiguredBass.editorial());
    figuredBass.footnote = impl::getFootnote(inMxFiguredBass.editorial());

    // Several figured basses before one note are the changes of figures under it. Each one starts when
    // the <duration> of the one before it ends.
    auto direction = api::DirectionData{};
    direction.tickTimePosition = myCurrentCursor.tickTimePosition + myFiguredBassTicks;
    direction.placement = api::Placement::below;
    direction.isStaffValueSpecified = true;
    myFiguredBassTicks += std::max(figuredBass.durationTimeTicks, 0);

    if (nextNotePtr)
    {
        direction.voice = NoteReader{*nextNotePtr}.getVoiceNumber();
    }

    direction.figuredBasses.emplace_back(std::move(figuredBass));

    const auto staffIndex = figuredBassStaffIndex(myCurrentCursor, myOutMeasureData, nextNotePtr);
    myOutMeasureData.staves.at(static_cast<size_t>(staffIndex)).directions.emplace_back(std::move(direction));
}

void MeasureReader::parsePrint(const core::Print &inMxPrint) const
{
    // The breaks and the system, page and staff layout of a <print> describe a system or a page, and
    // ScoreReader reads them into ScoreData::systems and ScoreData::pages. The measure numbering, the
    // part name displays and the id belong to this part, and are read here. MeasureData holds one
    // print id, so a later <print> in the same measure replaces the id of an earlier one, as it
    // replaces its measure numbering.
    const auto printId = getId(inMxPrint);
    if (printId.has_value())
    {
        if (myOutMeasureData.printId.has_value())
        {
            myDiagnostics.report(
                api::Severity::error, api::DiagnosticCode::droppedData, measureLocation(myCurrentCursor),
                "print id \"" + myOutMeasureData.printId->value() +
                    "\" is not kept; a later print in the measure has id \"" + printId->value() + "\"");
        }
        myOutMeasureData.printId = printId;
    }

    if (inMxPrint.measureNumbering().has_value())
    {
        const auto &measureNumbering = *inMxPrint.measureNumbering();
        myOutMeasureData.measureNumbering = myConverter.convertMeasureNumbering(measureNumbering.value());

        if (measureNumbering.multipleRestAlways().has_value())
        {
            myOutMeasureData.measureNumberingMultipleRestAlways =
                myConverter.convert(*measureNumbering.multipleRestAlways());
        }

        if (measureNumbering.multipleRestRange().has_value())
        {
            myOutMeasureData.measureNumberingMultipleRestRange =
                myConverter.convert(*measureNumbering.multipleRestRange());
        }

        if (measureNumbering.system().has_value())
        {
            myOutMeasureData.measureNumberingSystemRelation =
                myConverter.convertSystemRelation(*measureNumbering.system());
        }

        if (measureNumbering.staff().has_value())
        {
            // core staff numbers are one-based; the api index is zero-based.
            myOutMeasureData.measureNumberingStaffIndex = measureNumbering.staff()->value() - 1;
        }
    }

    if (inMxPrint.partNameDisplay().has_value())
    {
        myOutMeasureData.partNameDisplay = readNameDisplayData(*inMxPrint.partNameDisplay());
    }

    if (inMxPrint.partAbbreviationDisplay().has_value())
    {
        myOutMeasureData.partAbbreviationDisplay = readNameDisplayData(*inMxPrint.partAbbreviationDisplay());
    }
}

void MeasureReader::parseSound(const core::Sound &inMxSound) const
{
    auto soundData =
        readSoundData(inMxSound, myCurrentCursor.instrumentId, myDiagnostics, cursorLocation(myCurrentCursor));

    if (!soundData.isSpecified())
    {
        return;
    }

    if (myOutMeasureData.staves.empty())
    {
        return;
    }

    // A standalone <sound> has no <staff>; place it on staff 0 with isStaffValueSpecified = false
    // and no other direction content, so it round-trips as a standalone <sound> element.
    auto directionData = api::DirectionData{};
    directionData.tickTimePosition = myCurrentCursor.tickTimePosition;
    directionData.isStaffValueSpecified = false;
    directionData.isSoundDataSpecified = true;
    directionData.soundData = std::move(soundData);

    myOutMeasureData.staves.at(0).directions.emplace_back(std::move(directionData));
}

void MeasureReader::parseBarline(const core::Barline &inMxBarline) const
{
    auto barline = api::BarlineData{};
    auto loc = api::HorizontalAlignment::unspecified;
    auto style = api::BarlineType::unspecified;
    auto repeat = false;
    auto repeatTimes = 0;
    auto repeatDirection = api::RepeatDirection::unspecified;
    auto repeatAfterJump = api::Bool::unspecified;
    auto repeatWinged = api::RepeatWinged::unspecified;

    if (inMxBarline.location().has_value())
    {
        loc = myConverter.convertBarlinePlacement(*inMxBarline.location());
    }

    if (inMxBarline.barStyle().has_value())
    {
        style = myConverter.convert(inMxBarline.barStyle()->value());
    }

    // make a right-side barline last in the data
    if (loc == api::HorizontalAlignment::right)
    {
        barline.tickTimePosition = api::TICK_TIME_INFINITY;
    }
    else
    {
        barline.tickTimePosition = myCurrentCursor.tickTimePosition;
    }

    if (inMxBarline.ending().has_value())
    {
        const auto &mxEnding = *inMxBarline.ending();
        auto endingData = api::EndingData{};
        endingData.type = myConverter.convert(mxEnding.type());

        const auto numValues = mxEnding.number().values();
        endingData.numbers.assign(numValues.begin(), numValues.end());
        endingData.text = mxEnding.value();
        endingData.positionData = impl::getPositionData(mxEnding);

        if (mxEnding.endLength().has_value())
        {
            endingData.endLength = static_cast<double>(mxEnding.endLength()->value().value());
        }

        if (mxEnding.textX().has_value())
        {
            endingData.textX = static_cast<double>(mxEnding.textX()->value().value());
        }

        if (mxEnding.textY().has_value())
        {
            endingData.textY = static_cast<double>(mxEnding.textY()->value().value());
        }

        if (mxEnding.printObject().has_value())
        {
            endingData.printObject = myConverter.convert(*mxEnding.printObject());
        }

        barline.ending = std::move(endingData);
    }

    if (inMxBarline.repeat().has_value())
    {
        const auto &mxRepeat = *inMxBarline.repeat();
        repeat = true;
        repeatTimes = mxRepeat.times().value_or(core::NonNegativeInteger{0}).value();
        repeatDirection = myConverter.convert(mxRepeat.direction());

        if (mxRepeat.afterJump().has_value())
        {
            repeatAfterJump = myConverter.convert(*mxRepeat.afterJump());
        }

        if (mxRepeat.winged().has_value())
        {
            repeatWinged = myConverter.convert(*mxRepeat.winged());
        }
    }

    barline.barlineType = style;
    barline.location = loc;
    barline.repeat = repeat;
    barline.repeatTimes = repeatTimes;
    barline.repeatDirection = repeatDirection;
    barline.repeatAfterJump = repeatAfterJump;
    barline.repeatWinged = repeatWinged;
    barline.id = getId(inMxBarline);
    barline.level = getLevel(inMxBarline.editorial());
    barline.footnote = getFootnote(inMxBarline.editorial());
    myOutMeasureData.barlines.emplace_back(std::move(barline));
}

void MeasureReader::parseGrouping(const core::Grouping &inMxGrouping) const
{
    MX_UNUSED(inMxGrouping);
    // std::cout << "grouping is not supported" << std::endl;
}

void MeasureReader::parseLink(const core::Link &inMxLink) const
{
    MX_UNUSED(inMxLink);
    // std::cout << "link is not supported" << std::endl;
}

void MeasureReader::parseBookmark(const core::Bookmark &inMxBookmark) const
{
    MX_UNUSED(inMxBookmark);
    // std::cout << "bookmark is not supported" << std::endl;
}

void MeasureReader::importStaffDetails(const core::Attributes &inMxAttributes) const
{
    for (const auto &staffDetails : inMxAttributes.staffDetails())
    {
        api::StaffDetailsData entry;
        if (staffDetails.staffType().has_value())
        {
            entry.staffType = myConverter.convert(*staffDetails.staffType());
        }
        if (staffDetails.group().has_value())
        {
            entry.staffLines = staffDetails.group()->staffLines().value();
            for (const auto &lineDetail : staffDetails.group()->lineDetail())
            {
                api::LineDetailData outLineDetail;
                outLineDetail.line = lineDetail.line().value();
                if (lineDetail.width().has_value())
                {
                    outLineDetail.width = static_cast<double>(lineDetail.width()->value().value());
                }
                if (lineDetail.color().has_value())
                {
                    outLineDetail.color = impl::getColor(lineDetail);
                }
                if (lineDetail.lineType().has_value())
                {
                    outLineDetail.lineType = myConverter.convert(*lineDetail.lineType());
                }
                if (lineDetail.printObject().has_value())
                {
                    outLineDetail.printObject = myConverter.convert(*lineDetail.printObject());
                }
                entry.lineDetails.emplace_back(outLineDetail);
            }
        }
        for (const auto &staffTuning : staffDetails.staffTuning())
        {
            api::StaffTuningData outTuning;
            outTuning.line = staffTuning.line().value();
            readTuningGroup(staffTuning.tuning(), myConverter, outTuning);
            entry.staffTunings.emplace_back(outTuning);
        }
        if (staffDetails.capo().has_value())
        {
            entry.capo = staffDetails.capo()->value();
        }
        if (staffDetails.showFrets().has_value())
        {
            entry.showFrets = myConverter.convert(*staffDetails.showFrets());
        }
        if (staffDetails.staffSize().has_value())
        {
            entry.staffSize = staffDetails.staffSize()->value().value().value();
            if (staffDetails.staffSize()->scaling().has_value())
            {
                entry.staffScaling = staffDetails.staffSize()->scaling()->value().value();
            }
        }
        if (staffDetails.printObject().has_value())
        {
            entry.printObject = myConverter.convert(*staffDetails.printObject());
        }
        if (staffDetails.printSpacing().has_value())
        {
            entry.printSpacing = myConverter.convert(*staffDetails.printSpacing());
        }

        // An element with only a number, or with nothing, does not change the staff.
        if (isStaffDetailsEmpty(entry))
        {
            continue;
        }

        // Like a clef, a staff-details without a number belongs to the first staff.
        auto staffIndex = 0;
        if (staffDetails.number().has_value())
        {
            staffIndex = staffDetails.number()->value() - 1;
        }

        if (staffIndex < 0 || staffIndex >= static_cast<int>(myOutMeasureData.staves.size()))
        {
            myDiagnostics.report(
                api::Severity::error, api::DiagnosticCode::droppedData, measureLocation(myCurrentCursor),
                "staff-details staff number " + std::to_string(staffIndex + 1) + " is out of range; it is not read");
            continue;
        }

        const int tick = std::max(0, myCurrentCursor.tickTimePosition);
        entry.tickTimePosition = tick;
        auto &entries = myOutMeasureData.staves.at(static_cast<size_t>(staffIndex)).staffDetails;

        // Two elements that meet at one tick are one change. The entries stay in tick order.
        const auto sameTick =
            std::find_if(entries.begin(), entries.end(),
                         [tick](const api::StaffDetailsData &inEntry) { return inEntry.tickTimePosition == tick; });
        if (sameTick != entries.end())
        {
            for (const auto &name : mergeStaffDetails(*sameTick, entry))
            {
                auto location = measureLocation(myCurrentCursor);
                location.staffIndex = staffIndex;
                location.tickTimePosition = tick;
                myDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, std::move(location),
                                     "two staff-details for staff " + std::to_string(staffIndex + 1) + " at tick " +
                                         std::to_string(tick) + " both set " + name + "; the later one is kept");
            }
            continue;
        }

        const auto position = std::upper_bound(
            entries.begin(), entries.end(), tick,
            [](int inTick, const api::StaffDetailsData &inEntry) { return inTick < inEntry.tickTimePosition; });
        entries.insert(position, std::move(entry));
    }
}

void MeasureReader::importClefs(std::span<const core::Clef> inClefs) const
{
    for (const auto &clef : inClefs)
    {
        importClef(clef);
    }
}

void MeasureReader::importClef(const core::Clef &inClef) const
{
    api::ClefData clefData;
    clefData.tickTimePosition = myCurrentCursor.tickTimePosition;
    clefData.id = getId(inClef);
    auto converter = Converter{};
    clefData.symbol = converter.convert(inClef.clef().sign());

    if (inClef.clef().line().has_value())
    {
        clefData.line = inClef.clef().line()->value();
        clefData.isLineSpecified = true;
    }
    else
    {
        clefData.isLineSpecified = false;
        clefData.line = measureReaderDefaultClefLine(clefData.symbol);
    }

    if (inClef.clef().clefOctaveChange().has_value())
    {
        clefData.octaveChange = *inClef.clef().clefOctaveChange();
        clefData.isOctaveChangeSpecified = true;
    }
    else
    {
        clefData.octaveChange = 0;
        clefData.isOctaveChangeSpecified = false;
    }

    if (inClef.additional().has_value())
    {
        clefData.additional = converter.convert(*inClef.additional());
    }

    if (inClef.printObject().has_value())
    {
        clefData.printObject = converter.convert(*inClef.printObject());
    }

    const bool sourceHasNumber = inClef.number().has_value();
    int celfStaffIndex = sourceHasNumber ? inClef.number()->value() - 1 : 0;

    // PartReader counts clef numbers toward the staff count, so only a number below 1 is out of range
    if (celfStaffIndex < 0)
    {
        myDiagnostics.report(
            api::Severity::warning, api::DiagnosticCode::valueAdjusted, measureLocation(myCurrentCursor),
            "clef staff number " + std::to_string(celfStaffIndex + 1) + " is out of range; using staff 1");
        celfStaffIndex = 0;
    }

    // Auto rule (see ClefData::writeStaffNumber): include the number unless this is a single-staff
    // part carrying the implied 1 (staff index 0). Record an explicit override only when the source
    // diverges from that rule, so the common case stays unspecified.
    const bool autoIncludes = !(myCurrentCursor.getNumStaves() == 1 && celfStaffIndex == 0);
    if (sourceHasNumber && !autoIncludes)
    {
        clefData.writeStaffNumber = api::Bool::yes;
    }
    else if (!sourceHasNumber && autoIncludes)
    {
        clefData.writeStaffNumber = api::Bool::no;
    }

    if (myCurrentCursor.tickTimePosition == 0)
    {
        if (inClef.afterBarline().has_value())
        {
            if (inClef.afterBarline()->tag() == core::YesNo::Tag::yes)
            {
                clefData.location = api::ClefLocation::afterBarline;
            }
            else
            {
                clefData.location = api::ClefLocation::beforeBarline;
            }
        }
        else
        {
            clefData.location = api::ClefLocation::unspecified;
        }
    }
    else
    {
        clefData.location = api::ClefLocation::midMeasure;
    }
    insertClef(std::move(clefData), celfStaffIndex);
}

void MeasureReader::insertNoteData(api::NoteData &&noteData, int staff, int voice, const std::string &voiceLabel) const
{
    MX_ASSERT(staff >= 0);
    MX_ASSERT(static_cast<size_t>(staff) < myOutMeasureData.staves.size());
    auto &staffRef = myOutMeasureData.staves.at(static_cast<size_t>(staff));

    if (staffRef.voices.find(voice) == staffRef.voices.cend())
    {
        staffRef.voices[voice] = api::VoiceData{};
    }
    auto &voiceRef = staffRef.voices[voice];

    // The first note that names the voice names it for all of them. Notes without a <voice> get
    // the name of the voice they land in.
    if (voiceRef.label.empty())
    {
        voiceRef.label = voiceLabel;
    }

    voiceRef.notes.emplace_back(std::move(noteData));
}

void MeasureReader::insertClef(api::ClefData &&clefData, int staff) const
{
    MX_ASSERT(staff >= 0);
    MX_ASSERT(static_cast<size_t>(staff) < myOutMeasureData.staves.size());
    auto &staffRef = myOutMeasureData.staves.at(static_cast<size_t>(staff));
    staffRef.clefs.emplace_back(std::move(clefData));
}

void MeasureReader::consolidateVoicesForAllStaves() const
{
    for (auto &staff : myOutMeasureData.staves)
    {
        if (isUserRequestedVoiceNumberConsistentAcrossAllVoices(staff))
        {
            takeUserRequestedVoiceNumbers(staff);
        }
        else
        {
            collapseVoicesAutomatically(staff);
        }
    }

    dropRedundantVoiceLabels();
}

// A voice whose name is the number the writer would give it anyway does not need to carry one.
// Clearing those keeps VoiceData::label empty in the common case, where it stands for a voice
// name the index cannot express.
void MeasureReader::dropRedundantVoiceLabels() const
{
    for (auto &staff : myOutMeasureData.staves)
    {
        for (auto &voicePair : staff.voices)
        {
            if (voicePair.second.label == std::to_string(voicePair.first + 1))
            {
                voicePair.second.label.clear();
            }
        }
    }
}

void MeasureReader::takeUserRequestedVoiceNumbers(api::StaffData &staff) const
{
    std::map<int, api::VoiceData> newVoiceData;
    std::map<int, int> newVoiceKeys;
    for (auto &voicePair : staff.voices)
    {
        const int userRequestedVoiceNumber = getUserRequestedVoiceNumber(voicePair.second);
        MX_ASSERT(userRequestedVoiceNumber >= 1);
        newVoiceData[userRequestedVoiceNumber - 1] = std::move(voicePair.second);
        newVoiceKeys[voicePair.first] = userRequestedVoiceNumber - 1;
    }
    staff.voices = std::move(newVoiceData);
    renumberGraceNotePositions(staff, newVoiceKeys);
}

void MeasureReader::collapseVoicesAutomatically(api::StaffData &staff) const
{
    std::map<int, api::VoiceData> newVoiceData;
    std::map<int, int> newVoiceKeys;
    int newVoiceIndex = 0;
    for (auto &voicePair : staff.voices)
    {
        newVoiceData[newVoiceIndex] = std::move(voicePair.second);
        newVoiceKeys[voicePair.first] = newVoiceIndex;
        ++newVoiceIndex;
    }
    staff.voices = std::move(newVoiceData);
    renumberGraceNotePositions(staff, newVoiceKeys);
}

// Gives each direction's grace note position the voice key its voice has after renumbering.
void MeasureReader::renumberGraceNotePositions(api::StaffData &staff, const std::map<int, int> &inNewVoiceKeys)
{
    for (auto &direction : staff.directions)
    {
        if (!direction.graceNotePosition.has_value())
        {
            continue;
        }
        const auto newKey = inNewVoiceKeys.find(direction.graceNotePosition->voice);
        if (newKey == inNewVoiceKeys.cend())
        {
            direction.graceNotePosition.reset();
            continue;
        }
        direction.graceNotePosition->voice = newKey->second;
    }
}

bool MeasureReader::isUserRequestedVoiceNumberConsistent(const api::VoiceData &voiceData) const
{
    if (voiceData.notes.empty())
    {
        return true;
    }

    const int userRequestedVoiceNumber = voiceData.notes.front().userRequestedVoiceNumber;

    if (userRequestedVoiceNumber < 1)
    {
        return false;
    }

    for (const auto &note : voiceData.notes)
    {
        if (note.userRequestedVoiceNumber != userRequestedVoiceNumber)
        {
            return false;
        }
    }
    return true;
}

bool MeasureReader::isUserRequestedVoiceNumberConsistentAcrossAllVoices(const api::StaffData &staff) const
{
    std::set<int> userRequestedVoiceNumbers;
    for (const auto &voicePair : staff.voices)
    {
        if (!isUserRequestedVoiceNumberConsistent(voicePair.second))
        {
            return false;
        }
        const int userRequestedVoiceNumber = getUserRequestedVoiceNumber(voicePair.second);
        auto result = userRequestedVoiceNumbers.insert(userRequestedVoiceNumber);

        if (!result.second)
        {
            return false;
        }
    }
    return true;
}

int MeasureReader::getUserRequestedVoiceNumber(const api::VoiceData &voiceData) const
{
    if (voiceData.notes.empty())
    {
        return api::VALUE_UNSPECIFIED;
    }

    return voiceData.notes.front().userRequestedVoiceNumber;
}

void MeasureReader::advanceTickTimePosition(int amount) const
{
    myCurrentCursor.tickTimePosition += amount;
}

void MeasureReader::reportRoundedDuration(const char *element, double duration, api::Location location) const
{
    const double exactTicks = myCurrentCursor.convertDurationToExactGlobalTicks(duration);
    const int ticks = myCurrentCursor.convertDurationToGlobalTickScale(duration);

    if (std::abs(exactTicks - static_cast<double>(ticks)) > 1e-6)
    {
        myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted, std::move(location),
                             std::string{element} + " duration " + core::formatDouble(duration) + " is " +
                                 core::formatDouble(exactTicks) + " ticks; using " + std::to_string(ticks));
    }
}

void MeasureReader::reportBeamRepairs(const core::Note &inMxNote, const NoteReader &noteReader,
                                      const api::Location &location) const
{
    const auto beams = inMxNote.beam();
    std::set<int> numbers;
    int duplicateNumber = 0;

    for (const auto &beam : beams)
    {
        const int number = beam.number().has_value() ? beam.number()->value() : core::BeamLevel{}.value();
        if (!numbers.insert(number).second && duplicateNumber == 0)
        {
            duplicateNumber = number;
        }
    }

    if (duplicateNumber != 0)
    {
        const std::string duplicate = "a note has more than one beam number " + std::to_string(duplicateNumber);
        const auto droppedCount = beams.size() - noteReader.getBeams().size();

        if (droppedCount > 0)
        {
            myDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, location,
                                 duplicate + "; " + std::to_string(droppedCount) + " of its beams are not read");
        }
        else
        {
            myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted, location,
                                 duplicate + "; renumbering its beams");
        }
    }
    else if (!numbers.empty() && *numbers.crbegin() != static_cast<int>(numbers.size()))
    {
        myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted, location,
                             "a note's beam numbers do not count up from 1; renumbering its beams");
    }
}
} // namespace impl
} // namespace mx
