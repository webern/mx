// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mxtest/api/TestHelpers.h"
#include "mxtest/api/WrittenXml.h"

#include <string>

using namespace mx::api;

namespace mxtest::api::measure_style_test
{
// One part of measureCount 4/4 measures and staffCount staves, each staff holding four quarter
// notes per measure, at 4 ticks per quarter.
ScoreData makeMeasureStyleScore(int measureCount, int staffCount)
{
    ScoreData score;
    score.ticksPerQuarter = 4;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.uniqueId = "P1";
    for (int m = 0; m < measureCount; ++m)
    {
        auto &measure = part.measures.emplace_back();
        measure.timeSignature = TimeChoice{TimeSignatureData{"4", "4"}};
        measure.timeSignature.isImplicit = m > 0;
        for (int s = 0; s < staffCount; ++s)
        {
            auto &staff = measure.staves.emplace_back();
            if (m == 0)
            {
                ClefData clef;
                clef.setTreble();
                staff.clefs.push_back(clef);
            }
            auto &voice = staff.voices[0];
            for (int tick : {0, 4, 8, 12})
            {
                NoteData note;
                note.pitchData.step = Step::c;
                note.pitchData.octave = 5;
                note.durationData.durationName = DurationName::quarter;
                note.durationData.durationTimeTicks = 4;
                note.tickTimePosition = tick;
                voice.notes.push_back(note);
            }
        }
    }
    return score;
}

StaffData &measureStyleStaff(ScoreData &score, int measureIndex, int staffIndex)
{
    return score.parts.front()
        .measures.at(static_cast<size_t>(measureIndex))
        .staves.at(static_cast<size_t>(staffIndex));
}

const StaffData &measureStyleStaff(const ScoreData &score, int measureIndex, int staffIndex)
{
    return score.parts.front()
        .measures.at(static_cast<size_t>(measureIndex))
        .staves.at(static_cast<size_t>(staffIndex));
}

SlashNotationChoice makeSlashEntry(SlashNotationChoice entry, int tick, std::optional<int> stopTick)
{
    entry.tickTimePosition = tick;
    entry.stopTickTimePosition = stopTick;
    return entry;
}

int countMeasureStyleText(const std::string &haystack, const std::string &needle)
{
    int count = 0;
    for (auto pos = haystack.find(needle); pos != std::string::npos; pos = haystack.find(needle, pos + 1))
    {
        ++count;
    }
    return count;
}

int countMeasureStyleDiagnostics(const Diagnostics &diagnostics, DiagnosticCode code)
{
    int count = 0;
    for (const auto &diagnostic : diagnostics.all())
    {
        if (diagnostic.code == code)
        {
            ++count;
        }
    }
    return count;
}

// A two-staff part with one measure per entry of measureStyles; each entry is the XML placed in
// the measure's <attributes>, after the clefs of the first measure.
std::string makeMeasureStyleXml(const std::vector<std::string> &measureStyles)
{
    std::string xml = R"(<?xml version="1.0" encoding="UTF-8"?>
<score-partwise version="4.0">
  <part-list><score-part id="P1"><part-name>Music</part-name></score-part></part-list>
  <part id="P1">)";
    for (size_t m = 0; m < measureStyles.size(); ++m)
    {
        xml += "<measure number=\"" + std::to_string(m + 1) + "\"><attributes>";
        if (m == 0)
        {
            xml += "<divisions>1</divisions><time><beats>4</beats><beat-type>4</beat-type></time><staves>2</staves>"
                   "<clef number=\"1\"><sign>G</sign><line>2</line></clef>"
                   "<clef number=\"2\"><sign>F</sign><line>4</line></clef>";
        }
        xml += measureStyles[m];
        xml += "</attributes>"
               "<note><pitch><step>C</step><octave>5</octave></pitch><duration>4</duration><voice>1</voice>"
               "<type>whole</type><staff>1</staff></note>"
               "<backup><duration>4</duration></backup>"
               "<note><pitch><step>C</step><octave>3</octave></pitch><duration>4</duration><voice>2</voice>"
               "<type>whole</type><staff>2</staff></note>"
               "</measure>";
    }
    xml += "</part></score-partwise>";
    return xml;
}

// A bold italic 12-point font in one family, the kind a notation program would set on a measure style.
FontData makeMeasureStyleFont(const std::string &family)
{
    FontData font;
    font.fontFamily = {family};
    font.sizeType = FontSizeType::point;
    font.sizePoint = 12.0;
    font.weight = FontWeight::bold;
    font.style = FontStyle::italic;
    return font;
}

