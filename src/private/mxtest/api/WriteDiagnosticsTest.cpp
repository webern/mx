// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// fromScore recoveries reported through Diagnostics. Each write produces the same
// document with or without a collection.

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/CurveData.h"
#include "mx/api/Diagnostics.h"
#include "mx/api/MarkData.h"
#include "mx/api/MusicXml.h"
#include "mx/api/ScoreData.h"
#include "mxtest/api/WrittenXml.h"

#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace mx::api;

inline ScoreData writeDiagnosticsScore(int measureCount)
{
    ScoreData score;
    score.ticksPerQuarter = 10;
    auto &part = score.parts.emplace_back();
    part.uniqueId = "P1";
    for (int i = 0; i < measureCount; ++i)
    {
        auto &measure = part.measures.emplace_back();
        auto &staff = measure.staves.emplace_back();
        auto &note = staff.voices[0].notes.emplace_back();
        note.pitchData.step = Step::c;
        note.pitchData.octave = 4;
        note.durationData.durationTimeTicks = 40;
        note.durationData.durationName = DurationName::whole;
    }
    return score;
}

inline NoteData &writeDiagnosticsNote(ScoreData &score, int measureIndex)
{
    return score.parts.front().measures.at(static_cast<size_t>(measureIndex)).staves.front().voices[0].notes.front();
}

inline Diagnostics writeDiagnostics(const ScoreData &score)
{
    Diagnostics diagnostics;
    const auto observed = fromScore(score, diagnostics);
    const auto silent = fromScore(score);
    REQUIRE(observed.ok());
    REQUIRE(silent.ok());

    std::ostringstream observedXml;
    std::ostringstream silentXml;
    REQUIRE(observed.value().writeToStream(observedXml).ok());
    REQUIRE(silent.value().writeToStream(silentXml).ok());
    CHECK_EQUAL(silentXml.str(), observedXml.str());
    return diagnostics;
}

inline void writeDiagnosticsCheck(const Diagnostic &diagnostic, DiagnosticCode code, const std::string &message)
{
    const Severity severity = code == DiagnosticCode::droppedData ? Severity::error : Severity::warning;
    CHECK(severity == diagnostic.severity);
    CHECK(code == diagnostic.code);
    CHECK_EQUAL(message, diagnostic.message);
}

TEST(cleanScoreReportsNothing, WriteDiagnostics)
{
    const auto diagnostics = writeDiagnostics(writeDiagnosticsScore(2));
    CHECK(diagnostics.all().empty());
}

T_END

TEST(scrubbedNoteIdIsReportedAtTheNote, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(2);
    writeDiagnosticsNote(score, 1).id = Id{"1 note"};

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    const auto &diagnostic = diagnostics.all().front();
    writeDiagnosticsCheck(diagnostic, DiagnosticCode::invalidValue, "id \"1 note\" is not a valid id; using \"note\"");
    CHECK_EQUAL(0, diagnostic.location.partIndex);
    CHECK_EQUAL(1, diagnostic.location.measureIndex);
    CHECK_EQUAL(0, diagnostic.location.staffIndex);
    CHECK_EQUAL(0, diagnostic.location.voiceIndex);
    CHECK_EQUAL(0, diagnostic.location.tickTimePosition);
}

T_END

TEST(scrubbedPartIdIsReportedAtThePart, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    score.parts.front().uniqueId = "1 P1";

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    const auto &diagnostic = diagnostics.all().front();
    writeDiagnosticsCheck(diagnostic, DiagnosticCode::invalidValue, "part id \"1 P1\" is not a valid id; using \"P1\"");
    CHECK_EQUAL(0, diagnostic.location.partIndex);
    CHECK_EQUAL(-1, diagnostic.location.measureIndex);
}

T_END

TEST(outOfRangeOctaveIsClamped, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    writeDiagnosticsNote(score, 0).pitchData.octave = 12;

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    writeDiagnosticsCheck(diagnostics.all().front(), DiagnosticCode::valueAdjusted,
                          "note octave 12 is out of range; using 9");
}

T_END

