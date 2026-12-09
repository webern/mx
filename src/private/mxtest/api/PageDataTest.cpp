// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "cpul/cpulTestHarness.h"
#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "mx/api/MusicXml.h"
#include "mx/api/ScoreData.h"
#include "mxtest/file/MxFileRepository.h"

#include <sstream>

using namespace std;
using namespace mx::api;

// Make sure the equality macros (i.e. operator==) works correctly with std::optional
TEST(EqualityOfOptional, PageData)
{
    PageData a;
    PageData b;
    a.pageNumber = "x";
    CHECK(a.pageNumber);
    CHECK(!b.pageNumber);
    CHECK(a != b);
    PageData c;
    c.pageNumber = "1";
    PageData d;
    d.pageNumber = "2";
    CHECK(c != d);
    d.pageNumber = "1";
    CHECK(c == d);
    d.pageNumber = "foo";
    CHECK(c != d);
    c.pageNumber = "bar";
    CHECK(c != d);
    d.pageNumber = "bar";
    CHECK(c == d);
}

T_END;

namespace pageDataTest
{
inline mx::api::ScoreData makeSomeBoringMusic(int inNumMeasures)
{
    const auto ticksPerQuarter = 1024;
    const auto whole = ticksPerQuarter * 4;
    PartData p;
    p.uniqueId = "BORING_MUSIC";
    for (int i = 0; i < inNumMeasures; ++i)
    {
        NoteData n;
        n.pitchData.step = static_cast<Step>(i % 7);
        const int accidentalSurprise = i % 3;
        if (accidentalSurprise == 1)
        {
            n.pitchData.accidental = Accidental::sharp;
        }
        else if (accidentalSurprise == 2)
        {
            n.pitchData.accidental = Accidental::flat;
        }
        n.durationData.durationName = DurationName::whole;
        n.durationData.durationTimeTicks = whole;
        n.userRequestedVoiceNumber = 1;
        VoiceData v;
        v.notes.emplace_back(n);
        StaffData s;
        if (i == 0)
        {
            ClefData cd;
            cd.setAlto();
            s.clefs.emplace_back(cd);
        }
        s.voices.emplace(0, v);
        MeasureData m;
        m.staves.emplace_back(s);
        p.measures.emplace_back(m);
    }
    ScoreData score;
    score.ticksPerQuarter = ticksPerQuarter;
    score.defaults.scalingMillimeters = 7.2319;
    score.defaults.scalingTenths = 40;
    score.parts.emplace_back(p);
    return score;
}
} // namespace pageDataTest

// Returns a system that begins at inFirstMeasureIndex.
inline SystemData pageDataTestSystem(MeasureIndex inFirstMeasureIndex)
{
    SystemData system;
    system.firstMeasureIndex = inFirstMeasureIndex;
    return system;
}

