// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/MusicXml.h"
#include "mx/core/generated/Defaults.h"
#include "mx/core/generated/Document.h"
#include "mx/core/generated/LayoutGroup.h"
#include "mx/core/generated/MeasureNumbering.h"
#include "mx/core/generated/MeasureNumberingValue.h"
#include "mx/core/generated/MusicDataChoice.h"
#include "mx/core/generated/PartwiseMeasure.h"
#include "mx/core/generated/PartwisePart.h"
#include "mx/core/generated/Print.h"
#include "mx/core/generated/ScoreHeaderGroup.h"
#include "mx/core/generated/ScorePartwise.h"
#include "mx/core/generated/StaffLayout.h"
#include "mx/core/generated/StaffNumber.h"
#include "mx/core/generated/Tenths.h"
#include "mx/core/generated/YesNo.h"
#include "mxtest/api/RoundTrip.h"

#include <limits>
#include <map>
#include <optional>
#include <sstream>
#include <string>

using namespace std;
using namespace mx::api;

// A one-part score of numMeasures measures, each with one whole note, in part "P1".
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

// A system that begins at inFirstMeasureIndex.
SystemData printLayoutSystem(MeasureIndex inFirstMeasureIndex)
{
    SystemData system;
    system.firstMeasureIndex = inFirstMeasureIndex;
    return system;
}

// A page that begins at inFirstMeasureIndex.
PageData printLayoutPage(MeasureIndex inFirstMeasureIndex)
{
    PageData page;
    page.firstMeasureIndex = inFirstMeasureIndex;
    return page;
}

