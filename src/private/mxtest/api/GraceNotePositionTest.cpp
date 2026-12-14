// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// DirectionData::graceNotePosition says where a direction is written among the grace notes at its
// tick. These tests build scores in mx::api, write them, check where each direction stands among the
// grace notes, and check what reading the written file gives back.

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/ScoreData.h"
#include "mxpugi/mxpugi.hpp"
#include "mxtest/api/TestHelpers.h"

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace graceNotePositionTest
{
using namespace mx::api;

inline NoteData note(Step inStep, int inTick, int inTicks)
{
    NoteData result{};
    result.pitchData.step = inStep;
    result.pitchData.octave = 5;
    result.tickTimePosition = inTick;
    result.durationData.durationTimeTicks = inTicks;
    result.durationData.durationName = inTicks == 20 ? DurationName::half : DurationName::quarter;
    return result;
}

inline NoteData grace(Step inStep, int inTick, bool inIsChord = false)
{
    NoteData result = note(inStep, inTick, 0);
    result.isGrace = true;
    result.isChord = inIsChord;
    result.durationData.durationName = DurationName::eighth;
    return result;
}

inline DirectionData dynamic(StandardDynamic inDynamic, int inTick,
                             std::optional<GraceNotePosition> inPosition = std::nullopt)
{
    MarkData mark{inDynamic};
    mark.tickTimePosition = inTick;
    DirectionData result{};
    result.tickTimePosition = inTick;
    result.directionTypes.assign(1, DirectionChoice{mark});
    result.graceNotePosition = inPosition;
    return result;
}

inline DirectionData wedge(const DirectionChoice &inChoice, int inTick,
                           std::optional<GraceNotePosition> inPosition = std::nullopt)
{
    DirectionData result{};
    result.tickTimePosition = inTick;
    result.directionTypes.assign(1, inChoice);
    result.graceNotePosition = inPosition;
    return result;
}

// One measure with one staff, ten ticks to the quarter.
inline ScoreData score(std::map<int, VoiceData> inVoices, std::vector<DirectionData> inDirections)
{
    ScoreData result;
    result.ticksPerQuarter = 10;
    result.parts.emplace_back();
    auto &measure = result.parts.back().measures.emplace_back();
    measure.timeSignature = TimeChoice{TimeSignatureData{"2", "4"}};
    measure.timeSignature.isImplicit = false;
    auto &staff = measure.staves.emplace_back();
    staff.voices = std::move(inVoices);
    staff.directions = std::move(inDirections);
    return result;
}

// A, then grace notes D and E and the main note C on beat 2. With inGraceChord, E is a chord with G.
inline ScoreData graceRun(std::vector<DirectionData> inDirections, bool inGraceChord = false)
{
    VoiceData voice;
    voice.notes = {note(Step::a, 0, 10), grace(Step::d, 10), grace(Step::e, 10, inGraceChord)};
    if (inGraceChord)
    {
        voice.notes.push_back(grace(Step::g, 10, true));
    }
    voice.notes.push_back(note(Step::c, 10, 10));
    return score({{0, voice}}, std::move(inDirections));
}

// A half note, then grace notes D and E that end the measure.
inline ScoreData trailingGraces(std::vector<DirectionData> inDirections)
{
    VoiceData voice;
    voice.notes = {note(Step::a, 0, 20), grace(Step::d, 20), grace(Step::e, 20)};
    return score({{0, voice}}, std::move(inDirections));
}

// The notes, directions and moves of the written measure, in order: n for a note, g for a grace
// note, followed by its step; a dynamic by its name; a wedge by its type; back and fwd for <backup>
// and <forward>.
inline std::string layout(const ScoreData &inScore)
{
    const std::string xml = mxtest::toXml(inScore);
    mxpugi::xml_document doc;
    if (!doc.load_string(xml.c_str()))
    {
        return "the written score did not parse";
    }
    std::string result;
    const auto measure = doc.document_element().child("part").child("measure");
    for (mxpugi::xml_node c = measure.first_child(); c; c = c.next_sibling())
    {
        const std::string_view name{c.name()};
        std::string token;
        if (name == "note")
        {
            token = std::string{c.child("grace") ? "g" : "n"} + c.child("pitch").child_value("step");
        }
        else if (name == "direction" && c.child("direction-type").child("wedge"))
        {
            token = c.child("direction-type").child("wedge").attribute("type").value();
        }
        else if (name == "direction")
        {
            token = c.child("direction-type").child("dynamics").first_child().name();
        }
        else if (name == "backup")
        {
            token = "back";
        }
        else if (name == "forward")
        {
            token = "fwd";
        }
        if (!token.empty())
        {
            result += (result.empty() ? "" : " ") + token;
        }
    }
    return result;
}

inline const std::vector<DirectionData> &directionsOf(const ScoreData &inScore)
{
    return inScore.parts.front().measures.front().staves.front().directions;
}

inline ScoreData readBack(const ScoreData &inScore)
{
    return mxtest::fromXml(mxtest::toXml(inScore));
}

// The grace note position of each direction read back from the written file, in the order of the
// staff's directions: the voice and the number of grace notes before it, or "-" without one.
inline std::string positionsOf(const ScoreData &inScore);

inline std::string positionsReadBack(const ScoreData &inScore)
{
    return positionsOf(readBack(inScore));
}

// The warnings written for the score's grace note positions, each as its tick and its message.
inline std::vector<std::pair<int, std::string>> positionWarnings(const ScoreData &inScore)
{
    Diagnostics diagnostics;
    const auto result = fromScore(inScore, diagnostics);
    std::vector<std::pair<int, std::string>> warnings;
    if (!result.ok())
    {
        warnings.emplace_back(-1, "fromScore failed");
        return warnings;
    }
    for (const auto &diagnostic : diagnostics.all())
    {
        if (diagnostic.message.find("grace note position") != std::string::npos &&
            diagnostic.severity == Severity::warning && diagnostic.code == DiagnosticCode::valueAdjusted)
        {
            warnings.emplace_back(diagnostic.location.tickTimePosition, diagnostic.message);
        }
    }
    return warnings;
}

// A score with one part of one measure in 2/4, one division to the quarter unless inDivisions says
// otherwise, holding inMeasure.
inline ScoreData fromMeasure(const std::string &inMeasure, int inDivisions = 1)
{
    return mxtest::fromXml(R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<score-partwise version="4.0">
  <part-list><score-part id="P1"><part-name>P</part-name></score-part></part-list>
  <part id="P1">
    <measure number="1">
      <attributes><divisions>)" +
                           std::to_string(inDivisions) +
                           R"(</divisions><time><beats>2</beats><beat-type>4</beat-type></time></attributes>)" +
                           inMeasure +
                           R"(
    </measure>
  </part>
</score-partwise>)");
}

