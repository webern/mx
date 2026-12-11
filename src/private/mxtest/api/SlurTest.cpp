// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mxpugi/mxpugi.hpp"
#include "mxtest/api/TestHelpers.h"
#include "mxtest/file/MxFileRepository.h"

#include <sstream>

using namespace std;
using namespace mx::api;
using namespace mxtest;

namespace
{
constexpr const char *const fileName = "musescore-slur-start-stop.musicxml";
}

TEST(startStop, Slurs)
{
    const auto scoreData = mxtest::MxFileRepository::loadFile(fileName);
    CHECK_EQUAL(1, scoreData.parts.size());
    const auto &part = scoreData.parts.front();
    CHECK_EQUAL(2, part.measures.size())

    auto measure = part.measures.front();
    auto staff = measure.staves.front();
    auto voice = staff.voices.at(0);
    auto note = voice.notes.at(3);
    auto stop = note.noteAttachmentData.curveStops.at(0);
    CHECK(SpannerNumber(1) == stop.number);
    auto start = note.noteAttachmentData.curveStarts.at(0);
    CHECK(SpannerNumber(1) == start.number);

    // Write to XML and assert that stop happens before start
    const auto xml = toXml(scoreData);

    mxpugi::xml_document xdoc;
    xdoc.load_string(xml.c_str());
    auto root = xdoc.document_element();

    // Walk to the 6th child element (0-indexed: 5) which is "part"
    auto iter = root.begin();
    int idx = 0;
    while (iter != root.end() && idx < 5)
    {
        ++iter;
        ++idx;
    }
    REQUIRE(iter != root.end());
    CHECK_EQUAL(std::string{"part"}, std::string{iter->name()});

    // iter->begin() is the first measure; iter->begin()->begin() is first child of measure
    auto measureNode = iter->begin();
    REQUIRE(measureNode != iter->end());
    auto measureItemsIter = measureNode->begin();

    CHECK_EQUAL(std::string{"print"}, std::string{measureItemsIter->name()});
    ++measureItemsIter;
    CHECK_EQUAL(std::string{"attributes"}, std::string{measureItemsIter->name()});
    ++measureItemsIter;
    CHECK_EQUAL(std::string{"note"}, std::string{measureItemsIter->name()});
    ++measureItemsIter;
    CHECK_EQUAL(std::string{"note"}, std::string{measureItemsIter->name()});
    ++measureItemsIter;
    CHECK_EQUAL(std::string{"note"}, std::string{measureItemsIter->name()});
    ++measureItemsIter;
    CHECK_EQUAL(std::string{"note"}, std::string{measureItemsIter->name()});

    auto noteItemsIter = measureItemsIter->begin();
    CHECK_EQUAL(std::string{"pitch"}, std::string{noteItemsIter->name()});
    ++noteItemsIter;
    CHECK_EQUAL(std::string{"duration"}, std::string{noteItemsIter->name()});
    ++noteItemsIter;
    CHECK_EQUAL(std::string{"voice"}, std::string{noteItemsIter->name()});
    ++noteItemsIter;
    CHECK_EQUAL(std::string{"type"}, std::string{noteItemsIter->name()});
    ++noteItemsIter;
    CHECK_EQUAL(std::string{"stem"}, std::string{noteItemsIter->name()});
    ++noteItemsIter;
    CHECK_EQUAL(std::string{"notations"}, std::string{noteItemsIter->name()});

    auto notationIter = noteItemsIter->begin();
    CHECK_EQUAL(std::string{"slur"}, std::string{notationIter->name()});
    auto stopValue = std::string{notationIter->attribute("type").value()};
    CHECK_EQUAL(std::string{"stop"}, stopValue);

    ++notationIter;
    CHECK_EQUAL(std::string{"slur"}, std::string{notationIter->name()});
    auto startValue = std::string{notationIter->attribute("type").value()};
    CHECK_EQUAL(std::string{"start"}, startValue);
}

T_END

