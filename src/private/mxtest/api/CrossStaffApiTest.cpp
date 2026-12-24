// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/MusicXml.h"
#include "mxpugi/mxpugi.hpp"
#include "mxtest/api/RoundTrip.h"
#include "mxtest/api/TestHelpers.h"

#include <iterator>
#include <string>
#include <string_view>
#include <vector>

using namespace std;
using namespace mx::api;
using namespace mxtest;

namespace crossStaffApiTest
{
inline size_t countOccurrences(const std::string &haystack, const std::string &needle)
{
    size_t count = 0;
    for (auto pos = haystack.find(needle); pos != std::string::npos; pos = haystack.find(needle, pos + 1))
    {
        ++count;
    }
    return count;
}

// two staves, one voice on staff 1 whose beamed run dips onto staff 2 for its middle two
// notes, plus a whole rest on staff 2
inline ScoreData makeCrossStaffScore()
{
    ScoreData score;
    score.ticksPerQuarter = 2;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    measure.staves.emplace_back();

    auto &notes = measure.staves.at(0).voices[0].notes;

    for (int i = 0; i < 4; ++i)
    {
        NoteData note;
        note.pitchData.step = Step::c;
        note.pitchData.octave = 5;
        note.tickTimePosition = i;
        note.durationData.durationName = DurationName::eighth;
        note.durationData.durationTimeTicks = 1;
        notes.push_back(note);
    }

    notes.at(0).beams = {Beam::begin};
    notes.at(1).beams = {Beam::extend};
    notes.at(2).beams = {Beam::extend};
    notes.at(3).beams = {Beam::end};
    notes.at(1).crossStaffIndex = 1;
    notes.at(2).crossStaffIndex = 1;

    NoteData rest;
    rest.isRest = true;
    rest.tickTimePosition = 0;
    rest.durationData.durationName = DurationName::whole;
    rest.durationData.durationTimeTicks = 8;
    measure.staves.at(1).voices[0].notes.push_back(rest);

    return score;
}
} // namespace crossStaffApiTest

TEST(writeCrossStaffOverride, CrossStaff)
{
    const auto score = crossStaffApiTest::makeCrossStaffScore();
    const auto xml = mxtest::toXml(score);

    // the two overridden notes plus the staff-2 rest
    CHECK_EQUAL(3, crossStaffApiTest::countOccurrences(xml, "<staff>2</staff>"));

    // the two non-overridden beamed notes
    CHECK_EQUAL(2, crossStaffApiTest::countOccurrences(xml, "<staff>1</staff>"));

    // the beamed run stays adjacent in the stream: no forward, and only the single backup
    // that rewinds to write the staff-2 rest
    CHECK_EQUAL(0, crossStaffApiTest::countOccurrences(xml, "<forward>"));
    CHECK_EQUAL(1, crossStaffApiTest::countOccurrences(xml, "<backup>"));
}

T_END;

TEST(roundTripCrossStaffOverride, CrossStaff)
{
    const auto score = crossStaffApiTest::makeCrossStaffScore();
    const auto out = mxtest::roundTrip(score);

    REQUIRE(out.parts.size() == 1);
    const auto &measure = out.parts.at(0).measures.at(0);
    REQUIRE(measure.staves.size() == 2);
    REQUIRE(measure.staves.at(0).voices.size() == 1);
    const auto &notes = measure.staves.at(0).voices.at(0).notes;
    REQUIRE(notes.size() == 4);

    CHECK(!notes.at(0).crossStaffIndex.has_value());
    REQUIRE(notes.at(1).crossStaffIndex.has_value());
    CHECK_EQUAL(1, *notes.at(1).crossStaffIndex);
    REQUIRE(notes.at(2).crossStaffIndex.has_value());
    CHECK_EQUAL(1, *notes.at(2).crossStaffIndex);
    CHECK(!notes.at(3).crossStaffIndex.has_value());

    CHECK_EQUAL(0, notes.at(0).tickTimePosition);
    CHECK_EQUAL(1, notes.at(1).tickTimePosition);
    CHECK_EQUAL(2, notes.at(2).tickTimePosition);
    CHECK_EQUAL(3, notes.at(3).tickTimePosition);

    REQUIRE(measure.staves.at(1).voices.size() == 1);
    const auto &staffTwoNotes = measure.staves.at(1).voices.at(0).notes;
    REQUIRE(staffTwoNotes.size() == 1);
    CHECK(staffTwoNotes.at(0).isRest);
    CHECK(!staffTwoNotes.at(0).crossStaffIndex.has_value());
}

T_END;