ColorData makeMeasureStyleColor(uint8_t red, uint8_t green, uint8_t blue)
{
    ColorData color;
    color.red = red;
    color.green = green;
    color.blue = blue;
    return color;
}
} // namespace mxtest::api::measure_style_test

TEST(measureRepeatRunWritesOneStartAndOneStop, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(4, 1);
    measureStyleStaff(score, 1, 0).measureRepeat = MeasureRepeatData{};
    measureStyleStaff(score, 2, 0).measureRepeat = MeasureRepeatData{};

    const auto xml = mxtest::toXml(score);
    CHECK_EQUAL(1, countMeasureStyleText(xml, "<measure-repeat type=\"start\">1</measure-repeat>"));
    CHECK_EQUAL(1, mxtest::WrittenXml{xml}.countEmpty("measure-repeat", {{"type", "stop"}}));
    CHECK(xml.find("<measure-style number") == std::string::npos);

    const auto out = mxtest::fromXml(xml);
    CHECK(!measureStyleStaff(out, 0, 0).measureRepeat.has_value());
    CHECK(measureStyleStaff(out, 1, 0).measureRepeat == MeasureRepeatData{});
    CHECK(measureStyleStaff(out, 2, 0).measureRepeat == MeasureRepeatData{});
    CHECK(!measureStyleStaff(out, 3, 0).measureRepeat.has_value());
}

T_END;

TEST(measureRepeatOpenThroughTheEndOfThePart, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(3, 1);
    MeasureRepeatData twoBar;
    twoBar.measures = 2;
    twoBar.slashes = 2;
    measureStyleStaff(score, 1, 0).measureRepeat = twoBar;
    measureStyleStaff(score, 2, 0).measureRepeat = twoBar;

    const auto xml = mxtest::toXml(score);
    CHECK_EQUAL(1, countMeasureStyleText(xml, "<measure-repeat type=\"start\" slashes=\"2\">2</measure-repeat>"));
    CHECK_EQUAL(0, countMeasureStyleText(xml, "type=\"stop\""));

    const auto out = mxtest::fromXml(xml);
    CHECK(!measureStyleStaff(out, 0, 0).measureRepeat.has_value());
    CHECK(measureStyleStaff(out, 1, 0).measureRepeat == twoBar);
    CHECK(measureStyleStaff(out, 2, 0).measureRepeat == twoBar);
}

T_END;

TEST(differentMeasureRepeatsStopAndStartAtTheBarline, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(2, 1);
    MeasureRepeatData twoBar;
    twoBar.measures = 2;
    measureStyleStaff(score, 0, 0).measureRepeat = MeasureRepeatData{};
    measureStyleStaff(score, 1, 0).measureRepeat = twoBar;

    const auto xml = mxtest::toXml(score);
    const mxtest::WrittenXml written{xml};
    const auto stop = written.findEmpty("measure-repeat", {{"type", "stop"}});
    const auto start = written.findWithText("measure-repeat", {{"type", "start"}}, "2");
    REQUIRE(stop.has_value());
    REQUIRE(start.has_value());
    CHECK(*stop < *start);

    const auto out = mxtest::fromXml(xml);
    CHECK(measureStyleStaff(out, 0, 0).measureRepeat == MeasureRepeatData{});
    CHECK(measureStyleStaff(out, 1, 0).measureRepeat == twoBar);
}

T_END;

TEST(slashNotationStopsAndStartsMidMeasure, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(3, 1);
    SlashData stemless;
    stemless.useStems = Bool::no;
    SlashData stemmed;
    stemmed.useStems = Bool::yes;
    auto &first = measureStyleStaff(score, 0, 0).slashNotation;
    first.push_back(makeSlashEntry(SlashNotationChoice{stemless}, 4, 8));
    first.push_back(makeSlashEntry(SlashNotationChoice{stemmed}, 8, std::nullopt));
    measureStyleStaff(score, 1, 0).slashNotation.push_back(makeSlashEntry(SlashNotationChoice{stemmed}, 0, 12));

    const auto xml = mxtest::toXml(score);
    const mxtest::WrittenXml written{xml};
    CHECK_EQUAL(1, written.countEmpty("slash", {{"type", "start"}, {"use-stems", "no"}}));
    CHECK_EQUAL(1, written.countEmpty("slash", {{"type", "start"}, {"use-stems", "yes"}}));
    CHECK_EQUAL(2, written.countEmpty("slash", {{"type", "stop"}}));

    const auto out = mxtest::fromXml(xml);
    CHECK(measureStyleStaff(out, 0, 0).slashNotation == measureStyleStaff(score, 0, 0).slashNotation);
    CHECK(measureStyleStaff(out, 1, 0).slashNotation == measureStyleStaff(score, 1, 0).slashNotation);
    CHECK(measureStyleStaff(out, 2, 0).slashNotation.empty());
}