// A system's staff distance survives a round trip next to its system layout.
TEST(printLayoutRoundTrip, systemStaffDistance)
{
    auto in = makeScoreWithMeasures(4);
    in.systems.push_back(printLayoutSystem(0));
    auto sys = printLayoutSystem(2);
    sys.layout.systemDistance = 120.0;
    sys.staffDistances["P1"][0] = 87.5;
    in.systems.push_back(sys);

    const auto out = mxtest::roundTrip(in);

    REQUIRE(out.systems.size() == 2);
    const auto &sysOut = out.systems.at(1);
    CHECK_EQUAL(2, sysOut.firstMeasureIndex);
    REQUIRE(static_cast<bool>(sysOut.layout.systemDistance));
    CHECK_EQUAL(120.0, sysOut.layout.systemDistance.value());
    CHECK(in.systems == out.systems);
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
// page break is written in every part, and a new page does not need new-system="yes".
TEST(printLayoutRoundTrip, scoreLayoutInTopPartOnly)
{
    auto in = printLayoutTwoPartScore(2);

    in.systems.push_back(printLayoutSystem(0));
    auto sys = printLayoutSystem(1);
    sys.layout.margins = LeftRight{10.0, 20.0};
    sys.layout.systemDistance = 114.0;
    sys.layout.topSystemDistance = 70.0;
    in.systems.push_back(sys);
    auto page = printLayoutPage(1);
    page.pageNumber = "2";
    page.layout.size = SizeData{1500.0, 1200.0};
    in.pages.push_back(page);

    auto docResult = fromScore(in);
    REQUIRE(docResult.ok());
    const auto doc = std::move(docResult).value();
    const auto &score = doc.getCoreDocument().asScorePartwise();

    const auto *top = printLayoutFindPrint(score, 0, 1);
    REQUIRE(top != nullptr);
    CHECK(!top->newSystem().has_value());
    REQUIRE(top->newPage().has_value());
    CHECK(mx::core::YesNo::Tag::yes == top->newPage()->tag());
    REQUIRE(top->pageNumber().has_value());
    CHECK_EQUAL("2", *top->pageNumber());
    CHECK(top->layout().systemLayout().has_value());
    CHECK(top->layout().pageLayout().has_value());

    const auto *second = printLayoutFindPrint(score, 1, 1);
    REQUIRE(second != nullptr);
    CHECK(!second->newSystem().has_value());
    REQUIRE(second->newPage().has_value());
    CHECK(mx::core::YesNo::Tag::yes == second->newPage()->tag());
    CHECK(!second->pageNumber().has_value());
    CHECK(!second->layout().systemLayout().has_value());
    CHECK(!second->layout().pageLayout().has_value());

    const auto out = mxtest::roundTrip(in);
    CHECK(in.systems == out.systems);
    CHECK(in.pages == out.pages);
}

// The first system's layout writes a <print> in the top part and none in the others.
TEST(printLayoutRoundTrip, scoreLayoutWithoutBreakWritesNoPrintInLaterParts)
{
    auto in = printLayoutTwoPartScore(1);

    auto sys = printLayoutSystem(0);
    sys.layout.systemDistance = 121.0;
    in.systems.push_back(sys);

    auto docResult = fromScore(in);
    REQUIRE(docResult.ok());
    const auto doc = std::move(docResult).value();
    const auto &score = doc.getCoreDocument().asScorePartwise();

    const auto *top = printLayoutFindPrint(score, 0, 0);
    REQUIRE(top != nullptr);
    CHECK(top->layout().systemLayout().has_value());

    CHECK(printLayoutFindPrint(score, 1, 0) == nullptr);
}

// Adds a second staff, a copy of the first, to every measure of the first part.
void printLayoutAddSecondStaff(ScoreData &ioScore)
{
    for (auto &measure : ioScore.parts.front().measures)
    {
        measure.staves.push_back(measure.staves.front());
    }
}

// The number of <print> elements in one measure of one part as written by fromScore.
int printLayoutCountPrints(const mx::core::ScorePartwise &inScore, int inPartIndex, int inMeasureIndex)
{
    int count = 0;
    for (const auto &mdc : inScore.part()[inPartIndex].measure()[inMeasureIndex].musicData())
    {
        if (mdc.isPrint())
        {
            ++count;
        }
    }
    return count;
}

// The staff distance of the second staff of a two-staff part is written with number="2" and read
// back into that staff alone.
TEST(printLayoutRoundTrip, staffScopedStaffDistance)
{
    auto in = makeScoreWithMeasures(1);
    printLayoutAddSecondStaff(in);
    auto sys = printLayoutSystem(0);
    sys.staffDistances["P1"][1] = 65.0;
    in.systems.push_back(sys);

    auto docResult = fromScore(in);
    REQUIRE(docResult.ok());
    const auto doc = std::move(docResult).value();
    const auto &score = doc.getCoreDocument().asScorePartwise();

    const auto *print = printLayoutFindPrint(score, 0, 0);
    REQUIRE(print != nullptr);
    REQUIRE(print->layout().staffLayout().size() == 1);
    const auto &staffLayout = print->layout().staffLayout().front();
    REQUIRE(staffLayout.number().has_value());
    CHECK_EQUAL(2, staffLayout.number()->value());

    const auto out = mxtest::roundTrip(in);
    REQUIRE(out.systems.size() == 1);
    const auto &distances = out.systems.front().staffDistances;
    REQUIRE(distances.size() == 1);
    REQUIRE(distances.count("P1") == 1);
    CHECK(distances.at("P1") == (std::map<int, double>{{1, 65.0}}));
    CHECK(out.pages.empty());
}

// Each part writes and reads its own staff distances, in the <print> where its system begins.
TEST(printLayoutRoundTrip, staffDistanceInEachPart)
{
    auto in = printLayoutTwoPartScore(2);
    auto first = printLayoutSystem(0);
    first.staffDistances["P1"][0] = 80.0;
    first.staffDistances["P2"][0] = 90.0;
    in.systems.push_back(first);
    auto second = printLayoutSystem(1);
    second.staffDistances["P2"][0] = 100.0;
    in.systems.push_back(second);

    auto docResult = fromScore(in);
    REQUIRE(docResult.ok());
    const auto doc = std::move(docResult).value();
    const auto &score = doc.getCoreDocument().asScorePartwise();

    const auto *top = printLayoutFindPrint(score, 0, 1);
    REQUIRE(top != nullptr);
    CHECK(top->layout().staffLayout().empty());
    const auto *lower = printLayoutFindPrint(score, 1, 1);
    REQUIRE(lower != nullptr);
    REQUIRE(lower->newSystem().has_value());
    CHECK(mx::core::YesNo::Tag::yes == lower->newSystem()->tag());
    CHECK(!lower->newPage().has_value());
    CHECK(!lower->layout().systemLayout().has_value());
    REQUIRE(lower->layout().staffLayout().size() == 1);
    REQUIRE(lower->layout().staffLayout().front().staffDistance().has_value());
    CHECK_EQUAL(100.0, lower->layout().staffLayout().front().staffDistance()->value().value());

    const auto out = mxtest::roundTrip(in);
    CHECK(out.pages.empty());
    CHECK(in.systems == out.systems);
}

// A later part's staff layout shares one <print> with the page break, and the later part does
// not write the page number or the system layout.
TEST(printLayoutRoundTrip, staffDistanceSharesPrintWithBreak)
{
    auto in = printLayoutTwoPartScore(2);
    in.systems.push_back(printLayoutSystem(0));
    auto sys = printLayoutSystem(1);
    sys.layout.systemDistance = 114.0;
    sys.staffDistances["P2"][0] = 107.0;
    in.systems.push_back(sys);
    auto page = printLayoutPage(1);
    page.pageNumber = "2";
    in.pages.push_back(page);

    auto docResult = fromScore(in);
    REQUIRE(docResult.ok());
    const auto doc = std::move(docResult).value();
    const auto &score = doc.getCoreDocument().asScorePartwise();

    const auto *top = printLayoutFindPrint(score, 0, 1);
    REQUIRE(top != nullptr);
    CHECK(top->layout().staffLayout().empty());

    CHECK_EQUAL(1, printLayoutCountPrints(score, 1, 1));
    const auto *second = printLayoutFindPrint(score, 1, 1);
    REQUIRE(second != nullptr);
    REQUIRE(second->newPage().has_value());
    CHECK(mx::core::YesNo::Tag::yes == second->newPage()->tag());
    CHECK(!second->pageNumber().has_value());
    CHECK(!second->layout().systemLayout().has_value());
    REQUIRE(second->layout().staffLayout().size() == 1);
    REQUIRE(second->layout().staffLayout().front().staffDistance().has_value());
    CHECK_EQUAL(107.0, second->layout().staffLayout().front().staffDistance()->value().value());

    const auto out = mxtest::roundTrip(in);
    CHECK(in.systems == out.systems);
    CHECK(in.pages == out.pages);
}

// A two-staff part whose <print> has a staff-layout without a number, which applies to staff 1,
// and one for a third staff that the part does not have.
const char *printLayoutStaffLayoutXml()
{
    return R"(<?xml version="1.0" encoding="UTF-8"?>
<score-partwise version="4.0">
  <part-list>
    <score-part id="P1">
      <part-name>Piano</part-name>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <print>
        <staff-layout>
          <staff-distance>70</staff-distance>
        </staff-layout>
        <staff-layout number="3">
          <staff-distance>80</staff-distance>
        </staff-layout>
      </print>
      <attributes>
        <divisions>1</divisions>
        <staves>2</staves>
      </attributes>
      <note>
        <pitch>
          <step>C</step>
          <octave>5</octave>
        </pitch>
        <duration>4</duration>
        <voice>1</voice>
        <type>whole</type>
        <staff>1</staff>
      </note>
      <backup>
        <duration>4</duration>
      </backup>
      <note>
        <pitch>
          <step>C</step>
          <octave>3</octave>
        </pitch>
        <duration>4</duration>
        <voice>2</voice>
        <type>whole</type>
        <staff>2</staff>
      </note>
    </measure>
  </part>
</score-partwise>
)";
}