namespace crossStaffApiTest
{
constexpr const char *const xmlHeader = R"(<score-partwise version="3.0">
  <part-list>
    <score-part id="P1">
      <part-name>MusicXML Part</part-name>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes>
        <divisions>2</divisions>
        <staves>2</staves>
        <clef number="1">
          <sign>G</sign>
          <line>2</line>
        </clef>
        <clef number="2">
          <sign>F</sign>
          <line>4</line>
        </clef>
      </attributes>
)";

constexpr const char *const xmlFooter = R"(    </measure>
  </part>
</score-partwise>
)";

inline std::string makeNoteXml(const char *step, int octave, const char *staff, const char *beam)
{
    std::string xml;
    xml += "      <note>\n        <pitch>\n          <step>";
    xml += step;
    xml += "</step>\n          <octave>";
    xml += std::to_string(octave);
    xml += "</octave>\n        </pitch>\n        <duration>1</duration>\n        <voice>1</voice>\n";
    xml += "        <type>eighth</type>\n        <staff>";
    xml += staff;
    xml += "</staff>\n";
    if (beam)
    {
        xml += "        <beam number=\"1\">";
        xml += beam;
        xml += "</beam>\n";
    }
    xml += "      </note>\n";
    return xml;
}
} // namespace crossStaffApiTest

// the ly43d measure 1 shape: a voice living on staff 2 with two beam groups that cross to
// staff 1; the second group begins on the foreign staff, which exercises the sticky home
TEST(readStickyHomeCrossStaffBeams, CrossStaff)
{
    using namespace crossStaffApiTest;
    std::string xml = xmlHeader;
    xml += makeNoteXml("A", 3, "2", "begin");
    xml += makeNoteXml("E", 4, "1", "continue");
    xml += makeNoteXml("A", 3, "2", "continue");
    xml += makeNoteXml("E", 4, "1", "end");
    xml += makeNoteXml("C", 5, "1", "begin");
    xml += makeNoteXml("E", 4, "1", "continue");
    xml += makeNoteXml("A", 3, "2", "continue");
    xml += makeNoteXml("B", 4, "2", "end");
    xml += xmlFooter;

    const auto score = mxtest::fromXml(xml);
    REQUIRE(score.parts.size() == 1);
    const auto &measure = score.parts.at(0).measures.at(0);
    REQUIRE(measure.staves.size() == 2);

    // the whole voice stays on its home staff (staff 2)
    CHECK(measure.staves.at(0).voices.empty());
    REQUIRE(measure.staves.at(1).voices.size() == 1);
    const auto &notes = measure.staves.at(1).voices.at(0).notes;
    REQUIRE(notes.size() == 8);

    // every note whose <staff> named staff 1 carries the override; the rest do not
    const std::vector<bool> expectCross{false, true, false, true, true, true, false, false};
    for (size_t i = 0; i < notes.size(); ++i)
    {
        if (expectCross.at(i))
        {
            REQUIRE(notes.at(i).crossStaffIndex.has_value());
            CHECK_EQUAL(0, *notes.at(i).crossStaffIndex);
        }
        else
        {
            CHECK(!notes.at(i).crossStaffIndex.has_value());
        }
        CHECK_EQUAL(static_cast<int>(i), notes.at(i).tickTimePosition);
    }
}

T_END;

TEST(readCrossStaffChord, CrossStaff)
{
    using namespace crossStaffApiTest;
    std::string xml = xmlHeader;
    xml += R"(      <note>
        <pitch>
          <step>C</step>
          <octave>3</octave>
        </pitch>
        <duration>2</duration>
        <voice>1</voice>
        <type>quarter</type>
        <staff>2</staff>
      </note>
      <note>
        <chord/>
        <pitch>
          <step>E</step>
          <octave>4</octave>
        </pitch>
        <duration>2</duration>
        <voice>1</voice>
        <type>quarter</type>
        <staff>1</staff>
      </note>
)";
    xml += xmlFooter;

    const auto score = mxtest::fromXml(xml);
    const auto &measure = score.parts.at(0).measures.at(0);
    REQUIRE(measure.staves.size() == 2);

    // the chord member follows its chord's first note into staff 2 with the override set
    CHECK(measure.staves.at(0).voices.empty());
    REQUIRE(measure.staves.at(1).voices.size() == 1);
    const auto &notes = measure.staves.at(1).voices.at(0).notes;
    REQUIRE(notes.size() == 2);
    CHECK(notes.at(0).isChord);
    CHECK(notes.at(1).isChord);
    CHECK(!notes.at(0).crossStaffIndex.has_value());
    REQUIRE(notes.at(1).crossStaffIndex.has_value());
    CHECK_EQUAL(0, *notes.at(1).crossStaffIndex);
    CHECK_EQUAL(notes.at(0).tickTimePosition, notes.at(1).tickTimePosition);
}

