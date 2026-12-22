// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/Diagnostics.h"
#include "mx/api/MusicXml.h"
#include "mx/api/ScoreData.h"
#include "mxtest/api/RoundTrip.h"
#include "mxtest/api/TestHelpers.h"
#include "mxtest/file/MxFileRepository.h"

using namespace std;
using namespace mx::api;
using namespace mxtest;

namespace
{
// Builds a single-part, single-measure score whose first staff carries one harmony direction with a
// single default chord. Tests mutate that chord in place via chordOf() before round-tripping.
ScoreData makeScoreWithChord()
{
    ScoreData score;
    score.ticksPerQuarter = 4;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.name = "P1";
    part.uniqueId = "P1";
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    staff.directions.emplace_back();
    auto &direction = staff.directions.back();
    direction.tickTimePosition = 0;
    direction.isStaffValueSpecified = true;
    direction.chords.emplace_back();
    return score;
}

ChordData &chordOf(ScoreData &score)
{
    return score.parts.front().measures.front().staves.front().directions.front().chords.front();
}

const ChordData &firstChord(const ScoreData &score)
{
    return score.parts.front().measures.front().staves.front().directions.front().chords.front();
}
} // namespace

TEST(harmonyDegreeLayoutRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::dominantNinth;
    chord.stackDegrees = Bool::yes;
    chord.parenthesesDegrees = Bool::no;

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("stack-degrees=\"yes\"") != std::string::npos);
    CHECK(xml.find("parentheses-degrees=\"no\"") != std::string::npos);

    const auto out = mxtest::roundTrip(score);
    const auto &outChord = firstChord(out);
    CHECK(Bool::yes == outChord.stackDegrees);
    CHECK(Bool::no == outChord.parenthesesDegrees);
}

T_END;

TEST(harmonyDegreeLayoutUnspecifiedIsNotWritten, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("stack-degrees") == std::string::npos);
    CHECK(xml.find("parentheses-degrees") == std::string::npos);

    const auto out = mxtest::roundTrip(score);
    const auto &outChord = firstChord(out);
    CHECK(Bool::unspecified == outChord.stackDegrees);
    CHECK(Bool::unspecified == outChord.parenthesesDegrees);
}

T_END;

TEST(harmonyDegreeLayoutFromFile, HarmonyExtrasApi)
{
    const auto score = mxtest::MxFileRepository::loadFile("kind.3.0.xml");
    const auto &outChord = firstChord(score);
    CHECK(Bool::yes == outChord.stackDegrees);
    CHECK(Bool::yes == outChord.parenthesesDegrees);
}

T_END;

// A degree the <kind> text already spells out is marked print-object="no" so it is not printed
// twice. Finale exports exactly this: <kind text="7sus4">suspended-fourth</kind> plus a hidden
// seventh.
TEST(harmonyDegreePrintObjectRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::suspendedFourth;
    chord.text = "7sus4";
    Extension seventh;
    seventh.extensionType = ExtensionType::add;
    seventh.extensionNumber = ExtensionNumber::seventh;
    seventh.extensionAlter = ExtensionAlter::none;
    seventh.printObject = Bool::no;
    chord.extensions.push_back(seventh);

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<degree print-object=\"no\">") != std::string::npos);

    const auto out = mxtest::roundTrip(score);
    const auto &outChord = firstChord(out);
    REQUIRE(outChord.extensions.size() == 1);
    CHECK(Bool::no == outChord.extensions.front().printObject);
    CHECK(ExtensionNumber::seventh == outChord.extensions.front().extensionNumber);
}

T_END;

TEST(harmonyDegreePrintObjectUnspecifiedIsNotWritten, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;
    Extension ninth;
    ninth.extensionType = ExtensionType::add;
    ninth.extensionNumber = ExtensionNumber::ninth;
    ninth.extensionAlter = ExtensionAlter::sharp;
    chord.extensions.push_back(ninth);

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("print-object") == std::string::npos);

    const auto out = mxtest::roundTrip(score);
    const auto &outChord = firstChord(out);
    REQUIRE(outChord.extensions.size() == 1);
    CHECK(Bool::unspecified == outChord.extensions.front().printObject);
}

T_END;

