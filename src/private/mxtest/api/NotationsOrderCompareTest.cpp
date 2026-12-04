// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The api round-trip comparison accepts a <notations> whose children come in another order than mx
// writes them, as long as no spanner of one kind and number has its ends swapped. These tests run
// the comparison on small hand-written documents.

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mxpugi/mxpugi.hpp"
#include "mxtest/apiroundtrip/NotationsOrder.h"
#include "mxtest/corert/Compare.h"

#include <string>

namespace notationsOrderCompareTest
{
// A one-note score whose <notations> holds inNotations.
inline std::string makeScore(const std::string &inNotations)
{
    return "<score-partwise version=\"4.0\"><part id=\"P1\"><measure number=\"1\"><note><pitch><step>C</step>"
           "<octave>4</octave></pitch><duration>1</duration><notations>" +
           inNotations + "</notations></note></measure></part></score-partwise>";
}

// True when the comparison, with the <notations> alignment applied, finds the two scores equal.
inline bool comparesEqual(const std::string &inExpectedNotations, const std::string &inActualNotations)
{
    mxpugi::xml_document expected;
    mxpugi::xml_document actual;
    const bool parsed = expected.load_string(makeScore(inExpectedNotations).c_str()) &&
                        actual.load_string(makeScore(inActualNotations).c_str());
    if (!parsed)
    {
        return false;
    }
    mxtest::corert::normalizeForComparison(expected);
    mxtest::corert::normalizeForComparison(actual);
    mxtest::apiroundtrip::alignNotationsChildOrder(expected.document_element(), actual.document_element());
    return !mxtest::corert::compareElements(expected.document_element(), actual.document_element()).isFailure;
}
} // namespace notationsOrderCompareTest

TEST(sameOrderAccepted, NotationsOrderCompare)
{
    using namespace notationsOrderCompareTest;
    CHECK(comparesEqual(R"(<tied type="stop"/><slur type="start"/>)", R"(<tied type="stop"/><slur type="start"/>)"));
}

T_END

// A slur written ahead of a tie and a tuplet means the same as the tie, the tuplet, then the slur.
TEST(crossKindReorderAccepted, NotationsOrderCompare)
{
    using namespace notationsOrderCompareTest;
    CHECK(comparesEqual(
        R"(<slur type="stop"/><tuplet type="start"/><tied type="stop"/><articulations><accent/></articulations>)",
        R"(<tied type="stop"/><tuplet type="start"/><slur type="stop"/><articulations><accent/></articulations>)"));
    CHECK(comparesEqual(R"(<fermata/><slur type="start"/>)", R"(<slur type="start"/><fermata/>)"));
}

T_END

// Slur 2 ending and slur 1 beginning on one note are two different slurs, so their order means
// nothing.
TEST(differentNumberReorderAccepted, NotationsOrderCompare)
{
    using namespace notationsOrderCompareTest;
    CHECK(comparesEqual(R"(<slur number="2" type="stop"/><slur number="1" type="start"/>)",
                        R"(<slur number="1" type="start"/><slur number="2" type="stop"/>)"));
    CHECK(comparesEqual(R"(<tuplet number="2" type="stop"/><tuplet number="1" type="stop"/>)",
                        R"(<tuplet number="1" type="stop"/><tuplet number="2" type="stop"/>)"));
}

T_END

// Stop then start on one slur number is a chain: one slur ends where the next begins. Start then
// stop is a slur that begins and ends on this note. They are different music, so the comparison
// fails.
TEST(sameNumberStopStartRejected, NotationsOrderCompare)
{
    using namespace notationsOrderCompareTest;
    CHECK(!comparesEqual(R"(<slur number="1" type="stop"/><slur number="1" type="start"/>)",
                         R"(<slur number="1" type="start"/><slur number="1" type="stop"/>)"));
    CHECK(!comparesEqual(R"(<tied type="start"/><tied type="stop"/>)", R"(<tied type="stop"/><tied type="start"/>)"));
}

T_END

// A missing number means number 1, so a numbered and an unnumbered end of one kind still keep
// their order.
TEST(missingNumberIsNumberOne, NotationsOrderCompare)
{
    using namespace notationsOrderCompareTest;
    CHECK(!comparesEqual(R"(<slur type="stop"/><tied type="stop"/><slur number="1" type="start"/>)",
                         R"(<tied type="stop"/><slur number="1" type="start"/><slur type="stop"/>)"));
}