TEST(outOfRangeFrameNumbersAreClamped, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    auto &direction = score.parts.front().measures.front().staves.front().directions.emplace_back();
    direction.isStaffValueSpecified = true;
    auto &chord = direction.chords.emplace_back();
    chord.hasFrameData = true;
    chord.frameData.stringCount = 0;
    chord.frameData.notes.emplace_back().fretNumber = -2;

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 2);
    writeDiagnosticsCheck(diagnostics.all()[0], DiagnosticCode::valueAdjusted,
                          "frame string count 0 is out of range; using 1");
    CHECK_EQUAL(0, diagnostics.all()[0].location.measureIndex);
    CHECK_EQUAL(0, diagnostics.all()[0].location.staffIndex);
    writeDiagnosticsCheck(diagnostics.all()[1], DiagnosticCode::valueAdjusted,
                          "frame note fret -2 is out of range; using 0");
}

T_END

// Adds a harmony to the last measure, with one chord for each frame. A chord whose frame is nullopt
// does not have a frame.
inline void writeDiagnosticsAddHarmony(ScoreData &score, const std::vector<std::optional<FrameData>> &frames)
{
    auto &direction = score.parts.back().measures.back().staves.front().directions.emplace_back();
    direction.isStaffValueSpecified = true;
    direction.tickTimePosition = 20;
    for (const auto &frame : frames)
    {
        auto &chord = direction.chords.emplace_back();
        chord.chordKind = ChordKind::major;
        chord.hasFrameData = frame.has_value();
        chord.frameData = frame.value_or(FrameData{});
    }
}

// Checks that a diagnostic is at a harmony that writeDiagnosticsAddHarmony added. It is not about a
// voice.
inline void writeDiagnosticsCheckHarmonyLocation(const Diagnostic &diagnostic, int measureIndex)
{
    CHECK_EQUAL(0, diagnostic.location.partIndex);
    CHECK_EQUAL(measureIndex, diagnostic.location.measureIndex);
    CHECK_EQUAL(0, diagnostic.location.staffIndex);
    CHECK_EQUAL(-1, diagnostic.location.voiceIndex);
    CHECK_EQUAL(20, diagnostic.location.tickTimePosition);
}

inline FrameData writeDiagnosticsFrame(int fretCount)
{
    FrameData frame;
    frame.fretCount = fretCount;
    return frame;
}

inline std::string writeDiagnosticsXml(const ScoreData &score)
{
    const auto document = fromScore(score);
    REQUIRE(document.ok());
    std::ostringstream xml;
    REQUIRE(document.value().writeToStream(xml).ok());
    return xml.str();
}

// One report covers the harmony, however many frames are lost.
TEST(differentHarmonyFramesAreReportedOnce, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(2);
    writeDiagnosticsAddHarmony(
        score, {writeDiagnosticsFrame(3), writeDiagnosticsFrame(4), writeDiagnosticsFrame(5), std::nullopt});

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    const auto &diagnostic = diagnostics.all().front();
    writeDiagnosticsCheck(diagnostic, DiagnosticCode::droppedData,
                          "the chords of a harmony have different frames; only the frame of chord 3 is written");
    writeDiagnosticsCheckHarmonyLocation(diagnostic, 1);

    const mxtest::WrittenXml xml{writeDiagnosticsXml(score)};
    CHECK(xml.findWithText("frame-frets", {}, "5").has_value());
    CHECK(!xml.findWithText("frame-frets", {}, "3").has_value());
    CHECK(!xml.findWithText("frame-frets", {}, "4").has_value());
}

T_END

TEST(equalHarmonyFramesAreNotReported, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    writeDiagnosticsAddHarmony(score, {writeDiagnosticsFrame(5), writeDiagnosticsFrame(5)});

    CHECK(writeDiagnostics(score).all().empty());
    CHECK(mxtest::WrittenXml{writeDiagnosticsXml(score)}.findWithText("frame-frets", {}, "5").has_value());
}

T_END

TEST(harmonyChordWithoutFrameIsNotReported, WriteDiagnostics)
{
    for (const bool isFrameFirst : {true, false})
    {
        auto score = writeDiagnosticsScore(1);
        const std::optional<FrameData> frame = writeDiagnosticsFrame(5);
        writeDiagnosticsAddHarmony(score, {isFrameFirst ? frame : std::nullopt, isFrameFirst ? std::nullopt : frame});

        CHECK(writeDiagnostics(score).all().empty());
        CHECK(mxtest::WrittenXml{writeDiagnosticsXml(score)}.findWithText("frame-frets", {}, "5").has_value());
    }
}