// The read path against a real Finale export: three chord symbols in this file hide a degree the
// kind text already spells out.
TEST(harmonyDegreePrintObjectFromFinaleExport, HarmonyExtrasApi)
{
    const auto score = mxtest::MxFileRepository::loadFile("BrookeWestSample.xml");
    int hiddenDegreeCount = 0;

    for (const auto &part : score.parts)
    {
        for (const auto &measure : part.measures)
        {
            for (const auto &staff : measure.staves)
            {
                for (const auto &direction : staff.directions)
                {
                    for (const auto &chord : direction.chords)
                    {
                        for (const auto &extension : chord.extensions)
                        {
                            if (extension.printObject == Bool::no)
                            {
                                ++hiddenDegreeCount;
                            }
                        }
                    }
                }
            }
        }
    }

    CHECK_EQUAL(3, hiddenDegreeCount);
}

T_END;

TEST(harmonyInversionRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;
    chord.hasInversion = true;
    chord.inversion = 2;

    const auto out = mxtest::roundTrip(score);
    const auto &outChord = firstChord(out);
    CHECK(outChord.hasInversion);
    CHECK_EQUAL(2, outChord.inversion);
    CHECK(HarmonyChordSource::root == outChord.harmonyChordSource);
    CHECK(Step::c == outChord.root);
}

T_END;

TEST(harmonyFrameUnplayedRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;
    chord.hasFrameData = true;
    chord.frameData.unplayed = "x";

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("unplayed=\"x\"") != std::string::npos);

    const auto out = mxtest::roundTrip(score);
    CHECK(out.parts.front().measures.front().staves.front().directions.front().chords.front().frameData.unplayed ==
          std::optional<std::string>{"x"});
}

TEST(harmonyFrameFirstFretRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;
    chord.hasFrameData = true;
    chord.frameData.isFirstFretSpecified = true;
    chord.frameData.firstFret = 5;
    chord.frameData.firstFretText = "5fr.";
    chord.frameData.firstFretLocation = FirstFretLocation::right;

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("text=\"5fr.\"") != std::string::npos);
    CHECK(xml.find("location=\"right\"") != std::string::npos);

    const auto out = mxtest::roundTrip(score);
    const auto &outFrame = firstChord(out).frameData;
    CHECK(outFrame.isFirstFretSpecified);
    CHECK_EQUAL(5, outFrame.firstFret);
    CHECK(outFrame.firstFretText == std::optional<std::string>{"5fr."});
    CHECK(FirstFretLocation::right == outFrame.firstFretLocation);
}

T_END;

TEST(harmonyFrameFirstFretBareRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;
    chord.hasFrameData = true;
    chord.frameData.isFirstFretSpecified = true;
    chord.frameData.firstFret = 3;

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<first-fret>3</first-fret>") != std::string::npos);

    const auto out = mxtest::roundTrip(score);
    const auto &outFrame = firstChord(out).frameData;
    CHECK_EQUAL(3, outFrame.firstFret);
    CHECK(!outFrame.firstFretText.has_value());
    CHECK(FirstFretLocation::unspecified == outFrame.firstFretLocation);
}

T_END;

// The one <frame> of a <harmony> is read onto each of its chords. Those copies are equal, so writing
// the score again does not report a lost frame.
TEST(harmonyFrameMultiChordFromXml, HarmonyExtrasApi)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<score-partwise version="4.0">
  <part-list>
    <score-part id="P1">
      <part-name>P1</part-name>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes>
        <divisions>1</divisions>
      </attributes>
      <harmony>
        <root>
          <root-step>C</root-step>
        </root>
        <kind>major</kind>
        <root>
          <root-step>G</root-step>
        </root>
        <kind>dominant</kind>
        <frame id="f1">
          <frame-strings>6</frame-strings>
          <frame-frets>5</frame-frets>
          <first-fret>3</first-fret>
          <frame-note>
            <string>2</string>
            <fret>1</fret>
          </frame-note>
        </frame>
      </harmony>
    </measure>
  </part>
</score-partwise>
)";

    const auto score = mxtest::fromXml(xml);
    const auto &chords = score.parts.front().measures.front().staves.front().directions.front().chords;
    REQUIRE(chords.size() == 2);
    CHECK(chords[0].hasFrameData);
    CHECK(chords[1].hasFrameData);
    CHECK_EQUAL(5, chords[0].frameData.fretCount);
    CHECK(chords[0].frameData == chords[1].frameData);

    Diagnostics diagnostics;
    REQUIRE(fromScore(score, diagnostics).ok());
    CHECK(diagnostics.all().empty());

    const auto out = mxtest::roundTrip(score);
    CHECK(chords == out.parts.front().measures.front().staves.front().directions.front().chords);
}