// The grace note position of each of the score's directions: the voice and the number of grace
// notes before it, or "-" without one.
inline std::string positionsOf(const ScoreData &inScore)
{
    std::string result;
    for (const auto &direction : directionsOf(inScore))
    {
        result += result.empty() ? "" : " ";
        if (direction.graceNotePosition.has_value())
        {
            result += "{" + std::to_string(direction.graceNotePosition->voice) + "," +
                      std::to_string(direction.graceNotePosition->gracesBefore) + "}";
        }
        else
        {
            result += "-";
        }
    }
    return result;
}
} // namespace graceNotePositionTest

// Without a grace note position, a direction is written after the grace notes, just before the main
// note. Reading the file says that place explicitly: after the last grace note.
TEST(withoutPositionGoesAfterGraceNotes, GraceNotePosition)
{
    using namespace graceNotePositionTest;
    const auto source = graceRun({dynamic(StandardDynamic::f, 10)});
    CHECK_EQUAL("nA gD gE f nC", layout(source));
    CHECK_EQUAL("{0,2}", positionsReadBack(source));
    CHECK(positionWarnings(source).empty());
}

T_END

// Each place among the grace notes reads back as the same place.
TEST(eachPlaceAmongGraceNotes, GraceNotePosition)
{
    using namespace graceNotePositionTest;
    const std::vector<std::tuple<int, std::string, std::string>> places = {
        {0, "nA p gD gE nC", "{0,0}"}, {1, "nA gD p gE nC", "{0,1}"}, {2, "nA gD gE p nC", "{0,2}"}};
    for (const auto &[gracesBefore, expected, readPosition] : places)
    {
        const auto source = graceRun({dynamic(StandardDynamic::p, 10, GraceNotePosition{0, gracesBefore})});
        CHECK_EQUAL(expected, layout(source));
        CHECK_EQUAL(readPosition, positionsReadBack(source));
        CHECK(positionWarnings(source).empty());
    }
}