T_END

// Only the frame that is written reports its own values. The first frame here has a string count
// and a fret that are out of range, and an id that is not valid.
TEST(lostHarmonyFrameDoesNotReportItsValues, WriteDiagnostics)
{
    auto lost = writeDiagnosticsFrame(4);
    lost.stringCount = 0;
    lost.notes.emplace_back().fretNumber = -2;
    lost.id = Id{"1 frame"};
    auto score = writeDiagnosticsScore(1);
    writeDiagnosticsAddHarmony(score, {lost, writeDiagnosticsFrame(-1)});

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 2);
    writeDiagnosticsCheck(diagnostics.all()[0], DiagnosticCode::droppedData,
                          "the chords of a harmony have different frames; only the frame of chord 2 is written");
    writeDiagnosticsCheck(diagnostics.all()[1], DiagnosticCode::valueAdjusted,
                          "frame fret count -1 is out of range; using 1");
    writeDiagnosticsCheckHarmonyLocation(diagnostics.all()[0], 0);
    writeDiagnosticsCheckHarmonyLocation(diagnostics.all()[1], 0);
}

T_END

// Every report about the written frame is at the harmony, like the report of a lost one.
TEST(writtenHarmonyFrameReportsItsValuesAtTheHarmony, WriteDiagnostics)
{
    auto frame = writeDiagnosticsFrame(-1);
    frame.id = Id{"1 frame"};
    frame.stringCount = 0;
    frame.isFirstFretSpecified = true;
    frame.firstFret = 0;
    frame.notes.emplace_back().fretNumber = -2;
    auto score = writeDiagnosticsScore(1);
    writeDiagnosticsAddHarmony(score, {frame});

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 5);
    for (const auto &diagnostic : diagnostics.all())
    {
        writeDiagnosticsCheckHarmonyLocation(diagnostic, 0);
    }
}

T_END

// A direction over the middle of a whole note, where no note starts or ends. Without an offset of its
// own it is written before the note with an <offset> that reaches its tick. With one it is written at
// its tick. Either way, each report about it is at the direction and not at the note, and does not name
// a voice, although the direction has one. Only the direction with an offset has a figured bass, because
// a direction with a figured bass is never written before the note.
TEST(directionBetweenNotesIsReportedAtItsTick, WriteDiagnostics)
{
    for (const bool hasOffset : {false, true})
    {
        const int staffIndex = hasOffset ? 0 : 1;
        auto score = writeDiagnosticsScore(1);
        auto &staves = score.parts.front().measures.front().staves;
        staves.push_back(staves.front());
        auto &direction = staves.at(static_cast<size_t>(staffIndex)).directions.emplace_back();
        direction.tickTimePosition = 20;
        direction.voice = 1;
        if (hasOffset)
        {
            direction.offset = 3;
        }
        direction.id = Id{"1 direction"};
        direction.directionTypes.emplace_back(DirectionChoice{WedgeStart{}});
        direction.isSoundDataSpecified = true;
        auto &swing = direction.soundData.swing.emplace();
        swing.isStraight = false;
        swing.ratioFirst = 0;
        swing.ratioSecond = 1;
        direction.chords.emplace_back().root = Step::unspecified;
        std::vector<std::string> expected{
            "wedge start has no matching stop",           "id \"1 direction\" is not a valid id; using \"direction\"",
            "wedge type is unspecified; using crescendo", "swing first 0 is out of range; using 1",
            "harmony root-step is unspecified; using C",
        };
        if (hasOffset)
        {
            auto &figuredBass = direction.figuredBasses.emplace_back();
            figuredBass.id = Id{"1 bass"};
            figuredBass.figures.emplace_back().figureNumber = "6";
            expected.push_back("id \"1 bass\" is not a valid id; using \"bass\"");
        }

        const auto diagnostics = writeDiagnostics(score);
        REQUIRE(diagnostics.all().size() == expected.size());
        for (size_t i = 0; i < expected.size(); ++i)
        {
            const auto &diagnostic = diagnostics.all()[i];
            CHECK_EQUAL(expected[i], diagnostic.message);
            CHECK_EQUAL(0, diagnostic.location.partIndex);
            CHECK_EQUAL(0, diagnostic.location.measureIndex);
            CHECK_EQUAL(staffIndex, diagnostic.location.staffIndex);
            CHECK_EQUAL(-1, diagnostic.location.voiceIndex);
            CHECK_EQUAL(20, diagnostic.location.tickTimePosition);
        }

        const mxtest::WrittenXml xml{writeDiagnosticsXml(score)};
        CHECK(xml.findWithText("offset", {{"sound", "yes"}}, "20").has_value() == !hasOffset);
        CHECK(xml.findWithText("offset", {}, "3").has_value() == hasOffset);
    }
}

