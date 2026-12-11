// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mxtest/api/TestHelpers.h"

#include <optional>
#include <string>

using namespace mx::api;

namespace mxtest::api::part_name_display_test
{
// A clarinet part whose displayed name and abbreviation print a flat sign, and whose
// score-instrument has an empty <virtual-instrument>.
std::string clarinetXml()
{
    return R"(<?xml version="1.0" encoding="UTF-8"?>
<score-partwise version="4.0">
  <part-list>
    <score-part id="P1">
      <part-name>Clarinet in Bb</part-name>
      <part-name-display>
        <display-text>Clarinet in B</display-text>
        <accidental-text>flat</accidental-text>
      </part-name-display>
      <part-abbreviation>Bb Cl.</part-abbreviation>
      <part-abbreviation-display>
        <display-text>B</display-text>
        <accidental-text font-size="11">flat</accidental-text>
        <display-text> Cl.</display-text>
      </part-abbreviation-display>
      <score-instrument id="P1-I1">
        <instrument-name>Clarinet</instrument-name>
        <virtual-instrument/>
      </score-instrument>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes>
        <divisions>1</divisions>
      </attributes>
      <note>
        <rest measure="yes"/>
        <duration>4</duration>
      </note>
    </measure>
  </part>
</score-partwise>
)";
}

// A one-measure part with a whole rest, ready for a name to be set.
ScoreData makeScore()
{
    ScoreData score;
    score.ticksPerQuarter = 1;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.uniqueId = "P1";
    part.name = "Clarinet in Bb";
    part.instrumentData.uniqueId = "P1-I1";
    part.instrumentData.name = "Clarinet";
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    NoteData note;
    note.isRest = true;
    note.durationData.durationName = DurationName::whole;
    note.durationData.durationTimeTicks = 4;
    measure.staves.back().voices[0].notes.push_back(note);
    return score;
}

size_t countOf(const std::string &haystack, const std::string &needle)
{
    size_t count = 0;
    for (auto pos = haystack.find(needle); pos != std::string::npos; pos = haystack.find(needle, pos + 1))
    {
        ++count;
    }
    return count;
}

// A part whose second measure changes the displayed name to "Clarinet in Eb", and which changes
// to a sound with an empty <virtual-instrument>.
std::string midScoreXml()
{
    return R"(<?xml version="1.0" encoding="UTF-8"?>
<score-partwise version="4.0">
  <part-list>
    <score-part id="P1">
      <part-name>Clarinet</part-name>
      <part-name-display>
        <display-text font-weight="bold">Clarinet</display-text>
      </part-name-display>
      <score-instrument id="P1-I1">
        <instrument-name>Clarinet</instrument-name>
      </score-instrument>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes>
        <divisions>1</divisions>
      </attributes>
      <note>
        <rest measure="yes"/>
        <duration>4</duration>
      </note>
    </measure>
    <measure number="2">
      <print>
        <part-name-display>
          <display-text>Clarinet in E</display-text>
          <accidental-text smufl="accidentalFlatSmall">flat</accidental-text>
        </part-name-display>
      </print>
      <sound>
        <instrument-change id="P1-I1">
          <instrument-sound>wind.reed.clarinet.eflat</instrument-sound>
          <virtual-instrument/>
        </instrument-change>
      </sound>
      <note>
        <rest measure="yes"/>
        <duration>4</duration>
      </note>
    </measure>
  </part>
</score-partwise>
)";
}

std::optional<InstrumentChangeData> findInstrumentChange(const ScoreData &score, int measureIndex)
{
    for (const auto &direction : score.parts.front().measures.at(measureIndex).staves.front().directions)
    {
        if (direction.isSoundDataSpecified && direction.soundData.instrumentChange.has_value())
        {
            return direction.soundData.instrumentChange;
        }
    }
    return std::nullopt;
}
} // namespace mxtest::api::part_name_display_test

using namespace mxtest::api::part_name_display_test;

