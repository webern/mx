// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Staff-details changes (StaffData::staffDetails) and mid-measure clefs: how they are read, and
// where the writer puts them in the measure.

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/Diagnostics.h"
#include "mx/api/MusicXml.h"
#include "mx/api/ScoreData.h"
#include "mxtest/api/TestHelpers.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <sstream>
#include <string>

using namespace std;
using namespace mx::api;
using namespace mxtest;

// A one-measure score in 4/4 with one tick per quarter note and four quarter notes on each of
// inStaffCount staves.
static ScoreData makeScoreForStaffDetails(int inStaffCount)
{
    ScoreData score;
    score.ticksPerQuarter = 1;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.timeSignature = TimeChoice{TimeSignatureData{"4", "4"}};
    measure.timeSignature.isImplicit = false;
    for (int staffIndex = 0; staffIndex < inStaffCount; ++staffIndex)
    {
        measure.staves.emplace_back();
        auto &voice = measure.staves.back().voices[0];
        for (int tick = 0; tick < 4; ++tick)
        {
            NoteData note;
            note.tickTimePosition = tick;
            note.durationData.durationName = DurationName::quarter;
            note.durationData.durationTimeTicks = 1;
            voice.notes.push_back(note);
        }
    }
    return score;
}

// A one-measure score whose measure holds inMeasure, with one division per quarter note. inStaves
// above 1 declares that many staves.
static std::string xmlForStaffDetailsMeasure(const std::string &inMeasure, int inStaves = 1)
{
    const std::string staves = inStaves > 1 ? "<staves>" + std::to_string(inStaves) + "</staves>" : "";
    return R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<score-partwise version="4.0">
  <part-list>
    <score-part id="P1">
      <part-name>P1</part-name>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes>
        <divisions>1</divisions>)" +
           staves + R"(
      </attributes>)" +
           inMeasure + R"(
    </measure>
  </part>
</score-partwise>)";
}

// One measure of four quarter notes on a one-staff part. inStart goes in the measure-start
// <attributes>, and each entry of inBeforeNote goes just before the note with the same index.
static std::string xmlForStaffDetails(const std::string &inStart, const std::array<std::string, 4> &inBeforeNote)
{
    std::string notes;
    for (const auto &before : inBeforeNote)
    {
        notes += before + "<note><pitch><step>C</step><octave>4</octave></pitch><duration>1</duration>"
                          "<type>quarter</type></note>";
    }
    return xmlForStaffDetailsMeasure("<attributes>" + inStart + "</attributes>" + notes);
}

// A note of the given voice and staff, lasting inDuration quarters.
static std::string noteXmlForStaffDetails(int inDuration, int inVoice, int inStaff = 1)
{
    return "<note><pitch><step>C</step><octave>4</octave></pitch><duration>" + std::to_string(inDuration) +
           "</duration><voice>" + std::to_string(inVoice) + "</voice><staff>" + std::to_string(inStaff) +
           "</staff></note>";
}

// A mid-measure <attributes> that holds only the given <staff-details> children and attributes.
static std::string attributesForStaffDetails(const std::string &inChildren, const std::string &inAttributes = "")
{
    return "<attributes><staff-details" + inAttributes + ">" + inChildren + "</staff-details></attributes>";
}

// A mid-measure <attributes> that holds only a <staff-details> with inStaffLines lines.
static std::string staffLinesAttributesForStaffDetails(int inStaffLines)
{
    return attributesForStaffDetails("<staff-lines>" + std::to_string(inStaffLines) + "</staff-lines>");
}

// A staff-details change at inTick that sets the line count.
static StaffDetailsData staffLinesForStaffDetails(int inTick, int inStaffLines)
{
    StaffDetailsData details;
    details.tickTimePosition = inTick;
    details.staffLines = inStaffLines;
    return details;
}

// Counts the <note> elements that come before inNeedle in inXml, or -1 when inNeedle is not there.
static int notesBeforeForStaffDetails(const std::string &inXml, const std::string &inNeedle, std::size_t inFrom = 0)
{
    const auto end = inXml.find(inNeedle, inFrom);
    if (end == std::string::npos)
    {
        return -1;
    }
    // Match <note> and <note ...> but not <notehead> or <notations>.
    int count = 0;
    for (auto pos = inXml.find("<note"); pos != std::string::npos && pos < end; pos = inXml.find("<note", pos + 1))
    {
        const auto next = pos + 5;
        if (next < inXml.size() && (inXml[next] == '>' || inXml[next] == ' '))
        {
            ++count;
        }
    }
    return count;
}

// How many times inNeedle appears in inXml.
static int countForStaffDetails(const std::string &inXml, const std::string &inNeedle)
{
    int count = 0;
    for (auto pos = inXml.find(inNeedle); pos != std::string::npos; pos = inXml.find(inNeedle, pos + 1))
    {
        ++count;
    }
    return count;
}