T_END

TEST(outOfRangeSwingRatioIsClamped, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    auto &direction = score.parts.front().measures.front().staves.front().directions.emplace_back();
    direction.isSoundDataSpecified = true;
    SwingData swing;
    swing.isStraight = false;
    swing.ratioFirst = 2;
    direction.soundData.swing = swing;

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    writeDiagnosticsCheck(diagnostics.all().front(), DiagnosticCode::valueAdjusted,
                          "swing second 0 is out of range; using 1");
}

T_END

TEST(negativeFretMarkIsClamped, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    auto &mark = writeDiagnosticsNote(score, 0).noteAttachmentData.marks.emplace_back(MarkType::fret);
    mark.name = "-3";

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    writeDiagnosticsCheck(diagnostics.all().front(), DiagnosticCode::valueAdjusted, "fret -3 is out of range; using 0");
}

T_END

TEST(unspecifiedNoteTypeIsDefaulted, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    writeDiagnosticsNote(score, 0).durationData.durationName = DurationName::unspecified;

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    writeDiagnosticsCheck(diagnostics.all().front(), DiagnosticCode::missingValueDefaulted,
                          "note type is unspecified; using maxima");
}

T_END

TEST(pedalMarkOnANoteIsDropped, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    writeDiagnosticsNote(score, 0).noteAttachmentData.marks.emplace_back(MarkType::pedal);

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    writeDiagnosticsCheck(diagnostics.all().front(), DiagnosticCode::droppedData,
                          "a pedal mark on a note is not written; write it in a direction");
}

T_END

TEST(creditImageValignBaselineIsDropped, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    PageImageData img{};
    img.source = "logo.png";
    img.type = "image/png";
    img.positionData.verticalAlignment = VerticalAlignment::baseline;
    score.pageImageItems.push_back(img);

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    writeDiagnosticsCheck(diagnostics.all().front(), DiagnosticCode::droppedData,
                          "a credit-image valign of baseline is not written; an image has no baseline alignment");
}

T_END

TEST(partGroupSymbolPlacementAndAlignmentAreDropped, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    auto &group = score.partGroups.emplace_back();
    group.firstPartIndex = 0;
    group.lastPartIndex = 0;
    group.bracketType = BracketType::bracket;
    group.bracketPositionData.isDefaultXSpecified = true;
    group.bracketPositionData.defaultX = -10.0;
    group.bracketPositionData.placement = Placement::above;
    group.bracketPositionData.verticalAlignment = VerticalAlignment::top;

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    writeDiagnosticsCheck(
        diagnostics.all().front(), DiagnosticCode::droppedData,
        "a part group symbol's placement and alignment are not written; a group symbol has neither attribute");

    std::ostringstream xml;
    REQUIRE(fromScore(score).value().writeToStream(xml).ok());
    CHECK(xml.str().find(R"(default-x="-10")") != std::string::npos);
    CHECK(xml.str().find("placement=") == std::string::npos);
    CHECK(xml.str().find("valign=") == std::string::npos);
}

T_END