// A part at 2 divisions and a part at 3 give the score 6 ticks per quarter, so a bezier offset in
// the first part reads as three times as many ticks, and is written that way.
TEST(bezierOffsetIsInScoreTicks, Slurs)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<score-partwise version="4.0">
  <part-list>
    <score-part id="P1"><part-name>P1</part-name></score-part>
    <score-part id="P2"><part-name>P2</part-name></score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes><divisions>2</divisions></attributes>
      <note>
        <pitch><step>C</step><octave>4</octave></pitch><duration>2</duration><type>quarter</type>
        <notations><slur type="start" number="1" bezier-offset="1"/></notations>
      </note>
      <note>
        <pitch><step>D</step><octave>4</octave></pitch><duration>2</duration><type>quarter</type>
        <notations><slur type="continue" number="1" bezier-offset="-1" bezier-offset2="0.75"/></notations>
      </note>
      <note>
        <pitch><step>E</step><octave>4</octave></pitch><duration>2</duration><tie type="start"/><type>quarter</type>
        <notations>
          <tied type="start" bezier-offset="3"/>
          <slur type="stop" number="1" bezier-offset="-2"/>
        </notations>
      </note>
      <note>
        <pitch><step>E</step><octave>4</octave></pitch><duration>2</duration><tie type="stop"/><type>quarter</type>
        <notations><tied type="stop" bezier-offset="-4"/></notations>
      </note>
    </measure>
  </part>
  <part id="P2">
    <measure number="1">
      <attributes><divisions>3</divisions></attributes>
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>12</duration><type>whole</type></note>
    </measure>
  </part>
</score-partwise>)";

    const auto score = mxtest::fromXml(xml);
    CHECK_EQUAL(6, score.ticksPerQuarter);
    const auto &notes = score.parts.front().measures.front().staves.front().voices.at(0).notes;
    REQUIRE(notes.size() == 4);

    const auto &slurStarts = notes.at(0).noteAttachmentData.curveStarts;
    REQUIRE(slurStarts.size() == 1);
    CHECK(CurveType::slur == slurStarts.front().curveType);
    CHECK(slurStarts.front().curvePoints.isBezierOffsetSpecified);
    CHECK_EQUAL(3, slurStarts.front().curvePoints.bezierOffset);

    const auto &slurContinues = notes.at(1).noteAttachmentData.curveContinuations;
    REQUIRE(slurContinues.size() == 1);
    CHECK(slurContinues.front().curvePoints.isBezierOffsetSpecified);
    CHECK_EQUAL(-3, slurContinues.front().curvePoints.bezierOffset);
    CHECK(slurContinues.front().isBezierOffset2Specified);
    CHECK_DOUBLES_EQUAL(2.25, slurContinues.front().bezierOffset2, 1e-9);

    const auto &slurStops = notes.at(2).noteAttachmentData.curveStops;
    REQUIRE(slurStops.size() == 1);
    CHECK(slurStops.front().curvePoints.isBezierOffsetSpecified);
    CHECK_EQUAL(-6, slurStops.front().curvePoints.bezierOffset);

    const auto &tieStarts = notes.at(2).noteAttachmentData.curveStarts;
    REQUIRE(tieStarts.size() == 1);
    CHECK(CurveType::tie == tieStarts.front().curveType);
    CHECK(tieStarts.front().curvePoints.isBezierOffsetSpecified);
    CHECK_EQUAL(9, tieStarts.front().curvePoints.bezierOffset);

    const auto &tieStops = notes.at(3).noteAttachmentData.curveStops;
    REQUIRE(tieStops.size() == 1);
    CHECK(CurveType::tie == tieStops.front().curveType);
    CHECK(tieStops.front().curvePoints.isBezierOffsetSpecified);
    CHECK_EQUAL(-12, tieStops.front().curvePoints.bezierOffset);

    const auto written = mxtest::toXml(score);
    CHECK(written.find("<divisions>6</divisions>") != std::string::npos);
    for (const auto *const attribute : {"bezier-offset=\"3\"", "bezier-offset=\"-3\"", "bezier-offset2=\"2.25\"",
                                        "bezier-offset=\"-6\"", "bezier-offset=\"9\"", "bezier-offset=\"-12\""})
    {
        INFO(attribute);
        CHECK(written.find(attribute) != std::string::npos);
    }

    const auto reread = mxtest::fromXml(written);
    CHECK(reread.parts.front().measures.front().staves.front().voices.at(0).notes == notes);
}

T_END

// A bezier-offset2 is a double, and converting it to ticks can leave it a tiny bit off the number
// that is written: 0.1 at 2 divisions in a score at 6 is 0.1 * 3, which is not exactly 0.3.
TEST(bezierOffset2EqualAfterRoundTrip, Slurs)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<score-partwise version="4.0">
  <part-list>
    <score-part id="P1"><part-name>P1</part-name></score-part>
    <score-part id="P2"><part-name>P2</part-name></score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes><divisions>2</divisions></attributes>
      <note>
        <pitch><step>C</step><octave>4</octave></pitch><duration>8</duration><type>whole</type>
        <notations><slur type="continue" number="1" bezier-offset2="0.1"/></notations>
      </note>
    </measure>
  </part>
  <part id="P2">
    <measure number="1">
      <attributes><divisions>3</divisions></attributes>
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>12</duration><type>whole</type></note>
    </measure>
  </part>
