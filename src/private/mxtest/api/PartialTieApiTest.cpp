// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Coverage for issue #291: a partial tie is drawn on one side of a note only, such as the tie into
// the first note of a second ending. MusicXML writes it as <tied type="start"> followed by
// <tied type="stop"> on the one note, and the note's <tie> element says which side it is on. See
// docs/ai/design/partial-ties.md.

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/MusicXml.h"
#include "mxpugi/mxpugi.hpp"
#include "mxtest/api/TestHelpers.h"

#include <string>
#include <vector>

using namespace mx::api;
using namespace mxtest;

namespace partialTieApiTest
{
inline ScoreData makeScore(const NoteData &inNote)
{
    ScoreData score;
    score.ticksPerQuarter = 1;
    score.parts.emplace_back();
    score.parts.back().measures.emplace_back();
    score.parts.back().measures.back().staves.emplace_back();
    auto &voice = score.parts.back().measures.back().staves.back().voices[0];
    voice.notes.push_back(inNote);
    return score;
}

inline NoteData makeNote()
{
    NoteData note;
    note.pitchData.step = Step::e;
    note.pitchData.octave = 4;
    note.durationData.durationName = DurationName::whole;
    note.durationData.durationTimeTicks = 4;
    return note;
}

inline mxpugi::xml_node firstNote(const mxpugi::xml_document &inDoc)
{
    return inDoc.document_element().child("part").child("measure").child("note");
}

// The type attributes of the first note's <tie> elements, in document order.
inline std::vector<std::string> tieTypes(const std::string &inXml)
{
    mxpugi::xml_document doc;
    if (!doc.load_string(inXml.c_str()))
    {
        return {};
    }
    std::vector<std::string> result;
    for (const auto &tie : firstNote(doc).children("tie"))
    {
        result.emplace_back(tie.attribute("type").value());
    }
    return result;
}

// The type attributes of the first note's <tied> elements, in document order, across all of its
// <notations> elements.
inline std::vector<std::string> tiedTypes(const std::string &inXml)
{
    mxpugi::xml_document doc;
    if (!doc.load_string(inXml.c_str()))
    {
        return {};
    }
    std::vector<std::string> result;
    for (const auto &notations : firstNote(doc).children("notations"))
    {
        for (const auto &tied : notations.children("tied"))
        {
            result.emplace_back(tied.attribute("type").value());
        }
    }
    return result;
}

inline int notationsCount(const std::string &inXml)
{
    mxpugi::xml_document doc;
    if (!doc.load_string(inXml.c_str()))
    {
        return -1;
    }
    int count = 0;
    for (const auto &notations : firstNote(doc).children("notations"))
    {
        (void)notations;
        ++count;
    }
    return count;
}

inline NoteData readFirstNote(const std::string &inXml)
{
    const auto score = fromXml(inXml);
    if (score.parts.empty() || score.parts.front().measures.empty() ||
        score.parts.front().measures.front().staves.empty())
    {
        return NoteData{};
    }
    const auto &voices = score.parts.front().measures.front().staves.front().voices;
    const auto voice = voices.find(0);
    if (voice == voices.cend() || voice->second.notes.empty())
    {
        return NoteData{};
    }
    return voice->second.notes.front();
}

// A one-note score. inTies goes after <duration> and inNotations inside <notations>.
inline std::string makeXml(const std::string &inTies, const std::string &inNotations, bool inIsCue = false)
{
    return std::string{R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<score-partwise version="4.0">
  <part-list>
    <score-part id="P1">
      <part-name>Music</part-name>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes>
        <divisions>1</divisions>
      </attributes>
      <note>
)"} + (inIsCue ? "        <cue/>\n" : "") +
           R"(        <pitch>
          <step>E</step>
          <octave>4</octave>
        </pitch>
        <duration>4</duration>
)" + inTies +
           R"(        <voice>1</voice>
        <type>whole</type>
        <notations>
)" + inNotations +
           R"(        </notations>
      </note>
    </measure>
  </part>
</score-partwise>
)";
}

inline const std::vector<std::string> kPartialTieStartStop{"start", "stop"};
} // namespace partialTieApiTest

// The first note of a second ending, held from a note before the first ending.
TEST(incomingWritesTieStopAndTiedStartStop, PartialTie)
{
    using namespace partialTieApiTest;
    auto note = makeNote();
    note.incomingPartialTie = PartialTie{};
    const auto xml = toXml(makeScore(note));
    CHECK(tieTypes(xml) == std::vector<std::string>({"stop"}));
    CHECK(tiedTypes(xml) == std::vector<std::string>({"start", "stop"}));

    const auto read = readFirstNote(xml);
    CHECK(read.incomingPartialTie.has_value());
    CHECK(!read.outgoingPartialTie.has_value());
    CHECK(!read.isTieStart);
    CHECK(!read.isTieStop);
    CHECK(read.noteAttachmentData.curveStarts.empty());
    CHECK(read.noteAttachmentData.curveStops.empty());
}

T_END