T_END;

TEST(slashNotationRunningToTheBarlineStopsAtTheNextMeasure, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(2, 1);
    measureStyleStaff(score, 0, 0).slashNotation.push_back(makeSlashEntry(SlashNotationChoice{}, 8, std::nullopt));

    const auto xml = mxtest::toXml(score);
    const mxtest::WrittenXml written{xml};
    const auto secondMeasure = written.find("measure", {{"number", "2"}});
    const auto stop = written.findEmpty("slash", {{"type", "stop"}});
    REQUIRE(secondMeasure.has_value());
    REQUIRE(stop.has_value());
    CHECK(*secondMeasure < *stop);

    const auto out = mxtest::fromXml(xml);
    CHECK(measureStyleStaff(out, 0, 0).slashNotation == measureStyleStaff(score, 0, 0).slashNotation);
    CHECK(measureStyleStaff(out, 1, 0).slashNotation.empty());
}

T_END;

TEST(beatRepeatsTwiceInOneMeasure, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(1, 1);
    auto &entries = measureStyleStaff(score, 0, 0).slashNotation;
    entries.push_back(makeSlashEntry(SlashNotationChoice{BeatRepeatData{}}, 4, 8));
    entries.push_back(makeSlashEntry(SlashNotationChoice{BeatRepeatData{}}, 12, std::nullopt));

    const auto xml = mxtest::toXml(score);
    const mxtest::WrittenXml written{xml};
    CHECK_EQUAL(2, written.countEmpty("beat-repeat", {{"type", "start"}}));
    CHECK_EQUAL(1, written.countEmpty("beat-repeat", {{"type", "stop"}}));

    const auto out = mxtest::fromXml(xml);
    const auto &outEntries = measureStyleStaff(out, 0, 0).slashNotation;
    CHECK(outEntries == entries);
    REQUIRE(outEntries.size() == 2);
    CHECK(outEntries.front().isBeatRepeat());
}

T_END;

TEST(beatRepeatBeatAndExceptedVoice, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(1, 1);
    auto &staff = measureStyleStaff(score, 0, 0);
    staff.voices[1] = staff.voices[0];
    BeatRepeatData data;
    data.slashes = 2;
    SlashNotationChoice entry{data};
    entry.beatDurationName = DurationName::quarter;
    entry.beatDots = 1;
    entry.useDots = Bool::yes;
    entry.exceptVoices = {1};
    staff.slashNotation.push_back(entry);

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<beat-repeat type=\"start\" slashes=\"2\" use-dots=\"yes\">") != std::string::npos);
    CHECK(xml.find("<slash-type>quarter</slash-type>") != std::string::npos);
    CHECK(mxtest::WrittenXml{xml}.countEmpty("slash-dot") == 1);
    CHECK(xml.find("<except-voice>2</except-voice>") != std::string::npos);

    const auto out = mxtest::fromXml(xml);
    CHECK(measureStyleStaff(out, 0, 0).slashNotation == staff.slashNotation);
}

T_END;

TEST(exceptedVoiceUsesTheVoiceLabel, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(1, 1);
    auto &staff = measureStyleStaff(score, 0, 0);
    staff.voices[1] = staff.voices[0];
    staff.voices[1].label = "Drums";
    SlashNotationChoice entry;
    entry.exceptVoices = {1};
    staff.slashNotation.push_back(entry);

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<except-voice>Drums</except-voice>") != std::string::npos);

    const auto out = mxtest::fromXml(xml);
    CHECK(measureStyleStaff(out, 0, 0).slashNotation == staff.slashNotation);
}

T_END;

TEST(stavesWithDifferentStylesAreNumbered, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(2, 2);
    measureStyleStaff(score, 1, 1).measureRepeat = MeasureRepeatData{};

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<measure-style number=\"2\">") != std::string::npos);
    CHECK(xml.find("<measure-style number=\"1\">") == std::string::npos);

    const auto out = mxtest::fromXml(xml);
    CHECK(!measureStyleStaff(out, 1, 0).measureRepeat.has_value());
    CHECK(measureStyleStaff(out, 1, 1).measureRepeat == MeasureRepeatData{});
}

