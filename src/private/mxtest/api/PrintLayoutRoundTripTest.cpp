// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/MusicXml.h"
#include "mx/core/generated/Document.h"
#include "mx/core/generated/MeasureNumbering.h"
#include "mx/core/generated/MeasureNumberingValue.h"
#include "mx/core/generated/MusicDataChoice.h"
#include "mx/core/generated/Print.h"
#include "mx/core/generated/YesNo.h"
#include "mxtest/api/RoundTrip.h"

using namespace std;
using namespace mx::api;

namespace
{
ScoreData makeScoreWithMeasures(int numMeasures)
{
    std::vector<MeasureData> measures;
    for (int i = 0; i < numMeasures; ++i)
    {
        VoiceData voiceData;
        NoteData n;
        n.tickTimePosition = 0;
        n.pitchData.step = Step::c;
        n.pitchData.octave = 5;
        n.durationData.durationName = DurationName::whole;
        n.durationData.durationTimeTicks = 4 * DEFAULT_TICKS_PER_QUARTER;
        voiceData.notes.push_back(n);
        StaffData staff{};
        staff.voices.emplace(0, voiceData);
        MeasureData m;
        m.staves.push_back(staff);
        measures.push_back(m);
    }

    PartData pd;
    pd.uniqueId = "P1";
    pd.name = "Flute";
    pd.displayName = "Flute";
    pd.measures = measures;

    ScoreData s;
    s.parts.push_back(pd);
    return s;
}
} // namespace

// Per-measure <print> <staff-layout> staff-distance was written by
// MeasureWriter but never read back (parsePrint was a no-op and the
// score-level scan ignored staff-layout). Verify it now survives.
TEST(printLayoutRoundTrip, perMeasureStaffDistance)
{
    auto in = makeScoreWithMeasures(4);

    SystemData sys{};
    sys.newSystem = Bool::yes;
    sys.layout.staffDistance = 87.5;
    sys.layout.systemDistance = 120.0;
    in.layout.emplace(2, LayoutData{sys, PageData{}});

    const auto out = mxtest::roundTrip(in);

    const auto it = out.layout.find(2);
    REQUIRE(it != out.layout.end());
    const auto &sysOut = it->second.system;
    CHECK(Bool::yes == sysOut.newSystem);
    REQUIRE(static_cast<bool>(sysOut.layout.staffDistance));
    CHECK_EQUAL(87.5, sysOut.layout.staffDistance.value());
    REQUIRE(static_cast<bool>(sysOut.layout.systemDistance));
    CHECK_EQUAL(120.0, sysOut.layout.systemDistance.value());
}

// A <staff-layout number="N"> is scoped to one staff of a multi-staff part; the writer
// only ever emitted an unscoped <staff-layout> (matching SystemLayoutData::staffDistance),
// and the reader dropped the number attribute on the one it read back, silently
// misattributing the distance to staff 1. Verify a staff-scoped distance survives via
// SystemLayoutData::staffDistances.
TEST(printLayoutRoundTrip, staffScopedStaffDistance)
{
    auto in = makeScoreWithMeasures(1);
    auto &staff0 = in.parts.front().measures.front().staves.front();
    StaffData staff1 = staff0;
    in.parts.front().measures.front().staves.push_back(staff1);

    SystemData sys{};
    sys.layout.staffDistances[1] = 65.0;
    in.layout.emplace(0, LayoutData{sys, PageData{}});

    const auto out = mxtest::roundTrip(in);

    const auto it = out.layout.find(0);
    REQUIRE(it != out.layout.end());
    const auto &sysOut = it->second.system;
    CHECK(!static_cast<bool>(sysOut.layout.staffDistance));
    CHECK_EQUAL(1, static_cast<int>(sysOut.layout.staffDistances.size()));
    const auto sdIt = sysOut.layout.staffDistances.find(1);
    REQUIRE(sdIt != sysOut.layout.staffDistances.end());
    CHECK_EQUAL(65.0, sdIt->second);
}

// Adds a second part, a copy of the first, to a score made by makeScoreWithMeasures.
ScoreData printLayoutTwoPartScore(int numMeasures)
{
    auto score = makeScoreWithMeasures(numMeasures);
    auto second = score.parts.front();
    second.uniqueId = "P2";
    second.name = "Oboe";
    second.displayName = "Oboe";
    score.parts.push_back(second);
    return score;
}

// The <print> of one measure of one part as written by fromScore, or nullptr if there is none.
const mx::core::Print *printLayoutFindPrint(const mx::core::ScorePartwise &inScore, int inPartIndex, int inMeasureIndex)
{
    const auto &measure = inScore.part()[inPartIndex].measure()[inMeasureIndex];
    for (const auto &mdc : measure.musicData())
    {
        if (mdc.isPrint())
        {
            return &mdc.asPrint();
        }
    }
    return nullptr;
}