TEST(readsTextAndAccidentalSegments, PartNameDisplay)
{
    const auto score = mxtest::fromXml(clarinetXml());
    REQUIRE(score.parts.size() == 1);
    const auto &part = score.parts.front();

    REQUIRE(part.displayName.has_value());
    REQUIRE(part.displayName->segments.size() == 2);
    CHECK(part.displayName->segments.at(0).isText());
    CHECK_EQUAL("Clarinet in B", part.displayName->segments.at(0).text());
    CHECK(part.displayName->segments.at(1).isAccidental());
    CHECK(part.displayName->segments.at(1).accidentalText().accidental == Accidental::flat);
    CHECK(part.displayName->printObject == Bool::unspecified);

    REQUIRE(part.displayAbbreviation.has_value());
    REQUIRE(part.displayAbbreviation->segments.size() == 3);
    CHECK_EQUAL("B", part.displayAbbreviation->segments.at(0).text());
    const auto &flat = part.displayAbbreviation->segments.at(1);
    CHECK(flat.isAccidental());
    CHECK(flat.accidentalText().accidental == Accidental::flat);
    CHECK(flat.fontData.sizeType == FontSizeType::point);
    CHECK_DOUBLES_EQUAL(11.0, flat.fontData.sizePoint, 0.0001);
    const auto &rest = part.displayAbbreviation->segments.at(2);
    CHECK(rest.isText());
    CHECK_EQUAL(" Cl.", rest.text());
}

T_END;

TEST(writesTextAndAccidentalSegments, PartNameDisplay)
{
    const auto xml = mxtest::toXml(mxtest::fromXml(clarinetXml()));
    CHECK(xml.find("<display-text>Clarinet in B</display-text>") != std::string::npos);
    CHECK(xml.find("<display-text> Cl.</display-text>") != std::string::npos);
    CHECK_EQUAL(size_t{2}, countOf(xml, "<accidental-text"));
    CHECK(xml.find("<accidental-text font-size=\"11\">flat</accidental-text>") != std::string::npos);
}

T_END;

TEST(roundTripsTextAndAccidentalSegments, PartNameDisplay)
{
    const auto first = mxtest::fromXml(clarinetXml());
    const auto second = mxtest::fromXml(mxtest::toXml(first));
    REQUIRE(second.parts.size() == 1);
    CHECK(first.parts.front().displayName == second.parts.front().displayName);
    CHECK(first.parts.front().displayAbbreviation == second.parts.front().displayAbbreviation);
}

T_END;

TEST(authoredNameStartingWithAccidental, PartNameDisplay)
{
    auto score = makeScore();
    auto &part = score.parts.front();
    NameDisplayData name;
    name.segments.emplace_back(Accidental::flat);
    name.segments.emplace_back(" Clarinet");
    part.displayName = name;
    const auto xml = mxtest::toXml(score);

    CHECK(xml.find("<display-text></display-text>") == std::string::npos);
    CHECK(xml.find("<display-text/>") == std::string::npos);
    const auto flatPosition = xml.find("<accidental-text>flat</accidental-text>");
    const auto textPosition = xml.find("<display-text> Clarinet</display-text>");
    REQUIRE(flatPosition != std::string::npos);
    REQUIRE(textPosition != std::string::npos);
    CHECK(flatPosition < textPosition);

    const auto readBack = mxtest::fromXml(xml);
    REQUIRE(readBack.parts.front().displayName.has_value());
    CHECK(readBack.parts.front().displayName->segments.at(0).isAccidental());
    CHECK(readBack.parts.front().displayName == part.displayName);
}

T_END;

TEST(readsNameStartingWithAccidental, PartNameDisplay)
{
    auto xml = clarinetXml();
    const std::string from = "<display-text>B</display-text>";
    xml.replace(xml.find(from), from.size(), "");
    const auto score = mxtest::fromXml(xml);
    REQUIRE(score.parts.size() == 1);
    const auto &abbreviation = score.parts.front().displayAbbreviation;
    REQUIRE(abbreviation.has_value());
    REQUIRE(abbreviation->segments.size() == 2);
    CHECK(abbreviation->segments.at(0).isAccidental());
    CHECK(abbreviation->segments.at(0).accidentalText().accidental == Accidental::flat);
    CHECK_EQUAL("b Cl.", abbreviation->plainText());
}