// The same note, also tied on to the next note: the partial tie comes before the ordinary start.
TEST(incomingWithTieStartWritesStartStopStart, PartialTie)
{
    using namespace partialTieApiTest;
    auto note = makeNote();
    note.incomingPartialTie = PartialTie{};
    note.isTieStart = true;
    const auto xml = toXml(makeScore(note));
    CHECK(tieTypes(xml) == std::vector<std::string>({"stop", "start"}));
    CHECK(tiedTypes(xml) == std::vector<std::string>({"start", "stop", "start"}));
    CHECK_EQUAL(1, notationsCount(xml));

    const auto read = readFirstNote(xml);
    CHECK(read.incomingPartialTie.has_value());
    CHECK(!read.outgoingPartialTie.has_value());
    CHECK(read.isTieStart);
    CHECK(!read.isTieStop);
}

T_END

// The last note of a first ending, held into the start of the repeat.
TEST(outgoingWritesTieStartAndTiedStartStop, PartialTie)
{
    using namespace partialTieApiTest;
    auto note = makeNote();
    note.outgoingPartialTie = PartialTie{};
    const auto xml = toXml(makeScore(note));
    CHECK(tieTypes(xml) == std::vector<std::string>({"start"}));
    CHECK(tiedTypes(xml) == std::vector<std::string>({"start", "stop"}));

    const auto read = readFirstNote(xml);
    CHECK(!read.incomingPartialTie.has_value());
    CHECK(read.outgoingPartialTie.has_value());
    CHECK(!read.isTieStart);
    CHECK(!read.isTieStop);
}

T_END

// A note tied from the note before it that also has an outgoing partial tie.
TEST(tieStopWithOutgoingWritesStopStartStop, PartialTie)
{
    using namespace partialTieApiTest;
    auto note = makeNote();
    note.isTieStop = true;
    note.outgoingPartialTie = PartialTie{};
    const auto xml = toXml(makeScore(note));
    CHECK(tieTypes(xml) == std::vector<std::string>({"stop", "start"}));
    CHECK(tiedTypes(xml) == std::vector<std::string>({"stop", "start", "stop"}));

    const auto read = readFirstNote(xml);
    CHECK(!read.incomingPartialTie.has_value());
    CHECK(read.outgoingPartialTie.has_value());
    CHECK(!read.isTieStart);
    CHECK(read.isTieStop);
}

T_END

TEST(incomingAndOutgoingTogether, PartialTie)
{
    using namespace partialTieApiTest;
    auto note = makeNote();
    note.incomingPartialTie = PartialTie{};
    note.outgoingPartialTie = PartialTie{};
    const auto xml = toXml(makeScore(note));
    CHECK(tieTypes(xml) == std::vector<std::string>({"stop", "start"}));
    CHECK(tiedTypes(xml) == std::vector<std::string>({"start", "stop", "start", "stop"}));

    const auto read = readFirstNote(xml);
    CHECK(read.incomingPartialTie.has_value());
    CHECK(read.outgoingPartialTie.has_value());
    CHECK(!read.isTieStart);
    CHECK(!read.isTieStop);
}

T_END

TEST(orientationAndColorRoundTrip, PartialTie)
{
    using namespace partialTieApiTest;
    auto note = makeNote();
    PartialTie tie;
    tie.curveOrientation = CurveOrientation::underhand;
    ColorData color;
    color.red = 255;
    color.green = 0;
    color.blue = 0;
    tie.color = color;
    note.incomingPartialTie = tie;
    const auto read = readFirstNote(toXml(makeScore(note)));
    REQUIRE(read.incomingPartialTie.has_value());
    CHECK(tie == *read.incomingPartialTie);
}

T_END

// The encoding given for the tie into a second ending that also continues to the next note, in
// w3c-cg/musicxml discussion #666.
TEST(readsSecondEndingExample, PartialTie)
{
    using namespace partialTieApiTest;
    const auto xml = makeXml("        <tie type=\"stop\"/>\n        <tie type=\"start\"/>\n",
                             "          <tied type=\"start\"/>\n          <tied type=\"stop\"/>\n"
                             "          <tied type=\"start\"/>\n");
    const auto note = readFirstNote(xml);
    CHECK(note.incomingPartialTie.has_value());
    CHECK(!note.outgoingPartialTie.has_value());
    CHECK(note.isTieStart);
    CHECK(!note.isTieStop);
    CHECK_EQUAL(1, static_cast<int>(note.noteAttachmentData.curveStarts.size()));
    CHECK(note.noteAttachmentData.curveStops.empty());
}

T_END

// A start, stop pair with no <tie> is how let-ring ties were written before MusicXML had a
// let-ring type. It does not say which side, so it stays in the curve vectors.
TEST(pairWithoutTieStaysCurves, PartialTie)
{
    using namespace partialTieApiTest;
    const auto xml = makeXml("", "          <tied type=\"start\"/>\n          <tied type=\"stop\"/>\n");
    const auto note = readFirstNote(xml);
    CHECK(!note.incomingPartialTie.has_value());
    CHECK(!note.outgoingPartialTie.has_value());
    CHECK_EQUAL(1, static_cast<int>(note.noteAttachmentData.curveStarts.size()));
    CHECK_EQUAL(1, static_cast<int>(note.noteAttachmentData.curveStops.size()));

    // and it is written back as it was read
    CHECK(tiedTypes(toXml(makeScore(note))) == kPartialTieStartStop);
}