// Reads inXml and collects what the reader reports.
static ScoreData readForStaffDetails(const std::string &inXml, Diagnostics &outDiagnostics)
{
    std::istringstream stream{inXml};
    auto document = MusicXml::fromStream(stream);
    REQUIRE(document.ok());
    const auto scoreResult = getScore(document.value(), outDiagnostics);
    REQUIRE(scoreResult.ok());
    return scoreResult.value();
}

// The first staff of the first measure of the first part.
static const StaffData &firstStaffForStaffDetails(const ScoreData &inScore)
{
    return inScore.parts.front().measures.front().staves.front();
}

// A <staff-details> before the fourth note is read at the fourth note's tick.
TEST(midMeasureStaffDetailsRead, StaffDetails)
{
    const auto score = fromXml(xmlForStaffDetails("", {"", "", "", staffLinesAttributesForStaffDetails(0)}));
    REQUIRE(!score.parts.empty());
    const auto &staff = firstStaffForStaffDetails(score);
    REQUIRE(staff.staffDetails.size() == 1);
    CHECK(staff.staffDetails.front() == staffLinesForStaffDetails(3, 0));
}

T_END;

// A <staff-details> in the measure-start <attributes> is read at tick 0.
TEST(measureStartStaffDetailsRead, StaffDetails)
{
    const auto score =
        fromXml(xmlForStaffDetails("<staff-details><staff-lines>4</staff-lines></staff-details>", {"", "", "", ""}));
    REQUIRE(!score.parts.empty());
    const auto &staff = firstStaffForStaffDetails(score);
    REQUIRE(staff.staffDetails.size() == 1);
    CHECK(staff.staffDetails.front() == staffLinesForStaffDetails(0, 4));
}

T_END;

// A change and its revert in one measure read as two entries in tick order.
TEST(changeAndRevertRead, StaffDetails)
{
    Diagnostics diagnostics;
    const auto score = readForStaffDetails(xmlForStaffDetails("", {"", staffLinesAttributesForStaffDetails(1), "",
                                                                   staffLinesAttributesForStaffDetails(5)}),
                                           diagnostics);
    const auto &staff = firstStaffForStaffDetails(score);
    REQUIRE(staff.staffDetails.size() == 2);
    CHECK(staff.staffDetails.at(0) == staffLinesForStaffDetails(1, 1));
    CHECK(staff.staffDetails.at(1) == staffLinesForStaffDetails(3, 5));
    CHECK(diagnostics.all().empty());
}

T_END;

// A change at the barline and another later in the measure read as two entries.
TEST(barlineChangeAndLaterChangeRead, StaffDetails)
{
    Diagnostics diagnostics;
    const auto score = readForStaffDetails(
        xmlForStaffDetails(R"(<staff-details><staff-size scaling="75">75</staff-size></staff-details>)",
                           {"", "", attributesForStaffDetails(R"(<staff-size>100</staff-size>)"), ""}),
        diagnostics);
    const auto &staff = firstStaffForStaffDetails(score);
    REQUIRE(staff.staffDetails.size() == 2);
    CHECK_EQUAL(0, staff.staffDetails.at(0).tickTimePosition);
    CHECK(staff.staffDetails.at(0).staffSize == std::optional<double>{75.0});
    CHECK(staff.staffDetails.at(0).staffScaling == std::optional<double>{75.0});
    CHECK_EQUAL(2, staff.staffDetails.at(1).tickTimePosition);
    CHECK(staff.staffDetails.at(1).staffSize == std::optional<double>{100.0});
    CHECK(!staff.staffDetails.at(1).staffScaling.has_value());
    CHECK(diagnostics.all().empty());
}

T_END;

// Two <attributes> at one tick that change different settings read as one entry with both.
TEST(twoElementsAtOneTickRead, StaffDetails)
{
    Diagnostics diagnostics;
    const auto score =
        readForStaffDetails(xmlForStaffDetails("", {"", "",
                                                    staffLinesAttributesForStaffDetails(6) +
                                                        attributesForStaffDetails("", R"( show-frets="letters")"),
                                                    ""}),
                            diagnostics);
    const auto &staff = firstStaffForStaffDetails(score);
    REQUIRE(staff.staffDetails.size() == 1);
    auto expected = staffLinesForStaffDetails(2, 6);
    expected.showFrets = ShowFrets::letters;
    CHECK(staff.staffDetails.front() == expected);
    CHECK(diagnostics.all().empty());
}

T_END;

// Two <attributes> at one tick that set the line count differently read as one entry with the later
// count, and the earlier one is reported as dropped.
TEST(conflictingElementsAtOneTickRead, StaffDetails)
{
    Diagnostics diagnostics;
    const auto score = readForStaffDetails(
        xmlForStaffDetails(
            "", {"", "", staffLinesAttributesForStaffDetails(1) + staffLinesAttributesForStaffDetails(3), ""}),
        diagnostics);
    const auto &staff = firstStaffForStaffDetails(score);
    REQUIRE(staff.staffDetails.size() == 1);
    CHECK(staff.staffDetails.front() == staffLinesForStaffDetails(2, 3));
    REQUIRE(diagnostics.all().size() == 1);
    const auto &diagnostic = diagnostics.all().front();
    CHECK(Severity::error == diagnostic.severity);
    CHECK(DiagnosticCode::droppedData == diagnostic.code);
    CHECK_EQUAL("two staff-details for staff 1 at tick 2 both set staff-lines; the later one is kept",
                diagnostic.message);
}