T_END

// A dynamic on each grace note and one on the main note, the shape Finale users write.
TEST(oneDirectionForEachNote, GraceNotePosition)
{
    using namespace graceNotePositionTest;
    const auto source =
        graceRun({dynamic(StandardDynamic::pp, 10, GraceNotePosition{0, 0}),
                  dynamic(StandardDynamic::p, 10, GraceNotePosition{0, 1}), dynamic(StandardDynamic::f, 10)});
    CHECK_EQUAL("nA pp gD p gE f nC", layout(source));
    CHECK_EQUAL("{0,0} {0,1} {0,2}", positionsReadBack(source));
}

T_END

// The same three dynamics listed with the main note's first. Each is still written at its own note,
// because a grace note position wins over the order of the list.
TEST(positionWinsOverListOrder, GraceNotePosition)
{
    using namespace graceNotePositionTest;
    const auto source =
        graceRun({dynamic(StandardDynamic::f, 10), dynamic(StandardDynamic::pp, 10, GraceNotePosition{0, 0}),
                  dynamic(StandardDynamic::p, 10, GraceNotePosition{0, 1})});
    CHECK_EQUAL("nA pp gD p gE f nC", layout(source));
    CHECK(positionWarnings(source).empty());

    const auto reversed = graceRun({dynamic(StandardDynamic::p, 10, GraceNotePosition{0, 1}),
                                    dynamic(StandardDynamic::f, 10, GraceNotePosition{0, 0})});
    CHECK_EQUAL("nA f gD p gE nC", layout(reversed));
    CHECK(positionWarnings(reversed).empty());
}

T_END

// The notes of a grace chord count as one grace note, and a direction never goes inside the chord.
TEST(graceChordCountsOnce, GraceNotePosition)
{
    using namespace graceNotePositionTest;
    const auto chord = graceRun({dynamic(StandardDynamic::p, 10, GraceNotePosition{0, 1})}, true);
    CHECK_EQUAL("nA gD p gE gG nC", layout(chord));
    CHECK(directionsOf(readBack(chord)) == directionsOf(chord));

    const auto afterChord = graceRun({dynamic(StandardDynamic::p, 10, GraceNotePosition{0, 2})}, true);
    CHECK_EQUAL("nA gD gE gG p nC", layout(afterChord));
    CHECK_EQUAL("{0,2}", positionsReadBack(afterChord));
}

T_END

// Grace notes that end a measure do not lead into a main note. A direction without a grace note
// position comes after them, the same as one placed after the last of them.
TEST(afterTrailingGraceNotes, GraceNotePosition)
{
    using namespace graceNotePositionTest;
    const auto after = trailingGraces({dynamic(StandardDynamic::f, 20)});
    CHECK_EQUAL("nA gD gE f", layout(after));
    CHECK_EQUAL("{0,2}", positionsReadBack(after));

    const auto afterLast = trailingGraces({dynamic(StandardDynamic::f, 20, GraceNotePosition{0, 2})});
    CHECK_EQUAL("nA gD gE f", layout(afterLast));
    CHECK_EQUAL("{0,2}", positionsReadBack(afterLast));

    const auto before = trailingGraces({dynamic(StandardDynamic::f, 20, GraceNotePosition{0, 0})});
    CHECK_EQUAL("nA f gD gE", layout(before));
    CHECK(directionsOf(readBack(before)) == directionsOf(before));
}

T_END

// A position that counts more grace notes than the voice has is written after the last one, and one
// that counts fewer than none before the first, each with a warning.
TEST(pastTheRun, GraceNotePosition)
{
    using namespace graceNotePositionTest;
    const auto past = graceRun({dynamic(StandardDynamic::f, 10, GraceNotePosition{0, 3})});
    CHECK_EQUAL("nA gD gE f nC", layout(past));
    CHECK_EQUAL("{0,2}", positionsReadBack(past));
    const auto pastWarnings = positionWarnings(past);
    REQUIRE(pastWarnings.size() == 1);
    CHECK_EQUAL(10, pastWarnings.front().first);

    const auto negative = graceRun({dynamic(StandardDynamic::f, 10, GraceNotePosition{0, -1})});
    CHECK_EQUAL("nA f gD gE nC", layout(negative));
    CHECK_EQUAL("{0,0}", positionsReadBack(negative));
    CHECK(positionWarnings(negative).size() == 1);
}

