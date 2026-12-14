// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The api round-trip comparison accepts a <direction> written after another voice of its staff than
// mx writes it after, as long as it sounds at the same time with the same content and nothing else
// changes. The same goes for a clef or staff-details change partway through a measure. These tests
// run the comparison on small hand-written measures.

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mxpugi/mxpugi.hpp"
#include "mxtest/apiroundtrip/MovablePlacement.h"
#include "mxtest/corert/Compare.h"

#include <string>

namespace movablePlacementCompareTest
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

// True when the comparison, with the movable placement alignment applied, finds the two scores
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
    mxtest::apiroundtrip::alignMovablePlacement(expected.document_element(), actual.document_element());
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

// A mid-measure <attributes> that holds the given children.
inline std::string attributes(const std::string &inChildren)
{
    return "<attributes>" + inChildren + "</attributes>";
}

// A <staff-details> that sets the line count. A staff of 0 does not write a number.
inline std::string staffLines(int inLines, int inStaff = 0)
{
    const std::string number = inStaff == 0 ? "" : " number=\"" + std::to_string(inStaff) + "\"";
    return "<staff-details" + number + "><staff-lines>" + std::to_string(inLines) + "</staff-lines></staff-details>";
}

// A clef with the given sign. A staff of 0 does not write a number.
inline std::string clef(const std::string &inSign, int inStaff = 0)
{
    const std::string number = inStaff == 0 ? "" : " number=\"" + std::to_string(inStaff) + "\"";
    return "<clef" + number + "><sign>" + inSign + "</sign></clef>";
}

// The opening <attributes> of a part with two staves.
inline std::string twoStaves()
{
    return "<attributes><divisions>1</divisions><staves>2</staves></attributes>";
}
} // namespace movablePlacementCompareTest

TEST(sameLayoutAccepted, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    CHECK(comparesEqual(afterSecondVoice(words("a", -1)), afterSecondVoice(words("a", -1))));
}

T_END

// The source writes the direction after voice 2, mx after voice 1 with a forward. Same time.
TEST(afterLaterVoiceAccepted, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    CHECK(comparesEqual(afterSecondVoice(words("a", -1)), afterFirstVoice(words("a", -1))));
    CHECK(comparesEqual(afterSecondVoice(words("a")), afterFirstVoice(words("a"))));
}

T_END

// The reverse: the source writes the direction after voice 1 with a forward, mx after voice 2.
TEST(afterFirstVoiceAccepted, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    CHECK(comparesEqual(afterFirstVoice(words("a", -1)), afterSecondVoice(words("a", -1))));
}

T_END

// A forward that is one beat shorter moves the direction to beat 3.
TEST(differentTimeRejected, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    CHECK(!comparesEqual(afterSecondVoice(words("a", -1)), afterFirstVoice(words("a", -1), 2)));
    CHECK(!comparesEqual(afterSecondVoice(words("a", -1)), afterFirstVoice(words("a"))));
}

T_END

TEST(differentContentRejected, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    CHECK(!comparesEqual(afterSecondVoice(words("a", -1)), afterFirstVoice(words("b", -1))));
}

T_END

TEST(differentStaffRejected, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    CHECK(!comparesEqual(afterSecondVoice(words("a", -1)), afterFirstVoice(words("a", -1, 2))));
}

T_END

// A changed note fails, even with the direction at the same time.
TEST(changedNoteRejected, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string changed = note("C", 1, 1) + forward(3) + words("a", -1) + backup(4) + note("F", 4, 2);
    CHECK(!comparesEqual(afterSecondVoice(words("a", -1)), changed));
}

T_END

// The notes must stay in the same order. Here the voices swap places.
TEST(reorderedNotesRejected, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string swapped = note("E", 4, 2) + backup(4) + note("C", 1, 1) + forward(3) + words("a", -1);
    CHECK(!comparesEqual(afterSecondVoice(words("a", -1)), swapped));
}

T_END

// Two directions at the same time keep their order.
TEST(sameTimeOrderKept, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    CHECK(comparesEqual(afterSecondVoice(words("a") + words("b")), afterFirstVoice(words("a") + words("b"))));
    CHECK(!comparesEqual(afterSecondVoice(words("a") + words("b")), afterFirstVoice(words("b") + words("a"))));
}