T_END;

TEST(harmonyFunctionRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.harmonyChordSource = HarmonyChordSource::function;
    chord.functionText = "V";
    chord.chordKind = ChordKind::major;

    const auto out = mxtest::roundTrip(score);
    const auto &outChord = firstChord(out);
    CHECK(HarmonyChordSource::function == outChord.harmonyChordSource);
    CHECK_EQUAL("V", outChord.functionText);
}

T_END;

TEST(harmonyNumeralRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.harmonyChordSource = HarmonyChordSource::numeral;
    chord.numeralRoot = 5;
    chord.numeralRootText = "V";
    chord.hasNumeralAlter = true;
    chord.numeralAlter = 0;
    chord.hasNumeralKey = true;
    chord.numeralKeyFifths = -3;
    chord.numeralMode = NumeralMode::minor;
    chord.chordKind = ChordKind::major;

    const auto out = mxtest::roundTrip(score);
    const auto &outChord = firstChord(out);
    CHECK(HarmonyChordSource::numeral == outChord.harmonyChordSource);
    CHECK_EQUAL(5, outChord.numeralRoot);
    CHECK_EQUAL("V", outChord.numeralRootText);
    CHECK(outChord.hasNumeralAlter);
    CHECK_EQUAL(0, outChord.numeralAlter);
    CHECK(outChord.hasNumeralKey);
    CHECK_EQUAL(-3, outChord.numeralKeyFifths);
    CHECK(NumeralMode::minor == outChord.numeralMode);
}

T_END;

// <harmony> carries the same system attribute as <direction>; a harmony-only direction writes it
// and reads it back.
TEST(harmonySystemRelationRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;
    auto &direction = score.parts.front().measures.front().staves.front().directions.front();
    direction.systemRelation = SystemRelation::alsoTop;

    const auto out = mxtest::roundTrip(score);
    const auto &outDirection = out.parts.front().measures.front().staves.front().directions.front();
    CHECK(SystemRelation::alsoTop == outDirection.systemRelation);
    CHECK(Step::c == firstChord(out).root);
}

T_END;

// A harmony-only direction left at the default writes no system attribute.
TEST(harmonySystemRelationUnspecified, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;

    const auto out = mxtest::roundTrip(score);
    const auto &outDirection = out.parts.front().measures.front().staves.front().directions.front();
    CHECK(SystemRelation::unspecified == outDirection.systemRelation);
}

T_END;

TEST(harmonyPrintFrameRoundTrip, HarmonyExtrasApi)
{
    for (const auto value : {Bool::no, Bool::yes})
    {
        auto score = makeScoreWithChord();
        auto &chord = chordOf(score);
        chord.root = Step::c;
        chord.chordKind = ChordKind::major;
        chord.printFrame = value;

        const auto xml = mxtest::toXml(score);
        const std::string expected = value == Bool::no ? "print-frame=\"no\"" : "print-frame=\"yes\"";
        CHECK(xml.find(expected) != std::string::npos);

        const auto out = mxtest::roundTrip(score);
        CHECK(value == firstChord(out).printFrame);
    }
}

T_END;

TEST(harmonyPrintFrameUnspecifiedIsNotWritten, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("print-frame") == std::string::npos);

    const auto out = mxtest::roundTrip(score);
    CHECK(Bool::unspecified == firstChord(out).printFrame);
}

T_END;

// A chord symbol can hide its diagram even when it does not have one, so print-frame is written
// without a <frame>.
TEST(harmonyPrintFrameWithoutFrameData, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;
    chord.hasFrameData = false;
    chord.printFrame = Bool::no;

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("print-frame=\"no\"") != std::string::npos);
    CHECK(xml.find("<frame") == std::string::npos);

    const auto out = mxtest::roundTrip(score);
    CHECK(Bool::no == firstChord(out).printFrame);
}

T_END;

