// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/Diagnostics.h"
#include "mx/api/MusicXml.h"
#include "mxtest/api/RoundTrip.h"
#include "mxtest/api/TestHelpers.h"
#include "mxtest/api/WrittenXml.h"

using namespace std;
using namespace mx::api;

namespace
{
ScoreData makeMinimalScore()
{
    VoiceData voiceData;
    NoteData n;
    n.tickTimePosition = 0;
    n.pitchData.step = Step::c;
    n.pitchData.octave = 5;
    n.durationData.durationName = DurationName::quarter;
    n.durationData.durationTimeTicks = DEFAULT_TICKS_PER_QUARTER;
    voiceData.notes.push_back(n);
    StaffData staff{};
    staff.voices.emplace(0, voiceData);
    MeasureData m;
    m.staves.push_back(staff);

    PartData pd;
    pd.uniqueId = "P1";
    pd.name = "Flute";
    pd.displayName = "Flute";
    pd.measures.push_back(m);

    ScoreData s;
    // a scaling is required for the <defaults> element to be emitted
    s.defaults.scalingMillimeters = 7.0;
    s.defaults.scalingTenths = 40.0;
    s.parts.push_back(pd);
    return s;
}
} // namespace

TEST(defaultsFontsRoundTrip, wordAndMusicFont)
{
    auto in = makeMinimalScore();

    FontData wordFont{};
    wordFont.fontFamily = {"Times New Roman"};
    wordFont.sizeType = FontSizeType::point;
    wordFont.sizePoint = 10.5;
    wordFont.style = FontStyle::italic;
    wordFont.weight = FontWeight::bold;
    in.defaults.wordFont = wordFont;

    FontData musicFont{};
    musicFont.fontFamily = {"Maestro"};
    musicFont.sizeType = FontSizeType::point;
    musicFont.sizePoint = 20.0;
    in.defaults.musicFont = musicFont;

    const auto out = mxtest::roundTrip(in);

    REQUIRE(out.defaults.wordFont.has_value());
    CHECK(wordFont == out.defaults.wordFont.value());

    REQUIRE(out.defaults.musicFont.has_value());
    CHECK(musicFont == out.defaults.musicFont.value());
}

TEST(defaultsFontsRoundTrip, lyricFonts)
{
    auto in = makeMinimalScore();

    LyricFontData lf1{};
    lf1.number = "1";
    lf1.name = "verse";
    lf1.font.fontFamily = {"Arial"};
    lf1.font.sizeType = FontSizeType::point;
    lf1.font.sizePoint = 8.0;
    in.defaults.lyricFonts.push_back(lf1);

    LyricFontData lf2{};
    lf2.number = "2";
    lf2.font.fontFamily = {"Courier"};
    lf2.font.sizeType = FontSizeType::point;
    lf2.font.sizePoint = 9.0;
    in.defaults.lyricFonts.push_back(lf2);

    const auto out = mxtest::roundTrip(in);

    REQUIRE(out.defaults.lyricFonts.size() == 2);
    CHECK(lf1 == out.defaults.lyricFonts.at(0));
    CHECK(lf2 == out.defaults.lyricFonts.at(1));
}

TEST(defaultsAppearanceRoundTrip, otherAppearanceValue)
{
    // A number in <other-appearance> is read into value (#101).
    auto in = makeMinimalScore();

    AppearanceData oa{};
    oa.appearanceType = AppearanceType::OtherAppearance;
    oa.appearanceSubType = "misc-glyph-scale";
    oa.value = 1.25;
    in.defaults.appearance.push_back(oa);

    const auto out = mxtest::roundTrip(in);

    REQUIRE(out.defaults.appearance.size() == 1);
    CHECK(oa == out.defaults.appearance.front());
}

inline std::string appearanceTestXml(const std::string &appearance)
{
    return R"(<?xml version="1.0" encoding="UTF-8"?>
<score-partwise version="4.0">
  <defaults><appearance>)" +
           appearance + R"(</appearance></defaults>
  <part-list><score-part id="P1"><part-name>Flute</part-name></score-part></part-list>
  <part id="P1">
    <measure number="1">
      <attributes><divisions>1</divisions></attributes>
      <note><rest/><duration>4</duration><voice>1</voice><type>whole</type></note>
    </measure>
  </part>
</score-partwise>)";
}

TEST(defaultsAppearanceRoundTrip, otherAppearanceText)
{
    const auto score =
        mxtest::fromXml(appearanceTestXml(R"(<other-appearance type="empty-measure-rests">hide</other-appearance>)"));
    REQUIRE(score.defaults.appearance.size() == 1);
    const auto &appearance = score.defaults.appearance.front();
    CHECK(AppearanceType::OtherAppearance == appearance.appearanceType);
    CHECK_EQUAL("empty-measure-rests", appearance.appearanceSubType);
    REQUIRE(appearance.text.has_value());
    CHECK_EQUAL("hide", *appearance.text);

    const mxtest::WrittenXml written{mxtest::toXml(score)};
    CHECK(written.findWithText("other-appearance", {{"type", "empty-measure-rests"}}, "hide").has_value());

    const auto out = mxtest::roundTrip(score);
    CHECK(score.defaults.appearance == out.defaults.appearance);
}