T_END;

TEST(hiddenNameWithoutSegments, PartNameDisplay)
{
    auto score = makeScore();
    NameDisplayData hidden;
    hidden.printObject = Bool::no;
    score.parts.front().displayName = hidden;
    score.parts.front().displayAbbreviation = NameDisplayData{};

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<part-name-display print-object=\"no\" />") != std::string::npos);
    CHECK(xml.find("<part-abbreviation-display />") != std::string::npos);

    const auto readBack = mxtest::fromXml(xml);
    REQUIRE(readBack.parts.size() == 1);
    CHECK(readBack.parts.front().displayName == score.parts.front().displayName);
    CHECK(readBack.parts.front().displayAbbreviation == score.parts.front().displayAbbreviation);
}

T_END;

TEST(absentNameIsNotWritten, PartNameDisplay)
{
    const auto score = makeScore();
    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<part-name-display") == std::string::npos);
    CHECK(xml.find("<part-abbreviation-display") == std::string::npos);
    const auto readBack = mxtest::fromXml(xml);
    CHECK(!readBack.parts.front().displayName.has_value());
    CHECK(!readBack.parts.front().displayAbbreviation.has_value());
}

T_END;

TEST(plainStringAssignment, PartNameDisplay)
{
    auto score = makeScore();
    score.parts.front().displayName = "Flute";
    REQUIRE(score.parts.front().displayName.has_value());
    REQUIRE(score.parts.front().displayName->segments.size() == 1);
    CHECK_EQUAL("Flute", score.parts.front().displayName->segments.at(0).text());

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<part-name-display>") != std::string::npos);
    CHECK(xml.find("<display-text>Flute</display-text>") != std::string::npos);
}

T_END;

// An empty string is still a displayed name: one empty text segment. It writes a display
// element with an empty <display-text>. Leave displayName absent to write no display element.
TEST(emptyStringWritesEmptyDisplayText, PartNameDisplay)
{
    auto score = makeScore();
    score.parts.front().displayName = std::string{};
    score.parts.front().displayAbbreviation = static_cast<const char *>(nullptr);

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<part-name-display>\n        <display-text />\n      </part-name-display>") != std::string::npos);
    CHECK(xml.find("<part-abbreviation-display>\n        <display-text />\n      </part-abbreviation-display>") !=
          std::string::npos);

    const auto readBack = mxtest::fromXml(xml);
    REQUIRE(readBack.parts.size() == 1);
    const NameDisplayData empty{std::string{}};
    CHECK(readBack.parts.front().displayName == empty);
    CHECK(readBack.parts.front().displayAbbreviation == empty);
}

T_END;

TEST(nullTextIsEmpty, NameDisplayData)
{
    const NameDisplayData name{static_cast<const char *>(nullptr)};
    REQUIRE(name.segments.size() == 1);
    CHECK(name.segments.at(0).isText());
    CHECK_EQUAL("", name.segments.at(0).text());

    const NameDisplaySegment segment{static_cast<const char *>(nullptr)};
    CHECK(segment.isText());
    CHECK_EQUAL("", segment.text());
}

T_END;

TEST(segmentWrongKindAccess, PartNameDisplay)
{
    const NameDisplaySegment text{"in B"};
    CHECK(text.kind() == NameDisplaySegment::Kind::text);
    CHECK(text.accidentalText() == AccidentalTextData{});

    const NameDisplaySegment sign{Accidental::sharp};
    CHECK(sign.kind() == NameDisplaySegment::Kind::accidental);
    CHECK(sign.accidentalText().accidental == Accidental::sharp);
    CHECK(!sign.accidentalText().smufl.has_value());
    CHECK_EQUAL("", sign.text());

    CHECK(NameDisplaySegment{}.isText());
    CHECK(text != sign);
    CHECK(NameDisplaySegment{Accidental::flat} == NameDisplaySegment{AccidentalTextData{Accidental::flat, {}}});
}