T_END

// A reorder that also changes content still fails.
TEST(reorderWithDifferentContentRejected, NotationsOrderCompare)
{
    using namespace notationsOrderCompareTest;
    CHECK(!comparesEqual(R"(<slur type="start"/><tied type="stop"/>)", R"(<tied type="start"/><slur type="start"/>)"));
    CHECK(!comparesEqual(R"(<slur type="start"/><tied type="stop"/>)", R"(<tied type="stop"/>)"));
}

T_END

// Continue and stop on one slur number are two points along the same slur, so reversing them
// changes the music.
TEST(sameNumberContinueStopRejected, NotationsOrderCompare)
{
    using namespace notationsOrderCompareTest;
    CHECK(!comparesEqual(R"(<slur type="continue"/><slur type="stop"/>)",
                         R"(<slur type="stop"/><slur type="continue"/>)"));
}

T_END

// Two identical children keep their order among themselves, and the slur moves past them.
TEST(identicalChildrenReorderAccepted, NotationsOrderCompare)
{
    using namespace notationsOrderCompareTest;
    CHECK(comparesEqual(
        R"(<articulations><accent/></articulations><articulations><accent/></articulations><slur type="start"/>)",
        R"(<slur type="start"/><articulations><accent/></articulations><articulations><accent/></articulations>)"));
}

T_END

// The children of <ornaments> are compared in order. A wavy line that stops and one that starts
// inside one <ornaments> are not rearranged.
TEST(orderInsideOrnamentsStaysStrict, NotationsOrderCompare)
{
    using namespace notationsOrderCompareTest;
    CHECK(!comparesEqual(R"(<ornaments><wavy-line type="stop"/><wavy-line type="start"/></ornaments>)",
                         R"(<ornaments><wavy-line type="start"/><wavy-line type="stop"/></ornaments>)"));
}

T_END

// A footnote comes first in <notations>. It stays there while the children after it are
// rearranged.
TEST(footnoteStaysFirst, NotationsOrderCompare)
{
    using namespace notationsOrderCompareTest;
    CHECK(comparesEqual(R"(<footnote>a</footnote><slur type="stop"/><tied type="stop"/>)",
                        R"(<footnote>a</footnote><tied type="stop"/><slur type="stop"/>)"));
}

T_END

// A partial tie: a tie that starts and stops on one note, written start first. The same two
// elements written stop first are a tie chain instead, so the comparison fails.
TEST(partialTiePairRejected, NotationsOrderCompare)
{
    using namespace notationsOrderCompareTest;
    CHECK(!comparesEqual(R"(<tied type="start"/><tied type="stop"/>)", R"(<tied type="stop"/><tied type="start"/>)"));
}

T_END

// A partial tie followed by a tie on to the next note: start, stop, start. Every other order of
// those three ties is different music.
TEST(partialTieChainOtherOrdersRejected, NotationsOrderCompare)
{
    using namespace notationsOrderCompareTest;
    const std::string chain = R"(<tied type="start"/><tied type="stop"/><tied type="start"/>)";
    CHECK(!comparesEqual(chain, R"(<tied type="stop"/><tied type="start"/><tied type="start"/>)"));
    CHECK(!comparesEqual(chain, R"(<tied type="start"/><tied type="start"/><tied type="stop"/>)"));
}

T_END

// The same chain with a slur and a tuplet in other places. The ties keep their order, so the
// comparison passes.
TEST(partialTieChainCrossKindReorderAccepted, NotationsOrderCompare)
{
    using namespace notationsOrderCompareTest;
    const std::string written =
        R"(<tied type="start"/><tied type="stop"/><tied type="start"/><tuplet type="start"/><slur type="start"/>)";
    CHECK(comparesEqual(
        R"(<slur type="start"/><tied type="start"/><tuplet type="start"/><tied type="stop"/><tied type="start"/>)",
        written));
    CHECK(comparesEqual(
        R"(<tied type="start"/><slur type="start"/><tied type="stop"/><tuplet type="start"/><tied type="start"/>)",
        written));
}

T_END

#endif
