// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// DirectionData::beforeGraceNote says which grace note a direction belongs to. These tests build
// scores in mx::api, write them, and check where each direction stands among the grace notes, and
// that reading the written file gives back the same references.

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
#include <utility>
#include <vector>

namespace graceNoteRefTest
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
                             std::optional<GraceNoteRef> inBeforeGraceNote = std::nullopt)
{
    MarkData mark{inDynamic};
    mark.tickTimePosition = inTick;
    DirectionData result{};
    result.tickTimePosition = inTick;
    result.directionTypes.assign(1, DirectionChoice{mark});
    result.beforeGraceNote = inBeforeGraceNote;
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
// note, followed by its step; a dynamic by its name; back and fwd for <backup> and <forward>.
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
} // namespace graceNoteRefTest

// A direction that does not name a grace note belongs to the main note, so it comes after the grace
// notes, just before the main note.
TEST(withoutReferenceGoesBeforeMainNote, GraceNoteRef)
{
    using namespace graceNoteRefTest;
    const auto source = graceRun({dynamic(StandardDynamic::f, 10)});
    CHECK_EQUAL("nA gD gE f nC", layout(source));
    const auto read = readBack(source);
    REQUIRE(directionsOf(read).size() == 1);
    CHECK(!directionsOf(read).front().beforeGraceNote.has_value());
    CHECK(directionsOf(read) == directionsOf(source));
}

T_END

TEST(namesEachGraceNote, GraceNoteRef)
{
    using namespace graceNoteRefTest;
    const auto first = graceRun({dynamic(StandardDynamic::p, 10, GraceNoteRef{0, 0})});
    CHECK_EQUAL("nA p gD gE nC", layout(first));
    CHECK(directionsOf(readBack(first)) == directionsOf(first));

    const auto second = graceRun({dynamic(StandardDynamic::p, 10, GraceNoteRef{0, 1})});
    CHECK_EQUAL("nA gD p gE nC", layout(second));
    CHECK(directionsOf(readBack(second)) == directionsOf(second));
}

T_END

// A dynamic on each grace note and one on the main note, the shape Finale users write.
TEST(oneDirectionForEachNote, GraceNoteRef)
{
    using namespace graceNoteRefTest;
    const auto source =
        graceRun({dynamic(StandardDynamic::pp, 10, GraceNoteRef{0, 0}),
                  dynamic(StandardDynamic::p, 10, GraceNoteRef{0, 1}), dynamic(StandardDynamic::f, 10)});
    CHECK_EQUAL("nA pp gD p gE f nC", layout(source));
    CHECK(directionsOf(readBack(source)) == directionsOf(source));
}

T_END

// The notes of a grace chord count as one grace note, and a direction never goes inside the chord.
TEST(graceChordCountsOnce, GraceNoteRef)
{
    using namespace graceNoteRefTest;
    const auto chord = graceRun({dynamic(StandardDynamic::p, 10, GraceNoteRef{0, 1})}, true);
    CHECK_EQUAL("nA gD p gE gG nC", layout(chord));
    CHECK(directionsOf(readBack(chord)) == directionsOf(chord));

    const auto pastChord = graceRun({dynamic(StandardDynamic::p, 10, GraceNoteRef{0, 2})}, true);
    CHECK_EQUAL("nA gD gE gG p nC", layout(pastChord));
}

T_END

// Grace notes that end a measure do not lead into a main note. A direction that does not name one
// of them comes after them.
TEST(afterTrailingGraceNotes, GraceNoteRef)
{
    using namespace graceNoteRefTest;
    const auto after = trailingGraces({dynamic(StandardDynamic::f, 20)});
    CHECK_EQUAL("nA gD gE f", layout(after));
    CHECK(directionsOf(readBack(after)) == directionsOf(after));

    const auto before = trailingGraces({dynamic(StandardDynamic::f, 20, GraceNoteRef{0, 0})});
    CHECK_EQUAL("nA f gD gE", layout(before));
    CHECK(directionsOf(readBack(before)) == directionsOf(before));
}

T_END

// A reference to a voice the staff does not have, to a grace note past the end of the run, or at a
// tick without grace notes, is written as if it were absent. Reading the file back gives an absent
// reference.
TEST(referenceToNothingIsAbsent, GraceNoteRef)
{
    using namespace graceNoteRefTest;
    const std::vector<GraceNoteRef> dangling = {GraceNoteRef{3, 0}, GraceNoteRef{0, 2}, GraceNoteRef{0, -1},
                                                GraceNoteRef{-1, 0}};
    for (const auto &reference : dangling)
    {
        const auto source = graceRun({dynamic(StandardDynamic::f, 10, reference)});
        CHECK_EQUAL("nA gD gE f nC", layout(source));
        const auto read = readBack(source);
        REQUIRE(directionsOf(read).size() == 1);
        CHECK(!directionsOf(read).front().beforeGraceNote.has_value());
    }

    const auto noGraceHere = graceRun({dynamic(StandardDynamic::f, 0, GraceNoteRef{0, 0})});
    CHECK_EQUAL("f nA gD gE nC", layout(noGraceHere));
    CHECK(!directionsOf(readBack(noGraceHere)).front().beforeGraceNote.has_value());
}

T_END

// A direction listed after another at the same tick is never written in front of it, so a reader
// finds them in the same order. When it names an earlier grace note, it goes just after the other
// direction instead.
TEST(listOrderWins, GraceNoteRef)
{
    using namespace graceNoteRefTest;
    const auto source = graceRun(
        {dynamic(StandardDynamic::p, 10, GraceNoteRef{0, 1}), dynamic(StandardDynamic::f, 10, GraceNoteRef{0, 0})});
    CHECK_EQUAL("nA gD p f gE nC", layout(source));
}

T_END

// The grace notes are in the second voice. The reference names that voice by its key, while each
// direction's own <voice> can name either voice; the references survive read, write and read.
TEST(secondVoiceReadWriteRead, GraceNoteRef)
{
    using namespace graceNoteRefTest;
    VoiceData lower;
    lower.notes = {note(Step::f, 0, 10), note(Step::g, 10, 10)};
    VoiceData upper;
    upper.notes = {grace(Step::d, 0), grace(Step::e, 0), note(Step::c, 0, 10), note(Step::a, 10, 10)};
    auto first = dynamic(StandardDynamic::pp, 0, GraceNoteRef{1, 0});
    first.voice = 2;
    auto second = dynamic(StandardDynamic::p, 0, GraceNoteRef{1, 1});
    second.voice = 1;
    auto main = dynamic(StandardDynamic::f, 0);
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

// The reader gives a voice the key that its <voice> number asks for after the measure is read, and
// the reference follows it.
TEST(referenceFollowsVoiceNumber, GraceNoteRef)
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
      <note><pitch><step>C</step><octave>5</octave></pitch><duration>1</duration><voice>3</voice><type>quarter</type></note>
    </measure>
  </part>
</score-partwise>)";
    const auto read = mxtest::fromXml(xml);
    const auto &staff = read.parts.front().measures.front().staves.front();
    REQUIRE(staff.voices.count(2) == 1);
    REQUIRE(staff.directions.size() == 1);
    REQUIRE(staff.directions.front().beforeGraceNote.has_value());
    CHECK_EQUAL(2, staff.directions.front().beforeGraceNote->voice);
    CHECK_EQUAL(1, staff.directions.front().beforeGraceNote->index);
}

T_END

#endif