T_END

// A position that names a voice without grace notes at the direction's tick is written as if it were
// absent, with a warning.
TEST(voiceWithoutGraceNotesIsAbsent, GraceNotePosition)
{
    using namespace graceNotePositionTest;
    for (const auto &position : {GraceNotePosition{3, 0}, GraceNotePosition{-1, 0}})
    {
        const auto source = graceRun({dynamic(StandardDynamic::f, 10, position)});
        CHECK_EQUAL("nA gD gE f nC", layout(source));
        CHECK_EQUAL(1, static_cast<int>(positionWarnings(source).size()));
    }

    const auto noGraceHere = graceRun({dynamic(StandardDynamic::f, 0, GraceNotePosition{0, 0})});
    CHECK_EQUAL("f nA gD gE nC", layout(noGraceHere));
    CHECK_EQUAL("-", positionsReadBack(noGraceHere));
    CHECK_EQUAL(1, static_cast<int>(positionWarnings(noGraceHere).size()));
}

T_END

// The start of a spanner is written before its stop, so a direction that starts or stops a kind of
// spanner is never written ahead of one listed before it that starts or stops the same kind. Here a
// crescendo ends after the first grace note and a diminuendo listed after it asks to start before
// that grace note. The diminuendo is written after the end of the crescendo, with a warning.
TEST(spannerOrderWinsOverPosition, GraceNotePosition)
{
    using namespace graceNotePositionTest;
    WedgeStart crescendo{};
    crescendo.wedgeType = WedgeType::crescendo;
    WedgeStart diminuendo{};
    diminuendo.wedgeType = WedgeType::diminuendo;
    const auto source = graceRun(
        {wedge(DirectionChoice{crescendo}, 0), wedge(DirectionChoice{WedgeStop{}}, 10, GraceNotePosition{0, 1}),
         wedge(DirectionChoice{diminuendo}, 10, GraceNotePosition{0, 0}), wedge(DirectionChoice{WedgeStop{}}, 20)});
    CHECK_EQUAL("crescendo nA gD stop diminuendo gE nC stop", layout(source));
    const auto warnings = positionWarnings(source);
    REQUIRE(warnings.size() == 1);
    CHECK_EQUAL(10, warnings.front().first);

    const auto read = readBack(source);
    REQUIRE(directionsOf(read).size() == 4);
    CHECK(directionsOf(read).at(1).directionTypes.front().isWedgeStop());
    CHECK(directionsOf(read).at(2).directionTypes.front().isWedgeStart());
}

T_END

// The grace notes are in the second voice. The position names that voice by its index in
// StaffData::voices, while each direction's own <voice> can name either voice: the position says
// where the direction is written, not which voice it belongs to. The positions survive read, write and read.
TEST(secondVoiceReadWriteRead, GraceNotePosition)
{
    using namespace graceNotePositionTest;
    VoiceData lower;
    lower.notes = {note(Step::f, 0, 10), note(Step::g, 10, 10)};
    VoiceData upper;
    upper.notes = {grace(Step::d, 0), grace(Step::e, 0), note(Step::c, 0, 10), note(Step::a, 10, 10)};
    auto first = dynamic(StandardDynamic::pp, 0, GraceNotePosition{1, 0});
    first.voice = 2;
    auto second = dynamic(StandardDynamic::p, 0, GraceNotePosition{1, 1});
    second.voice = 1;
    auto main = dynamic(StandardDynamic::f, 0, GraceNotePosition{1, 2});
    main.voice = 2;
    const auto source = score({{0, lower}, {1, upper}}, {first, second, main});
    CHECK_EQUAL("nF nG back pp gD p gE f nC nA", layout(source));

    const auto read = readBack(source);
    CHECK(directionsOf(read) == directionsOf(source));
    const auto readAgain = readBack(read);
    CHECK(directionsOf(readAgain) == directionsOf(source));
    CHECK_EQUAL(layout(source), layout(readAgain));
}

T_END

