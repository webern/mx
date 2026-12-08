// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/Diagnostics.h"
#include "mx/api/MusicXml.h"
#include "mx/api/ScoreData.h"
#include "mxtest/api/TestHelpers.h"

#include <algorithm>
#include <array>
#include <sstream>
#include <string>

using namespace std;
using namespace mx::api;
using namespace mxtest;

// A one-measure score in 4/4 with one quarter tick per quarter note and four quarter notes on each
// of inStaffCount staves.
static ScoreData makeScoreForStaffDetailsTick(int inStaffCount)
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

// One measure of four quarter notes on a one-staff part. inStart goes in the measure-start
// <attributes>, and each entry of inBeforeNote goes just before the note with the same index.
static std::string xmlForStaffDetailsTick(const std::string &inStart, const std::array<std::string, 4> &inBeforeNote)
{
    const std::string note = R"(
      <note>
        <pitch>
          <step>C</step>
          <octave>4</octave>
        </pitch>
        <duration>1</duration>
        <type>quarter</type>
      </note>)";
    std::string notes;
    for (const auto &before : inBeforeNote)
    {
        notes += before + note;
    }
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
           inStart + R"(
      </attributes>)" +
           notes + R"(
    </measure>
  </part>
</score-partwise>)";
}

// A mid-measure <attributes> that holds only a <staff-details> with inStaffLines lines.
static std::string staffLinesAttributesForStaffDetailsTick(int inStaffLines)
{
    return R"(
      <attributes>
        <staff-details>
          <staff-lines>)" +
           std::to_string(inStaffLines) + R"(</staff-lines>
        </staff-details>
      </attributes>)";
}

// Counts the <note> elements that come before inNeedle in inXml.
static int notesBeforeForStaffDetailsTick(const std::string &inXml, const std::string &inNeedle)
{
    const auto end = inXml.find(inNeedle);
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

// A <staff-details> before the fourth note is read at the fourth note's tick.
TEST(midMeasureStaffDetailsRead, StaffDetailsTick)
{
    const auto score = fromXml(xmlForStaffDetailsTick("", {"", "", "", staffLinesAttributesForStaffDetailsTick(0)}));
    REQUIRE(!score.parts.empty());
    const auto &staff = score.parts.back().measures.back().staves.back();
    CHECK_EQUAL(0, staff.staffLines);
    CHECK_EQUAL(3 * score.ticksPerQuarter, staff.staffDetailsTickTimePosition);
}

T_END;

// A <staff-details> in the measure-start <attributes> is read at tick 0.
TEST(measureStartStaffDetailsRead, StaffDetailsTick)
{
    const auto score = fromXml(xmlForStaffDetailsTick(R"(
        <staff-details>
          <staff-lines>4</staff-lines>
        </staff-details>)",
                                                      {"", "", "", ""}));
    REQUIRE(!score.parts.empty());
    const auto &staff = score.parts.back().measures.back().staves.back();
    CHECK_EQUAL(4, staff.staffLines);
    CHECK_EQUAL(0, staff.staffDetailsTickTimePosition);
}

T_END;

// When one staff changes twice in a measure, the later change is kept at its own tick and the
// earlier one is reported as dropped.
TEST(twoStaffDetailsChangesRead, StaffDetailsTick)
{
    const auto xml = xmlForStaffDetailsTick(
        "", {"", staffLinesAttributesForStaffDetailsTick(0), "", staffLinesAttributesForStaffDetailsTick(5)});
    std::istringstream stream{xml};
    auto document = MusicXml::fromStream(stream);
    REQUIRE(document.ok());
    Diagnostics diagnostics;
    const auto scoreResult = getScore(document.value(), diagnostics);
    REQUIRE(scoreResult.ok());
    const auto &score = scoreResult.value();
    const auto &staff = score.parts.back().measures.back().staves.back();
    CHECK_EQUAL(5, staff.staffLines);
    CHECK_EQUAL(3 * score.ticksPerQuarter, staff.staffDetailsTickTimePosition);

    bool isReported = false;
    for (const auto &diagnostic : diagnostics.all())
    {
        if (diagnostic.code == DiagnosticCode::droppedData &&
            diagnostic.message.find("the earlier change at tick") != std::string::npos)
        {
            isReported = true;
        }
    }
    CHECK(isReported);
}