// Two chords in one direction are one <harmony>, so print-frame is written once. It is taken from
// the first chord that sets it and read back onto every chord.
TEST(harmonyPrintFrameMultiChord, HarmonyExtrasApi)
{
    for (const int settingIndex : {0, 1})
    {
        auto score = makeScoreWithChord();
        auto &direction = score.parts.front().measures.front().staves.front().directions.front();
        direction.chords.emplace_back();
        for (auto &chord : direction.chords)
        {
            chord.root = Step::c;
            chord.chordKind = ChordKind::major;
        }
        direction.chords[static_cast<size_t>(settingIndex)].printFrame = Bool::no;

        const auto xml = mxtest::toXml(score);
        const auto first = xml.find("print-frame=\"no\"");
        CHECK(first != std::string::npos);
        CHECK(xml.find("print-frame", first + 1) == std::string::npos);

        const auto out = mxtest::roundTrip(score);
        const auto &outDirection = out.parts.front().measures.front().staves.front().directions.front();
        REQUIRE(outDirection.chords.size() == 2);
        CHECK(Bool::no == outDirection.chords[0].printFrame);
        CHECK(Bool::no == outDirection.chords[1].printFrame);
    }
}

T_END;

// An empty kind text is different from an absent one: C major spelled with nothing.
TEST(harmonyKindTextEmptyRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;
    chord.text = "";

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<kind text=\"\">") != std::string::npos);

    const auto out = mxtest::roundTrip(score);
    CHECK(firstChord(out).text == std::optional<std::string>{""});
}

T_END;

TEST(harmonyKindTextAbsentIsNotWritten, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<kind>") != std::string::npos);
    CHECK(xml.find("<kind text=") == std::string::npos);

    const auto out = mxtest::roundTrip(score);
    CHECK(!firstChord(out).text.has_value());
}

T_END;

// B-flat spelled in solfege: the root text replaces the letter and the alter is still written.
TEST(harmonyRootTextRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::b;
    chord.rootAlter = -1;
    chord.rootText = "Si";
    chord.chordKind = ChordKind::major;

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<root-step text=\"Si\">B</root-step>") != std::string::npos);
    CHECK(xml.find("<root-alter>") != std::string::npos);

    const auto out = mxtest::roundTrip(score);
    const auto &outChord = firstChord(out);
    CHECK(outChord.rootText == std::optional<std::string>{"Si"});
    CHECK(Step::b == outChord.root);
    CHECK(-1 == outChord.rootAlter);
}

T_END;

// An empty root text is different from an absent one: nothing is printed for the root, which is how
// a chord symbol shows only its kind text, such as "rit.".
TEST(harmonyRootTextEmptyRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.rootText = "";
    chord.chordKind = ChordKind::none;
    chord.text = "rit.";

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<root-step text=\"\">C</root-step>") != std::string::npos);

    const auto out = mxtest::roundTrip(score);
    CHECK(firstChord(out).rootText == std::optional<std::string>{""});
}

T_END;

TEST(harmonyRootTextAbsentIsNotWritten, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<root-step>C</root-step>") != std::string::npos);
    CHECK(xml.find("<root-step text=") == std::string::npos);

    const auto out = mxtest::roundTrip(score);
    CHECK(!firstChord(out).rootText.has_value());
}

T_END;

TEST(harmonyBassTextRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;
    chord.bass = Step::g;
    chord.bassText = "Sol";

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<bass-step text=\"Sol\">G</bass-step>") != std::string::npos);

    const auto out = mxtest::roundTrip(score);
    const auto &outChord = firstChord(out);
    CHECK(Step::g == outChord.bass);
    CHECK(outChord.bassText == std::optional<std::string>{"Sol"});
    CHECK(!outChord.rootText.has_value());
}

T_END;

// The bass text belongs to a bass note, so without one there is nothing to write.
TEST(harmonyBassTextWithoutBassIsNotWritten, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;
    chord.bassText = "Sol";

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<bass") == std::string::npos);

    const auto out = mxtest::roundTrip(score);
    CHECK(!firstChord(out).bassText.has_value());
}

T_END;

