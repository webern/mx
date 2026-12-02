// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/ScoreData.h"
#include "mxtest/api/TestHelpers.h"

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

// One measure of four quarter notes on a one-staff part, with inMiddle placed between the third and
// fourth notes.
static std::string xmlForStaffDetailsTick(const std::string &inMiddle)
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
        <divisions>1</divisions>
      </attributes>)" +
           note + note + note + inMiddle + note + R"(
    </measure>
  </part>
</score-partwise>)";
}

// Counts the <note> elements that come before inNeedle in inXml.
static int notesBeforeForStaffDetailsTick(const std::string &inXml, const std::string &inNeedle)
{
    const auto end = inXml.find(inNeedle);
    if (end == std::string::npos)
    {
        return -1;
    }
    int count = 0;
    for (auto pos = inXml.find("<note"); pos != std::string::npos && pos < end; pos = inXml.find("<note", pos + 1))
    {
        ++count;
    }
    return count;
}

// A <staff-details> before the fourth note is read at the fourth note's tick.
TEST(midMeasureStaffDetailsRead, StaffDetailsTick)
{
    const auto score = fromXml(xmlForStaffDetailsTick(R"(
      <attributes>
        <staff-details>
          <staff-lines>0</staff-lines>
        </staff-details>
      </attributes>)"));
    REQUIRE(!score.parts.empty());
    const auto &staff = score.parts.back().measures.back().staves.back();
    CHECK_EQUAL(0, staff.staffLines);
    CHECK_EQUAL(3 * score.ticksPerQuarter, staff.staffDetailsTickTimePosition);
}

T_END;

// A <staff-details> at the start of the measure is read at tick 0.
TEST(measureStartStaffDetailsRead, StaffDetailsTick)
{
    const auto score = fromXml(xmlForStaffDetailsTick(""));
    REQUIRE(!score.parts.empty());
    const auto &staff = score.parts.back().measures.back().staves.back();
    CHECK_EQUAL(VALUE_UNSPECIFIED, staff.staffLines);
    CHECK_EQUAL(0, staff.staffDetailsTickTimePosition);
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

#endif