T_END

// Directions at different times may change their order, since each one keeps its own time.
TEST(differentTimeOrderAccepted, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string expected = note("C", 1, 1) + backup(1) + note("E", 4, 2) + words("late") + backup(3) + words("b");
    const std::string actual = note("C", 1, 1) + words("b") + forward(3) + words("late") + backup(4) + note("E", 4, 2);
    CHECK(comparesEqual(expected, actual));
}

T_END

// A <forward> that names a voice is not reproduced by mx, so the measure is left for the
// comparison to report.
TEST(forwardWithVoiceRejected, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string expected = note("C", 1, 1) + "<forward><duration>3</duration><voice>1</voice></forward>" +
                                 words("a") + backup(4) + note("E", 4, 2);
    CHECK(!comparesEqual(expected, afterSecondVoice(words("a"))));
}

T_END

// A dynamic written between a grace note and its principal note belongs to the principal note.
// Written before the grace note, it belongs to the grace note. Both sit at the same time, so the
// time alone cannot tell them apart.
TEST(directionPastGraceNoteRejected, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    CHECK(!comparesEqual(grace("C") + words("p") + note("D", 4, 1), words("p") + grace("C") + note("D", 4, 1)));
    CHECK(!comparesEqual(words("p") + grace("C") + note("D", 4, 1), grace("C") + words("p") + note("D", 4, 1)));
}

T_END

// An offset draws a direction elsewhere, but it still belongs to the next note after where it is
// written. Here it sounds a beat after the grace note, and moving it past the grace note still
// changes which note it belongs to.
TEST(offsetDirectionPastGraceNoteRejected, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    CHECK(!comparesEqual(grace("C") + words("p", 1) + note("D", 4, 1), words("p", 1) + grace("C") + note("D", 4, 1)));
    CHECK(!comparesEqual(words("p", 1) + grace("C") + note("D", 4, 1), grace("C") + words("p", 1) + note("D", 4, 1)));
}

T_END

// A trailing <forward> makes the measure longer, so adding or dropping one changes the music.
TEST(trailingForwardRejected, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    CHECK(!comparesEqual(afterSecondVoice(words("a")), afterSecondVoice(words("a")) + forward(2)));
    CHECK(!comparesEqual(afterSecondVoice(words("a")) + forward(2), afterSecondVoice(words("a"))));
    CHECK(!comparesEqual(afterSecondVoice(words("a")), afterFirstVoice(words("a")) + forward(2)));
}

T_END

// A mid-measure <barline> or <attributes> at the direction's time stays on the same side of it.
TEST(directionPastZeroTimeElementRejected, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string barline = R"(<barline location="middle"><bar-style>dashed</bar-style></barline>)";
    CHECK(!comparesEqual(note("C", 2, 1) + barline + words("a") + note("D", 2, 1),
                         note("C", 2, 1) + words("a") + barline + note("D", 2, 1)));
    const std::string clef = "<attributes><clef><sign>F</sign><line>4</line></clef></attributes>";
    CHECK(!comparesEqual(note("C", 2, 1) + words("a") + clef + note("D", 2, 1),
                         note("C", 2, 1) + clef + words("a") + note("D", 2, 1)));
}

T_END

// The same <barline> at another time does not get in the way.
TEST(directionPastEarlierBarlineAccepted, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string barline = R"(<barline location="middle"><bar-style>dashed</bar-style></barline>)";
    CHECK(comparesEqual(note("C", 2, 1) + barline + note("D", 2, 1) + backup(4) + note("E", 4, 2) + words("a"),
                        note("C", 2, 1) + barline + note("D", 2, 1) + words("a") + backup(4) + note("E", 4, 2)));
}

T_END