// C over B-flat with an empty bass text: nothing is printed for the bass letter, and the alter is
// still written beside it.
TEST(harmonyBassTextEmptyRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;
    chord.bass = Step::b;
    chord.bassAlter = -1;
    chord.bassText = "";

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<bass-step text=\"\">B</bass-step>") != std::string::npos);
    CHECK(xml.find("<bass-alter>") != std::string::npos);

    const auto out = mxtest::roundTrip(score);
    const auto &outChord = firstChord(out);
    CHECK(outChord.bassText == std::optional<std::string>{""});
    CHECK(Step::b == outChord.bass);
    CHECK(-1 == outChord.bassAlter);
}

T_END;

TEST(harmonyBassTextAbsentIsNotWritten, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;
    chord.bass = Step::g;

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<bass-step>G</bass-step>") != std::string::npos);

    const auto out = mxtest::roundTrip(score);
    CHECK(!firstChord(out).bassText.has_value());
}

T_END;

// The root text belongs to a root, so a chord named by a numeral does not write it.
TEST(harmonyRootTextOnNumeralChordIsNotWritten, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.harmonyChordSource = HarmonyChordSource::numeral;
    chord.numeralRoot = 5;
    chord.chordKind = ChordKind::major;
    chord.rootText = "Do";

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<root") == std::string::npos);
    CHECK(xml.find("text=\"Do\"") == std::string::npos);

    const auto out = mxtest::roundTrip(score);
    const auto &outChord = firstChord(out);
    CHECK(HarmonyChordSource::numeral == outChord.harmonyChordSource);
    CHECK(!outChord.rootText.has_value());
}

T_END;

TEST(harmonyRootAndBassTextEquality, HarmonyExtrasApi)
{
    const ChordData base;

    ChordData withRootText;
    withRootText.rootText = "Do";
    CHECK(base != withRootText);

    ChordData withEmptyRootText;
    withEmptyRootText.rootText = "";
    CHECK(base != withEmptyRootText);

    ChordData withBassText;
    withBassText.bassText = "Sol";
    CHECK(base != withBassText);

    ChordData withEmptyBassText;
    withEmptyBassText.bassText = "";
    CHECK(base != withEmptyBassText);
}

T_END;

// C on G, written with the word "on" between the chord and its bass, and the bass printed below
// the chord.
TEST(harmonyBassSeparatorAndArrangementRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;
    chord.bass = Step::g;
    chord.bassAlter = -1;
    chord.bassSeparator = "on";
    chord.bassArrangement = BassArrangement::vertical;

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<bass arrangement=\"vertical\">") != std::string::npos);
    const auto separatorPos = xml.find("<bass-separator>on</bass-separator>");
    const auto stepPos = xml.find("<bass-step>G</bass-step>");
    const auto alterPos = xml.find("<bass-alter>");
    CHECK(separatorPos != std::string::npos);
    CHECK(stepPos != std::string::npos);
    CHECK(alterPos != std::string::npos);
    CHECK(separatorPos < stepPos);
    CHECK(stepPos < alterPos);

    const auto out = mxtest::roundTrip(score);
    const auto &outChord = firstChord(out);
    CHECK(Step::g == outChord.bass);
    CHECK(-1 == outChord.bassAlter);
    CHECK(outChord.bassSeparator == std::optional<std::string>{"on"});
    CHECK(BassArrangement::vertical == outChord.bassArrangement);
}

T_END;

TEST(harmonyBassArrangementEveryValueRoundTrip, HarmonyExtrasApi)
{
    const std::vector<std::pair<BassArrangement, std::string>> cases = {
        {BassArrangement::vertical, "vertical"},
        {BassArrangement::horizontal, "horizontal"},
        {BassArrangement::diagonal, "diagonal"},
    };

    for (const auto &[arrangement, wire] : cases)
    {
        auto score = makeScoreWithChord();
        auto &chord = chordOf(score);
        chord.root = Step::c;
        chord.chordKind = ChordKind::major;
        chord.bass = Step::e;
        chord.bassArrangement = arrangement;

        const auto xml = mxtest::toXml(score);
        CHECK(xml.find("<bass arrangement=\"" + wire + "\">") != std::string::npos);

        const auto out = mxtest::roundTrip(score);
        CHECK(arrangement == firstChord(out).bassArrangement);
    }
}

T_END;