TEST(defaultsAppearanceRoundTrip, emptyOtherAppearanceStaysEmpty)
{
    const auto score = mxtest::fromXml(appearanceTestXml(R"(<other-appearance type="x"></other-appearance>)"));
    REQUIRE(score.defaults.appearance.size() == 1);
    REQUIRE(score.defaults.appearance.front().text.has_value());
    CHECK(score.defaults.appearance.front().text->empty());

    const mxtest::WrittenXml written{mxtest::toXml(score)};
    CHECK_EQUAL(1, written.countEmpty("other-appearance", {{"type", "x"}}));
}

TEST(defaultsAppearanceRoundTrip, numbersDoNotHaveText)
{
    const auto score = mxtest::fromXml(appearanceTestXml(R"(<line-width type="beam">5</line-width>
      <note-size type="cue">75</note-size>
      <distance type="hyphen">60</distance>
      <other-appearance type="misc-glyph-scale">1.25</other-appearance>)"));
    REQUIRE(score.defaults.appearance.size() == 4);
    const std::vector<double> expected{5.0, 75.0, 60.0, 1.25};
    for (size_t i = 0; i < expected.size(); ++i)
    {
        CHECK_DOUBLES_EQUAL(expected.at(i), score.defaults.appearance.at(i).value, 0.00001);
        CHECK(!score.defaults.appearance.at(i).text.has_value());
    }

    const mxtest::WrittenXml written{mxtest::toXml(score)};
    CHECK(written.findWithText("line-width", {{"type", "beam"}}, "5").has_value());
    CHECK(written.findWithText("note-size", {{"type", "cue"}}, "75").has_value());
    CHECK(written.findWithText("distance", {{"type", "hyphen"}}, "60").has_value());
    CHECK(written.findWithText("other-appearance", {{"type", "misc-glyph-scale"}}, "1.25").has_value());
}

TEST(defaultsAppearanceRoundTrip, textOnANumericAppearanceIsReported)
{
    auto in = makeMinimalScore();
    AppearanceData lineWidth{};
    lineWidth.appearanceType = AppearanceType::LineWidth;
    lineWidth.appearanceSubType = "beam";
    lineWidth.value = 5.0;
    lineWidth.text = "thick";
    in.defaults.appearance.push_back(lineWidth);

    Diagnostics diagnostics;
    REQUIRE(fromScore(in, diagnostics).ok());
    REQUIRE(diagnostics.all().size() == 1);
    CHECK(DiagnosticCode::droppedData == diagnostics.all().front().code);

    const mxtest::WrittenXml written{mxtest::toXml(in)};
    CHECK(written.findWithText("line-width", {{"type", "beam"}}, "5").has_value());
}

TEST(defaultsAppearanceRoundTrip, otherAppearanceTextIsWrittenInPlaceOfValue)
{
    auto in = makeMinimalScore();
    AppearanceData oa{};
    oa.appearanceType = AppearanceType::OtherAppearance;
    oa.appearanceSubType = "x";
    oa.text = "hide";
    in.defaults.appearance.push_back(oa);

    Diagnostics withoutValue;
    REQUIRE(fromScore(in, withoutValue).ok());
    CHECK(withoutValue.all().empty());

    in.defaults.appearance.front().value = 5.0;
    Diagnostics withValue;
    REQUIRE(fromScore(in, withValue).ok());
    REQUIRE(withValue.all().size() == 1);
    CHECK(DiagnosticCode::droppedData == withValue.all().front().code);
    CHECK_EQUAL("the value of other-appearance \"x\" is not written; its text is written instead",
                withValue.all().front().message);

    const mxtest::WrittenXml written{mxtest::toXml(in)};
    CHECK(written.findWithText("other-appearance", {{"type", "x"}}, "hide").has_value());
}

TEST(defaultsAppearanceRoundTrip, readingOtherAppearanceTextIsNotReported)
{
    std::istringstream stream{appearanceTestXml(R"(<other-appearance type="x">hide</other-appearance>)")};
    const auto document = MusicXml::fromStream(stream);
    REQUIRE(document.ok());

    Diagnostics diagnostics;
    const auto score = getScore(document.value(), diagnostics);
    REQUIRE(score.ok());
    REQUIRE(score.value().defaults.appearance.size() == 1);
    CHECK(diagnostics.all().empty());
}

TEST(defaultsAppearanceRoundTrip, textIsPartOfEquality)
{
    AppearanceData a{};
    AppearanceData b{};
    CHECK(a == b);
    b.text = "hide";
    CHECK(a != b);
}

#endif