T_END;

// A staff-details change on beat 4 is written between the third and fourth notes and reads back at
// the same tick.
TEST(midMeasureStaffDetailsWrite, StaffDetailsTick)
{
    auto score = makeScoreForStaffDetailsTick(1);
    auto &staff = score.parts.back().measures.back().staves.back();
    staff.staffLines = 0;
    staff.staffDetailsTickTimePosition = 3;

    const auto xml = toXml(score);
    CHECK_EQUAL(3, notesBeforeForStaffDetailsTick(xml, "<staff-details>"));

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outStaff = outScore.parts.back().measures.back().staves.back();
    CHECK_EQUAL(0, outStaff.staffLines);
    CHECK_EQUAL(3, outStaff.staffDetailsTickTimePosition);
}

T_END;

// The default position writes the staff-details change before the first note.
TEST(measureStartStaffDetailsWrite, StaffDetailsTick)
{
    auto score = makeScoreForStaffDetailsTick(1);
    score.parts.back().measures.back().staves.back().staffLines = 4;

    const auto xml = toXml(score);
    CHECK_EQUAL(0, notesBeforeForStaffDetailsTick(xml, "<staff-details>"));
}

T_END;

// A change at the end of the measure, after the last note, is written after the last note and reads
// back at the same tick.
TEST(endOfMeasureStaffDetailsWrite, StaffDetailsTick)
{
    auto score = makeScoreForStaffDetailsTick(1);
    auto &staff = score.parts.back().measures.back().staves.back();
    staff.staffLines = 1;
    staff.staffDetailsTickTimePosition = 4;

    const auto xml = toXml(score);
    CHECK_EQUAL(4, notesBeforeForStaffDetailsTick(xml, "<staff-details>"));

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outStaff = outScore.parts.back().measures.back().staves.back();
    CHECK_EQUAL(1, outStaff.staffLines);
    CHECK_EQUAL(4, outStaff.staffDetailsTickTimePosition);
}

T_END;

// On a two-staff part, a change partway through the second staff is written with that staff's
// notes and keeps its staff and tick, while the first staff is not changed.
TEST(midMeasureStaffDetailsSecondStaff, StaffDetailsTick)
{
    auto score = makeScoreForStaffDetailsTick(2);
    auto &staff = score.parts.back().measures.back().staves.at(1);
    staff.staffLines = 3;
    staff.staffDetailsTickTimePosition = 2;

    const auto xml = toXml(score);
    CHECK_EQUAL(6, notesBeforeForStaffDetailsTick(xml, R"(<staff-details number="2">)"));

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outMeasure = outScore.parts.back().measures.back();
    REQUIRE(outMeasure.staves.size() == 2);
    CHECK_EQUAL(VALUE_UNSPECIFIED, outMeasure.staves.at(0).staffLines);
    CHECK_EQUAL(0, outMeasure.staves.at(0).staffDetailsTickTimePosition);
    CHECK_EQUAL(3, outMeasure.staves.at(1).staffLines);
    CHECK_EQUAL(2, outMeasure.staves.at(1).staffDetailsTickTimePosition);
}

T_END;

// When the first voice has no note at the change's tick, the change is written in the pass of the
// voice that reaches it: after the first voice's whole note and the second voice's first two
// quarters.
TEST(staffDetailsTickReachedByLaterVoice, StaffDetailsTick)
{
    auto score = makeScoreForStaffDetailsTick(1);
    auto &staff = score.parts.back().measures.back().staves.back();
    staff.voices[1] = staff.voices[0];
    NoteData whole;
    whole.tickTimePosition = 0;
    whole.durationData.durationName = DurationName::whole;
    whole.durationData.durationTimeTicks = 4;
    staff.voices[0].notes = {whole};
    staff.staffLines = 0;
    staff.staffDetailsTickTimePosition = 2;

    const auto xml = toXml(score);
    CHECK_EQUAL(3, notesBeforeForStaffDetailsTick(xml, "<staff-details>"));

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outStaff = outScore.parts.back().measures.back().staves.back();
    CHECK_EQUAL(0, outStaff.staffLines);
    CHECK_EQUAL(2, outStaff.staffDetailsTickTimePosition);
}