T_END;

TEST(identicalStylesOnEveryStaffAreWrittenOnce, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(2, 2);
    measureStyleStaff(score, 1, 0).measureRepeat = MeasureRepeatData{};
    measureStyleStaff(score, 1, 1).measureRepeat = MeasureRepeatData{};
    measureStyleStaff(score, 1, 0).slashNotation.push_back(makeSlashEntry(SlashNotationChoice{}, 8, std::nullopt));
    measureStyleStaff(score, 1, 1).slashNotation.push_back(makeSlashEntry(SlashNotationChoice{}, 8, std::nullopt));

    const auto xml = mxtest::toXml(score);
    CHECK_EQUAL(1, countMeasureStyleText(xml, "<measure-repeat type=\"start\">"));
    CHECK_EQUAL(1, mxtest::WrittenXml{xml}.countEmpty("slash", {{"type", "start"}}));
    CHECK(xml.find("<measure-style number=") == std::string::npos);

    const auto out = mxtest::fromXml(xml);
    for (int s = 0; s < 2; ++s)
    {
        CHECK(measureStyleStaff(out, 1, s).measureRepeat == MeasureRepeatData{});
        CHECK(measureStyleStaff(out, 1, s).slashNotation == measureStyleStaff(score, 1, s).slashNotation);
    }
}

T_END;

TEST(numberlessStyleIsReadOntoEveryStaff, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    const auto xml = makeMeasureStyleXml({"<measure-style><slash type=\"start\" use-stems=\"yes\" /></measure-style>",
                                          "", "<measure-style><slash type=\"stop\" /></measure-style>"});
    const auto out = mxtest::fromXml(xml);
    REQUIRE(out.parts.size() == 1);
    REQUIRE(out.parts.front().measures.size() == 3);
    for (int s = 0; s < 2; ++s)
    {
        for (int m = 0; m < 2; ++m)
        {
            const auto &entries = measureStyleStaff(out, m, s).slashNotation;
            REQUIRE(entries.size() == 1);
            CHECK_EQUAL(0, entries.front().tickTimePosition);
            CHECK(!entries.front().stopTickTimePosition.has_value());
            CHECK(entries.front().slash().useStems == Bool::yes);
        }
        CHECK(measureStyleStaff(out, 2, s).slashNotation.empty());
    }
}

T_END;

TEST(numberedStyleIsReadOntoItsStaff, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    const auto xml = makeMeasureStyleXml(
        {"<measure-style number=\"2\"><measure-repeat type=\"start\">1</measure-repeat></measure-style>",
         "<measure-style number=\"2\"><measure-repeat type=\"stop\" /></measure-style>"});
    const auto out = mxtest::fromXml(xml);
    REQUIRE(out.parts.front().measures.size() == 2);
    CHECK(!measureStyleStaff(out, 0, 0).measureRepeat.has_value());
    CHECK(measureStyleStaff(out, 0, 1).measureRepeat == MeasureRepeatData{});
    CHECK(!measureStyleStaff(out, 1, 1).measureRepeat.has_value());
}

T_END;

TEST(outOfRangeStaffNumberIsDropped, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    const auto xml =
        makeMeasureStyleXml({"<measure-style number=\"5\"><measure-repeat type=\"start\">1</measure-repeat>"
                             "</measure-style>"});
    std::istringstream iss{xml};
    auto docResult = MusicXml::fromStream(iss);
    REQUIRE(docResult.ok());
    Diagnostics diagnostics;
    const auto scoreResult = getScore(std::move(docResult).value(), diagnostics);
    REQUIRE(scoreResult.ok());
    const auto &out = scoreResult.value();
    CHECK(!measureStyleStaff(out, 0, 0).measureRepeat.has_value());
    CHECK(!measureStyleStaff(out, 0, 1).measureRepeat.has_value());
    CHECK_EQUAL(1, countMeasureStyleDiagnostics(diagnostics, DiagnosticCode::droppedData));
}

T_END;

TEST(multiMeasureRestStaffIndexRoundTrip, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(1, 2);
    auto &measure = score.parts.front().measures.front();
    MultiMeasureRestData rest{3};
    rest.staffIndex = 1;
    measure.multiMeasureRest = rest;

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<measure-style number=\"2\">") != std::string::npos);

    const auto out = mxtest::fromXml(xml);
    const auto &outRest = out.parts.front().measures.front().multiMeasureRest;
    REQUIRE(outRest.has_value());
    CHECK_EQUAL(3, outRest->measures);
    REQUIRE(outRest->staffIndex.has_value());
    CHECK_EQUAL(1, *outRest->staffIndex);
}