TEST(endingPlacementAndAlignmentAreDropped, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(2);
    auto &barline = score.parts.front().measures.at(1).barlines.emplace_back();
    barline.location = HorizontalAlignment::left;
    EndingData ending;
    ending.numbers = {2};
    ending.positionData.isDefaultYSpecified = true;
    ending.positionData.defaultY = 40.0;
    ending.positionData.placement = Placement::above;
    ending.positionData.horizontalAlignment = HorizontalAlignment::center;
    barline.ending = ending;

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    const auto &diagnostic = diagnostics.all().front();
    writeDiagnosticsCheck(diagnostic, DiagnosticCode::droppedData,
                          "an ending's placement and alignment are not written; an ending has neither attribute");
    CHECK_EQUAL(1, diagnostic.location.measureIndex);

    std::ostringstream xml;
    REQUIRE(fromScore(score).value().writeToStream(xml).ok());
    CHECK(xml.str().find(R"(default-y="40")") != std::string::npos);
    CHECK(xml.str().find("placement=") == std::string::npos);
    CHECK(xml.str().find("halign=") == std::string::npos);
}

T_END

TEST(lineDetailsWithoutStaffLinesAreDropped, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(2);
    auto &staff = score.parts.front().measures.at(1).staves.front();
    LineDetailData lineDetail;
    lineDetail.line = 3;
    lineDetail.printObject = Bool::no;
    StaffDetailsData details;
    details.lineDetails = {lineDetail};
    staff.staffDetails = {details};

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    const auto &diagnostic = diagnostics.all().front();
    writeDiagnosticsCheck(diagnostic, DiagnosticCode::droppedData,
                          "staff line details are not written because the staff does not have a line count");
    CHECK_EQUAL(1, diagnostic.location.measureIndex);

    std::ostringstream xml;
    REQUIRE(fromScore(score).value().writeToStream(xml).ok());
    CHECK(xml.str().find("<line-detail") == std::string::npos);
}

T_END

// A clef change at inTick.
inline ClefData writeDiagnosticsClef(int inTick)
{
    ClefData clef;
    clef.setBass();
    clef.tickTimePosition = inTick;
    clef.location = ClefLocation::midMeasure;
    return clef;
}

// fromScore puts the clefs of each staff in tick order before writing, so clefs out of order are
// written in tick order without a report.
TEST(clefsOutOfOrderAreSorted, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    auto &staff = score.parts.front().measures.front().staves.front();
    auto alto = writeDiagnosticsClef(10);
    alto.setAlto();
    staff.clefs = {writeDiagnosticsClef(30), alto};

    const auto diagnostics = writeDiagnostics(score);
    CHECK(diagnostics.all().empty());

    std::ostringstream xml;
    REQUIRE(fromScore(score).value().writeToStream(xml).ok());
    CHECK(xml.str().find("<sign>C</sign>") < xml.str().find("<sign>F</sign>"));
}

T_END

TEST(clefTickBelowZeroIsMovedToZero, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    score.parts.front().measures.front().staves.front().clefs = {writeDiagnosticsClef(-5)};

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    const auto &diagnostic = diagnostics.all().front();
    writeDiagnosticsCheck(diagnostic, DiagnosticCode::valueAdjusted, "clef tick -5 is out of range; using 0");
    CHECK_EQUAL(-5, diagnostic.location.tickTimePosition);
}

T_END

TEST(clefTickPastMeasureEndIsMovedToEnd, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    score.parts.front().measures.front().staves.front().clefs = {writeDiagnosticsClef(50)};

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    writeDiagnosticsCheck(diagnostics.all().front(), DiagnosticCode::valueAdjusted,
                          "clef tick 50 is out of range; using 40");

    const auto readBack = getScore(fromScore(score).value()).value();
    const auto &clefs = readBack.parts.front().measures.front().staves.front().clefs;
    REQUIRE(clefs.size() == 1);
    CHECK_EQUAL(40, clefs.front().tickTimePosition);
}

T_END

// A staff-details change at inTick that sets the line count.
inline StaffDetailsData writeDiagnosticsStaffLines(int inTick, int inStaffLines)
{
    StaffDetailsData details;
    details.tickTimePosition = inTick;
    details.staffLines = inStaffLines;
    return details;
}

// The staff-details changes of the first staff of the first measure, after writing and reading
// the score.
inline std::vector<StaffDetailsData> writeDiagnosticsReadBackDetails(const ScoreData &score)
{
    const auto readBack = getScore(fromScore(score).value()).value();
    return readBack.parts.front().measures.front().staves.front().staffDetails;
}