T_END;

// A staff-details change and a clef change at the same tick share one <attributes> element.
TEST(staffDetailsTickWithMidMeasureClef, StaffDetailsTick)
{
    auto score = makeScoreForStaffDetailsTick(1);
    auto &staff = score.parts.back().measures.back().staves.back();
    staff.staffLines = 1;
    staff.staffDetailsTickTimePosition = 2;
    ClefData clef;
    clef.setBass();
    clef.tickTimePosition = 2;
    clef.location = ClefLocation::midMeasure;
    staff.clefs.push_back(clef);

    const auto xml = toXml(score);
    CHECK_EQUAL(2, notesBeforeForStaffDetailsTick(xml, "<staff-details>"));
    CHECK_EQUAL(2, notesBeforeForStaffDetailsTick(xml, "<sign>F</sign>"));
    const auto clefPos = xml.find("<sign>F</sign>");
    const auto staffDetailsPos = xml.find("<staff-details>");
    REQUIRE(clefPos != std::string::npos);
    REQUIRE(staffDetailsPos != std::string::npos);
    const auto first = std::min(clefPos, staffDetailsPos);
    const auto last = std::max(clefPos, staffDetailsPos);
    CHECK(xml.substr(first, last - first).find("</attributes>") == std::string::npos);

    const auto outScore = fromXml(xml);
    REQUIRE(!outScore.parts.empty());
    const auto &outStaff = outScore.parts.back().measures.back().staves.back();
    CHECK_EQUAL(1, outStaff.staffLines);
    CHECK_EQUAL(2, outStaff.staffDetailsTickTimePosition);
    REQUIRE(outStaff.clefs.size() == 1);
    CHECK_EQUAL(2, outStaff.clefs.front().tickTimePosition);
}

T_END;

// Two staves that differ only in where their staff-details change happens are not equal.
TEST(staffDetailsTickEquality, StaffDetailsTick)
{
    StaffData base;
    base.staffLines = 0;
    auto later = base;
    later.staffDetailsTickTimePosition = 3;
    CHECK(base != later);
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
TEST(clefInGapWrite, StaffDetailsTick)
{
    auto score = makeScoreForStaffDetailsTick(1);
    score.ticksPerQuarter = 2;
    auto &staff = score.parts.back().measures.back().staves.back();
    staff.voices[0].notes = {noteForClefPlacement(0, 2), noteForClefPlacement(2, 1), noteForClefPlacement(4, 4)};
    staff.clefs.push_back(bassClefForClefPlacement(3));

    const auto xml = toXml(score);
    CHECK_EQUAL(2, notesBeforeForStaffDetailsTick(xml, "<sign>F</sign>"));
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
TEST(clefAtMeasureEndAfterShortVoiceWrite, StaffDetailsTick)
{
    auto score = makeScoreForStaffDetailsTick(1);
    auto &staff = score.parts.back().measures.back().staves.back();
    staff.voices[0].notes = {noteForClefPlacement(0, 4)};
    staff.voices[1].notes = {noteForClefPlacement(0, 2)};
    staff.clefs.push_back(bassClefForClefPlacement(4));

    const auto xml = toXml(score);
    CHECK_EQUAL(2, notesBeforeForStaffDetailsTick(xml, "<sign>F</sign>"));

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
TEST(clefAfterMiddleBarlineWrite, StaffDetailsTick)
{
    auto score = makeScoreForStaffDetailsTick(2);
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
TEST(clefsAcrossVoicesReadSorted, StaffDetailsTick)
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

#endif