// System and page layout belong to the whole score and are written in the top part only. The
// system and page breaks are written in every part.
TEST(printLayoutRoundTrip, scoreLayoutInTopPartOnly)
{
    auto in = printLayoutTwoPartScore(2);

    SystemData sys{};
    sys.newSystem = Bool::yes;
    sys.layout.margins = LeftRight{10.0, 20.0};
    sys.layout.systemDistance = 114.0;
    sys.layout.topSystemDistance = 70.0;
    PageData page{};
    page.newPage = Bool::yes;
    page.pageNumber = "2";
    page.pageLayoutData.size = SizeData{1500.0, 1200.0};
    in.layout.emplace(1, LayoutData{sys, page});

    auto docResult = fromScore(in);
    REQUIRE(docResult.ok());
    const auto doc = std::move(docResult).value();
    const auto &score = doc.getCoreDocument().asScorePartwise();

    const auto *top = printLayoutFindPrint(score, 0, 1);
    REQUIRE(top != nullptr);
    REQUIRE(top->newSystem().has_value());
    CHECK(mx::core::YesNo::Tag::yes == top->newSystem()->tag());
    REQUIRE(top->newPage().has_value());
    CHECK(mx::core::YesNo::Tag::yes == top->newPage()->tag());
    REQUIRE(top->pageNumber().has_value());
    CHECK_EQUAL("2", *top->pageNumber());
    CHECK(top->layout().systemLayout().has_value());
    CHECK(top->layout().pageLayout().has_value());

    const auto *second = printLayoutFindPrint(score, 1, 1);
    REQUIRE(second != nullptr);
    REQUIRE(second->newSystem().has_value());
    CHECK(mx::core::YesNo::Tag::yes == second->newSystem()->tag());
    REQUIRE(second->newPage().has_value());
    CHECK(mx::core::YesNo::Tag::yes == second->newPage()->tag());
    CHECK(!second->pageNumber().has_value());
    CHECK(!second->layout().systemLayout().has_value());
    CHECK(!second->layout().pageLayout().has_value());

    const auto out = mxtest::roundTrip(in);
    const auto it = out.layout.find(1);
    REQUIRE(it != out.layout.end());
    CHECK(in.layout.at(1) == it->second);
}

// A measure whose layout has no break writes a <print> in the top part and none in the others.
TEST(printLayoutRoundTrip, scoreLayoutWithoutBreakWritesNoPrintInLaterParts)
{
    auto in = printLayoutTwoPartScore(1);

    SystemData sys{};
    sys.layout.systemDistance = 121.0;
    PageData page{};
    page.pageNumber = "1";
    in.layout.emplace(0, LayoutData{sys, page});

    auto docResult = fromScore(in);
    REQUIRE(docResult.ok());
    const auto doc = std::move(docResult).value();
    const auto &score = doc.getCoreDocument().asScorePartwise();

    const auto *top = printLayoutFindPrint(score, 0, 0);
    REQUIRE(top != nullptr);
    CHECK(top->layout().systemLayout().has_value());
    REQUIRE(top->pageNumber().has_value());
    CHECK_EQUAL("1", *top->pageNumber());

    CHECK(printLayoutFindPrint(score, 1, 0) == nullptr);
}

// A page break without a system break gives a later part a <print new-page="yes"> without the page
// number or page layout.
TEST(printLayoutRoundTrip, pageBreakOnlyInLaterPart)
{
    auto in = printLayoutTwoPartScore(2);

    PageData page{};
    page.newPage = Bool::yes;
    page.pageNumber = "2";
    page.pageLayoutData.size = SizeData{1500.0, 1200.0};
    in.layout.emplace(1, LayoutData{SystemData{}, page});

    auto docResult = fromScore(in);
    REQUIRE(docResult.ok());
    const auto doc = std::move(docResult).value();
    const auto &score = doc.getCoreDocument().asScorePartwise();

    const auto *second = printLayoutFindPrint(score, 1, 1);
    REQUIRE(second != nullptr);
    REQUIRE(second->newPage().has_value());
    CHECK(mx::core::YesNo::Tag::yes == second->newPage()->tag());
    CHECK(!second->newSystem().has_value());
    CHECK(!second->pageNumber().has_value());
    CHECK(!second->layout().systemLayout().has_value());
    CHECK(!second->layout().pageLayout().has_value());
}

// A later part with a break and measure numbering in the same measure writes one <print> that holds
// both.
TEST(printLayoutRoundTrip, breakAndMeasureNumberingInLaterPart)
{
    auto in = printLayoutTwoPartScore(2);
    in.parts.at(1).measures.at(1).measureNumbering = MeasureNumbering::system;

    SystemData sys{};
    sys.newSystem = Bool::yes;
    sys.layout.systemDistance = 114.0;
    in.layout.emplace(1, LayoutData{sys, PageData{}});

    auto docResult = fromScore(in);
    REQUIRE(docResult.ok());
    const auto doc = std::move(docResult).value();
    const auto &score = doc.getCoreDocument().asScorePartwise();

    int printCount = 0;
    for (const auto &mdc : score.part()[1].measure()[1].musicData())
    {
        if (mdc.isPrint())
        {
            ++printCount;
        }
    }
    CHECK_EQUAL(1, printCount);

    const auto *second = printLayoutFindPrint(score, 1, 1);
    REQUIRE(second != nullptr);
    REQUIRE(second->newSystem().has_value());
    CHECK(mx::core::YesNo::Tag::yes == second->newSystem()->tag());
    CHECK(!second->layout().systemLayout().has_value());
    REQUIRE(second->measureNumbering().has_value());
    CHECK(mx::core::MeasureNumberingValue::Tag::system == second->measureNumbering()->value().tag());
}

#endif