T_END;

TEST(secondMultipleRestForAnotherStaffIsReported, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    const auto xml =
        makeMeasureStyleXml({"<measure-style number=\"1\"><multiple-rest>3</multiple-rest></measure-style>"
                             "<measure-style number=\"2\"><multiple-rest>3</multiple-rest></measure-style>"});
    std::istringstream iss{xml};
    auto docResult = MusicXml::fromStream(iss);
    REQUIRE(docResult.ok());
    Diagnostics diagnostics;
    const auto scoreResult = getScore(std::move(docResult).value(), diagnostics);
    REQUIRE(scoreResult.ok());
    const auto &rest = scoreResult.value().parts.front().measures.front().multiMeasureRest;
    REQUIRE(rest.has_value());
    CHECK_EQUAL(3, rest->measures);
    REQUIRE(rest->staffIndex.has_value());
    CHECK_EQUAL(1, *rest->staffIndex);
    CHECK_EQUAL(1, countMeasureStyleDiagnostics(diagnostics, DiagnosticCode::droppedData));
}

T_END;

TEST(invalidMeasureRepeatValuesAreWrittenAsOne, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(1, 1);
    MeasureRepeatData data;
    data.measures = 0;
    data.slashes = -3;
    measureStyleStaff(score, 0, 0).measureRepeat = data;

    Diagnostics diagnostics;
    auto docResult = fromScore(score, diagnostics);
    REQUIRE(docResult.ok());
    std::stringstream ss;
    REQUIRE(std::move(docResult).value().writeToStream(ss).ok());
    CHECK(ss.str().find("<measure-repeat type=\"start\" slashes=\"1\">1</measure-repeat>") != std::string::npos);
    CHECK_EQUAL(2, countMeasureStyleDiagnostics(diagnostics, DiagnosticCode::valueAdjusted));
}

T_END;

TEST(slashNotationChoiceAccessors, MeasureStyle)
{
    SlashNotationChoice choice;
    CHECK(choice.isSlash());
    CHECK(choice.kind() == SlashNotationChoice::Kind::slash);
    CHECK(!choice.beatRepeat().slashes.has_value());

    BeatRepeatData data;
    data.slashes = 3;
    choice = SlashNotationChoice{data};
    CHECK(choice.isBeatRepeat());
    CHECK(choice.beatRepeat().slashes == std::optional<int>{3});
    CHECK(choice.slash().useStems == Bool::unspecified);
    CHECK(choice != SlashNotationChoice{});
}

T_END;

TEST(measureRepeatFontAndColorRoundTrip, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(4, 1);
    MeasureRepeatData repeat;
    repeat.fontData = makeMeasureStyleFont("Bravura");
    repeat.color = makeMeasureStyleColor(255, 0, 0);
    measureStyleStaff(score, 1, 0).measureRepeat = repeat;
    measureStyleStaff(score, 2, 0).measureRepeat = repeat;

    const auto xml = mxtest::toXml(score);
    CHECK_EQUAL(1, countMeasureStyleText(xml, "font-family=\"Bravura\""));
    CHECK_EQUAL(1, countMeasureStyleText(xml, "color=\"#FF0000\""));

    const auto out = mxtest::fromXml(xml);
    CHECK(!measureStyleStaff(out, 0, 0).measureRepeat.has_value());
    CHECK(measureStyleStaff(out, 1, 0).measureRepeat == repeat);
    CHECK(measureStyleStaff(out, 2, 0).measureRepeat == repeat);
    CHECK(!measureStyleStaff(out, 3, 0).measureRepeat.has_value());
}

T_END;

TEST(measureRepeatColorChangeStartsANewRun, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(2, 1);
    MeasureRepeatData red;
    red.color = makeMeasureStyleColor(255, 0, 0);
    MeasureRepeatData blue;
    blue.color = makeMeasureStyleColor(0, 0, 255);
    measureStyleStaff(score, 0, 0).measureRepeat = red;
    measureStyleStaff(score, 1, 0).measureRepeat = blue;

    const auto xml = mxtest::toXml(score);
    CHECK_EQUAL(2, countMeasureStyleText(xml, "<measure-repeat type=\"start\">"));
    CHECK_EQUAL(1, countMeasureStyleText(xml, "<measure-repeat type=\"stop\""));

    const auto out = mxtest::fromXml(xml);
    CHECK(measureStyleStaff(out, 0, 0).measureRepeat == red);
    CHECK(measureStyleStaff(out, 1, 0).measureRepeat == blue);
}

