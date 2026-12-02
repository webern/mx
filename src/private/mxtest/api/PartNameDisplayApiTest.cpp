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

TEST(readsTextAndAccidentalPieces, PartNameDisplay)
{
    const auto score = mxtest::fromXml(clarinetXml());
    REQUIRE(score.parts.size() == 1);
    const auto &part = score.parts.front();

    CHECK_EQUAL("Clarinet in B", part.displayName);
    REQUIRE(part.displayNameContinuations.size() == 1);
    CHECK(part.displayNameContinuations.at(0).isAccidental());
    CHECK(part.displayNameContinuations.at(0).accidental() == Accidental::flat);

    CHECK_EQUAL("B", part.displayAbbreviation);
    REQUIRE(part.displayAbbreviationContinuations.size() == 2);
    const auto &flat = part.displayAbbreviationContinuations.at(0);
    CHECK(flat.isAccidental());
    CHECK(flat.accidental() == Accidental::flat);
    CHECK(flat.printData.fontData.sizeType == FontSizeType::point);
    CHECK_DOUBLES_EQUAL(11.0, flat.printData.fontData.sizePoint, 0.0001);
    const auto &rest = part.displayAbbreviationContinuations.at(1);
    CHECK(rest.isText());
    CHECK_EQUAL(" Cl.", rest.text());
}

T_END;

TEST(writesTextAndAccidentalPieces, PartNameDisplay)
{
    const auto xml = mxtest::toXml(mxtest::fromXml(clarinetXml()));
    CHECK(xml.find("<display-text>Clarinet in B</display-text>") != std::string::npos);
    CHECK(xml.find("<display-text> Cl.</display-text>") != std::string::npos);
    CHECK_EQUAL(size_t{2}, countOf(xml, "<accidental-text"));
    CHECK(xml.find("<accidental-text font-size=\"11\">flat</accidental-text>") != std::string::npos);
}

T_END;

TEST(roundTripsTextAndAccidentalPieces, PartNameDisplay)
{
    const auto first = mxtest::fromXml(clarinetXml());
    const auto second = mxtest::fromXml(mxtest::toXml(first));
    REQUIRE(second.parts.size() == 1);
    CHECK(first.parts.front().displayNameContinuations == second.parts.front().displayNameContinuations);
    CHECK(first.parts.front().displayAbbreviationContinuations ==
          second.parts.front().displayAbbreviationContinuations);
}

T_END;

TEST(authoredNameStartingWithAccidental, PartNameDisplay)
{
    auto score = makeScore();
    auto &part = score.parts.front();
    part.displayNameContinuations.emplace_back(Accidental::flat);
    part.displayNameContinuations.emplace_back(std::string{" Clarinet"});
    const auto xml = mxtest::toXml(score);

    // The name starts with the flat, so the empty head text is not written.
    CHECK(xml.find("<display-text></display-text>") == std::string::npos);
    CHECK(xml.find("<display-text/>") == std::string::npos);
    const auto flatPosition = xml.find("<accidental-text>flat</accidental-text>");
    const auto textPosition = xml.find("<display-text> Clarinet</display-text>");
    REQUIRE(flatPosition != std::string::npos);
    REQUIRE(textPosition != std::string::npos);
    CHECK(flatPosition < textPosition);

    const auto readBack = mxtest::fromXml(xml);
    CHECK_EQUAL("", readBack.parts.front().displayName);
    CHECK(readBack.parts.front().displayNameContinuations == part.displayNameContinuations);
}

T_END;