TEST(TestPageData, PageData)
{
    auto score1 = pageDataTest::makeSomeBoringMusic(33);
    score1.systems.push_back(pageDataTestSystem(0));
    score1.systems.push_back(pageDataTestSystem(1));
    auto sd = pageDataTestSystem(5);
    sd.layout.topSystemDistance = 1;
    sd.layout.margins = LeftRight{2, 3};
    sd.layout.systemDistance = 0;
    score1.systems.push_back(sd);
    sd = pageDataTestSystem(10);
    sd.layout.topSystemDistance = 4;
    sd.layout.margins = LeftRight{5, 6};
    score1.systems.push_back(sd);
    sd = pageDataTestSystem(20);
    sd.layout.margins = LeftRight{7, 8};
    sd.layout.systemDistance = 9;
    score1.systems.push_back(sd);
    sd = pageDataTestSystem(30);
    sd.layout.topSystemDistance = 10;
    sd.layout.margins = LeftRight{11, 12};
    sd.layout.systemDistance = 13;
    score1.systems.push_back(sd);
    PageData pd;
    pd.layout.size = SizeData{1501, 1500};
    pd.layout.margins.even = MarginsData{12.0, 0.0, 0.0, 0.0};
    pd.layout.margins.odd = MarginsData{12.0, 0.0, 0.0, 0.0};
    score1.pages.push_back(pd);
    pd = PageData{};
    pd.firstMeasureIndex = 10;
    pd.pageNumber = "2";
    score1.pages.push_back(pd);
    auto rId1 = fromScore(score1);
    REQUIRE(rId1.ok());
    std::stringstream xml1;
    std::move(rId1).value().writeToStream(xml1);
    std::istringstream xml1is{xml1.str()};
    auto rId2 = MusicXml::fromStream(xml1is);
    REQUIRE(rId2.ok());
    const auto rScore2 = getScore(std::move(rId2).value());
    REQUIRE(rScore2.ok());
    const auto score2 = rScore2.value();
    // The write side always emits version="4.0"; normalize so version fields
    // do not cause a false mismatch when the original score was built from scratch.
    score1.musicXmlVersion = score2.musicXmlVersion;
    score1.declaredMusicXmlVersion = score2.declaredMusicXmlVersion;
    CHECK(score1 == score2);
    auto rId3 = fromScore(score2);
    REQUIRE(rId3.ok());
    std::stringstream xml3;
    std::move(rId3).value().writeToStream(xml3);
    CHECK(xml1.str() == xml3.str());
}

