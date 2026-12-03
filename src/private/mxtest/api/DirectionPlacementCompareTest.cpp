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
#include "mxtest/corert/Compare.h"
#include "mxtest/corert/DirectionPlacement.h"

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
    mxtest::corert::alignDirectionPlacement(expected.document_element(), actual.document_element());
    return !mxtest::corert::compareElements(expected.document_element(), actual.document_element()).isFailure;
}

// Voice 1 is a quarter note, voice 2 a whole note. The direction sounds on beat 4.
// After voice 2: the position is 4, so an offset of -1 reaches beat 4.
inline std::string afterSecondVoice(const std::string &inDirection)
{
    return note("C", 1, 1) + backup(1) + note("E", 4, 2) + inDirection;
}

// After voice 1 with a forward to the end of the measure, then a longer backup to voice 2.
inline std::string afterFirstVoice(const std::string &inDirection, int inForward = 3)
{
    return note("C", 1, 1) + forward(inForward) + inDirection + backup(1 + inForward) + note("E", 4, 2);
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

#endif