T_END;

TEST(readUnbeamedStaffChangeIsStructural, CrossStaff)
{
    using namespace crossStaffApiTest;
    std::string xml = xmlHeader;
    xml += R"(      <note>
        <pitch>
          <step>C</step>
          <octave>5</octave>
        </pitch>
        <duration>2</duration>
        <voice>1</voice>
        <type>quarter</type>
        <staff>1</staff>
      </note>
      <note>
        <pitch>
          <step>C</step>
          <octave>3</octave>
        </pitch>
        <duration>2</duration>
        <voice>1</voice>
        <type>quarter</type>
        <staff>2</staff>
      </note>
)";
    xml += xmlFooter;

    const auto score = mxtest::fromXml(xml);
    const auto &measure = score.parts.at(0).measures.at(0);
    REQUIRE(measure.staves.size() == 2);

    // no beam, no chord: the notes bucket to the staves their <staff> values name
    REQUIRE(measure.staves.at(0).voices.size() == 1);
    REQUIRE(measure.staves.at(1).voices.size() == 1);
    const auto &staffOneNotes = measure.staves.at(0).voices.at(0).notes;
    const auto &staffTwoNotes = measure.staves.at(1).voices.at(0).notes;
    REQUIRE(staffOneNotes.size() == 1);
    REQUIRE(staffTwoNotes.size() == 1);
    CHECK(!staffOneNotes.at(0).crossStaffIndex.has_value());
    CHECK(!staffTwoNotes.at(0).crossStaffIndex.has_value());
}

T_END;

TEST(readPureForeignStaffGroupNotRelocated, CrossStaff)
{
    using namespace crossStaffApiTest;
    std::string xml = xmlHeader;
    xml += R"(      <note>
        <pitch>
          <step>C</step>
          <octave>5</octave>
        </pitch>
        <duration>2</duration>
        <voice>1</voice>
        <type>quarter</type>
        <staff>1</staff>
      </note>
)";
    xml += makeNoteXml("C", 3, "2", "begin");
    xml += makeNoteXml("D", 3, "2", "continue");
    xml += makeNoteXml("E", 3, "2", "continue");
    xml += makeNoteXml("F", 3, "2", "end");
    xml += xmlFooter;

    const auto score = mxtest::fromXml(xml);
    const auto &measure = score.parts.at(0).measures.at(0);
    REQUIRE(measure.staves.size() == 2);

    // a beam group entirely on one staff never relocates, even though the voice started
    // on the other staff
    REQUIRE(measure.staves.at(0).voices.size() == 1);
    REQUIRE(measure.staves.at(1).voices.size() == 1);
    CHECK_EQUAL(1, measure.staves.at(0).voices.at(0).notes.size());
    const auto &groupNotes = measure.staves.at(1).voices.at(0).notes;
    REQUIRE(groupNotes.size() == 4);

    for (const auto &note : groupNotes)
    {
        CHECK(!note.crossStaffIndex.has_value());
    }
}

T_END;

namespace crossStaffApiTest
{
// Voice 1 beams four eighths that cross down to staff 2 for the third one, and leaves the second
// eighth as a rest. Voice 2 plays in that rest, on the staff {otherVoiceStaff} names. There is no
// <backup>: the <voice> text alone tells the two voices apart.
constexpr const char *const kOtherVoiceInBeamGroupXml = R"(      <note>
        <pitch>
          <step>C</step>
          <octave>5</octave>
        </pitch>
        <duration>1</duration>
        <voice>1</voice>
        <type>eighth</type>
        <staff>1</staff>
        <beam number="1">begin</beam>
      </note>
      <note>
        <pitch>
          <step>G</step>
          <octave>4</octave>
        </pitch>
        <duration>1</duration>
        <voice>2</voice>
        <type>eighth</type>
        <staff>{otherVoiceStaff}</staff>
      </note>
      <note>
        <pitch>
          <step>A</step>
          <octave>3</octave>
        </pitch>
        <duration>1</duration>
        <voice>1</voice>
        <type>eighth</type>
        <staff>2</staff>
        <beam number="1">continue</beam>
      </note>
      <note>
        <pitch>
          <step>E</step>
          <octave>5</octave>
        </pitch>
        <duration>1</duration>
        <voice>1</voice>
        <type>eighth</type>
        <staff>1</staff>
        <beam number="1">end</beam>
      </note>
)";