T_END;

TEST(slashNotationFontAndColorOnEveryStaffAreWrittenOnce, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(2, 2);
    SlashNotationChoice entry{BeatRepeatData{}};
    entry.tickTimePosition = 4;
    entry.fontData = makeMeasureStyleFont("Petaluma");
    entry.color = makeMeasureStyleColor(0, 128, 0);
    entry.color->isAlphaSpecified = true;
    entry.color->alpha = 128;
    for (int s = 0; s < 2; ++s)
    {
        measureStyleStaff(score, 0, s).slashNotation = {entry};
    }

    const auto xml = mxtest::toXml(score);
    CHECK_EQUAL(1, countMeasureStyleText(xml, "font-family=\"Petaluma\""));
    CHECK_EQUAL(1, countMeasureStyleText(xml, "color=\"#80008000\""));
    CHECK(xml.find("<measure-style number") == std::string::npos);

    const auto out = mxtest::fromXml(xml);
    for (int s = 0; s < 2; ++s)
    {
        CHECK(measureStyleStaff(out, 0, s).slashNotation == measureStyleStaff(score, 0, s).slashNotation);
        CHECK(measureStyleStaff(out, 1, s).slashNotation.empty());
    }
}

T_END;

TEST(slashNotationStavesWithDifferentColorsAreNumbered, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(1, 2);
    SlashNotationChoice entry;
    measureStyleStaff(score, 0, 0).slashNotation = {entry};
    entry.color = makeMeasureStyleColor(0, 0, 255);
    measureStyleStaff(score, 0, 1).slashNotation = {entry};

    const auto xml = mxtest::toXml(score);
    CHECK_EQUAL(1, countMeasureStyleText(xml, "<measure-style number=\"1\">"));
    CHECK_EQUAL(1, countMeasureStyleText(xml, "<measure-style number=\"2\" color=\"#0000FF\">"));

    const auto out = mxtest::fromXml(xml);
    CHECK(measureStyleStaff(out, 0, 0).slashNotation == measureStyleStaff(score, 0, 0).slashNotation);
    CHECK(measureStyleStaff(out, 0, 1).slashNotation == measureStyleStaff(score, 0, 1).slashNotation);
}

T_END;

TEST(multiMeasureRestFontAndColorRoundTrip, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(1, 1);
    auto &measure = score.parts.front().measures.front();
    MultiMeasureRestData rest{4};
    rest.fontData = makeMeasureStyleFont("Times New Roman");
    rest.color = makeMeasureStyleColor(16, 32, 48);
    measure.multiMeasureRest = rest;

    const auto xml = mxtest::toXml(score);
    CHECK_EQUAL(1, countMeasureStyleText(xml, "font-family=\"Times New Roman\""));
    CHECK_EQUAL(1, countMeasureStyleText(xml, "color=\"#102030\""));

    const auto out = mxtest::fromXml(xml);
    const auto &outRest = out.parts.front().measures.front().multiMeasureRest;
    REQUIRE(outRest.has_value());
    CHECK_EQUAL(4, outRest->measures);
    CHECK(outRest->fontData == rest.fontData);
    CHECK(outRest->color == rest.color);
}

T_END;

TEST(multiMeasureRestFormattingIsReadFromXml, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    const auto xml = makeMeasureStyleXml({"<measure-style number=\"1\" font-family=\"x\" font-style=\"normal\" "
                                          "font-size=\"1\" font-weight=\"normal\" color=\"#FF000000\">"
                                          "<multiple-rest>1</multiple-rest></measure-style>"});
    const auto out = mxtest::fromXml(xml);
    const auto &rest = out.parts.front().measures.front().multiMeasureRest;
    REQUIRE(rest.has_value());
    CHECK_EQUAL(1, rest->measures);
    REQUIRE(rest->staffIndex.has_value());
    CHECK_EQUAL(0, *rest->staffIndex);
    CHECK(rest->fontData.fontFamily == std::vector<std::string>{"x"});
    CHECK(rest->fontData.style == FontStyle::normal);
    CHECK(rest->fontData.weight == FontWeight::normal);
    CHECK(rest->fontData.sizeType == FontSizeType::point);
    CHECK_DOUBLES_EQUAL(1.0, rest->fontData.sizePoint, 0.0001);
    REQUIRE(rest->color.has_value());
    CHECK(rest->color->isAlphaSpecified);
    CHECK_EQUAL(255, static_cast<int>(rest->color->alpha));
    CHECK_EQUAL(0, static_cast<int>(rest->color->red));

    const auto rewritten = mxtest::toXml(out);
    CHECK_EQUAL(1, countMeasureStyleText(rewritten, "color=\"#FF000000\""));
}