T_END;

// A <staff-details> with only attributes is a change: hiding the staff, the frets as letters, or
// what the staff is for. One with only a number changes nothing and is not read.
TEST(attributeOnlyStaffDetailsRead, StaffDetails)
{
    Diagnostics diagnostics;
    const auto score = readForStaffDetails(
        xmlForStaffDetails(R"(<staff-details number="1"/>)",
                           {"", attributesForStaffDetails("", R"( print-object="no" print-spacing="yes")"),
                            attributesForStaffDetails("", R"( show-frets="numbers")"),
                            attributesForStaffDetails("<staff-type>cue</staff-type>")}),
        diagnostics);
    const auto &staff = firstStaffForStaffDetails(score);
    REQUIRE(staff.staffDetails.size() == 3);

    StaffDetailsData hidden;
    hidden.tickTimePosition = 1;
    hidden.printObject = Bool::no;
    hidden.printSpacing = Bool::yes;
    CHECK(staff.staffDetails.at(0) == hidden);

    StaffDetailsData numbers;
    numbers.tickTimePosition = 2;
    numbers.showFrets = ShowFrets::numbers;
    CHECK(staff.staffDetails.at(1) == numbers);

    StaffDetailsData cue;
    cue.tickTimePosition = 3;
    cue.staffType = StaffType::cue;
    CHECK(staff.staffDetails.at(2) == cue);
    CHECK(diagnostics.all().empty());
}

T_END;

// A file can write a later change in the first voice and an earlier one after a <backup> into the
// second voice. The entries read in tick order.
TEST(changesAcrossVoicesReadSorted, StaffDetails)
{
    const auto score = fromXml(xmlForStaffDetailsMeasure(
        noteXmlForStaffDetails(3, 1) + staffLinesAttributesForStaffDetails(5) + noteXmlForStaffDetails(1, 1) +
        "<backup><duration>4</duration></backup>" + noteXmlForStaffDetails(1, 2) +
        staffLinesAttributesForStaffDetails(1) + noteXmlForStaffDetails(3, 2)));
    REQUIRE(!score.parts.empty());
    const auto &staff = firstStaffForStaffDetails(score);
    REQUIRE(staff.staffDetails.size() == 2);
    CHECK(staff.staffDetails.at(0) == staffLinesForStaffDetails(1, 1));
    CHECK(staff.staffDetails.at(1) == staffLinesForStaffDetails(3, 5));
}

T_END;

// On a part with two staves, a <staff-details> without a number belongs to the first staff, as a
// clef without a number does.
TEST(unnumberedStaffDetailsOnTwoStavesRead, StaffDetails)
{
    const auto score = fromXml(xmlForStaffDetailsMeasure(
        noteXmlForStaffDetails(2, 1, 1) + staffLinesAttributesForStaffDetails(1) + noteXmlForStaffDetails(2, 1, 1) +
            "<backup><duration>4</duration></backup>" + noteXmlForStaffDetails(4, 5, 2),
        2));
    REQUIRE(!score.parts.empty());
    const auto &measure = score.parts.front().measures.front();
    REQUIRE(measure.staves.size() == 2);
    REQUIRE(measure.staves.at(0).staffDetails.size() == 1);
    CHECK(measure.staves.at(0).staffDetails.front() == staffLinesForStaffDetails(2, 1));
    CHECK(measure.staves.at(1).staffDetails.empty());
}

T_END;

// A staff-details change on beat 4 is written between the third and fourth notes and reads back at
// the same tick.
TEST(midMeasureStaffDetailsWrite, StaffDetails)
{
    auto score = makeScoreForStaffDetails(1);
    score.parts.back().measures.back().staves.back().staffDetails = {staffLinesForStaffDetails(3, 0)};

    const auto xml = toXml(score);
    CHECK_EQUAL(3, notesBeforeForStaffDetails(xml, "<staff-details>"));

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outStaff = firstStaffForStaffDetails(outScore);
    REQUIRE(outStaff.staffDetails.size() == 1);
    CHECK(outStaff.staffDetails.front() == staffLinesForStaffDetails(3, 0));
}

T_END;

// A change at tick 0 is written before the first note.
TEST(measureStartStaffDetailsWrite, StaffDetails)
{
    auto score = makeScoreForStaffDetails(1);
    score.parts.back().measures.back().staves.back().staffDetails = {staffLinesForStaffDetails(0, 4)};

    const auto xml = toXml(score);
    CHECK_EQUAL(0, notesBeforeForStaffDetails(xml, "<staff-details>"));
}

