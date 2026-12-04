// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The api round-trip comparison accepts a <direction> written after another voice of its staff than
// mx writes it after, as long as it sounds at the same time with the same content and nothing else
// changes. These tests run the comparison on small hand-written measures.

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mxpugi/mxpugi.hpp"
#include "mxtest/apiroundtrip/DirectionPlacement.h"
#include "mxtest/corert/Compare.h"

#include <string>

namespace directionPlacementCompareTest
{
// A one-measure score whose measure holds inMeasure.
inline std::string makeScore(const std::string &inMeasure)
{
    return "<score-partwise version=\"4.0\"><part id=\"P1\"><measure number=\"1\">" + inMeasure +
           "</measure></part></score-partwise>";
}

// A note on staff 1 with the given step, duration and voice.
inline std::string note(const std::string &inStep, int inDuration, int inVoice)
{
    return "<note><pitch><step>" + inStep + "</step><octave>4</octave></pitch><duration>" + std::to_string(inDuration) +
           "</duration><voice>" + std::to_string(inVoice) + "</voice><staff>1</staff></note>";
}

inline std::string backup(int inDuration)
{
    return "<backup><duration>" + std::to_string(inDuration) + "</duration></backup>";
}

inline std::string forward(int inDuration)
{
    return "<forward><duration>" + std::to_string(inDuration) + "</duration></forward>";
}

// A words direction. An offset of zero is not written.
inline std::string words(const std::string &inText, int inOffset = 0, int inStaff = 1)
{
    const std::string offset = inOffset == 0 ? "" : "<offset>" + std::to_string(inOffset) + "</offset>";
    return "<direction><direction-type><words>" + inText + "</words></direction-type>" + offset + "<staff>" +
           std::to_string(inStaff) + "</staff></direction>";
}

// True when the comparison, with the direction placement alignment applied, finds the two scores
// equal.
inline bool comparesEqual(const std::string &inExpectedMeasure, const std::string &inActualMeasure)
{
    mxpugi::xml_document expected;
    mxpugi::xml_document actual;
    const bool parsed = expected.load_string(makeScore(inExpectedMeasure).c_str()) &&
                        actual.load_string(makeScore(inActualMeasure).c_str());
    if (!parsed)
    {
        return false;
    }
    mxtest::corert::normalizeForComparison(expected);
    mxtest::corert::normalizeForComparison(actual);
    mxtest::apiroundtrip::alignDirectionPlacement(expected.document_element(), actual.document_element());
    return !mxtest::corert::compareElements(expected.document_element(), actual.document_element()).isFailure;
}

// Voice 1 is a quarter note, voice 2 a whole note. The direction is written after voice 2, where
// the position is the end of beat 4. Without an offset it sounds there; an offset of -1 moves it to
// the start of beat 4.
inline std::string afterSecondVoice(const std::string &inDirection)
{
    return note("C", 1, 1) + backup(1) + note("E", 4, 2) + inDirection;
}

// The same, written after voice 1 with a forward to the end of the measure, then a longer backup to
// voice 2.
inline std::string afterFirstVoice(const std::string &inDirection, int inForward = 3)
{
    return note("C", 1, 1) + forward(inForward) + inDirection + backup(1 + inForward) + note("E", 4, 2);
}

// A grace note on staff 1 in voice 1.
inline std::string grace(const std::string &inStep)
{
    return "<note><grace/><pitch><step>" + inStep +
           "</step><octave>4</octave></pitch><voice>1</voice><staff>1</staff></note>";
}

// A note that is part of a chord with the note before it.
inline std::string chordNote(const std::string &inStep, int inDuration, int inVoice)
{
    return "<note><chord/><pitch><step>" + inStep + "</step><octave>4</octave></pitch><duration>" +
           std::to_string(inDuration) + "</duration><voice>" + std::to_string(inVoice) +
           "</voice><staff>1</staff></note>";
}

// A note on staff 1 that carries a <notations> with the given children.
inline std::string notatedNote(const std::string &inStep, int inDuration, int inVoice, const std::string &inNotations)
{
    return "<note><pitch><step>" + inStep + "</step><octave>4</octave></pitch><duration>" + std::to_string(inDuration) +
           "</duration><voice>" + std::to_string(inVoice) + "</voice><staff>1</staff><notations>" + inNotations +
           "</notations></note>";
}

// A note on the given staff.
inline std::string staffNote(const std::string &inStep, int inDuration, int inVoice, int inStaff)
{
    return "<note><pitch><step>" + inStep + "</step><octave>4</octave></pitch><duration>" + std::to_string(inDuration) +
           "</duration><voice>" + std::to_string(inVoice) + "</voice><staff>" + std::to_string(inStaff) +
           "</staff></note>";
}
} // namespace directionPlacementCompareTest