TEST(staffScalingWithoutStaffSizeIsDropped, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    StaffDetailsData details;
    details.staffScaling = 75.0;
    score.parts.front().measures.front().staves.front().staffDetails = {details};

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    writeDiagnosticsCheck(diagnostics.all().front(), DiagnosticCode::droppedData,
                          "staff scaling is not written because the staff does not have a staff size");
    CHECK(writeDiagnosticsReadBackDetails(score).empty());
}

T_END

TEST(staffDetailsOutOfOrderAreSorted, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    score.parts.front().measures.front().staves.front().staffDetails = {writeDiagnosticsStaffLines(30, 5),
                                                                        writeDiagnosticsStaffLines(10, 1)};

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    writeDiagnosticsCheck(diagnostics.all().front(), DiagnosticCode::valueAdjusted,
                          "the staff-details changes of staff 1 are not in tick order; they are written in tick order");
    const auto readBack = writeDiagnosticsReadBackDetails(score);
    REQUIRE(readBack.size() == 2);
    CHECK(readBack.at(0) == writeDiagnosticsStaffLines(10, 1));
    CHECK(readBack.at(1) == writeDiagnosticsStaffLines(30, 5));
}

T_END

TEST(staffDetailsAtOneTickAreMerged, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    StaffDetailsData frets;
    frets.tickTimePosition = 20;
    frets.showFrets = ShowFrets::letters;
    score.parts.front().measures.front().staves.front().staffDetails = {writeDiagnosticsStaffLines(20, 6), frets};

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    writeDiagnosticsCheck(diagnostics.all().front(), DiagnosticCode::valueAdjusted,
                          "two staff-details changes of staff 1 at tick 20 are written as one");
    CHECK_EQUAL(20, diagnostics.all().front().location.tickTimePosition);
    const auto readBack = writeDiagnosticsReadBackDetails(score);
    REQUIRE(readBack.size() == 1);
    auto expected = writeDiagnosticsStaffLines(20, 6);
    expected.showFrets = ShowFrets::letters;
    CHECK(readBack.front() == expected);
}

T_END

TEST(conflictingStaffDetailsAtOneTickKeepTheLater, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    score.parts.front().measures.front().staves.front().staffDetails = {writeDiagnosticsStaffLines(20, 1),
                                                                        writeDiagnosticsStaffLines(20, 3)};

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 2);
    writeDiagnosticsCheck(diagnostics.all()[0], DiagnosticCode::valueAdjusted,
                          "two staff-details changes of staff 1 at tick 20 are written as one");
    writeDiagnosticsCheck(diagnostics.all()[1], DiagnosticCode::droppedData,
                          "two staff-details changes of staff 1 at tick 20 both set staff-lines; the later value is "
                          "written");
    const auto readBack = writeDiagnosticsReadBackDetails(score);
    REQUIRE(readBack.size() == 1);
    CHECK(readBack.front() == writeDiagnosticsStaffLines(20, 3));
}

T_END

TEST(staffDetailsTickOutsideTheMeasureIsMoved, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    score.parts.front().measures.front().staves.front().staffDetails = {writeDiagnosticsStaffLines(-5, 1),
                                                                        writeDiagnosticsStaffLines(50, 5)};

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 2);
    writeDiagnosticsCheck(diagnostics.all()[0], DiagnosticCode::valueAdjusted,
                          "staff-details tick -5 is out of range; using 0");
    writeDiagnosticsCheck(diagnostics.all()[1], DiagnosticCode::valueAdjusted,
                          "staff-details tick 50 is out of range; using 40");
    const auto readBack = writeDiagnosticsReadBackDetails(score);
    REQUIRE(readBack.size() == 2);
    CHECK(readBack.at(0) == writeDiagnosticsStaffLines(0, 1));
    CHECK(readBack.at(1) == writeDiagnosticsStaffLines(40, 5));
}

T_END