T_END;

// A change at the end of the measure, after the last note, is written after the last note and reads
// back at the same tick.
TEST(endOfMeasureStaffDetailsWrite, StaffDetails)
{
    auto score = makeScoreForStaffDetails(1);
    score.parts.back().measures.back().staves.back().staffDetails = {staffLinesForStaffDetails(4, 1)};

    const auto xml = toXml(score);
    CHECK_EQUAL(4, notesBeforeForStaffDetails(xml, "<staff-details>"));

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outStaff = firstStaffForStaffDetails(outScore);
    REQUIRE(outStaff.staffDetails.size() == 1);
    CHECK(outStaff.staffDetails.front() == staffLinesForStaffDetails(4, 1));
}

T_END;

// On a two-staff part, a change partway through the second staff is written with that staff's
// notes and keeps its staff and tick, while the first staff is not changed.
TEST(midMeasureStaffDetailsSecondStaff, StaffDetails)
{
    auto score = makeScoreForStaffDetails(2);
    score.parts.back().measures.back().staves.at(1).staffDetails = {staffLinesForStaffDetails(2, 3)};

    const auto xml = toXml(score);
    CHECK_EQUAL(6, notesBeforeForStaffDetails(xml, R"(<staff-details number="2">)"));

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outMeasure = outScore.parts.back().measures.back();
    REQUIRE(outMeasure.staves.size() == 2);
    CHECK(outMeasure.staves.at(0).staffDetails.empty());
    REQUIRE(outMeasure.staves.at(1).staffDetails.size() == 1);
    CHECK(outMeasure.staves.at(1).staffDetails.front() == staffLinesForStaffDetails(2, 3));
}

T_END;

// When the first voice has no note at the change's tick, the change is written in the pass of the
// voice that reaches it: after the first voice's whole note and the second voice's first two
// quarters.
TEST(staffDetailsTickReachedByLaterVoice, StaffDetails)
{
    auto score = makeScoreForStaffDetails(1);
    auto &staff = score.parts.back().measures.back().staves.back();
    staff.voices[1] = staff.voices[0];
    NoteData whole;
    whole.tickTimePosition = 0;
    whole.durationData.durationName = DurationName::whole;
    whole.durationData.durationTimeTicks = 4;
    staff.voices[0].notes = {whole};
    staff.staffDetails = {staffLinesForStaffDetails(2, 0)};

    const auto xml = toXml(score);
    CHECK_EQUAL(3, notesBeforeForStaffDetails(xml, "<staff-details>"));

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outStaff = firstStaffForStaffDetails(outScore);
    REQUIRE(outStaff.staffDetails.size() == 1);
    CHECK(outStaff.staffDetails.front() == staffLinesForStaffDetails(2, 0));
}

T_END;

// A staff-details change and a clef change at the same tick share one <attributes> element.
TEST(staffDetailsWithMidMeasureClef, StaffDetails)
{
    auto score = makeScoreForStaffDetails(1);
    auto &staff = score.parts.back().measures.back().staves.back();
    staff.staffDetails = {staffLinesForStaffDetails(2, 1)};
    ClefData clef;
    clef.setBass();
    clef.tickTimePosition = 2;
    clef.location = ClefLocation::midMeasure;
    staff.clefs.push_back(clef);

    const auto xml = toXml(score);
    CHECK_EQUAL(2, notesBeforeForStaffDetails(xml, "<staff-details>"));
    CHECK_EQUAL(2, notesBeforeForStaffDetails(xml, "<sign>F</sign>"));
    const auto clefPos = xml.find("<sign>F</sign>");
    const auto staffDetailsPos = xml.find("<staff-details>");
    REQUIRE(clefPos != std::string::npos);
    REQUIRE(staffDetailsPos != std::string::npos);
    const auto first = std::min(clefPos, staffDetailsPos);
    const auto last = std::max(clefPos, staffDetailsPos);
    CHECK(xml.substr(first, last - first).find("</attributes>") == std::string::npos);

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outStaff = firstStaffForStaffDetails(outScore);
    REQUIRE(outStaff.staffDetails.size() == 1);
    CHECK(outStaff.staffDetails.front() == staffLinesForStaffDetails(2, 1));
    REQUIRE(outStaff.clefs.size() == 1);
    CHECK_EQUAL(2, outStaff.clefs.front().tickTimePosition);
}

T_END;

// A change and its revert at two note starts are written as two <attributes>, each before its note.
TEST(changeAndRevertAtNoteStartsWrite, StaffDetails)
{
    auto score = makeScoreForStaffDetails(1);
    auto &staff = score.parts.back().measures.back().staves.back();
    staff.staffDetails = {staffLinesForStaffDetails(1, 1), staffLinesForStaffDetails(3, 5)};

    const auto xml = toXml(score);
    CHECK_EQUAL(1, notesBeforeForStaffDetails(xml, "<staff-lines>1</staff-lines>"));
    CHECK_EQUAL(3, notesBeforeForStaffDetails(xml, "<staff-lines>5</staff-lines>"));

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    CHECK(firstStaffForStaffDetails(outScore).staffDetails == staff.staffDetails);
}