TEST(sameLayoutAccepted, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    CHECK(comparesEqual(afterSecondVoice(words("a", -1)), afterSecondVoice(words("a", -1))));
}

T_END

// The source writes the direction after voice 2, mx after voice 1 with a forward. Same time.
TEST(afterLaterVoiceAccepted, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    CHECK(comparesEqual(afterSecondVoice(words("a", -1)), afterFirstVoice(words("a", -1))));
    CHECK(comparesEqual(afterSecondVoice(words("a")), afterFirstVoice(words("a"))));
}

T_END

// The reverse: the source writes the direction after voice 1 with a forward, mx after voice 2.
TEST(afterFirstVoiceAccepted, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    CHECK(comparesEqual(afterFirstVoice(words("a", -1)), afterSecondVoice(words("a", -1))));
}

T_END

// A forward that is one beat shorter moves the direction to beat 3.
TEST(differentTimeRejected, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    CHECK(!comparesEqual(afterSecondVoice(words("a", -1)), afterFirstVoice(words("a", -1), 2)));
    CHECK(!comparesEqual(afterSecondVoice(words("a", -1)), afterFirstVoice(words("a"))));
}

T_END

TEST(differentContentRejected, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    CHECK(!comparesEqual(afterSecondVoice(words("a", -1)), afterFirstVoice(words("b", -1))));
}

T_END

TEST(differentStaffRejected, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    CHECK(!comparesEqual(afterSecondVoice(words("a", -1)), afterFirstVoice(words("a", -1, 2))));
}

T_END

// A changed note fails, even with the direction at the same time.
TEST(changedNoteRejected, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    const std::string changed = note("C", 1, 1) + forward(3) + words("a", -1) + backup(4) + note("F", 4, 2);
    CHECK(!comparesEqual(afterSecondVoice(words("a", -1)), changed));
}

T_END

// The notes must stay in the same order. Here the voices swap places.
TEST(reorderedNotesRejected, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    const std::string swapped = note("E", 4, 2) + backup(4) + note("C", 1, 1) + forward(3) + words("a", -1);
    CHECK(!comparesEqual(afterSecondVoice(words("a", -1)), swapped));
}

T_END

// Two directions at the same time keep their order.
TEST(sameTimeOrderKept, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    CHECK(comparesEqual(afterSecondVoice(words("a") + words("b")), afterFirstVoice(words("a") + words("b"))));
    CHECK(!comparesEqual(afterSecondVoice(words("a") + words("b")), afterFirstVoice(words("b") + words("a"))));
}

T_END

// Directions at different times may change their order, since each one keeps its own time.
TEST(differentTimeOrderAccepted, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    const std::string expected = note("C", 1, 1) + backup(1) + note("E", 4, 2) + words("late") + backup(3) + words("b");
    const std::string actual = note("C", 1, 1) + words("b") + forward(3) + words("late") + backup(4) + note("E", 4, 2);
    CHECK(comparesEqual(expected, actual));
}

T_END

// A <forward> that names a voice is not reproduced by mx, so the measure is left for the
// comparison to report.
TEST(forwardWithVoiceRejected, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    const std::string expected = note("C", 1, 1) + "<forward><duration>3</duration><voice>1</voice></forward>" +
                                 words("a") + backup(4) + note("E", 4, 2);
    CHECK(!comparesEqual(expected, afterSecondVoice(words("a"))));
}

T_END

// A dynamic written between a grace note and its principal note belongs to the principal note.
// Written before the grace note, it belongs to the grace note. Both sit at the same time, so the
// time alone cannot tell them apart.
TEST(directionPastGraceNoteRejected, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    CHECK(!comparesEqual(grace("C") + words("p") + note("D", 4, 1), words("p") + grace("C") + note("D", 4, 1)));
    CHECK(!comparesEqual(words("p") + grace("C") + note("D", 4, 1), grace("C") + words("p") + note("D", 4, 1)));
}

T_END