// The score of kOtherVoiceInBeamGroupXml with voice 2 on staff inOtherVoiceStaff (1 or 2).
inline std::string makeOtherVoiceInBeamGroupXml(int inOtherVoiceStaff)
{
    std::string body = kOtherVoiceInBeamGroupXml;
    const std::string placeholder = "{otherVoiceStaff}";
    body.replace(body.find(placeholder), placeholder.size(), std::to_string(inOtherVoiceStaff));
    return std::string{xmlHeader} + body + xmlFooter;
}

// Checks that the voice 1 beam group of kOtherVoiceInBeamGroupXml stays together on staff 1, with
// its third note marked as drawn on staff 2, and that voice 2 is a voice of its own on staff
// inOtherVoiceStaff.
inline void checkOtherVoiceInBeamGroup(const ScoreData &inScore, int inOtherVoiceStaff)
{
    REQUIRE(inScore.parts.size() == 1);
    const auto &measure = inScore.parts.at(0).measures.at(0);
    REQUIRE(measure.staves.size() == 2);

    const auto &groupVoices = measure.staves.at(0).voices;
    const auto &otherVoices = measure.staves.at(inOtherVoiceStaff - 1).voices;
    const bool isSameStaff = inOtherVoiceStaff == 1;
    REQUIRE(groupVoices.size() == (isSameStaff ? 2 : 1));
    REQUIRE(measure.staves.at(1).voices.size() == (isSameStaff ? 0 : 1));
    const auto &groupNotes = groupVoices.begin()->second.notes;
    const auto &otherNotes = std::prev(otherVoices.end())->second.notes;

    REQUIRE(groupNotes.size() == 3);
    CHECK(groupNotes.at(0).pitchData.step == Step::c);
    CHECK(groupNotes.at(1).pitchData.step == Step::a);
    CHECK(groupNotes.at(2).pitchData.step == Step::e);
    CHECK_EQUAL(0, groupNotes.at(0).tickTimePosition);
    CHECK_EQUAL(2, groupNotes.at(1).tickTimePosition);
    CHECK_EQUAL(3, groupNotes.at(2).tickTimePosition);
    CHECK(!groupNotes.at(0).crossStaffIndex.has_value());
    REQUIRE(groupNotes.at(1).crossStaffIndex.has_value());
    CHECK_EQUAL(1, *groupNotes.at(1).crossStaffIndex);
    CHECK(!groupNotes.at(2).crossStaffIndex.has_value());
    CHECK(groupNotes.at(0).beams == std::vector<BeamData>{Beam::begin});
    CHECK(groupNotes.at(1).beams == std::vector<BeamData>{Beam::extend});
    CHECK(groupNotes.at(2).beams == std::vector<BeamData>{Beam::end});

    REQUIRE(otherNotes.size() == 1);
    CHECK(otherNotes.at(0).pitchData.step == Step::g);
    CHECK_EQUAL(1, otherNotes.at(0).tickTimePosition);
    CHECK(!otherNotes.at(0).crossStaffIndex.has_value());
}
} // namespace crossStaffApiTest

// a note of another voice inside a cross-staff beam group, with no <backup>, does not break the
// group
TEST(readCrossStaffBeamGroupAroundOtherVoice, CrossStaff)
{
    using namespace crossStaffApiTest;
    const auto score = mxtest::fromXml(makeOtherVoiceInBeamGroupXml(1));
    checkOtherVoiceInBeamGroup(score, 1);
    checkOtherVoiceInBeamGroup(mxtest::fromXml(mxtest::toXml(score)), 1);
}

T_END;

// the same, with the other voice on the staff the group crosses to
TEST(writeCrossStaffBeamGroupAroundOtherStaffVoice, CrossStaff)
{
    using namespace crossStaffApiTest;
    const auto score = mxtest::fromXml(makeOtherVoiceInBeamGroupXml(2));
    checkOtherVoiceInBeamGroup(score, 2);
    checkOtherVoiceInBeamGroup(mxtest::fromXml(mxtest::toXml(score)), 2);
}

T_END;