TEST(printLayoutRoundTrip, staffLayoutRead)
{
    std::istringstream stream{printLayoutStaffLayoutXml()};
    auto document = MusicXml::fromStream(stream);
    REQUIRE(document.ok());

    Diagnostics diagnostics;
    const auto score = getScore(document.value(), diagnostics);
    REQUIRE(score.ok());

    const auto &systems = score.value().systems;
    REQUIRE(systems.size() == 1);
    CHECK_EQUAL(0, systems.front().firstMeasureIndex);
    REQUIRE(systems.front().staffDistances.count("P1") == 1);
    CHECK(systems.front().staffDistances.at("P1") == (std::map<int, double>{{0, 70.0}}));
    CHECK(score.value().pages.empty());

    int droppedCount = 0;
    for (const auto &diagnostic : diagnostics.all())
    {
        if (diagnostic.code == DiagnosticCode::droppedData)
        {
            CHECK(Severity::error == diagnostic.severity);
            ++droppedCount;
        }
    }
    CHECK_EQUAL(1, droppedCount);
}

// Each staff distance in <defaults> is written as a staff-layout with a number, staff 1 included.
// They do not need a <system-layout>.
TEST(printLayoutRoundTrip, defaultsStaffDistance)
{
    auto in = makeScoreWithMeasures(1);
    in.defaults.staffDistances[0] = 75.0;
    in.defaults.staffDistances[1] = 60.0;

    auto docResult = fromScore(in);
    REQUIRE(docResult.ok());
    const auto doc = std::move(docResult).value();
    const auto &score = doc.getCoreDocument().asScorePartwise();

    const auto &defaults = score.scoreHeader().defaults();
    REQUIRE(defaults.has_value());
    CHECK(!defaults->layout().systemLayout().has_value());
    const auto staffLayouts = defaults->layout().staffLayout();
    REQUIRE(staffLayouts.size() == 2);
    REQUIRE(staffLayouts[0].number().has_value());
    CHECK_EQUAL(1, staffLayouts[0].number()->value());
    REQUIRE(staffLayouts[0].staffDistance().has_value());
    CHECK_EQUAL(75.0, staffLayouts[0].staffDistance()->value().value());
    REQUIRE(staffLayouts[1].number().has_value());
    CHECK_EQUAL(2, staffLayouts[1].number()->value());
    REQUIRE(staffLayouts[1].staffDistance().has_value());
    CHECK_EQUAL(60.0, staffLayouts[1].staffDistance()->value().value());

    const auto out = mxtest::roundTrip(in);
    CHECK(in.defaults.staffDistances == out.defaults.staffDistances);
    CHECK(!out.defaults.systemLayout.isUsed());
}