T_END

// A note that ends an ordinary tie and also carries a let-ring style pair: the <tie type="stop">
// belongs to the ordinary tie, so the pair stays in the curve vectors.
TEST(tieStopAccountedForStaysCurves, PartialTie)
{
    using namespace partialTieApiTest;
    const auto xml = makeXml("        <tie type=\"stop\"/>\n", "          <tied type=\"stop\"/>\n"
                                                               "          <tied type=\"start\"/>\n"
                                                               "          <tied type=\"stop\"/>\n");
    const auto note = readFirstNote(xml);
    CHECK(!note.incomingPartialTie.has_value());
    CHECK(!note.outgoingPartialTie.has_value());
    CHECK(note.isTieStop);
    CHECK_EQUAL(1, static_cast<int>(note.noteAttachmentData.curveStarts.size()));
    CHECK_EQUAL(2, static_cast<int>(note.noteAttachmentData.curveStops.size()));
}

T_END

// A numbered pair holds something a PartialTie cannot, so it stays in the curve vectors.
TEST(numberedPairStaysCurves, PartialTie)
{
    using namespace partialTieApiTest;
    const auto xml = makeXml("        <tie type=\"stop\"/>\n", "          <tied type=\"start\" number=\"2\"/>\n"
                                                               "          <tied type=\"stop\" number=\"2\"/>\n");
    const auto note = readFirstNote(xml);
    CHECK(!note.incomingPartialTie.has_value());
    CHECK(note.isTieStop);
    CHECK_EQUAL(1, static_cast<int>(note.noteAttachmentData.curveStarts.size()));
    CHECK_EQUAL(1, static_cast<int>(note.noteAttachmentData.curveStops.size()));
}

T_END

// A cue note is not played and cannot carry <tie>, so only the drawn pair is written.
TEST(cueNoteWritesOnlyTheTiedPair, PartialTie)
{
    using namespace partialTieApiTest;
    auto note = makeNote();
    note.isCue = true;
    note.incomingPartialTie = PartialTie{};
    const auto xml = toXml(makeScore(note));
    CHECK(tieTypes(xml).empty());
    CHECK(tiedTypes(xml) == kPartialTieStartStop);
}

T_END

// Ordinary ties set with isTieStop and isTieStart are written in the same <notations> element as
// the note's other notations, here an accent.
TEST(ordinaryTiesShareOneNotations, PartialTie)
{
    using namespace partialTieApiTest;
    auto note = makeNote();
    note.isTieStop = true;
    note.isTieStart = true;
    note.noteAttachmentData.marks.emplace_back(Placement::unspecified, MarkType::accent);
    const auto xml = toXml(makeScore(note));
    CHECK(tieTypes(xml) == std::vector<std::string>({"stop", "start"}));
    CHECK(tiedTypes(xml) == std::vector<std::string>({"stop", "start"}));
    CHECK_EQUAL(1, notationsCount(xml));
}

T_END

// A let-ring tie is written after the note's other ties, in the same <notations> element.
TEST(letRingComesAfterOtherTies, PartialTie)
{
    using namespace partialTieApiTest;
    auto note = makeNote();
    note.isTieStart = true;
    note.tieLetRing = TieLetRing{};
    const auto xml = toXml(makeScore(note));
    CHECK(tiedTypes(xml) == std::vector<std::string>({"start", "let-ring"}));
    CHECK_EQUAL(1, notationsCount(xml));
}

T_END

// isTieStop and incomingPartialTie both mean the note is held, so only one <tie> is written, and
// both ties are drawn.
TEST(tieStopWithIncomingWritesOneTie, PartialTie)
{
    using namespace partialTieApiTest;
    auto note = makeNote();
    note.isTieStop = true;
    note.incomingPartialTie = PartialTie{};
    const auto xml = toXml(makeScore(note));
    CHECK(tieTypes(xml) == std::vector<std::string>({"stop"}));
    CHECK(tiedTypes(xml) == std::vector<std::string>({"stop", "start", "stop"}));
}

T_END

// The two halves of a partial tie must agree. A pair whose colors differ stays in the curve
// vectors so that both colors are kept.
TEST(pairWithDifferentColorsStaysCurves, PartialTie)
{
    using namespace partialTieApiTest;
    const auto xml = makeXml("        <tie type=\"stop\"/>\n", "          <tied type=\"start\" color=\"#FF0000\"/>\n"
                                                               "          <tied type=\"stop\" color=\"#0000FF\"/>\n");
    const auto note = readFirstNote(xml);
    CHECK(!note.incomingPartialTie.has_value());
    CHECK(note.isTieStop);
    CHECK_EQUAL(1, static_cast<int>(note.noteAttachmentData.curveStarts.size()));
    CHECK_EQUAL(1, static_cast<int>(note.noteAttachmentData.curveStops.size()));
}

T_END

#endif