// A trailing <forward> makes the measure longer, so adding or dropping one changes the music.
TEST(trailingForwardRejected, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    CHECK(!comparesEqual(afterSecondVoice(words("a")), afterSecondVoice(words("a")) + forward(2)));
    CHECK(!comparesEqual(afterSecondVoice(words("a")) + forward(2), afterSecondVoice(words("a"))));
    CHECK(!comparesEqual(afterSecondVoice(words("a")), afterFirstVoice(words("a")) + forward(2)));
}

T_END

// A mid-measure <barline> or <attributes> at the direction's time stays on the same side of it.
TEST(directionPastZeroTimeElementRejected, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    const std::string barline = R"(<barline location="middle"><bar-style>dashed</bar-style></barline>)";
    CHECK(!comparesEqual(note("C", 2, 1) + barline + words("a") + note("D", 2, 1),
                         note("C", 2, 1) + words("a") + barline + note("D", 2, 1)));
    const std::string clef = "<attributes><clef><sign>F</sign><line>4</line></clef></attributes>";
    CHECK(!comparesEqual(note("C", 2, 1) + words("a") + clef + note("D", 2, 1),
                         note("C", 2, 1) + clef + words("a") + note("D", 2, 1)));
}

T_END

// The same <barline> at another time does not get in the way.
TEST(directionPastEarlierBarlineAccepted, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    const std::string barline = R"(<barline location="middle"><bar-style>dashed</bar-style></barline>)";
    CHECK(comparesEqual(note("C", 2, 1) + barline + note("D", 2, 1) + backup(4) + note("E", 4, 2) + words("a"),
                        note("C", 2, 1) + barline + note("D", 2, 1) + words("a") + backup(4) + note("E", 4, 2)));
}

T_END

// Two staves with a direction on each at the same time, written after different voices.
TEST(twoStavesAccepted, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    const std::string staves = "<attributes><divisions>1</divisions><staves>2</staves></attributes>";
    const std::string expected = staves + staffNote("C", 1, 1, 1) + backup(1) + staffNote("E", 4, 2, 1) + words("a") +
                                 backup(4) + staffNote("G", 4, 3, 2) + words("b", 0, 2);
    const std::string actual = staves + staffNote("C", 1, 1, 1) + forward(3) + words("a") + words("b", 0, 2) +
                               backup(4) + staffNote("E", 4, 2, 1) + backup(4) + staffNote("G", 4, 3, 2);
    CHECK(comparesEqual(expected, actual));
}

T_END

// With two staves, a direction that moves and does not name its staff could be read on another
// staff, so it fails.
TEST(twoStavesWithoutStaffRejected, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    const std::string staves = "<attributes><divisions>1</divisions><staves>2</staves></attributes>";
    const std::string bare = "<direction><direction-type><words>a</words></direction-type></direction>";
    const std::string expected = staves + staffNote("C", 1, 1, 1) + backup(1) + staffNote("G", 4, 3, 2) + bare;
    const std::string actual =
        staves + staffNote("C", 1, 1, 1) + forward(3) + bare + backup(4) + staffNote("G", 4, 3, 2);
    CHECK(!comparesEqual(expected, actual));
}

T_END

// A note whose <notations> children come in another order still matches while a direction moves.
TEST(notationsReorderWithMoveAccepted, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    const std::string sourceOrder = R"(<slur type="start"/><tied type="start"/>)";
    const std::string writtenOrder = R"(<tied type="start"/><slur type="start"/>)";
    CHECK(comparesEqual(note("C", 1, 1) + backup(1) + notatedNote("E", 4, 2, sourceOrder) + words("a"),
                        note("C", 1, 1) + forward(3) + words("a") + backup(4) + notatedNote("E", 4, 2, writtenOrder)));
}

T_END

// A chord in voice 1. The direction is written after voice 2 on one side and after the chord with
// a <forward> on the other. Both chord notes stay where they are.
TEST(directionPastChordAccepted, DirectionPlacementCompare)
{
    using namespace directionPlacementCompareTest;
    const std::string chord = note("C", 1, 1) + chordNote("E", 1, 1);
    CHECK(comparesEqual(chord + backup(1) + note("G", 4, 2) + words("a"),
                        chord + forward(3) + words("a") + backup(4) + note("G", 4, 2)));
    CHECK(comparesEqual(chord + forward(3) + words("a") + backup(4) + note("G", 4, 2),
                        chord + backup(1) + note("G", 4, 2) + words("a")));
}

T_END

#endif