// A page break gives a later part a <print new-page="yes"> without the page number or page layout.
TEST(printLayoutRoundTrip, pageBreakOnlyInLaterPart)
{
    auto in = printLayoutTwoPartScore(2);

    in.systems.push_back(printLayoutSystem(0));
    in.systems.push_back(printLayoutSystem(1));
    auto page = printLayoutPage(1);
    page.pageNumber = "2";
    page.layout.size = SizeData{1500.0, 1200.0};
    in.pages.push_back(page);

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

    in.systems.push_back(printLayoutSystem(0));
    auto sys = printLayoutSystem(1);
    sys.layout.systemDistance = 114.0;
    in.systems.push_back(sys);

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

// A one-staff part whose <print> has two staff-layouts for staff 1.
const char *printLayoutDuplicateStaffLayoutXml()
{
    return R"(<?xml version="1.0" encoding="UTF-8"?>
<score-partwise version="4.0">
  <part-list>
    <score-part id="P1">
      <part-name>Flute</part-name>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <print>
        <staff-layout number="1">
          <staff-distance>70</staff-distance>
        </staff-layout>
        <staff-layout number="1">
          <staff-distance>90</staff-distance>
        </staff-layout>
      </print>
      <attributes>
        <divisions>1</divisions>
      </attributes>
      <note>
        <pitch>
          <step>C</step>
          <octave>5</octave>
        </pitch>
        <duration>4</duration>
        <voice>1</voice>
        <type>whole</type>
      </note>
    </measure>
  </part>
</score-partwise>
)";
}

// Two staff distances for the same staff in one measure keep the last one and report the other as
// dropped.
TEST(printLayoutRoundTrip, duplicateStaffLayoutRead)
{
    std::istringstream stream{printLayoutDuplicateStaffLayoutXml()};
    auto document = MusicXml::fromStream(stream);
    REQUIRE(document.ok());

    Diagnostics diagnostics;
    const auto score = getScore(document.value(), diagnostics);
    REQUIRE(score.ok());

    const auto &systems = score.value().systems;
    REQUIRE(systems.size() == 1);
    REQUIRE(systems.front().staffDistances.count("P1") == 1);
    CHECK(systems.front().staffDistances.at("P1") == (std::map<int, double>{{0, 90.0}}));

    int droppedCount = 0;
    for (const auto &diagnostic : diagnostics.all())
    {
        if (diagnostic.code == DiagnosticCode::droppedData)
        {
            CHECK(Severity::error == diagnostic.severity);
            ++droppedCount;
        }
    }
    CHECK_EQUAL(1, droppedCount);
}