T_END;

TEST(multiMeasureRestBelowOneIsWrittenAsOne, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(1, 1);
    MultiMeasureRestData rest{0};
    rest.color = makeMeasureStyleColor(16, 32, 48);
    score.parts.front().measures.front().multiMeasureRest = rest;

    Diagnostics diagnostics;
    auto docResult = fromScore(score, diagnostics);
    REQUIRE(docResult.ok());
    std::stringstream ss;
    REQUIRE(std::move(docResult).value().writeToStream(ss).ok());
    CHECK_EQUAL(1, countMeasureStyleText(ss.str(), "<measure-style color=\"#102030\">"));
    CHECK_EQUAL(1, countMeasureStyleText(ss.str(), "<multiple-rest>1</multiple-rest>"));
    CHECK_EQUAL(1, countMeasureStyleDiagnostics(diagnostics, DiagnosticCode::valueAdjusted));
}

T_END;

TEST(multiMeasureRestNegativeStaffIndexIsWrittenForEveryStaff, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(1, 2);
    MultiMeasureRestData rest{2};
    rest.staffIndex = -1;
    score.parts.front().measures.front().multiMeasureRest = rest;

    Diagnostics diagnostics;
    auto docResult = fromScore(score, diagnostics);
    REQUIRE(docResult.ok());
    std::stringstream ss;
    REQUIRE(std::move(docResult).value().writeToStream(ss).ok());
    CHECK_EQUAL(1, countMeasureStyleText(ss.str(), "<measure-style>"));
    CHECK_EQUAL(1, countMeasureStyleDiagnostics(diagnostics, DiagnosticCode::valueAdjusted));

    const auto out = mxtest::fromXml(ss.str());
    const auto &outRest = out.parts.front().measures.front().multiMeasureRest;
    REQUIRE(outRest.has_value());
    CHECK(!outRest->staffIndex.has_value());
}

T_END;

TEST(multiMeasureRestStaffIndexPastTheLastStaffIsWrittenForEveryStaff, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(1, 1);
    MultiMeasureRestData rest{2};
    rest.staffIndex = 5;
    score.parts.front().measures.front().multiMeasureRest = rest;

    Diagnostics diagnostics;
    auto docResult = fromScore(score, diagnostics);
    REQUIRE(docResult.ok());
    std::stringstream ss;
    REQUIRE(std::move(docResult).value().writeToStream(ss).ok());
    CHECK_EQUAL(1, countMeasureStyleText(ss.str(), "<measure-style>"));
    CHECK_EQUAL(0, countMeasureStyleText(ss.str(), "<measure-style number="));
    CHECK_EQUAL(1, countMeasureStyleDiagnostics(diagnostics, DiagnosticCode::valueAdjusted));

    const auto out = mxtest::fromXml(ss.str());
    const auto &outRest = out.parts.front().measures.front().multiMeasureRest;
    REQUIRE(outRest.has_value());
    CHECK_EQUAL(2, outRest->measures);
    CHECK(!outRest->staffIndex.has_value());
}

T_END;

TEST(multiMeasureRestCountOfZeroIsReadAsOneWithItsFormatting, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    const auto xml = makeMeasureStyleXml({"<measure-style font-family=\"x\" color=\"#102030\">"
                                          "<multiple-rest use-symbols=\"yes\">0</multiple-rest></measure-style>"});
    std::istringstream iss{xml};
    Diagnostics diagnostics;
    auto docResult = MusicXml::fromStream(iss, diagnostics);
    REQUIRE(docResult.ok());
    const auto scoreResult = getScore(std::move(docResult).value(), diagnostics);
    REQUIRE(scoreResult.ok());
    const auto &rest = scoreResult.value().parts.front().measures.front().multiMeasureRest;
    REQUIRE(rest.has_value());
    CHECK_EQUAL(1, rest->measures);
    CHECK(Bool::yes == rest->useSymbols);
    CHECK(!rest->staffIndex.has_value());
    CHECK(rest->fontData.fontFamily == std::vector<std::string>{"x"});
    CHECK(rest->color == makeMeasureStyleColor(16, 32, 48));
    CHECK_EQUAL(1, countMeasureStyleDiagnostics(diagnostics, DiagnosticCode::valueAdjusted));
}