// a beam group over a rest written as a <forward> stays one group, so a group that crosses staves
// keeps its notes on one staff
TEST(readCrossStaffBeamGroupOverForwardRest, CrossStaff)
{
    using namespace crossStaffApiTest;
    std::string xml = xmlHeader;
    xml += makeNoteXml("C", 5, "1", "begin");
    xml += R"(      <forward>
        <duration>1</duration>
      </forward>
)";
    xml += makeNoteXml("A", 3, "2", "continue");
    xml += makeNoteXml("E", 5, "1", "end");
    xml += xmlFooter;

    const auto check = [](const ScoreData &inScore) {
        REQUIRE(inScore.parts.size() == 1);
        const auto &measure = inScore.parts.at(0).measures.at(0);
        REQUIRE(measure.staves.size() == 2);
        CHECK(measure.staves.at(1).voices.empty());
        REQUIRE(measure.staves.at(0).voices.size() == 1);
        const auto &notes = measure.staves.at(0).voices.begin()->second.notes;
        REQUIRE(notes.size() == 3);
        CHECK_EQUAL(0, notes.at(0).tickTimePosition);
        CHECK_EQUAL(2, notes.at(1).tickTimePosition);
        CHECK_EQUAL(3, notes.at(2).tickTimePosition);
        CHECK(!notes.at(0).crossStaffIndex.has_value());
        REQUIRE(notes.at(1).crossStaffIndex.has_value());
        CHECK_EQUAL(1, *notes.at(1).crossStaffIndex);
        CHECK(!notes.at(2).crossStaffIndex.has_value());
        CHECK(notes.at(0).beams == std::vector<BeamData>{Beam::begin});
        CHECK(notes.at(1).beams == std::vector<BeamData>{Beam::extend});
        CHECK(notes.at(2).beams == std::vector<BeamData>{Beam::end});
    };

    const auto score = mxtest::fromXml(xml);
    check(score);
    check(mxtest::fromXml(mxtest::toXml(score)));
}

T_END;

