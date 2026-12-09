// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The api round-trip comparison accepts a break on the first measure that mx does not write, and a
// page break that also says new-system="yes". These tests run the comparison on small hand-written
// documents.

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mxpugi/mxpugi.hpp"
#include "mxtest/apiroundtrip/SystemBreaks.h"
#include "mxtest/corert/Compare.h"

#include <string>

namespace systemBreaksCompareTest
{
// A one-part score of two measures that begin with inFirst and inSecond.
inline std::string makeScore(const std::string &inFirst, const std::string &inSecond)
{
    return "<score-partwise version=\"4.0\"><part id=\"P1\"><measure number=\"1\">" + inFirst +
           "<note><rest/><duration>1</duration></note></measure><measure number=\"2\">" + inSecond +
           "<note><rest/><duration>1</duration></note></measure></part></score-partwise>";
}

// True when the comparison, with the break normalization applied to the expected side, finds the
// two scores equal.
inline bool comparesEqual(const std::string &inExpected, const std::string &inActual)
{
    mxpugi::xml_document expected;
    mxpugi::xml_document actual;
    const bool parsed = expected.load_string(inExpected.c_str()) && actual.load_string(inActual.c_str());
    if (!parsed)
    {
        return false;
    }
    mxtest::corert::normalizeForComparison(expected);
    mxtest::corert::normalizeForComparison(actual);
    mxtest::apiroundtrip::normalizeSystemBreaks(expected.document_element());
    return !mxtest::corert::compareElements(expected.document_element(), actual.document_element()).isFailure;
}
} // namespace systemBreaksCompareTest

// A break on the first measure is removed, and so is the <print> it leaves empty. MusicXML uses a
// page-number only with new-page="yes", so the last pair differs in meaning: mx writes the first
// page's number without the break, as many programs do, and the comparison accepts that.
TEST(firstMeasureBreak, SystemBreaksCompare)
{
    using namespace systemBreaksCompareTest;
    CHECK(comparesEqual(makeScore(R"(<print new-system="yes"/>)", ""), makeScore("", "")));
    CHECK(comparesEqual(makeScore(R"(<print new-page="yes" new-system="yes"/>)", ""), makeScore("", "")));
    CHECK(comparesEqual(makeScore(R"(<print new-page="yes" page-number="1"/>)", ""),
                        makeScore(R"(<print page-number="1"/>)", "")));
}

T_END

// A page break does not need new-system="yes".
TEST(pageBreakWithSystemBreak, SystemBreaksCompare)
{
    using namespace systemBreaksCompareTest;
    CHECK(comparesEqual(makeScore("", R"(<print new-page="yes" new-system="yes"/>)"),
                        makeScore("", R"(<print new-page="yes"/>)")));
}

T_END

// Breaks after the first measure stay, and a <print> that did not hold a break stays.
TEST(otherBreaksKept, SystemBreaksCompare)
{
    using namespace systemBreaksCompareTest;
    CHECK(!comparesEqual(makeScore("", R"(<print new-system="yes"/>)"), makeScore("", "")));
    CHECK(!comparesEqual(makeScore("", R"(<print new-system="no"/>)"), makeScore("", "")));
    CHECK(!comparesEqual(makeScore("<print/>", ""), makeScore("", "")));
}

T_END

#endif