T_END;

TEST(slashFormattingContinuesAcrossTheBarline, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(3, 1);
    SlashNotationChoice entry;
    entry.fontData = makeMeasureStyleFont("Bravura");
    entry.color = makeMeasureStyleColor(255, 0, 0);
    measureStyleStaff(score, 0, 0).slashNotation = {makeSlashEntry(entry, 8, std::nullopt)};
    measureStyleStaff(score, 1, 0).slashNotation = {makeSlashEntry(entry, 0, std::nullopt)};

    const auto xml = mxtest::toXml(score);
    CHECK_EQUAL(1, countMeasureStyleText(xml, "<slash type=\"start\""));
    CHECK_EQUAL(1, countMeasureStyleText(xml, "<slash type=\"stop\""));
    CHECK_EQUAL(1, countMeasureStyleText(xml, "font-family=\"Bravura\""));
    CHECK_EQUAL(1, countMeasureStyleText(xml, "color=\"#FF0000\""));

    const auto out = mxtest::fromXml(xml);
    CHECK(measureStyleStaff(out, 0, 0).slashNotation == measureStyleStaff(score, 0, 0).slashNotation);
    CHECK(measureStyleStaff(out, 1, 0).slashNotation == measureStyleStaff(score, 1, 0).slashNotation);
    CHECK(measureStyleStaff(out, 2, 0).slashNotation.empty());
}

T_END;

TEST(slashColorChangeAtTheBarlineStopsAndStarts, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    auto score = makeMeasureStyleScore(2, 1);
    SlashNotationChoice red;
    red.color = makeMeasureStyleColor(255, 0, 0);
    SlashNotationChoice blue;
    blue.color = makeMeasureStyleColor(0, 0, 255);
    measureStyleStaff(score, 0, 0).slashNotation = {red};
    measureStyleStaff(score, 1, 0).slashNotation = {blue};

    const auto xml = mxtest::toXml(score);
    CHECK_EQUAL(2, countMeasureStyleText(xml, "<slash type=\"start\""));
    CHECK_EQUAL(1, countMeasureStyleText(xml, "<slash type=\"stop\""));
    CHECK_EQUAL(1, countMeasureStyleText(xml, "color=\"#FF0000\""));
    CHECK_EQUAL(1, countMeasureStyleText(xml, "color=\"#0000FF\""));

    const auto out = mxtest::fromXml(xml);
    CHECK(measureStyleStaff(out, 0, 0).slashNotation == measureStyleStaff(score, 0, 0).slashNotation);
    CHECK(measureStyleStaff(out, 1, 0).slashNotation == measureStyleStaff(score, 1, 0).slashNotation);
}

T_END;

TEST(formattedStylesAreReadFromXml, MeasureStyle)
{
    using namespace mxtest::api::measure_style_test;
    const auto xml = makeMeasureStyleXml(
        {"<measure-style font-family=\"Bravura\" color=\"#00FF00\"><measure-repeat type=\"start\">1</measure-repeat>"
         "</measure-style><measure-style number=\"2\" color=\"#0000FF\"><slash type=\"start\" /></measure-style>",
         "<measure-style><measure-repeat type=\"stop\" /></measure-style>"
         "<measure-style number=\"2\"><slash type=\"stop\" /></measure-style>"});
    const auto out = mxtest::fromXml(xml);
    REQUIRE(out.parts.front().measures.size() == 2);

    MeasureRepeatData expectedRepeat;
    expectedRepeat.fontData.fontFamily = {"Bravura"};
    expectedRepeat.color = makeMeasureStyleColor(0, 255, 0);
    for (int s = 0; s < 2; ++s)
    {
        CHECK(measureStyleStaff(out, 0, s).measureRepeat == expectedRepeat);
        CHECK(!measureStyleStaff(out, 1, s).measureRepeat.has_value());
    }

    CHECK(measureStyleStaff(out, 0, 0).slashNotation.empty());
    const auto &entries = measureStyleStaff(out, 0, 1).slashNotation;
    REQUIRE(entries.size() == 1);
    CHECK(entries.front().color == std::optional<ColorData>{makeMeasureStyleColor(0, 0, 255)});
    CHECK(entries.front().fontData == FontData{});
    CHECK(measureStyleStaff(out, 1, 1).slashNotation.empty());
}

T_END;

#endif