TEST(unmatchedSlurIsReportedAtItsNote, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(2);
    writeDiagnosticsNote(score, 1).noteAttachmentData.curveStarts.emplace_back(CurveType::slur);

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    const auto &diagnostic = diagnostics.all().front();
    writeDiagnosticsCheck(diagnostic, DiagnosticCode::unmatchedSpanner, "slur start has no matching stop");
    CHECK_EQUAL(0, diagnostic.location.partIndex);
    CHECK_EQUAL(1, diagnostic.location.measureIndex);
    CHECK_EQUAL(0, diagnostic.location.staffIndex);
    CHECK_EQUAL(0, diagnostic.location.tickTimePosition);
}

T_END

TEST(sameNoteSlurStopAndStartAreMatched, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(3);
    writeDiagnosticsNote(score, 0).noteAttachmentData.curveStarts.emplace_back(CurveType::slur);
    auto &middle = writeDiagnosticsNote(score, 1).noteAttachmentData;
    middle.curveStarts.emplace_back(CurveType::slur);
    middle.curveStops.emplace_back(CurveType::slur);
    writeDiagnosticsNote(score, 2).noteAttachmentData.curveStops.emplace_back(CurveType::slur);

    const auto diagnostics = writeDiagnostics(score);
    CHECK(diagnostics.all().empty());
}

T_END

// Ties and slurs are written in separate passes, but a curve that is neither is reported only once.
TEST(curveWithUnspecifiedTypeIsReportedOnce, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(2);
    auto &first = writeDiagnosticsNote(score, 0).noteAttachmentData;
    first.curveStarts.emplace_back(CurveType::tie);
    first.curveStarts.emplace_back(CurveType::unspecified);
    first.curveStarts.emplace_back(CurveType::slur);
    auto &second = writeDiagnosticsNote(score, 1).noteAttachmentData;
    second.curveStops.emplace_back(CurveType::slur);
    second.curveStops.emplace_back(CurveType::tie);

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    const auto &diagnostic = diagnostics.all().front();
    writeDiagnosticsCheck(diagnostic, DiagnosticCode::droppedData, "a curve with an unspecified type is not written");
    CHECK_EQUAL(0, diagnostic.location.measureIndex);
}

T_END

// A note that names an instrument its part does not have keeps the instruments the part does have.
TEST(noteInstrumentNotInPartIsDropped, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(2);
    auto &part = score.parts.front();
    part.instrumentData.uniqueId = "P1-I1";
    part.instrumentData.name = "Flute";
    auto &piccolo = part.additionalInstruments.emplace_back();
    piccolo.uniqueId = "P1-I2";
    piccolo.name = "Piccolo";
    writeDiagnosticsNote(score, 1).instruments = {"P1-I9", "P1-I2"};

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    const auto &diagnostic = diagnostics.all().front();
    writeDiagnosticsCheck(diagnostic, DiagnosticCode::droppedData,
                          "note instrument \"P1-I9\" is not one of the part's instruments; it is not written");
    CHECK_EQUAL(0, diagnostic.location.partIndex);
    CHECK_EQUAL(1, diagnostic.location.measureIndex);

    std::ostringstream xml;
    REQUIRE(fromScore(score).value().writeToStream(xml).ok());
    CHECK(xml.str().find("P1-I9") == std::string::npos);
    CHECK(mxtest::WrittenXml{xml.str()}.countEmpty("instrument", {{"id", "P1-I2"}}) == 1);
}

T_END

TEST(unspecifiedHammerOnPullOffIsDropped, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    writeDiagnosticsNote(score, 0).noteAttachmentData.hammerOnPullOffStarts.emplace_back(
        HammerOnPullOffType::unspecified);

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    writeDiagnosticsCheck(diagnostics.all().front(), DiagnosticCode::droppedData,
                          "a hammer-on or pull-off with an unspecified type is not written");
}

T_END

TEST(unspecifiedHammerOnPullOffStopIsDropped, WriteDiagnostics)
{
    auto score = writeDiagnosticsScore(1);
    writeDiagnosticsNote(score, 0).noteAttachmentData.hammerOnPullOffStops.emplace_back(
        HammerOnPullOffType::unspecified);

    const auto diagnostics = writeDiagnostics(score);
    REQUIRE(diagnostics.all().size() == 1);
    writeDiagnosticsCheck(diagnostics.all().front(), DiagnosticCode::droppedData,
                          "a hammer-on or pull-off with an unspecified type is not written");
}

T_END

#endif