// Without a position, a direction at the tick of the second voice's grace notes is written with the
// first voice, which has a note there, and the second voice's grace notes are not in its way.
TEST(withoutPositionStaysWithFirstVoice, GraceNotePosition)
{
    using namespace graceNotePositionTest;
    VoiceData lower;
    lower.notes = {note(Step::f, 0, 10), note(Step::g, 10, 10)};
    VoiceData upper;
    upper.notes = {grace(Step::d, 0), grace(Step::e, 0), note(Step::c, 0, 10), note(Step::a, 10, 10)};
    const auto source = score({{0, lower}, {1, upper}}, {dynamic(StandardDynamic::f, 0)});
    CHECK_EQUAL("f nF nG back gD gE nC nA", layout(source));
    CHECK_EQUAL("-", positionsReadBack(source));
}

T_END

// A voice that starts where the voice before it ends is written straight after it, without a
// <backup>. A direction without a position at that tick still goes after the second voice's grace
// note, not in front of it, and it reads back as after that grace note. Without the rule in
// directionPlacementChooseUnpositioned that moves it past the next pass's grace notes, it is written
// in front of E and reads back as {1,0}.
TEST(withoutPositionNotBeforeNextVoiceGraceNotes, GraceNotePosition)
{
    using namespace graceNotePositionTest;
    VoiceData first;
    first.notes = {note(Step::c, 0, 10)};
    VoiceData second;
    second.notes = {grace(Step::e, 10), note(Step::f, 10, 10)};
    const auto source = score({{0, first}, {1, second}}, {dynamic(StandardDynamic::p, 10)});
    CHECK_EQUAL("nC gE p nF", layout(source));
    CHECK_EQUAL("{1,1}", positionsReadBack(source));
}

T_END

// The second voice's stream comes first in this file. Its diminuendo starts at beat 2, before its
// note G, and the first voice's crescendo starts there too, before the grace note D. The crescendo
// has a position and stays in front of D. The diminuendo does not, and it is written with G, the
// first note at its tick without grace notes, so it does not stand next to D either; its stop
// follows it into the second voice. Without the rule in directionPlacementChooseTick that prefers a
// voice without grace notes, the diminuendo is written after D. Without numbers keeping the two
// wedges apart (isDirectionPlacementSpannerPair), the crescendo is moved after D with a warning.
TEST(spannerStartsBeforeGraceNoteAfterOtherVoice, GraceNotePosition)
{
    using namespace graceNotePositionTest;
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<score-partwise version="4.0">
  <part-list><score-part id="P1"><part-name>P</part-name></score-part></part-list>
  <part id="P1">
    <measure number="1">
      <attributes><divisions>1</divisions><time><beats>2</beats><beat-type>4</beat-type></time></attributes>
      <note><pitch><step>F</step><octave>4</octave></pitch><duration>1</duration><voice>2</voice><type>quarter</type></note>
      <direction><direction-type><wedge type="diminuendo" number="1"/></direction-type></direction>
      <note><pitch><step>G</step><octave>4</octave></pitch><duration>1</duration><voice>2</voice><type>quarter</type></note>
      <backup><duration>2</duration></backup>
      <note><pitch><step>C</step><octave>5</octave></pitch><duration>1</duration><voice>1</voice><type>quarter</type></note>
      <direction><direction-type><wedge type="crescendo" number="2"/></direction-type></direction>
      <note><grace/><pitch><step>D</step><octave>5</octave></pitch><voice>1</voice><type>eighth</type></note>
      <note><pitch><step>A</step><octave>4</octave></pitch><duration>1</duration><voice>1</voice><type>quarter</type></note>
      <direction><direction-type><wedge type="stop" number="2"/></direction-type></direction>
      <direction><direction-type><wedge type="stop" number="1"/></direction-type></direction>
    </measure>
  </part>
</score-partwise>)";
    const auto read = mxtest::fromXml(xml);
    CHECK_EQUAL("- {0,0} - -", positionsOf(read));
    CHECK_EQUAL("nC crescendo gD nA stop back nF diminuendo nG stop", layout(read));
    CHECK(positionWarnings(read).empty());
    CHECK_EQUAL(layout(read), layout(readBack(read)));
}

T_END