// Two staves with a direction on each at the same time, written after different voices.
TEST(twoStavesAccepted, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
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
TEST(twoStavesWithoutStaffRejected, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string staves = "<attributes><divisions>1</divisions><staves>2</staves></attributes>";
    const std::string bare = "<direction><direction-type><words>a</words></direction-type></direction>";
    const std::string expected = staves + staffNote("C", 1, 1, 1) + backup(1) + staffNote("G", 4, 3, 2) + bare;
    const std::string actual =
        staves + staffNote("C", 1, 1, 1) + forward(3) + bare + backup(4) + staffNote("G", 4, 3, 2);
    CHECK(!comparesEqual(expected, actual));
}

T_END

// A note whose <notations> children come in another order still matches while a direction moves.
TEST(notationsReorderWithMoveAccepted, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string sourceOrder = R"(<slur type="start"/><tied type="start"/>)";
    const std::string writtenOrder = R"(<tied type="start"/><slur type="start"/>)";
    CHECK(comparesEqual(note("C", 1, 1) + backup(1) + notatedNote("E", 4, 2, sourceOrder) + words("a"),
                        note("C", 1, 1) + forward(3) + words("a") + backup(4) + notatedNote("E", 4, 2, writtenOrder)));
}

T_END

// A chord in voice 1. The direction is written after voice 2 on one side and after the chord with
// a <forward> on the other. Both chord notes stay where they are.
TEST(directionPastChordAccepted, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string chord = note("C", 1, 1) + chordNote("E", 1, 1);
    CHECK(comparesEqual(chord + backup(1) + note("G", 4, 2) + words("a"),
                        chord + forward(3) + words("a") + backup(4) + note("G", 4, 2)));
    CHECK(comparesEqual(chord + forward(3) + words("a") + backup(4) + note("G", 4, 2),
                        chord + backup(1) + note("G", 4, 2) + words("a")));
}

T_END

// A staff-details change at beat 3 under a held note of voice 2. The source writes it after voice
// 2 with a <backup> to its time, and mx writes it before voice 1's note that starts there.
TEST(staffDetailsPastNotesAccepted, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string change = attributes(staffLines(1));
    const std::string expected = note("C", 2, 1) + note("D", 2, 1) + backup(4) + note("E", 4, 2) + backup(2) + change;
    const std::string actual = note("C", 2, 1) + change + note("D", 2, 1) + backup(4) + note("E", 4, 2);
    CHECK(comparesEqual(expected, actual));
}

T_END

// The other way around fails: a change that the source puts before a note of its staff starting at
// its time may not be written after that note, or a program reading in document order would draw
// the note with the old staff.
TEST(attributesAfterSameStaffNoteAtItsTimeRejected, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string expected =
        note("C", 2, 1) + attributes(staffLines(1)) + note("D", 2, 1) + backup(4) + note("E", 4, 2);
    CHECK(!comparesEqual(expected, note("C", 2, 1) + note("D", 2, 1) + backup(4) + note("E", 4, 2) + backup(2) +
                                       attributes(staffLines(1))));
    CHECK(!comparesEqual(note("C", 2, 1) + attributes(clef("F")) + note("D", 2, 1) + backup(4) + note("E", 4, 2),
                         note("C", 2, 1) + note("D", 2, 1) + backup(4) + note("E", 4, 2) + backup(2) +
                             attributes(clef("F"))));
}

T_END

// A change of staff 1 may pass a note of staff 2 that starts at its time.
TEST(attributesPastOtherStaffNoteAtItsTimeAccepted, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string change = attributes(staffLines(1, 1));
    const std::string expected = twoStaves() + staffNote("C", 4, 1, 1) + backup(2) + change + forward(2) + backup(4) +
                                 staffNote("E", 2, 5, 2) + staffNote("F", 2, 5, 2);
    const std::string actual = twoStaves() + staffNote("C", 4, 1, 1) + backup(4) + staffNote("E", 2, 5, 2) +
                               staffNote("F", 2, 5, 2) + backup(2) + change;
    CHECK(comparesEqual(expected, actual));
}

T_END

// The same change at another time fails.
TEST(staffDetailsAtOtherTimeRejected, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string change = attributes(staffLines(1));
    const std::string expected = note("C", 2, 1) + change + note("D", 2, 1) + backup(4) + note("E", 4, 2);
    const std::string actual = note("C", 2, 1) + note("D", 2, 1) + backup(4) + note("E", 4, 2) + backup(1) + change;
    CHECK(!comparesEqual(expected, actual));
}

T_END

// The source writes a clef for staff 2 and a staff-details change for staff 1 in one <attributes>,
// and mx writes each in its own staff's part of the measure.
TEST(twoStavesInOneAttributesAccepted, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string expected = twoStaves() + staffNote("C", 2, 1, 1) + staffNote("D", 2, 1, 1) + backup(4) +
                                 staffNote("E", 2, 5, 2) + attributes(clef("F", 2) + staffLines(1, 1)) +
                                 staffNote("F", 2, 5, 2);
    const std::string actual = twoStaves() + staffNote("C", 2, 1, 1) + attributes(staffLines(1, 1)) +
                               staffNote("D", 2, 1, 1) + backup(4) + staffNote("E", 2, 5, 2) +
                               attributes(clef("F", 2)) + staffNote("F", 2, 5, 2);
    CHECK(comparesEqual(expected, actual));
}

T_END

// A change may not pass a grace note at its own time: which side of the grace note it is on can
// matter.
TEST(attributesPastGraceNoteRejected, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string change = attributes(clef("F"));
    CHECK(!comparesEqual(note("C", 2, 1) + grace("D") + change + note("E", 2, 1),
                         note("C", 2, 1) + change + grace("D") + note("E", 2, 1)));
}

T_END

// With two staves, a change that moves and does not have a number could be read on another staff,
// so it fails.
TEST(twoStavesWithoutNumberRejected, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string change = attributes(staffLines(1));
    const std::string expected =
        twoStaves() + staffNote("C", 2, 1, 1) + change + staffNote("D", 2, 1, 1) + backup(4) + staffNote("G", 4, 5, 2);
    const std::string actual = twoStaves() + staffNote("C", 2, 1, 1) + staffNote("D", 2, 1, 1) + backup(4) +
                               staffNote("G", 4, 5, 2) + backup(2) + change;
    CHECK(!comparesEqual(expected, actual));
}

T_END

// An <attributes> that holds more than clefs and staff-details stays where it is.
TEST(attributesWithKeyDoesNotMove, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string change = attributes("<key><fifths>1</fifths></key>" + clef("F"));
    const std::string expected = note("C", 2, 1) + change + note("D", 2, 1) + backup(4) + note("E", 4, 2);
    const std::string actual = note("C", 2, 1) + note("D", 2, 1) + backup(4) + note("E", 4, 2) + backup(2) + change;
    CHECK(!comparesEqual(expected, actual));
}

T_END

// Two clefs of one staff at one time keep their order.
TEST(sameStaffClefOrderKept, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string first = attributes(clef("F"));
    const std::string second = attributes(clef("C"));
    const std::string expected =
        note("C", 2, 1) + note("D", 2, 1) + backup(4) + note("E", 4, 2) + backup(2) + first + second;
    CHECK(comparesEqual(expected, note("C", 2, 1) + first + second + note("D", 2, 1) + backup(4) + note("E", 4, 2)));
    CHECK(!comparesEqual(expected, note("C", 2, 1) + second + first + note("D", 2, 1) + backup(4) + note("E", 4, 2)));
}

T_END

// A clef without a number belongs to staff 1, so it and a clef with number="1" are changes of one
// staff and keep their order.
TEST(clefWithoutNumberIsStaffOne, MovablePlacementCompare)
{
    using namespace movablePlacementCompareTest;
    const std::string unnumbered = attributes(clef("F"));
    const std::string numbered = attributes(clef("C", 1));
    const std::string expected =
        note("C", 2, 1) + note("D", 2, 1) + backup(4) + note("E", 4, 2) + backup(2) + unnumbered + numbered;
    CHECK(comparesEqual(expected,
                        note("C", 2, 1) + unnumbered + numbered + note("D", 2, 1) + backup(4) + note("E", 4, 2)));
    CHECK(!comparesEqual(expected,
                         note("C", 2, 1) + numbered + unnumbered + note("D", 2, 1) + backup(4) + note("E", 4, 2)));
}

T_END

#endif