TEST(harmonyBassSeparatorAndArrangementFromXml, HarmonyExtrasApi)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<score-partwise version="4.0">
  <part-list>
    <score-part id="P1">
      <part-name>P1</part-name>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes>
        <divisions>1</divisions>
      </attributes>
      <harmony>
        <root>
          <root-step>C</root-step>
        </root>
        <kind>major</kind>
        <bass arrangement="diagonal">
          <bass-separator>over</bass-separator>
          <bass-step>B</bass-step>
          <bass-alter>-1</bass-alter>
        </bass>
      </harmony>
    </measure>
  </part>
</score-partwise>
)";

    const auto score = mxtest::fromXml(xml);
    const auto &chord = firstChord(score);
    CHECK(Step::b == chord.bass);
    CHECK(-1 == chord.bassAlter);
    CHECK(chord.bassSeparator == std::optional<std::string>{"over"});
    CHECK(BassArrangement::diagonal == chord.bassArrangement);
}

T_END;

TEST(harmonyBassSeparatorAndArrangementAbsentIsNotWritten, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;
    chord.bass = Step::g;

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<bass>") != std::string::npos);
    CHECK(xml.find("arrangement") == std::string::npos);
    CHECK(xml.find("<bass-separator") == std::string::npos);

    const auto out = mxtest::roundTrip(score);
    const auto &outChord = firstChord(out);
    CHECK(!outChord.bassSeparator.has_value());
    CHECK(BassArrangement::unspecified == outChord.bassArrangement);
}

T_END;

// The separator and the arrangement belong to a bass note, so without one there is nothing to write.
TEST(harmonyBassSeparatorAndArrangementWithoutBassIsNotWritten, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;
    chord.bassSeparator = "on";
    chord.bassArrangement = BassArrangement::horizontal;

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<bass") == std::string::npos);
    CHECK(xml.find("arrangement") == std::string::npos);

    const auto out = mxtest::roundTrip(score);
    const auto &outChord = firstChord(out);
    CHECK(!outChord.bassSeparator.has_value());
    CHECK(BassArrangement::unspecified == outChord.bassArrangement);
}

T_END;

TEST(harmonyBassSeparatorAndArrangementEquality, HarmonyExtrasApi)
{
    const ChordData base;

    ChordData withSeparator;
    withSeparator.bassSeparator = "on";
    CHECK(base != withSeparator);

    ChordData withEmptySeparator;
    withEmptySeparator.bassSeparator = "";
    CHECK(base != withEmptySeparator);

    ChordData withArrangement;
    withArrangement.bassArrangement = BassArrangement::diagonal;
    CHECK(base != withArrangement);
}

T_END;

// Builds a font with only a family, so each piece of a chord symbol can carry a font of its own.
static FontData chordFontNamed(const std::string &family)
{
    FontData font;
    font.fontFamily.push_back(family);
    return font;
}

// The whole chord symbol prints in one font, written on <harmony>.
TEST(harmonyFontRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;
    chord.fontData = chordFontNamed("Times New Roman");
    chord.fontData.sizeType = FontSizeType::point;
    chord.fontData.sizePoint = 12.0;
    chord.fontData.weight = FontWeight::bold;

    const auto xml = mxtest::toXml(score);
    const auto harmonyStart = xml.find("<harmony");
    REQUIRE(harmonyStart != std::string::npos);
    const auto harmonyTag = xml.substr(harmonyStart, xml.find('>', harmonyStart) - harmonyStart);
    CHECK(harmonyTag.find("font-family=\"Times New Roman\"") != std::string::npos);
    CHECK(harmonyTag.find("font-weight=\"bold\"") != std::string::npos);

    const auto out = mxtest::roundTrip(score);
    const auto &outChord = firstChord(out);
    CHECK(chord.fontData == outChord.fontData);
    CHECK(ChordComponentFonts{} == outChord.componentFonts);
}

T_END;