T_END;

// A change and its revert under one whole note are written after the note: a <backup> to the
// change, then a <forward> to the revert. The staff still reads as one voice.
TEST(changeAndRevertUnderHeldNoteWrite, StaffDetails)
{
    auto score = makeScoreForStaffDetails(1);
    score.ticksPerQuarter = 2;
    auto &staff = score.parts.back().measures.back().staves.back();
    NoteData whole;
    whole.durationData.durationName = DurationName::whole;
    whole.durationData.durationTimeTicks = 8;
    staff.voices[0].notes = {whole};
    staff.staffDetails = {staffLinesForStaffDetails(2, 1), staffLinesForStaffDetails(6, 5)};

    const auto xml = toXml(score);
    const auto notePos = xml.find("</note>");
    const auto backupPos = xml.find("<backup>");
    const auto changePos = xml.find("<staff-lines>1</staff-lines>");
    const auto forwardPos = xml.find("<forward>");
    const auto revertPos = xml.find("<staff-lines>5</staff-lines>");
    REQUIRE(notePos != std::string::npos);
    REQUIRE(backupPos != std::string::npos);
    REQUIRE(changePos != std::string::npos);
    REQUIRE(forwardPos != std::string::npos);
    REQUIRE(revertPos != std::string::npos);
    CHECK(notePos < backupPos);
    CHECK(backupPos < changePos);
    CHECK(changePos < forwardPos);
    CHECK(forwardPos < revertPos);
    // The measure-start <attributes>, then one for the change and one for the revert.
    CHECK_EQUAL(3, countForStaffDetails(xml, "<attributes>"));
    const auto backupDurationPos = xml.find("<duration>", backupPos);
    CHECK(xml.find("<duration>6</duration>", backupPos) == backupDurationPos);

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outStaff = firstStaffForStaffDetails(outScore);
    CHECK(outStaff.staffDetails == staff.staffDetails);
    CHECK_EQUAL(1, static_cast<int>(outStaff.voices.size()));
}

T_END;

// A change under held notes of both voices of a staff is written after the staff's last note.
TEST(changeUnderHeldNotesOfTwoVoicesWrite, StaffDetails)
{
    auto score = makeScoreForStaffDetails(1);
    auto &staff = score.parts.back().measures.back().staves.back();
    NoteData half;
    half.durationData.durationName = DurationName::half;
    half.durationData.durationTimeTicks = 2;
    NoteData secondHalf = half;
    secondHalf.tickTimePosition = 2;
    NoteData whole;
    whole.durationData.durationName = DurationName::whole;
    whole.durationData.durationTimeTicks = 4;
    staff.voices[0].notes = {half, secondHalf};
    staff.voices[1].notes = {whole};
    // Neither voice starts a note at tick 1.
    staff.staffDetails = {staffLinesForStaffDetails(1, 1)};

    const auto xml = toXml(score);
    CHECK_EQUAL(3, notesBeforeForStaffDetails(xml, "<staff-details>"));

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outStaff = firstStaffForStaffDetails(outScore);
    CHECK(outStaff.staffDetails == staff.staffDetails);
    CHECK_EQUAL(2, static_cast<int>(outStaff.voices.size()));
}

T_END;

// A change on the first staff of a two-staff part, under a held note, is written after the first
// staff's notes. The second staff's notes keep their ticks.
TEST(changeUnderHeldNoteOnFirstOfTwoStavesWrite, StaffDetails)
{
    auto score = makeScoreForStaffDetails(2);
    auto &measure = score.parts.back().measures.back();
    NoteData whole;
    whole.durationData.durationName = DurationName::whole;
    whole.durationData.durationTimeTicks = 4;
    measure.staves.at(0).voices[0].notes = {whole};
    measure.staves.at(0).staffDetails = {staffLinesForStaffDetails(3, 1)};

    const auto xml = toXml(score);
    CHECK_EQUAL(1, notesBeforeForStaffDetails(xml, R"(<staff-details number="1">)"));

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outMeasure = outScore.parts.back().measures.back();
    REQUIRE(outMeasure.staves.size() == 2);
    CHECK(outMeasure.staves.at(0).staffDetails == measure.staves.at(0).staffDetails);
    CHECK(outMeasure.staves.at(1).staffDetails.empty());
    REQUIRE(outMeasure.staves.at(1).voices.size() == 1);
    const auto &notes = outMeasure.staves.at(1).voices.begin()->second.notes;
    REQUIRE(notes.size() == 4);
    for (int tick = 0; tick < 4; ++tick)
    {
        CHECK_EQUAL(tick, notes.at(static_cast<std::size_t>(tick)).tickTimePosition);
    }
}

T_END;