// A later part with a staff distance and measure numbering in the same measure writes one <print>
// that holds both.
TEST(printLayoutRoundTrip, staffDistanceAndMeasureNumberingInLaterPart)
{
    auto in = printLayoutTwoPartScore(2);
    in.systems.push_back(printLayoutSystem(0));
    auto sys = printLayoutSystem(1);
    sys.staffDistances["P2"][0] = 95.0;
    in.systems.push_back(sys);
    in.parts.at(1).measures.at(1).measureNumbering = MeasureNumbering::system;

    auto docResult = fromScore(in);
    REQUIRE(docResult.ok());
    const auto doc = std::move(docResult).value();
    const auto &score = doc.getCoreDocument().asScorePartwise();

    CHECK_EQUAL(1, printLayoutCountPrints(score, 1, 1));
    const auto *second = printLayoutFindPrint(score, 1, 1);
    REQUIRE(second != nullptr);
    REQUIRE(second->layout().staffLayout().size() == 1);
    REQUIRE(second->layout().staffLayout().front().staffDistance().has_value());
    CHECK_EQUAL(95.0, second->layout().staffLayout().front().staffDistance()->value().value());
    REQUIRE(second->measureNumbering().has_value());
    CHECK(mx::core::MeasureNumberingValue::Tag::system == second->measureNumbering()->value().tag());

    const auto out = mxtest::roundTrip(in);
    CHECK(in.systems == out.systems);
    CHECK(MeasureNumbering::system == out.parts.at(1).measures.at(1).measureNumbering);
}

// A staffDistances key that is not a zero-based staff index is not written and is reported as
// dropped, so it cannot clamp to staff 1 and repeat the real staff 1 entry.
TEST(printLayoutRoundTrip, invalidDefaultsStaffDistancesKeyWrite)
{
    auto in = makeScoreWithMeasures(1);
    in.defaults.staffDistances[0] = 70.0;
    in.defaults.staffDistances[-1] = 80.0;
    in.defaults.staffDistances[std::numeric_limits<int>::max()] = 90.0;

    Diagnostics diagnostics;
    auto docResult = fromScore(in, diagnostics);
    REQUIRE(docResult.ok());

    int droppedCount = 0;
    for (const auto &diagnostic : diagnostics.all())
    {
        if (diagnostic.code == DiagnosticCode::droppedData)
        {
            CHECK(Severity::error == diagnostic.severity);
            ++droppedCount;
        }
    }
    CHECK_EQUAL(2, droppedCount);

    const auto out = mxtest::roundTrip(in);
    REQUIRE(out.defaults.staffDistances.size() == 1);
    CHECK_DOUBLES_EQUAL(70.0, out.defaults.staffDistances.at(0), 0.0001);
}

// MusicXML tenths may be negative, so negative defaults layout distances are written as given and
// read back unchanged, with no diagnostic.
TEST(printLayoutRoundTrip, negativeDefaultsDistancesRoundTrip)
{
    auto in = makeScoreWithMeasures(1);
    in.defaults.staffDistances[0] = -10.0;
    in.defaults.staffDistances[1] = -20.0;
    in.defaults.systemLayout.systemDistance = -30.0;
    in.defaults.systemLayout.topSystemDistance = -40.0;

    Diagnostics diagnostics;
    REQUIRE(fromScore(in, diagnostics).ok());
    CHECK(diagnostics.all().empty());

    const auto out = mxtest::roundTrip(in);
    REQUIRE(out.defaults.staffDistances.size() == 2);
    CHECK_DOUBLES_EQUAL(-10.0, out.defaults.staffDistances.at(0), 0.0001);
    CHECK_DOUBLES_EQUAL(-20.0, out.defaults.staffDistances.at(1), 0.0001);
    REQUIRE(out.defaults.systemLayout.systemDistance.has_value());
    CHECK_DOUBLES_EQUAL(-30.0, *out.defaults.systemLayout.systemDistance, 0.0001);
    REQUIRE(out.defaults.systemLayout.topSystemDistance.has_value());
    CHECK_DOUBLES_EQUAL(-40.0, *out.defaults.systemLayout.topSystemDistance, 0.0001);
}