</score-partwise>)";

    const auto continuationOf = [](const ScoreData &score) {
        const auto &notes = score.parts.front().measures.front().staves.front().voices.at(0).notes;
        return notes.at(0).noteAttachmentData.curveContinuations.at(0);
    };

    const auto score = mxtest::fromXml(xml);
    CHECK_EQUAL(6, score.ticksPerQuarter);
    const auto read = continuationOf(score);
    CHECK(read.isBezierOffset2Specified);
    CHECK_DOUBLES_EQUAL(0.3, read.bezierOffset2, 1e-9);

    const auto written = mxtest::toXml(score);
    CHECK(written.find("bezier-offset2=\"0.3\"") != std::string::npos);
    CHECK(read == continuationOf(mxtest::fromXml(written)));

    auto different = read;
    different.bezierOffset2 = 0.31;
    CHECK(read != different);
}

T_END

// A part that changes <divisions> converts each bezier offset by the divisions in effect where it
// stands. The first part starts at 1 division and changes to 2 in measure 2, then back to 1 in the
// middle of measure 3; the second part is at 2, so the score has 2 ticks per quarter. One slur
// crosses each change.
TEST(bezierOffsetFollowsDivisionsChange, Slurs)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<score-partwise version="4.0">
  <part-list>
    <score-part id="P1"><part-name>P1</part-name></score-part>
    <score-part id="P2"><part-name>P2</part-name></score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes><divisions>1</divisions></attributes>
      <note>
        <pitch><step>C</step><octave>4</octave></pitch><duration>4</duration><type>whole</type>
        <notations><slur type="start" number="1" bezier-offset="1"/></notations>
      </note>
    </measure>
    <measure number="2">
      <attributes><divisions>2</divisions></attributes>
      <note>
        <pitch><step>D</step><octave>4</octave></pitch><duration>8</duration><type>whole</type>
        <notations><slur type="stop" number="1" bezier-offset="1"/></notations>
      </note>
    </measure>
    <measure number="3">
      <note>
        <pitch><step>E</step><octave>4</octave></pitch><duration>4</duration><type>half</type>
        <notations><slur type="start" number="1" bezier-offset="1"/></notations>
      </note>
      <attributes><divisions>1</divisions></attributes>
      <note>
        <pitch><step>F</step><octave>4</octave></pitch><duration>2</duration><type>half</type>
        <notations><slur type="stop" number="1" bezier-offset="1"/></notations>
      </note>
    </measure>
  </part>
  <part id="P2">
    <measure number="1">
      <attributes><divisions>2</divisions></attributes>
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>8</duration><type>whole</type></note>
    </measure>
    <measure number="2">
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>8</duration><type>whole</type></note>
    </measure>
    <measure number="3">
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>8</duration><type>whole</type></note>
    </measure>
  </part>
</score-partwise>)";

    const auto score = mxtest::fromXml(xml);
    CHECK_EQUAL(2, score.ticksPerQuarter);
    const auto &measures = score.parts.front().measures;
    REQUIRE(measures.size() == 3);
    const auto attachmentsOf = [&measures](std::size_t measureIndex, std::size_t noteIndex) {
        const auto &notes = measures.at(measureIndex).staves.front().voices.at(0).notes;
        return notes.at(noteIndex).noteAttachmentData;
    };

    const auto firstStarts = attachmentsOf(0, 0).curveStarts;
    REQUIRE(firstStarts.size() == 1);
    CHECK_EQUAL(2, firstStarts.front().curvePoints.bezierOffset);

    const auto firstStops = attachmentsOf(1, 0).curveStops;
    REQUIRE(firstStops.size() == 1);
    CHECK_EQUAL(1, firstStops.front().curvePoints.bezierOffset);

    const auto secondStarts = attachmentsOf(2, 0).curveStarts;
    REQUIRE(secondStarts.size() == 1);
    CHECK_EQUAL(1, secondStarts.front().curvePoints.bezierOffset);

    const auto secondStops = attachmentsOf(2, 1).curveStops;
    REQUIRE(secondStops.size() == 1);
    CHECK_EQUAL(2, secondStops.front().curvePoints.bezierOffset);
}

T_END

#endif