// A change in a gap of a voice, where no note sounds, is written at its tick: a <forward> to the
// change, the <attributes>, then a <forward> on to the next note.
TEST(changeInGapWrite, StaffDetails)
{
    auto score = makeScoreForStaffDetails(1);
    auto &staff = score.parts.back().measures.back().staves.back();
    NoteData first;
    first.durationData.durationName = DurationName::quarter;
    first.durationData.durationTimeTicks = 1;
    NoteData last = first;
    last.tickTimePosition = 3;
    staff.voices[0].notes = {first, last};
    staff.staffDetails = {staffLinesForStaffDetails(2, 1)};

    const auto xml = toXml(score);
    const auto changePos = xml.find("<staff-details>");
    REQUIRE(changePos != std::string::npos);
    CHECK_EQUAL(1, notesBeforeForStaffDetails(xml, "<staff-details>"));
    CHECK_EQUAL(2, countForStaffDetails(xml, "<forward>"));
    CHECK(xml.find("<forward>") < changePos);
    CHECK(xml.find("<forward>", changePos) != std::string::npos);

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outStaff = firstStaffForStaffDetails(outScore);
    CHECK(outStaff.staffDetails == staff.staffDetails);
    REQUIRE(outStaff.voices.size() == 1);
    REQUIRE(outStaff.voices.begin()->second.notes.size() == 2);
    CHECK_EQUAL(3, outStaff.voices.begin()->second.notes.back().tickTimePosition);
}

T_END;

// staffType, printObject and printSpacing are written and read back.
TEST(staffTypeAndPrintRoundTrip, StaffDetails)
{
    auto score = makeScoreForStaffDetails(1);
    StaffDetailsData hidden;
    hidden.tickTimePosition = 1;
    hidden.staffType = StaffType::ossia;
    hidden.printObject = Bool::no;
    hidden.printSpacing = Bool::yes;
    StaffDetailsData shown;
    shown.tickTimePosition = 3;
    shown.printObject = Bool::yes;
    score.parts.back().measures.back().staves.back().staffDetails = {hidden, shown};

    const auto xml = toXml(score);
    CHECK(xml.find(R"(print-object="no")") != std::string::npos);
    CHECK(xml.find(R"(print-spacing="yes")") != std::string::npos);
    CHECK(xml.find("<staff-type>ossia</staff-type>") != std::string::npos);

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    CHECK(firstStaffForStaffDetails(outScore).staffDetails ==
          score.parts.back().measures.back().staves.back().staffDetails);
}

T_END;

// Two entries that differ only in their tick are not equal, and neither are two staves that differ
// only in their staff-details changes.
TEST(staffDetailsEquality, StaffDetails)
{
    const auto early = staffLinesForStaffDetails(0, 1);
    const auto later = staffLinesForStaffDetails(3, 1);
    CHECK(early != later);

    StaffData base;
    base.staffDetails = {early};
    auto other = base;
    other.staffDetails = {later};
    CHECK(base != other);
    StaffData none;
    CHECK(base != none);
}

T_END;

// A note for the clef placement tests, at inTick and lasting inTicks.
static NoteData noteForClefPlacement(int inTick, int inTicks)
{
    NoteData note;
    note.tickTimePosition = inTick;
    note.durationData.durationName = DurationName::quarter;
    note.durationData.durationTimeTicks = inTicks;
    return note;
}

// A clef change at inTick.
static ClefData bassClefForClefPlacement(int inTick)
{
    ClefData clef;
    clef.setBass();
    clef.tickTimePosition = inTick;
    clef.location = ClefLocation::midMeasure;
    return clef;
}

// A clef after the end of a note, where no note of the voice starts, is written at its tick, not at
// the next note. The next note's <forward> follows it.
TEST(clefInGapWrite, StaffDetails)
{
    auto score = makeScoreForStaffDetails(1);
    score.ticksPerQuarter = 2;
    auto &staff = score.parts.back().measures.back().staves.back();
    staff.voices[0].notes = {noteForClefPlacement(0, 2), noteForClefPlacement(2, 1), noteForClefPlacement(4, 4)};
    staff.clefs.push_back(bassClefForClefPlacement(3));

    const auto xml = toXml(score);
    CHECK_EQUAL(2, notesBeforeForStaffDetails(xml, "<sign>F</sign>"));
    CHECK(xml.find("<sign>F</sign>") < xml.find("<forward>"));

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outStaff = outScore.parts.back().measures.back().staves.back();
    REQUIRE(outStaff.clefs.size() == 1);
    CHECK_EQUAL(3, outStaff.clefs.front().tickTimePosition);
    REQUIRE(outStaff.voices.size() == 1);
    REQUIRE(outStaff.voices.at(0).notes.size() == 3);
    CHECK_EQUAL(4, outStaff.voices.at(0).notes.at(2).tickTimePosition);
}

T_END;