// Each piece of a root chord with a bass, an inversion, and a degree prints in its own font.
TEST(harmonyRootChordComponentFontsRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.rootAlter = 1;
    chord.chordKind = ChordKind::minorSeventh;
    chord.text = "m7";
    chord.bass = Step::g;
    chord.bassAlter = -1;
    chord.bassSeparator = "/";
    chord.hasInversion = true;
    chord.inversion = 1;
    chord.componentFonts.root = chordFontNamed("Root Font");
    chord.componentFonts.rootAlter = chordFontNamed("Root Alter Font");
    chord.componentFonts.kind = chordFontNamed("Kind Font");
    chord.componentFonts.bass = chordFontNamed("Bass Font");
    chord.componentFonts.bassAlter = chordFontNamed("Bass Alter Font");
    chord.componentFonts.bassSeparator = chordFontNamed("Bass Separator Font");
    chord.componentFonts.inversion = chordFontNamed("Inversion Font");
    Extension extension;
    extension.extensionType = ExtensionType::add;
    extension.extensionNumber = ExtensionNumber::ninth;
    extension.extensionAlter = ExtensionAlter::sharp;
    extension.componentFonts.value = chordFontNamed("Degree Value Font");
    extension.componentFonts.alter = chordFontNamed("Degree Alter Font");
    extension.componentFonts.type = chordFontNamed("Degree Type Font");
    chord.extensions.push_back(extension);

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("font-family=\"Kind Font\">minor-seventh</kind>") != std::string::npos);
    CHECK(xml.find("<degree-alter font-family=\"Degree Alter Font\"") != std::string::npos);

    const auto out = mxtest::roundTrip(score);
    const auto &outChord = firstChord(out);
    CHECK(FontData{} == outChord.fontData);
    CHECK(chord.componentFonts == outChord.componentFonts);
    REQUIRE(outChord.extensions.size() == 1);
    CHECK(extension.componentFonts == outChord.extensions.front().componentFonts);
}

T_END;

TEST(harmonyNumeralComponentFontsRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.harmonyChordSource = HarmonyChordSource::numeral;
    chord.numeralRoot = 7;
    chord.numeralRootText = "VII";
    chord.hasNumeralAlter = true;
    chord.numeralAlter = -1;
    chord.chordKind = ChordKind::major;
    chord.componentFonts.numeralRoot = chordFontNamed("Numeral Font");
    chord.componentFonts.numeralAlter = chordFontNamed("Numeral Alter Font");

    const auto out = mxtest::roundTrip(score);
    CHECK(chord.componentFonts == firstChord(out).componentFonts);
}

T_END;

TEST(harmonyFunctionFontRoundTrip, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.harmonyChordSource = HarmonyChordSource::function;
    chord.functionText = "V";
    chord.chordKind = ChordKind::major;
    chord.componentFonts.function = chordFontNamed("Function Font");

    const auto out = mxtest::roundTrip(score);
    CHECK(chord.componentFonts == firstChord(out).componentFonts);
}

T_END;

TEST(harmonyFontUnspecifiedIsNotWritten, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &chord = chordOf(score);
    chord.root = Step::c;
    chord.rootAlter = 1;
    chord.chordKind = ChordKind::major;
    chord.bass = Step::g;
    chord.bassSeparator = "/";
    chord.extensions.emplace_back();

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("font-") == std::string::npos);
}

T_END;

// The chords of one <harmony> share its font; it comes from the first chord that states one.
TEST(harmonyFontMultiChord, HarmonyExtrasApi)
{
    auto score = makeScoreWithChord();
    auto &direction = score.parts.front().measures.front().staves.front().directions.front();
    direction.chords.emplace_back();
    direction.chords.emplace_back();
    for (auto &chord : direction.chords)
    {
        chord.root = Step::c;
        chord.chordKind = ChordKind::major;
    }
    direction.chords[1].fontData = chordFontNamed("Second");
    direction.chords[2].fontData = chordFontNamed("Third");

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("font-family=\"Second\"") != std::string::npos);
    CHECK(xml.find("Third") == std::string::npos);

    const auto out = mxtest::roundTrip(score);
    const auto &outDirection = out.parts.front().measures.front().staves.front().directions.front();
    REQUIRE(outDirection.chords.size() == 3);
    for (const auto &outChord : outDirection.chords)
    {
        CHECK(direction.chords[1].fontData == outChord.fontData);
    }
}

T_END;

TEST(harmonyComponentFontFromFile, HarmonyExtrasApi)
{
    const auto score = mxtest::MxFileRepository::loadFile("kind.3.0.xml");
    const auto &outChord = firstChord(score);
    REQUIRE(outChord.componentFonts.kind.fontFamily.size() == 1);
    CHECK_EQUAL("x", outChord.componentFonts.kind.fontFamily.front());
    CHECK(FontStyle::normal == outChord.componentFonts.kind.style);
    CHECK(FontData{} == outChord.fontData);
}

T_END;

#endif