T_END;

TEST(segmentEquality, NameDisplayData)
{
    const NameDisplaySegment base{"Clarinet"};
    auto changed = base;
    changed.fontData.weight = FontWeight::bold;
    CHECK(base != changed);
    changed = base;
    changed.color = ColorData{};
    CHECK(base != changed);
    changed = base;
    changed.positionData.isDefaultXSpecified = true;
    CHECK(base != changed);
    CHECK(base != NameDisplaySegment{"Oboe"});

    AccidentalTextData flat{Accidental::flat, {}};
    auto smuflFlat = flat;
    smuflFlat.smufl = "accidentalFlatSmall";
    CHECK(flat != smuflFlat);
    CHECK(flat != AccidentalTextData{Accidental::sharp, {}});
    CHECK(NameDisplaySegment{flat} != NameDisplaySegment{smuflFlat});
}

T_END;

TEST(midScoreNameChangeKeepsSegments, PartNameDisplay)
{
    const auto first = mxtest::fromXml(midScoreXml());
    REQUIRE(first.parts.size() == 1);
    REQUIRE(first.parts.front().measures.size() == 2);
    const auto &display = first.parts.front().measures.at(1).partNameDisplay;
    REQUIRE(display.has_value());
    REQUIRE(display->segments.size() == 2);
    CHECK_EQUAL("Clarinet in E", display->segments.at(0).text());
    const auto flat = display->segments.at(1).accidentalText();
    CHECK(flat.accidental == Accidental::flat);
    REQUIRE(flat.smufl.has_value());
    CHECK_EQUAL("accidentalFlatSmall", *flat.smufl);

    const auto xml = mxtest::toXml(first);
    CHECK(xml.find("<accidental-text smufl=\"accidentalFlatSmall\">flat</accidental-text>") != std::string::npos);
    const auto second = mxtest::fromXml(xml);
    REQUIRE(second.parts.size() == 1);
    CHECK(second.parts.front().measures.at(1).partNameDisplay == display);
}

T_END;

TEST(textFormattingRoundTrips, PartNameDisplay)
{
    const auto first = mxtest::fromXml(midScoreXml());
    const auto second = mxtest::fromXml(mxtest::toXml(first));
    REQUIRE(second.parts.size() == 1);
    const auto &name = second.parts.front().displayName;
    REQUIRE(name.has_value());
    REQUIRE(name->segments.size() == 1);
    CHECK_EQUAL("Clarinet", name->segments.at(0).text());
    CHECK(name->segments.at(0).fontData.weight == FontWeight::bold);
}

T_END;