// A clef at the end of the measure, where the last voice written ends early, is written after that
// voice with a <forward> to the end of the measure.
TEST(clefAtMeasureEndAfterShortVoiceWrite, StaffDetails)
{
    auto score = makeScoreForStaffDetails(1);
    auto &staff = score.parts.back().measures.back().staves.back();
    staff.voices[0].notes = {noteForClefPlacement(0, 4)};
    staff.voices[1].notes = {noteForClefPlacement(0, 2)};
    staff.clefs.push_back(bassClefForClefPlacement(4));

    const auto xml = toXml(score);
    CHECK_EQUAL(2, notesBeforeForStaffDetails(xml, "<sign>F</sign>"));

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outStaff = outScore.parts.back().measures.back().staves.back();
    REQUIRE(outStaff.clefs.size() == 1);
    CHECK_EQUAL(4, outStaff.clefs.front().tickTimePosition);
    CHECK_EQUAL(2, static_cast<int>(outStaff.voices.size()));
}

T_END;

// A middle barline between the end of a staff's notes and a clef after them is written at its own
// tick on the way to the clef.
TEST(clefAfterMiddleBarlineWrite, StaffDetails)
{
    auto score = makeScoreForStaffDetails(2);
    auto &measure = score.parts.back().measures.back();
    measure.staves.at(0).voices[0].notes = {noteForClefPlacement(0, 2)};
    measure.staves.at(0).clefs.push_back(bassClefForClefPlacement(4));
    measure.staves.at(1).voices[0].notes = {noteForClefPlacement(0, 4)};
    BarlineData barline;
    barline.tickTimePosition = 3;
    barline.location = HorizontalAlignment::center;
    barline.barlineType = BarlineType::dashed;
    measure.barlines.push_back(barline);

    const auto xml = toXml(score);
    CHECK(xml.find("<bar-style>dashed</bar-style>") < xml.find("<sign>F</sign>"));

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outMeasure = outScore.parts.back().measures.back();
    REQUIRE(outMeasure.barlines.size() == 1);
    CHECK_EQUAL(3, outMeasure.barlines.front().tickTimePosition);
    REQUIRE(outMeasure.staves.size() == 2);
    REQUIRE(outMeasure.staves.at(0).clefs.size() == 1);
    CHECK_EQUAL(4, outMeasure.staves.at(0).clefs.front().tickTimePosition);
    CHECK(outMeasure.staves.at(1).clefs.empty());
}

T_END;

// A file can write a later clef in the first voice and an earlier one after a <backup> into the
// second voice. The clefs read in tick order.
TEST(clefsAcrossVoicesReadSorted, StaffDetails)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<score-partwise version="4.0">
  <part-list>
    <score-part id="P1">
      <part-name>P1</part-name>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes>
        <divisions>1</divisions>
        <clef><sign>G</sign><line>2</line></clef>
      </attributes>
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>3</duration><voice>1</voice></note>
      <attributes>
        <clef><sign>C</sign><line>3</line></clef>
      </attributes>
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>1</duration><voice>1</voice></note>
      <backup><duration>4</duration></backup>
      <note><pitch><step>E</step><octave>4</octave></pitch><duration>1</duration><voice>2</voice></note>
      <attributes>
        <clef><sign>F</sign><line>4</line></clef>
      </attributes>
      <note><pitch><step>E</step><octave>4</octave></pitch><duration>3</duration><voice>2</voice></note>
    </measure>
  </part>
</score-partwise>)";
    const auto score = fromXml(xml);
    REQUIRE(!score.parts.empty());
    const auto &staff = score.parts.back().measures.back().staves.back();
    REQUIRE(staff.clefs.size() == 3);
    CHECK_EQUAL(0, staff.clefs.at(0).tickTimePosition);
    CHECK_EQUAL(1, staff.clefs.at(1).tickTimePosition);
    CHECK(ClefSymbol::f == staff.clefs.at(1).symbol);
    CHECK_EQUAL(3, staff.clefs.at(2).tickTimePosition);
    CHECK(ClefSymbol::c == staff.clefs.at(2).symbol);
}

T_END;

// A clef change at inTick in the alto clef.
static ClefData altoClefForClefPlacement(int inTick)
{
    ClefData clef;
    clef.setAlto();
    clef.tickTimePosition = inTick;
    clef.location = ClefLocation::midMeasure;
    return clef;
}