TEST(LoadFinaleExport, PageData)
{
    const auto filepath = mxtest::MxFileRepository::getFullPath("systems-and-pages.xml");
    auto rId = MusicXml::fromFile(filepath);
    REQUIRE(rId.ok());
    const auto rScore = getScore(std::move(rId).value());
    REQUIRE(rScore.ok());
    const auto score = rScore.value();

    // The loaded file has page and system information as follows. A new page also begins a system.
    // measure number 1  index 0  : page : system
    // measure number 3  index 2  :      : system
    // measure number 5  index 4  : page : system
    // measure number 9  index 8  :      : system
    // measure number 13 index 12 : page : system
    // measure number 22 index 21 : page : system
    // measure number 31 index 30 :      : system
    REQUIRE(score.systems.size() == 7);
    const std::vector<MeasureIndex> systemStarts{0, 2, 4, 8, 12, 21, 30};
    for (size_t i = 0; i < systemStarts.size(); ++i)
    {
        CHECK_EQUAL(systemStarts[i], score.systems[i].firstMeasureIndex);
        CHECK(score.systems[i].staffDistances.empty());
        CHECK(!score.systems[i].keepTogether);
    }
    REQUIRE(score.pages.size() == 4);
    const std::vector<MeasureIndex> pageStarts{0, 4, 12, 21};
    for (size_t i = 0; i < pageStarts.size(); ++i)
    {
        CHECK_EQUAL(pageStarts[i], score.pages[i].firstMeasureIndex);
    }

    // Measure 1 (measure index 0)
    // <print page-number="1">
    //   <page-layout>
    //     <page-height>1545</page-height>
    //     <page-width>1194</page-width>
    //   </page-layout>
    //   <system-layout>
    //     <system-margins>
    //       <left-margin>70</left-margin>
    //       <right-margin>0</right-margin>
    //     </system-margins>
    //     <top-system-distance>211</top-system-distance>
    //   </system-layout>
    //   <measure-numbering>system</measure-numbering>
    // </print>
    const auto &pageM0 = score.pages.at(0);
    const auto &systemM0 = score.systems.at(0);
    CHECK(pageM0.layout.isUsed());
    CHECK_DOUBLES_EQUAL(1545.0, pageM0.layout.size.value().height, MX_API_EQUALITY_EPSILON);
    CHECK_DOUBLES_EQUAL(1194.0, pageM0.layout.size.value().width, MX_API_EQUALITY_EPSILON);
    CHECK(!pageM0.layout.margins.isUsed());
    CHECK(pageM0.pageNumber);
    CHECK("1" == *pageM0.pageNumber);
    CHECK(systemM0.layout.margins);
    CHECK_DOUBLES_EQUAL(0.0, systemM0.layout.margins.value().right, MX_API_EQUALITY_EPSILON);
    CHECK_DOUBLES_EQUAL(70.0, systemM0.layout.margins.value().left, MX_API_EQUALITY_EPSILON);
    CHECK(!systemM0.layout.systemDistance);
    CHECK(systemM0.layout.topSystemDistance);
    CHECK_DOUBLES_EQUAL(211.0, systemM0.layout.topSystemDistance.value(), MX_API_EQUALITY_EPSILON);

    // Measure 3 (measure index 2)
    // <print new-system="yes">
    //   <system-layout>
    //     <system-distance>114</system-distance>
    //   </system-layout>
    // </print>
    const auto &systemM2 = score.systems.at(1);
    CHECK(!systemM2.layout.margins);
    CHECK(systemM2.layout.systemDistance);
    CHECK_DOUBLES_EQUAL(114.0, systemM2.layout.systemDistance.value(), MX_API_EQUALITY_EPSILON);
    CHECK(!systemM2.layout.topSystemDistance);

    // Measure 5 (measure index 4)
    // <print new-page="yes" page-number="2"/>
    const auto &pageM4 = score.pages.at(1);
    CHECK(!score.systems.at(2).layout.isUsed());
    CHECK(!pageM4.layout.isUsed());
    CHECK(pageM4.pageNumber);
    CHECK("2" == *pageM4.pageNumber);

    // Measure 9 (measure index 8)
    // <print new-system="yes">
    //   <system-layout>
    //     <system-distance>114</system-distance>
    //   </system-layout>
    // </print>
    const auto &systemM8 = score.systems.at(3);
    CHECK(!systemM8.layout.margins);
    CHECK(systemM8.layout.systemDistance);
    CHECK_DOUBLES_EQUAL(114.0, systemM8.layout.systemDistance.value(), MX_API_EQUALITY_EPSILON);
    CHECK(!systemM8.layout.topSystemDistance);

    // Measure 13 (measure index 12)
    // <print new-page="yes" page-number="3">
    //   <page-layout>
    //     <page-height>1599</page-height>
    //     <page-width>1203</page-width>
    //   </page-layout>
    // </print>
    const auto &pageM12 = score.pages.at(2);
    CHECK(pageM12.layout.isUsed());
    CHECK_DOUBLES_EQUAL(1599.0, pageM12.layout.size.value().height, MX_API_EQUALITY_EPSILON);
    CHECK_DOUBLES_EQUAL(1203.0, pageM12.layout.size.value().width, MX_API_EQUALITY_EPSILON);
    CHECK(!pageM12.layout.margins.isUsed());
    CHECK(pageM12.pageNumber);
    CHECK("3" == *pageM12.pageNumber);

    // Measure 22 (measure index 21)
    // <print new-page="yes" page-number="4">
    //   <page-layout>
    //     <page-height>1775</page-height>
    //     <page-width>1776</page-width>
    //   </page-layout>
    // </print>
    const auto &pageM21 = score.pages.at(3);
    CHECK(pageM21.layout.isUsed());
    CHECK_DOUBLES_EQUAL(1775.0, pageM21.layout.size.value().height, MX_API_EQUALITY_EPSILON);
    CHECK_DOUBLES_EQUAL(1776.0, pageM21.layout.size.value().width, MX_API_EQUALITY_EPSILON);
    CHECK(!pageM21.layout.margins.isUsed());
    CHECK(pageM21.pageNumber);
    CHECK("4" == *pageM21.pageNumber);

    // Measure 31 (measure index 30)
    const auto &systemM30 = score.systems.at(6);
    CHECK(systemM30.layout.systemDistance);
    CHECK_DOUBLES_EQUAL(114.0, systemM30.layout.systemDistance.value(), MX_API_EQUALITY_EPSILON);
}

#endif