TEST(segmentWrongKindAccess, PartNameDisplay)
{
    const NameDisplaySegment text{std::string{"in B"}};
    CHECK(text.kind() == NameDisplaySegment::Kind::text);
    CHECK(text.accidental() == Accidental::none);

    const NameDisplaySegment sign{Accidental::sharp};
    CHECK(sign.kind() == NameDisplaySegment::Kind::accidental);
    CHECK_EQUAL("", sign.text());

    CHECK(NameDisplaySegment{}.isText());
    CHECK(text != sign);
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

TEST(midScoreNameChangeKeepsPieces, PartNameDisplay)
{
    const auto first = mxtest::fromXml(midScoreXml());
    REQUIRE(first.parts.size() == 1);
    REQUIRE(first.parts.front().measures.size() == 2);
    const auto &display = first.parts.front().measures.at(1).partNameDisplay;
    REQUIRE(display.has_value());
    CHECK_EQUAL("Clarinet in E", display->text);
    REQUIRE(display->continuations.size() == 1);
    CHECK(display->continuations.at(0).accidental() == Accidental::flat);
    REQUIRE(display->continuations.at(0).smufl.has_value());
    CHECK_EQUAL("accidentalFlatSmall", *display->continuations.at(0).smufl);

    const auto xml = mxtest::toXml(first);
    CHECK(xml.find("<accidental-text smufl=\"accidentalFlatSmall\">flat</accidental-text>") != std::string::npos);
    const auto second = mxtest::fromXml(xml);
    REQUIRE(second.parts.size() == 1);
    CHECK(second.parts.front().measures.at(1).partNameDisplay == display);
}

T_END;

TEST(headTextAndFormattingRoundTrip, PartNameDisplay)
{
    const auto first = mxtest::fromXml(midScoreXml());
    const auto second = mxtest::fromXml(mxtest::toXml(first));
    REQUIRE(second.parts.size() == 1);
    const auto &part = second.parts.front();
    CHECK_EQUAL("Clarinet", part.displayName);
    CHECK(part.displayNamePrintData.fontData.weight == FontWeight::bold);
    CHECK(part.displayNameContinuations.empty());

    const auto clarinet = mxtest::fromXml(mxtest::toXml(mxtest::fromXml(clarinetXml())));
    REQUIRE(clarinet.parts.size() == 1);
    CHECK_EQUAL("Clarinet in B", clarinet.parts.front().displayName);
    CHECK_EQUAL("B", clarinet.parts.front().displayAbbreviation);
}

T_END;

TEST(formattedEmptyHeadIsKept, PartNameDisplay)
{
    auto score = makeScore();
    auto &part = score.parts.front();
    part.displayNamePrintData.fontData.weight = FontWeight::bold;
    part.displayNameContinuations.emplace_back(Accidental::flat);
    const auto readBack = mxtest::fromXml(mxtest::toXml(score));
    REQUIRE(readBack.parts.size() == 1);
    CHECK(readBack.parts.front().displayNamePrintData.fontData.weight == FontWeight::bold);
    CHECK(readBack.parts.front().displayNameContinuations == part.displayNameContinuations);
}

T_END;

TEST(plainText, PartNameDisplay)
{
    const auto score = mxtest::fromXml(clarinetXml());
    REQUIRE(score.parts.size() == 1);
    const auto &part = score.parts.front();
    CHECK_EQUAL("Clarinet in Bb", part.displayNameText());
    CHECK_EQUAL("Bb Cl.", part.displayAbbreviationText());

    auto unnamed = part;
    unnamed.name.clear();
    unnamed.abbreviation.clear();
    CHECK_EQUAL("Clarinet in Bb", unnamed.effectiveName());
    CHECK_EQUAL("Bb Cl.", unnamed.effectiveAbbreviation());

    CHECK_EQUAL("#", toPlainText(Accidental::sharp));
    CHECK_EQUAL("", toPlainText(Accidental::sori));
}

T_END;

TEST(invalidSmuflIsReported, PartNameDisplay)
{
    auto score = makeScore();
    NameDisplaySegment flat{Accidental::flat};
    flat.smufl = "notAGlyph";
    score.parts.front().displayNameContinuations.push_back(flat);
    score.parts.front().displayName = "Clarinet in B";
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
