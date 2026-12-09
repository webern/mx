// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The api round-trip comparison gives number="1" to the first <staff-layout> of a <defaults> or
// <print> that does not have a number, because mx always writes the number. These tests run the
// comparison on small hand-written documents.

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mxpugi/mxpugi.hpp"
#include "mxtest/apiroundtrip/StaffLayoutNumber.h"
#include "mxtest/corert/Compare.h"

#include <string>

namespace staffLayoutNumberCompareTest
{
// A one-measure score whose <defaults> and <print> hold inDefaults and inPrint.
inline std::string makeScore(const std::string &inDefaults, const std::string &inPrint)
{
    return "<score-partwise version=\"4.0\"><defaults>" + inDefaults +
           "</defaults><part id=\"P1\"><measure number=\"1\"><print>" + inPrint +
           "</print></measure></part></score-partwise>";
}

// True when the comparison, with the staff-layout number added, finds the two scores equal.
inline bool comparesEqual(const std::string &inExpected, const std::string &inActual)
{
    mxpugi::xml_document expected;
    mxpugi::xml_document actual;
    const bool parsed = expected.load_string(makeScore(inExpected, inExpected).c_str()) &&
                        actual.load_string(makeScore(inActual, inActual).c_str());
    if (!parsed)
    {
        return false;
    }
    mxtest::corert::normalizeForComparison(expected);
    mxtest::corert::normalizeForComparison(actual);
    mxtest::apiroundtrip::numberFirstStaffLayout(expected.document_element());
    return !mxtest::corert::compareElements(expected.document_element(), actual.document_element()).isFailure;
}
} // namespace staffLayoutNumberCompareTest

// A first staff-layout without a number means staff 1.
TEST(firstWithoutNumberAccepted, StaffLayoutNumberCompare)
{
    using namespace staffLayoutNumberCompareTest;
    CHECK(comparesEqual(R"(<staff-layout><staff-distance>70</staff-distance></staff-layout>)",
                        R"(<staff-layout number="1"><staff-distance>70</staff-distance></staff-layout>)"));
    CHECK(comparesEqual(R"(<staff-layout><staff-distance>70</staff-distance></staff-layout>)"
                        R"(<staff-layout number="2"><staff-distance>80</staff-distance></staff-layout>)",
                        R"(<staff-layout number="1"><staff-distance>70</staff-distance></staff-layout>)"
                        R"(<staff-layout number="2"><staff-distance>80</staff-distance></staff-layout>)"));
}

T_END

// A number the source wrote is kept, so a first staff-layout for another staff still differs.
TEST(firstWithNumberKept, StaffLayoutNumberCompare)
{
    using namespace staffLayoutNumberCompareTest;
    CHECK(!comparesEqual(R"(<staff-layout number="2"><staff-distance>70</staff-distance></staff-layout>)",
                         R"(<staff-layout number="1"><staff-distance>70</staff-distance></staff-layout>)"));
}

T_END

// Only the first staff-layout gets the number, so a later one without a number is still reported.
TEST(laterWithoutNumberRejected, StaffLayoutNumberCompare)
{
    using namespace staffLayoutNumberCompareTest;
    CHECK(!comparesEqual(R"(<staff-layout number="2"><staff-distance>80</staff-distance></staff-layout>)"
                         R"(<staff-layout><staff-distance>70</staff-distance></staff-layout>)",
                         R"(<staff-layout number="2"><staff-distance>80</staff-distance></staff-layout>)"
                         R"(<staff-layout number="1"><staff-distance>70</staff-distance></staff-layout>)"));
}

T_END

#endif