// A score whose <defaults> has a staff-layout without a number, one with number="1" and two with
// number="2".
const char *printLayoutDefaultsStaffLayoutXml()
{
    return R"(<?xml version="1.0" encoding="UTF-8"?>
<score-partwise version="4.0">
  <defaults>
    <staff-layout>
      <staff-distance>65</staff-distance>
    </staff-layout>
    <staff-layout number="1">
      <staff-distance>70</staff-distance>
    </staff-layout>
    <staff-layout number="2">
      <staff-distance>80</staff-distance>
    </staff-layout>
    <staff-layout number="2">
      <staff-distance>90</staff-distance>
    </staff-layout>
  </defaults>
  <part-list>
    <score-part id="P1">
      <part-name>Flute</part-name>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes>
        <divisions>1</divisions>
      </attributes>
      <note>
        <pitch>
          <step>C</step>
          <octave>5</octave>
        </pitch>
        <duration>4</duration>
        <voice>1</voice>
        <type>whole</type>
      </note>
    </measure>
  </part>
</score-partwise>
)";
}

// A defaults staff-layout without a number applies to staff 1, the same as one with number="1".
// When two give a distance for one staff, the last one is kept and the others are reported as
// dropped, the same as in a <print>.
TEST(printLayoutRoundTrip, defaultsStaffLayoutRead)
{
    std::istringstream stream{printLayoutDefaultsStaffLayoutXml()};
    auto document = MusicXml::fromStream(stream);
    REQUIRE(document.ok());

    Diagnostics diagnostics;
    const auto score = getScore(document.value(), diagnostics);
    REQUIRE(score.ok());

    const auto &staffDistances = score.value().defaults.staffDistances;
    REQUIRE(staffDistances.size() == 2);
    CHECK_DOUBLES_EQUAL(70.0, staffDistances.at(0), 0.0001);
    CHECK_DOUBLES_EQUAL(90.0, staffDistances.at(1), 0.0001);

    int droppedCount = 0;
    for (const auto &diagnostic : diagnostics.all())
    {
        if (diagnostic.code == DiagnosticCode::droppedData)
        {
            CHECK(Severity::error == diagnostic.severity);
            ++droppedCount;
        }
    }
    CHECK_EQUAL(2, droppedCount);
}

// NaN and infinity have no decimal spelling, so a layout distance that is not finite is written as
// 0 and reported as adjusted, in <defaults> and in a measure's <print> alike.
TEST(printLayoutRoundTrip, nonFiniteLayoutDistancesWrite)
{
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();

    auto in = makeScoreWithMeasures(2);
    in.defaults.staffDistances[0] = nan;
    in.defaults.pageLayout.size = SizeData{inf, 1700.0};
    in.systems.push_back(printLayoutSystem(0));
    auto sys = printLayoutSystem(1);
    sys.staffDistances["P1"][0] = -inf;
    sys.layout.systemDistance = nan;
    sys.layout.margins = LeftRight{inf, 0.0};
    in.systems.push_back(sys);
    auto page = printLayoutPage(1);
    page.layout.margins.odd = MarginsData{nan, 0.0, 0.0, 0.0};
    in.pages.push_back(page);

    Diagnostics diagnostics;
    auto docResult = fromScore(in, diagnostics);
    REQUIRE(docResult.ok());

    int adjustedCount = 0;
    for (const auto &diagnostic : diagnostics.all())
    {
        if (diagnostic.code == DiagnosticCode::valueAdjusted)
        {
            CHECK(Severity::warning == diagnostic.severity);
            ++adjustedCount;
        }
    }
    CHECK_EQUAL(6, adjustedCount);

    std::ostringstream xml;
    REQUIRE(std::move(docResult).value().writeToStream(xml).ok());
    CHECK(xml.str().find("nan<") == std::string::npos);
    CHECK(xml.str().find("inf<") == std::string::npos);

    const auto out = mxtest::roundTrip(in);
    CHECK_DOUBLES_EQUAL(0.0, out.defaults.staffDistances.at(0), 0.0001);
    REQUIRE(out.systems.size() == 2);
    CHECK_DOUBLES_EQUAL(0.0, out.systems.at(1).staffDistances.at("P1").at(0), 0.0001);
}

#endif