TEST(deprecatedPartNameFormatting, PartNameDisplay)
{
    auto xml = midScoreXml();
    const std::string display = R"(<part-name-display>
        <display-text font-weight="bold">Clarinet</display-text>
      </part-name-display>)";
    xml.replace(xml.find(display), display.size(), "");
    const std::string name = "<part-name>Clarinet</part-name>";
    xml.replace(xml.find(name), name.size(), R"(<part-name font-style="italic" color="#FF0000">Clarinet</part-name>)");

    const auto score = mxtest::fromXml(xml);
    REQUIRE(score.parts.size() == 1);
    const auto &displayName = score.parts.front().displayName;
    REQUIRE(displayName.has_value());
    REQUIRE(displayName->segments.size() == 1);
    CHECK_EQUAL("Clarinet", displayName->segments.at(0).text());
    CHECK(displayName->segments.at(0).fontData.style == FontStyle::italic);
    REQUIRE(displayName->segments.at(0).color.has_value());
    CHECK_EQUAL(255, static_cast<int>(displayName->segments.at(0).color->red));

    const auto written = mxtest::toXml(score);
    CHECK(written.find("<part-name>Clarinet</part-name>") != std::string::npos);
    CHECK(written.find(R"(<display-text font-style="italic" color="#FF0000">Clarinet</display-text>)") !=
          std::string::npos);
}

T_END;

// MusicXML 2.0 deprecated the formatting attributes of <part-abbreviation>. Reading moves them
// into displayAbbreviation, and writing puts them in <part-abbreviation-display>.
TEST(deprecatedPartAbbreviationFormatting, PartNameDisplay)
{
    auto xml = midScoreXml();
    const std::string display = "</part-name-display>";
    xml.replace(xml.find(display), display.size(),
                display + R"(<part-abbreviation font-weight="bold" default-x="-5">Cl.</part-abbreviation>)");

    const auto score = mxtest::fromXml(xml);
    REQUIRE(score.parts.size() == 1);
    const auto &part = score.parts.front();
    CHECK_EQUAL("Cl.", part.abbreviation);
    REQUIRE(part.displayAbbreviation.has_value());
    REQUIRE(part.displayAbbreviation->segments.size() == 1);
    const auto &segment = part.displayAbbreviation->segments.at(0);
    CHECK_EQUAL("Cl.", segment.text());
    CHECK(segment.fontData.weight == FontWeight::bold);
    CHECK(segment.positionData.isDefaultXSpecified);
    CHECK_DOUBLES_EQUAL(-5.0, segment.positionData.defaultX, 0.0001);

    const auto written = mxtest::toXml(score);
    CHECK(written.find("<part-abbreviation>Cl.</part-abbreviation>") != std::string::npos);
    CHECK(written.find(R"(<display-text default-x="-5" font-weight="bold">Cl.</display-text>)") != std::string::npos);
}

T_END;

TEST(plainText, PartNameDisplay)
{
    const auto score = mxtest::fromXml(clarinetXml());
    REQUIRE(score.parts.size() == 1);
    const auto &part = score.parts.front();
    REQUIRE(part.displayName.has_value());
    REQUIRE(part.displayAbbreviation.has_value());
    CHECK_EQUAL("Clarinet in Bb", part.displayName->plainText());
    CHECK_EQUAL("Bb Cl.", part.displayAbbreviation->plainText());

    auto unnamed = part;
    unnamed.name.clear();
    unnamed.abbreviation.clear();
    CHECK_EQUAL("Clarinet in Bb", unnamed.effectiveName());
    CHECK_EQUAL("Bb Cl.", unnamed.effectiveAbbreviation());

    unnamed.displayName.reset();
    unnamed.displayAbbreviation.reset();
    CHECK_EQUAL("", unnamed.effectiveName());
    CHECK_EQUAL("", unnamed.effectiveAbbreviation());
}

T_END;

TEST(plainTextSpellings, NameDisplayData)
{
    CHECK_EQUAL("#", toPlainText(Accidental::sharp));
    CHECK_EQUAL("n", toPlainText(Accidental::natural));
    CHECK_EQUAL("b", toPlainText(Accidental::flat));
    CHECK_EQUAL("x", toPlainText(Accidental::doubleSharp));
    CHECK_EQUAL("##", toPlainText(Accidental::sharpSharp));
    CHECK_EQUAL("bb", toPlainText(Accidental::flatFlat));
    CHECK_EQUAL("n#", toPlainText(Accidental::naturalSharp));
    CHECK_EQUAL("nb", toPlainText(Accidental::naturalFlat));
    CHECK_EQUAL("#x", toPlainText(Accidental::tripleSharp));
    CHECK_EQUAL("bbb", toPlainText(Accidental::tripleFlat));
    CHECK_EQUAL("", toPlainText(Accidental::none));
    CHECK_EQUAL("", toPlainText(Accidental::sori));
    CHECK_EQUAL("", toPlainText(Accidental::other));

    NameDisplayData name;
    name.segments.emplace_back("E");
    name.segments.emplace_back(Accidental::flatFlat);
    name.segments.emplace_back(Accidental::quarterFlat);
    name.segments.emplace_back(" Horn");
    CHECK_EQUAL("Ebb Horn", name.plainText());
}

T_END;

TEST(nameDisplayDataEquality, NameDisplayData)
{
    const NameDisplayData base{"Clarinet"};
    auto changed = base;
    changed.printObject = Bool::no;
    CHECK(base != changed);
    changed = base;
    changed.segments.emplace_back(Accidental::flat);
    CHECK(base != changed);
    CHECK(base == NameDisplayData{std::string{"Clarinet"}});
}

T_END;

TEST(partNameEquality, PartNameDisplay)
{
    const PartData base;
    auto changed = base;
    changed.displayName = "Flute";
    CHECK(base != changed);
    changed = base;
    changed.displayAbbreviation = "Fl.";
    CHECK(base != changed);
    changed = base;
    changed.displayName = NameDisplayData{};
    CHECK(base != changed);
}

T_END;

TEST(noneSegmentIsNotWritten, PartNameDisplay)
{
    auto score = makeScore();
    NameDisplayData name{"Clarinet"};
    name.segments.emplace_back(Accidental::none);
    score.parts.front().displayName = name;
    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<accidental-text") == std::string::npos);
    CHECK(xml.find("<display-text>Clarinet</display-text>") != std::string::npos);
}

T_END;

TEST(readsEmptyVirtualInstrument, VirtualInstrument)
{
    const auto score = mxtest::fromXml(clarinetXml());
    REQUIRE(score.parts.size() == 1);
    const auto &midi = score.parts.front().instrumentData.midiData;
    CHECK(midi.writeEmptyVirtualInstrument);
    CHECK(midi.virtualLibrary.empty());
    CHECK(midi.virtualName.empty());

    const auto xml = mxtest::toXml(score);
    CHECK_EQUAL(size_t{1}, countOf(xml, "<virtual-instrument"));
    CHECK(xml.find("<virtual-library") == std::string::npos);
    CHECK(xml.find("<virtual-name") == std::string::npos);
}

T_END;

TEST(noVirtualInstrumentByDefault, VirtualInstrument)
{
    const auto xml = mxtest::toXml(makeScore());
    CHECK(!xml.empty());
    CHECK(xml.find("<virtual-instrument") == std::string::npos);
}

T_END;

TEST(namedVirtualInstrumentIsNotEmpty, VirtualInstrument)
{
    auto score = makeScore();
    score.parts.front().instrumentData.midiData.virtualLibrary = "Library";
    const auto readBack = mxtest::fromXml(mxtest::toXml(score));
    REQUIRE(readBack.parts.size() == 1);
    const auto &midi = readBack.parts.front().instrumentData.midiData;
    CHECK_EQUAL("Library", midi.virtualLibrary);
    CHECK(!midi.writeEmptyVirtualInstrument);
}

T_END;

TEST(invalidSmuflIsReported, PartNameDisplay)
{
    auto score = makeScore();
    NameDisplayData name{"Clarinet in B"};
    name.segments.emplace_back(AccidentalTextData{Accidental::flat, "notAGlyph"});
    score.parts.front().displayName = name;
    Diagnostics diagnostics;
    auto document = fromScore(score, diagnostics);
    REQUIRE(document.ok());
    bool isReported = false;
    for (const auto &diagnostic : diagnostics.all())
    {
        isReported = isReported || (diagnostic.code == DiagnosticCode::droppedData &&
                                    diagnostic.message.find("notAGlyph") != std::string::npos);
    }
    CHECK(isReported);
    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<accidental-text>flat</accidental-text>") != std::string::npos);
}

T_END;

TEST(instrumentChangeEmptyVirtualInstrument, VirtualInstrument)
{
    const auto first = mxtest::fromXml(midScoreXml());
    REQUIRE(first.parts.size() == 1);
    const auto change = findInstrumentChange(first, 1);
    REQUIRE(change.has_value());
    CHECK(change->writeEmptyVirtualInstrument);

    const auto xml = mxtest::toXml(first);
    CHECK_EQUAL(size_t{1}, countOf(xml, "<virtual-instrument"));
    const auto second = mxtest::fromXml(xml);
    REQUIRE(second.parts.size() == 1);
    CHECK(findInstrumentChange(second, 1) == change);
}

T_END;

#endif