namespace crossStaffApiTest
{
// A note of the given number of ticks, two to the quarter. Its pitch is inStep in octave 4, or it is
// a rest when inStep is empty. inBeam is the value of its first beam, or empty.
inline std::string shortNote(const std::string &inStep, int inStaff, int inVoice, int inTicks,
                             const std::string &inBeam = "")
{
    const std::string pitch = "<pitch><step>" + inStep + "</step><octave>4</octave></pitch>";
    const std::string beam = "<beam number=\"1\">" + inBeam + "</beam>";
    return "<note>" + (inStep.empty() ? std::string{"<rest/>"} : pitch) + "<duration>" + std::to_string(inTicks) +
           "</duration><voice>" + std::to_string(inVoice) + "</voice><staff>" + std::to_string(inStaff) + "</staff>" +
           (inBeam.empty() ? std::string{} : beam) + "</note>";
}

// A grace note, written with <chord/> when inIsChord is true. inAttributes is the text of the
// attributes of its <grace>.
inline std::string shortGrace(const std::string &inStep, int inStaff, int inVoice, bool inIsChord = false,
                              const std::string &inAttributes = "")
{
    return "<note><grace " + inAttributes + "/>" + (inIsChord ? "<chord/>" : "") + "<pitch><step>" + inStep +
           "</step><octave>4</octave></pitch><voice>" + std::to_string(inVoice) + "</voice><type>eighth</type><staff>" +
           std::to_string(inStaff) + "</staff></note>";
}

inline std::string shortDynamic(const std::string &inDynamic, int inStaff)
{
    return "<direction><direction-type><dynamics><" + inDynamic + "/></dynamics></direction-type><staff>" +
           std::to_string(inStaff) + "</staff></direction>";
}

inline std::string shortMove(const std::string &inElement, int inTicks)
{
    return "<" + inElement + "><duration>" + std::to_string(inTicks) + "</duration></" + inElement + ">";
}

inline ScoreData readMeasure(const std::string &inMeasure)
{
    return mxtest::fromXml(xmlHeader + inMeasure + xmlFooter);
}

// The notes of the first measure as mx::api holds them. Each voice is its staff number, a colon and
// its notes in brackets. A note is n, g for a grace note or r for a rest, then its step, then the
// number of the staff it is drawn on when crossStaffIndex names one: "1:[gG2 nG] 2:[r]".
inline std::string voicesOf(const ScoreData &inScore)
{
    const std::string steps = "CDEFGAB";
    std::string result;
    int staffNumber = 0;
    for (const auto &staff : inScore.parts.at(0).measures.at(0).staves)
    {
        ++staffNumber;
        for (const auto &voice : staff.voices)
        {
            result += (result.empty() ? "" : " ") + std::to_string(staffNumber) + ":[";
            std::string separator;
            for (const auto &note : voice.second.notes)
            {
                result += separator + (note.isRest ? "r" : note.isGrace ? "g" : "n");
                result += note.isRest ? "" : steps.substr(static_cast<size_t>(note.pitchData.step), 1);
                result += note.crossStaffIndex.has_value() ? std::to_string(*note.crossStaffIndex + 1) : "";
                separator = " ";
            }
            result += "]";
        }
    }
    return result;
}

// The dynamics of the first measure as mx::api holds them: the staff number of each, a colon, and
// its grace note position as {voice,gracesBefore}, or - when it does not have one.
inline std::string dynamicPlacesOf(const ScoreData &inScore)
{
    std::string result;
    int staffNumber = 0;
    for (const auto &staff : inScore.parts.at(0).measures.at(0).staves)
    {
        ++staffNumber;
        for (const auto &direction : staff.directions)
        {
            const auto &position = direction.graceNotePosition;
            result += (result.empty() ? "" : " ") + std::to_string(staffNumber) + ":";
            result += position.has_value()
                          ? "{" + std::to_string(position->voice) + "," + std::to_string(position->gracesBefore) + "}"
                          : std::string{"-"};
        }
    }
    return result;
}

// The notes, dynamics and moves of the first measure in the order they are written. A note is n, g
// or r as in voicesOf, then its step and the number in its <staff>, then + when it has a <chord/>. A
// dynamic is its name and the number in its <staff>. back and fwd are <backup> and <forward>.
inline std::string writtenOrder(const ScoreData &inScore)
{
    const std::string xml = mxtest::toXml(inScore);
    mxpugi::xml_document doc;
    if (!doc.load_string(xml.c_str()))
    {
        return "the written score did not parse";
    }
    std::string result;
    const auto measure = doc.document_element().child("part").child("measure");
    for (mxpugi::xml_node element = measure.first_child(); element; element = element.next_sibling())
    {
        const std::string_view name{element.name()};
        std::string token;
        if (name == "note")
        {
            token = element.child("rest") ? "r" : element.child("grace") ? "g" : "n";
            token += element.child("pitch").child_value("step");
            token += element.child_value("staff");
            token += element.child("chord") ? "+" : "";
        }
        else if (name == "direction")
        {
            token = element.child("direction-type").child("dynamics").first_child().name();
            token += element.child_value("staff");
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

// Checks what mx::api holds after reading inMeasure, the order in which that is written, and that
// reading the written file gives the same notes.
inline void checkMeasure(const std::string &inMeasure, const std::string &inVoices, const std::string &inWritten)
{
    const auto score = readMeasure(inMeasure);
    CHECK_EQUAL(inVoices, voicesOf(score));
    CHECK_EQUAL(inWritten, writtenOrder(score));
    CHECK_EQUAL(inVoices, voicesOf(mxtest::fromXml(mxtest::toXml(score))));
}
} // namespace crossStaffApiTest

// A grace note drawn on staff 2 that leads into a note on staff 1 stays in front of that note, in its
// voice, and is not left alone in front of staff 2's own voice (issue #642).
TEST(graceNoteLeadsIntoOtherStaff, CrossStaff)
{
    using namespace crossStaffApiTest;
    checkMeasure(shortGrace("G", 2, 1) + shortNote("G", 1, 1, 4) + shortMove("backup", 4) + shortNote("", 2, 2, 4),
                 "1:[gG2 nG] 2:[r]", "gG2 nG1 back r2");
}

T_END;

// The same from staff 1 into staff 2, where the voice moves to staff 2 with the grace note.
TEST(graceNoteLeadsIntoLowerStaff, CrossStaff)
{
    using namespace crossStaffApiTest;
    checkMeasure(shortNote("C", 1, 1, 2) + shortGrace("D", 1, 1) + shortNote("E", 2, 1, 2) + shortMove("backup", 4) +
                     shortNote("F", 1, 2, 4),
                 "1:[nC] 1:[nF] 2:[gD1 nE]", "nC1 back nF1 back gD1 nE2");
}

T_END;

// A run of grace notes drawn on both staves stays together, and a grace chord stays a chord.
TEST(graceRunOnBothStaves, CrossStaff)
{
    using namespace crossStaffApiTest;
    const auto measure = shortGrace("C", 2, 1) + shortGrace("D", 1, 1) + shortGrace("E", 2, 1) +
                         shortGrace("G", 1, 1, true) + shortNote("A", 1, 1, 4) + shortMove("backup", 4) +
                         shortNote("", 2, 2, 4);
    checkMeasure(measure, "1:[gC2 gD gE2 gG nA] 2:[r]", "gC2 gD1 gE2 gG1+ nA1 back r2");

    const auto score = readMeasure(measure);
    const auto &notes = score.parts.at(0).measures.at(0).staves.at(0).voices.begin()->second.notes;
    REQUIRE(notes.size() == 5);
    CHECK(!notes.at(1).isChord);
    CHECK(notes.at(2).isChord);
    CHECK(notes.at(3).isChord);
    CHECK(!notes.at(4).isChord);
}

T_END;

// The main note can be in a beam group that crosses staves. The grace notes go to the staff that
// holds the group, which is not always the staff their main note is drawn on: here the group starts
// on staff 2, but its voice was on staff 1 before it.
TEST(graceNoteLeadsIntoCrossStaffBeamGroup, CrossStaff)
{
    using namespace crossStaffApiTest;
    checkMeasure(shortNote("C", 1, 1, 2) + shortGrace("D", 2, 1) + shortNote("E", 2, 1, 1, "begin") +
                     shortGrace("F", 1, 1) + shortNote("G", 1, 1, 1, "continue") + shortGrace("A", 1, 1) +
                     shortNote("B", 2, 1, 1, "end") + shortMove("backup", 5) + shortNote("", 2, 2, 5),
                 "1:[nC gD2 nE2 gF nG gA nB2] 2:[r]", "nC1 gD2 nE2 gF1 nG1 gA1 nB2 back r2");
}

T_END;

// mx::api cannot tell two grace chords in a row in one voice from one chord. When they are drawn on
// different staves, the run stays on those staves, so that each chord keeps its own notes.
TEST(graceChordsInARowOnBothStavesStay, CrossStaff)
{
    using namespace crossStaffApiTest;
    const auto measure = shortGrace("C", 2, 1) + shortGrace("E", 2, 1, true) + shortGrace("D", 1, 1) +
                         shortGrace("F", 1, 1, true) + shortNote("A", 1, 1, 4);
    checkMeasure(measure, "1:[gD gF nA] 2:[gC gE]", "gD1 gF1+ nA1 back gC2 gE2+");

    // a single grace note before the chords stays with them
    checkMeasure(shortGrace("B", 2, 1) + measure, "1:[gD gF nA] 2:[gB gC gE]", "gD1 gF1+ nA1 back gB2 gC2 gE2+");
}

T_END;

// Grace chords that would not join, or that are on one staff and so are joined already, go to the main
// note's staff.
TEST(graceChordsThatDoNotJoinLeadIntoOtherStaff, CrossStaff)
{
    using namespace crossStaffApiTest;
    const auto firstChord = shortGrace("C", 2, 1) + shortGrace("E", 2, 1, true);
    checkMeasure(firstChord + shortGrace("B", 1, 1) + shortGrace("D", 2, 1) + shortGrace("F", 2, 1, true) +
                     shortNote("A", 1, 1, 4),
                 "1:[gC2 gE2 gB gD2 gF2 nA]", "gC2 gE2+ gB1 gD2 gF2+ nA1");
    checkMeasure(firstChord + shortGrace("D", 2, 1) + shortGrace("F", 2, 1, true) + shortNote("A", 1, 1, 4),
                 "1:[gC2 gE2 gD2 gF2 nA]", "gC2 gE2+ gD2+ gF2+ nA1");
}

T_END;

// A grace note that takes its time from the note before it, and not from the note after it, ends the
// note before, so it stays with that note. The rest of its run stays too.
TEST(graceNoteThatEndsPreviousNoteStays, CrossStaff)
{
    using namespace crossStaffApiTest;
    const std::string previous = "steal-time-previous=\"20\"";
    const auto before = shortNote("C", 1, 1, 2);
    const auto after = shortNote("E", 2, 1, 2) + shortMove("backup", 4) + shortNote("F", 1, 2, 4);
    checkMeasure(before + shortGrace("B", 1, 1, false, previous) + after, "1:[nC gB] 1:[nF] 2:[nE]",
                 "nC1 gB1 back nF1 back nE2");
    checkMeasure(before + shortGrace("B", 1, 1, false, previous) + shortGrace("D", 1, 1) + after,
                 "1:[nC gB gD] 1:[nF] 2:[nE]", "nC1 gB1 gD1 back nF1 back nE2");
    checkMeasure(before + shortGrace("B", 1, 1, false, previous) + shortGrace("D", 1, 1, true, previous) + after,
                 "1:[nC gB gD] 1:[nF] 2:[nE]", "nC1 gB1 gD1+ back nF1 back nE2");
}

T_END;

// A grace note that takes time from the note after it, or from both notes, leads into the note after.
TEST(graceNoteThatTakesTimeFromMainNoteLeadsIntoOtherStaff, CrossStaff)
{
    using namespace crossStaffApiTest;
    const std::string previous = "steal-time-previous=\"20\"";
    const std::string following = "steal-time-following=\"20\"";
    const auto before = shortNote("C", 1, 1, 2);
    const auto after = shortNote("E", 2, 1, 2) + shortMove("backup", 4) + shortNote("F", 1, 2, 4);
    checkMeasure(before + shortGrace("B", 1, 1, false, following) + after, "1:[nC] 1:[nF] 2:[gB1 nE]",
                 "nC1 back nF1 back gB1 nE2");
    checkMeasure(before + shortGrace("B", 1, 1, false, previous + " " + following) + after, "1:[nC] 1:[nF] 2:[gB1 nE]",
                 "nC1 back nF1 back gB1 nE2");
}

T_END;

// A grace note does not lead into a rest, so it stays on the staff it is drawn on.
TEST(graceNoteBeforeRestStays, CrossStaff)
{
    using namespace crossStaffApiTest;
    checkMeasure(shortNote("C", 1, 1, 2) + shortGrace("D", 1, 1) + shortNote("", 2, 1, 2) + shortMove("backup", 4) +
                     shortNote("F", 1, 2, 4),
                 "1:[nC gD] 1:[nF] 2:[r]", "nC1 gD1 back nF1 back r2");
}

T_END;

// Grace notes that do not have a main note in the measure stay on the staff they are drawn on: at the
// end of the measure, and before a <backup> or a <forward>.
TEST(graceNoteWithoutMainNoteStaysOnItsStaff, CrossStaff)
{
    using namespace crossStaffApiTest;
    checkMeasure(shortNote("C", 1, 1, 4) + shortGrace("D", 2, 1), "1:[nC] 2:[gD]", "nC1 gD2");
    checkMeasure(shortGrace("D", 2, 1) + shortMove("forward", 2) + shortNote("C", 1, 1, 2), "1:[nC] 2:[gD]",
                 "fwd nC1 back gD2");
    checkMeasure(shortNote("C", 1, 1, 4) + shortGrace("D", 2, 1) + shortMove("backup", 4) + shortNote("E", 1, 1, 4),
                 "1:[nC] 1:[nE] 2:[gD]", "nC1 back nE1 gD2");
}

T_END;

// The <voice> text alone can change the voice. Another voice's note does not take the grace note, and
// when that note moves time on, the grace note's own voice comes too late to be its main note.
TEST(graceNoteBeforeOtherVoiceStaysOnItsStaff, CrossStaff)
{
    using namespace crossStaffApiTest;
    const auto score = readMeasure(shortGrace("D", 2, 1) + shortNote("E", 1, 2, 2) + shortNote("C", 1, 1, 2));
    CHECK_EQUAL("1:[nC] 1:[nE] 2:[gD]", voicesOf(score));
}

T_END;

// A direction on the staff that holds the grace note keeps its place next to it, although the grace
// note is drawn on the other staff.
TEST(directionOnMainNoteStaffBesideCrossStaffGraceNote, CrossStaff)
{
    using namespace crossStaffApiTest;
    const auto score = readMeasure(shortDynamic("p", 1) + shortGrace("G", 2, 1) + shortDynamic("f", 1) +
                                   shortNote("G", 1, 1, 4) + shortMove("backup", 4) + shortNote("", 2, 2, 4));
    CHECK_EQUAL("1:{0,0} 1:{0,1}", dynamicPlacesOf(score));
    CHECK_EQUAL("p1 gG2 f1 nG1 back r2", writtenOrder(score));
    CHECK_EQUAL("1:{0,0} 1:{0,1}", dynamicPlacesOf(mxtest::fromXml(mxtest::toXml(score))));
}

T_END;

// A direction on the staff the grace note is drawn on stays on that staff at its tick. A grace note
// position counts the grace notes of a voice on the direction's own staff, so it does not get one.
TEST(directionOnDrawnStaffBesideCrossStaffGraceNote, CrossStaff)
{
    using namespace crossStaffApiTest;
    const auto score = readMeasure(shortDynamic("p", 2) + shortGrace("G", 2, 1) + shortNote("G", 1, 1, 4) +
                                   shortMove("backup", 4) + shortNote("", 2, 2, 4));
    CHECK_EQUAL("1:[gG2 nG] 2:[r]", voicesOf(score));
    CHECK_EQUAL("2:-", dynamicPlacesOf(score));
    CHECK_EQUAL("gG2 nG1 back p2 r2", writtenOrder(score));
    CHECK_EQUAL("2:-", dynamicPlacesOf(mxtest::fromXml(mxtest::toXml(score))));
}

T_END;

#endif