// A change held under the notes of every voice does not hold back a later change. Voice 1 has half
// notes at beats 1 and 3, voice 2 a whole note. The clef at beat 2 can only be written after the
// staff's last note, but the clef at beat 3 still goes before voice 1's note that starts there.
TEST(heldClefDoesNotHoldBackLaterClefWrite, StaffDetails)
{
    auto score = makeScoreForStaffDetails(1);
    score.ticksPerQuarter = 2;
    auto &staff = score.parts.back().measures.back().staves.back();
    staff.voices[0].notes = {noteForClefPlacement(0, 4), noteForClefPlacement(4, 4)};
    staff.voices[1].notes = {noteForClefPlacement(0, 8)};
    staff.clefs = {bassClefForClefPlacement(2), altoClefForClefPlacement(4)};

    const auto xml = toXml(score);
    CHECK_EQUAL(1, notesBeforeForStaffDetails(xml, "<sign>C</sign>"));
    CHECK_EQUAL(3, notesBeforeForStaffDetails(xml, "<sign>F</sign>"));

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outStaff = outScore.parts.back().measures.back().staves.back();
    REQUIRE(outStaff.clefs.size() == 2);
    CHECK_EQUAL(2, outStaff.clefs.at(0).tickTimePosition);
    CHECK(outStaff.clefs.at(0).symbol == ClefSymbol::f);
    CHECK_EQUAL(4, outStaff.clefs.at(1).tickTimePosition);
    CHECK(outStaff.clefs.at(1).symbol == ClefSymbol::c);
    REQUIRE(outStaff.voices.size() == 2);
    CHECK_EQUAL(2, static_cast<int>(outStaff.voices.begin()->second.notes.size()));
}

T_END;

// A change in a gap of a voice that only a later pass reaches. Voice 1's whole note holds through
// beat 3, and voice 2 rests between its notes on beats 1 and 4. The clef is written in voice 2's
// gap, with a <forward> to it and another on to the next note, and voice 2 is not split.
TEST(clefInGapOfLaterPassWrite, StaffDetails)
{
    auto score = makeScoreForStaffDetails(1);
    score.ticksPerQuarter = 2;
    auto &staff = score.parts.back().measures.back().staves.back();
    staff.voices[0].notes = {noteForClefPlacement(0, 8)};
    staff.voices[1].notes = {noteForClefPlacement(0, 2), noteForClefPlacement(6, 2)};
    staff.clefs = {bassClefForClefPlacement(4)};

    const auto xml = toXml(score);
    const auto clefPos = xml.find("<sign>F</sign>");
    REQUIRE(clefPos != std::string::npos);
    CHECK_EQUAL(2, notesBeforeForStaffDetails(xml, "<sign>F</sign>"));
    const auto backupPos = xml.find("<backup>");
    REQUIRE(backupPos != std::string::npos);
    const auto forwardPos = xml.find("<forward>", backupPos);
    CHECK(forwardPos < clefPos);
    CHECK(xml.find("<forward>", clefPos) != std::string::npos);
    CHECK_EQUAL(1, countForStaffDetails(xml, "<backup>"));

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outStaff = outScore.parts.back().measures.back().staves.back();
    REQUIRE(outStaff.clefs.size() == 1);
    CHECK_EQUAL(4, outStaff.clefs.front().tickTimePosition);
    REQUIRE(outStaff.voices.size() == 2);
    const auto &secondVoice = std::next(outStaff.voices.begin())->second;
    REQUIRE(secondVoice.notes.size() == 2);
    CHECK_EQUAL(6, secondVoice.notes.back().tickTimePosition);
}

T_END;

// A clef and a staff-details change at the same tick as a key change and a slash notation start
// are all written before the note at that tick, and read back at it.
TEST(changesAtTheTickOfKeyAndMeasureStyleWrite, StaffDetails)
{
    auto score = makeScoreForStaffDetails(1);
    auto &measure = score.parts.back().measures.back();
    auto &staff = measure.staves.back();
    KeyData key;
    key.fifths = 2;
    key.tickTimePosition = 2;
    measure.keys.push_back(key);
    SlashNotationChoice slash{SlashData{}};
    slash.tickTimePosition = 2;
    staff.slashNotation.push_back(slash);
    staff.clefs = {bassClefForClefPlacement(2)};
    staff.staffDetails = {staffLinesForStaffDetails(2, 1)};

    const auto xml = toXml(score);
    CHECK_EQUAL(2, notesBeforeForStaffDetails(xml, "<fifths>2</fifths>"));
    CHECK_EQUAL(2, notesBeforeForStaffDetails(xml, "<slash type=\"start\""));
    CHECK_EQUAL(2, notesBeforeForStaffDetails(xml, "<sign>F</sign>"));
    CHECK_EQUAL(2, notesBeforeForStaffDetails(xml, "<staff-lines>1</staff-lines>"));

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outMeasure = outScore.parts.back().measures.back();
    const auto &outStaff = outMeasure.staves.back();
    REQUIRE(outStaff.clefs.size() == 1);
    CHECK_EQUAL(2, outStaff.clefs.front().tickTimePosition);
    CHECK(outStaff.staffDetails == staff.staffDetails);
    REQUIRE(outStaff.slashNotation.size() == 1);
    CHECK_EQUAL(2, outStaff.slashNotation.front().tickTimePosition);
    const auto isKeyAtTwo = [](const KeyData &inKey) { return inKey.tickTimePosition == 2 && inKey.fifths == 2; };
    CHECK((std::any_of(outMeasure.keys.cbegin(), outMeasure.keys.cend(), isKeyAtTwo) ||
           std::any_of(outStaff.keys.cbegin(), outStaff.keys.cend(), isKeyAtTwo)));
}

T_END;

#endif