// The reader gives a voice the key that its <voice> number asks for after the measure is read, and
// the positions follow it. A direction between grace notes gets the place before the next one, and
// a direction after the last grace note gets the place after it.
TEST(positionFollowsVoiceNumber, GraceNotePosition)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<score-partwise version="4.0">
  <part-list><score-part id="P1"><part-name>P</part-name></score-part></part-list>
  <part id="P1">
    <measure number="1">
      <attributes><divisions>1</divisions></attributes>
      <note><pitch><step>A</step><octave>4</octave></pitch><duration>1</duration><voice>3</voice><type>quarter</type></note>
      <note><grace/><pitch><step>D</step><octave>5</octave></pitch><voice>3</voice><type>eighth</type></note>
      <direction><direction-type><dynamics><p/></dynamics></direction-type></direction>
      <note><grace/><pitch><step>E</step><octave>5</octave></pitch><voice>3</voice><type>eighth</type></note>
      <direction><direction-type><dynamics><f/></dynamics></direction-type></direction>
      <note><pitch><step>C</step><octave>5</octave></pitch><duration>1</duration><voice>3</voice><type>quarter</type></note>
    </measure>
  </part>
</score-partwise>)";
    const auto read = mxtest::fromXml(xml);
    const auto &staff = read.parts.front().measures.front().staves.front();
    REQUIRE(staff.voices.count(2) == 1);
    REQUIRE(staff.directions.size() == 2);
    CHECK(staff.directions.at(0).graceNotePosition == std::optional<mx::api::GraceNotePosition>{{2, 1}});
    CHECK(staff.directions.at(1).graceNotePosition == std::optional<mx::api::GraceNotePosition>{{2, 2}});
}

T_END

// Two wedges with different numbers are two spanners that cannot be taken for each other, so the order
// in which they are written does not matter. The second voice's diminuendo starts before its grace
// note and is written there. The first voice's crescendo, listed before it, still stops at the end
// of the first voice, ahead of the <backup>.
TEST(spannersWithOtherNumbersKeepTheirPlaces, GraceNotePosition)
{
    using namespace graceNotePositionTest;
    const auto read = fromMeasure(R"(
      <direction><direction-type><wedge type="crescendo" number="1"/></direction-type></direction>
      <note><pitch><step>C</step><octave>5</octave></pitch><duration>2</duration><voice>1</voice><type>half</type></note>
      <direction><direction-type><wedge type="stop" number="1"/></direction-type></direction>
      <backup><duration>2</duration></backup>
      <direction><direction-type><wedge type="diminuendo" number="2"/></direction-type></direction>
      <note><grace/><pitch><step>D</step><octave>5</octave></pitch><voice>2</voice><type>eighth</type></note>
      <note><pitch><step>F</step><octave>4</octave></pitch><duration>2</duration><voice>2</voice><type>half</type></note>
      <direction><direction-type><wedge type="stop" number="2"/></direction-type></direction>)");
    CHECK_EQUAL("- {1,0} - -", positionsOf(read));
    CHECK_EQUAL("crescendo nC stop back diminuendo gD nF stop", layout(read));
    CHECK(positionWarnings(read).empty());
}

T_END

// The second voice's stream comes first in this file, so its grace note C comes before the first
// voice's crescendo. The crescendo is not next to a grace note, so it does not get a position, and
// the reader does not look at where the other voice's grace notes are. The file is written in voice
// order, without a warning, and the stop stays before D.
TEST(otherVoiceGraceNotesDoNotGivePosition, GraceNotePosition)
{
    using namespace graceNotePositionTest;
    const auto read = fromMeasure(R"(
      <note><grace/><pitch><step>C</step><octave>5</octave></pitch><voice>2</voice><type>eighth</type></note>
      <note><pitch><step>G</step><octave>4</octave></pitch><duration>2</duration><voice>2</voice><type>half</type></note>
      <backup><duration>2</duration></backup>
      <direction><direction-type><wedge type="crescendo"/></direction-type></direction>
      <note><pitch><step>E</step><octave>5</octave></pitch><duration>1</duration><voice>1</voice><type>quarter</type></note>
      <direction><direction-type><wedge type="stop"/></direction-type></direction>
      <note><grace/><pitch><step>D</step><octave>5</octave></pitch><voice>1</voice><type>eighth</type></note>
      <note><pitch><step>F</step><octave>5</octave></pitch><duration>1</duration><voice>1</voice><type>quarter</type></note>)");
    CHECK_EQUAL("- {0,0}", positionsOf(read));
    CHECK_EQUAL("crescendo nE stop gD nF back gC nG", layout(read));
    CHECK(positionWarnings(read).empty());
    CHECK(directionsOf(readBack(read)) == directionsOf(read));
}

T_END

#endif
