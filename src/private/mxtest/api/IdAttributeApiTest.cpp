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

#include <map>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

using namespace std;
using namespace mx::api;
using namespace mxtest;

// A one-part, one-measure score holding a single quarter note, ready for a test to hang ids on.
static ScoreData idAttributeMakeScore()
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

    NoteData note{};
    note.pitchData.step = Step::c;
    note.pitchData.octave = 4;
    note.durationData.durationTimeTicks = 4;
    note.durationData.durationName = DurationName::quarter;
    note.tickTimePosition = 0;
    staff.voices[0].notes.push_back(note);

    return score;
}

static MeasureData &idAttributeMeasure(ScoreData &score)
{
    return score.parts.back().measures.back();
}

static const MeasureData &idAttributeMeasure(const ScoreData &score)
{
    return score.parts.back().measures.back();
}

static NoteData &idAttributeNote(ScoreData &score)
{
    return idAttributeMeasure(score).staves.back().voices.at(0).notes.back();
}

static const NoteData &idAttributeNote(const ScoreData &score)
{
    return idAttributeMeasure(score).staves.back().voices.at(0).notes.back();
}

// The text of an id, or an empty string when there is none.
static std::string idAttributeText(const std::optional<Id> &id)
{
    return id.has_value() ? id->value() : std::string{};
}

// The <note> id, the reason for issue 399, plus the <measure> and <lyric> ids around it.
TEST(noteMeasureAndLyricIds, IdAttribute)
{
    auto score = idAttributeMakeScore();
    idAttributeMeasure(score).id = "m1";

    auto &note = idAttributeNote(score);
    note.id = "n1";

    LyricData lyric;
    lyric.text = "la";
    lyric.id = "ly1";
    note.lyrics.push_back(lyric);

    const auto xml = toXml(score);
    CHECK(xml.find("id=\"n1\"") != std::string::npos);

    const auto out = roundTrip(score);
    CHECK_EQUAL("m1", idAttributeText(idAttributeMeasure(out).id));

    const auto &onote = idAttributeNote(out);
    CHECK_EQUAL("n1", idAttributeText(onote.id));
    REQUIRE(onote.lyrics.size() == 1);
    CHECK_EQUAL("ly1", idAttributeText(onote.lyrics.front().id));
}

T_END;

// The ids on the elements that live in <attributes>, plus the <barline> id.
TEST(attributesAndBarlineIds, IdAttribute)
{
    auto score = idAttributeMakeScore();
    auto &measure = idAttributeMeasure(score);

    measure.timeSignature = TimeChoice{TimeSignatureData{}};
    measure.timeSignature.isImplicit = false;
    measure.timeSignature.id = "t1";

    KeyData key;
    key.fifths = 2;
    key.mode = KeyMode::major;
    key.id = "k1";
    measure.keys.push_back(key);

    ClefData clef;
    clef.setTreble();
    clef.id = "c1";
    measure.staves.back().clefs.push_back(clef);

    TransposeData transpose{-2, -1};
    transpose.id = "x1";
    measure.transpositions.push_back(transpose);

    BarlineData barline;
    barline.barlineType = BarlineType::lightHeavy;
    barline.location = HorizontalAlignment::right;
    barline.id = "b1";
    measure.barlines.push_back(barline);

    const auto out = roundTrip(score);
    const auto &omeasure = idAttributeMeasure(out);

    CHECK_EQUAL("t1", idAttributeText(omeasure.timeSignature.id));
    REQUIRE(omeasure.keys.size() == 1);
    CHECK_EQUAL("k1", idAttributeText(omeasure.keys.front().id));
    REQUIRE(omeasure.staves.back().clefs.size() == 1);
    CHECK_EQUAL("c1", idAttributeText(omeasure.staves.back().clefs.front().id));
    REQUIRE(omeasure.transpositions.size() == 1);
    CHECK_EQUAL("x1", idAttributeText(omeasure.transpositions.front().id));
    REQUIRE(omeasure.barlines.size() == 1);
    CHECK_EQUAL("b1", idAttributeText(omeasure.barlines.front().id));
}

T_END;

// A time signature that a later measure inherits carries no id: only the measure that states the
// <time> element owns it.
TEST(inheritedTimeSignatureHasNoId, IdAttribute)
{
    auto score = idAttributeMakeScore();
    auto &measure = idAttributeMeasure(score);
    measure.timeSignature = TimeChoice{TimeSignatureData{}};
    measure.timeSignature.isImplicit = false;
    measure.timeSignature.id = "t1";

    auto &part = score.parts.back();
    part.measures.push_back(part.measures.back());
    part.measures.back().timeSignature.isImplicit = true;
    part.measures.back().id = std::nullopt;

    const auto out = roundTrip(score);
    REQUIRE(out.parts.back().measures.size() == 2);
    CHECK_EQUAL("t1", idAttributeText(out.parts.back().measures.front().timeSignature.id));
    CHECK(!out.parts.back().measures.back().timeSignature.id.has_value());
}

T_END;

// The <direction> id and the ids of the direction-type elements mx::api models as their own types.
TEST(directionIds, IdAttribute)
{
    auto score = idAttributeMakeScore();
    auto &staff = idAttributeMeasure(score).staves.back();

    DirectionData direction;
    direction.tickTimePosition = 0;
    direction.id = "d1";

    WordsData words;
    words.text = "dolce";
    words.id = "w1";

    SymbolData symbol;
    symbol.smufl = "arrowBlackUp";
    symbol.id = "sy1";

    direction.directionTypes.emplace_back(
        DirectionChoice{std::vector<WordsChoice>{WordsChoice{words}, WordsChoice{symbol}}});

    RehearsalData rehearsal;
    rehearsal.text = "A";
    rehearsal.id = "r1";
    direction.directionTypes.emplace_back(DirectionChoice{rehearsal});

    WedgeStart wedgeStart;
    wedgeStart.wedgeType = WedgeType::crescendo;
    wedgeStart.id = "we1";
    direction.directionTypes.emplace_back(DirectionChoice{wedgeStart});

    SpannerStart bracketStart;
    bracketStart.id = "br1";
    direction.directionTypes.emplace_back(DirectionChoice::bracketStart(bracketStart));

    SpannerStart dashesStart;
    dashesStart.id = "da1";
    direction.directionTypes.emplace_back(DirectionChoice::dashesStart(dashesStart));

    OttavaStart ottavaStart;
    ottavaStart.ottavaType = OttavaType::o8va;
    ottavaStart.spannerStart.id = "o1";
    direction.directionTypes.emplace_back(DirectionChoice{ottavaStart});

    PedalLineData pedal{PedalLineKind::start};
    pedal.id = "p1";
    direction.directionTypes.emplace_back(DirectionChoice{pedal});

    SegnoData segno;
    segno.id = "sg1";
    direction.directionTypes.emplace_back(DirectionChoice{segno});

    CodaData coda;
    coda.id = "co1";
    direction.directionTypes.emplace_back(DirectionChoice{coda});

    direction.isSoundDataSpecified = true;
    direction.soundData.tempo = 120.0;
    direction.soundData.id = "so1";

    staff.directions.push_back(direction);

    const auto out = roundTrip(score);
    const auto &odirections = idAttributeMeasure(out).staves.back().directions;
    REQUIRE(odirections.size() == 1);
    const auto &odirection = odirections.front();

    CHECK_EQUAL("d1", idAttributeText(odirection.id));
    CHECK_EQUAL("so1", idAttributeText(odirection.soundData.id));

    std::optional<Id> foundWords;
    std::optional<Id> foundSymbol;
    std::optional<Id> foundRehearsal;
    std::optional<Id> foundWedge;
    std::optional<Id> foundBracket;
    std::optional<Id> foundDashes;
    std::optional<Id> foundOttava;
    std::optional<Id> foundPedal;
    std::optional<Id> foundSegno;
    std::optional<Id> foundCoda;

    for (const auto &choice : odirection.directionTypes)
    {
        switch (choice.kind())
        {
        case DirectionChoice::Kind::wordsRun:
            for (const auto &item : choice.wordsRun())
            {
                if (item.isWords())
                {
                    foundWords = item.words().id;
                }
                else if (item.isSymbol())
                {
                    foundSymbol = item.symbol().id;
                }
            }
            break;
        case DirectionChoice::Kind::rehearsal:
            foundRehearsal = choice.rehearsal().id;
            break;
        case DirectionChoice::Kind::wedgeStart:
            foundWedge = choice.wedgeStart().id;
            break;
        case DirectionChoice::Kind::bracketStart:
            foundBracket = choice.bracketStart().id;
            break;
        case DirectionChoice::Kind::dashesStart:
            foundDashes = choice.dashesStart().id;
            break;
        case DirectionChoice::Kind::ottavaStart:
            foundOttava = choice.ottavaStart().spannerStart.id;
            break;
        case DirectionChoice::Kind::pedal:
            foundPedal = choice.pedal().id;
            break;
        case DirectionChoice::Kind::segno:
            foundSegno = choice.segno().id;
            break;
        case DirectionChoice::Kind::coda:
            foundCoda = choice.coda().id;
            break;
        default:
            break;
        }
    }

    CHECK_EQUAL("w1", idAttributeText(foundWords));
    CHECK_EQUAL("sy1", idAttributeText(foundSymbol));
    CHECK_EQUAL("r1", idAttributeText(foundRehearsal));
    CHECK_EQUAL("we1", idAttributeText(foundWedge));
    CHECK_EQUAL("br1", idAttributeText(foundBracket));
    CHECK_EQUAL("da1", idAttributeText(foundDashes));
    CHECK_EQUAL("o1", idAttributeText(foundOttava));
    CHECK_EQUAL("p1", idAttributeText(foundPedal));
    CHECK_EQUAL("sg1", idAttributeText(foundSegno));
    CHECK_EQUAL("co1", idAttributeText(foundCoda));
}

T_END;

// The ids on the note-attached elements: <slur>, <tuplet> and a let-ring <tied>.
TEST(notationIds, IdAttribute)
{
    auto score = idAttributeMakeScore();
    auto &staff = idAttributeMeasure(score).staves.back();
    auto &notes = staff.voices.at(0).notes;

    NoteData second = notes.back();
    second.tickTimePosition = 4;
    notes.push_back(second);

    CurveStart slurStart{CurveType::slur};
    slurStart.id = "s1";
    notes.front().noteAttachmentData.curveStarts.push_back(slurStart);

    CurveStop slurStop{CurveType::slur};
    slurStop.id = "s2";
    notes.back().noteAttachmentData.curveStops.push_back(slurStop);

    TupletStart tupletStart;
    tupletStart.actualNumber = 3;
    tupletStart.actualDurationName = DurationName::quarter;
    tupletStart.normalNumber = 2;
    tupletStart.normalDurationName = DurationName::quarter;
    tupletStart.id = "tu1";
    notes.front().noteAttachmentData.tupletStarts.push_back(tupletStart);

    TupletStop tupletStop;
    tupletStop.id = "tu2";
    notes.back().noteAttachmentData.tupletStops.push_back(tupletStop);

    TieLetRing letRing;
    letRing.id = "lr1";
    notes.back().tieLetRing = letRing;

    const auto out = roundTrip(score);
    const auto &onotes = idAttributeMeasure(out).staves.back().voices.at(0).notes;
    REQUIRE(onotes.size() == 2);

    REQUIRE(onotes.front().noteAttachmentData.curveStarts.size() == 1);
    CHECK_EQUAL("s1", idAttributeText(onotes.front().noteAttachmentData.curveStarts.front().id));
    REQUIRE(onotes.back().noteAttachmentData.curveStops.size() == 1);
    CHECK_EQUAL("s2", idAttributeText(onotes.back().noteAttachmentData.curveStops.front().id));

    REQUIRE(onotes.front().noteAttachmentData.tupletStarts.size() == 1);
    CHECK_EQUAL("tu1", idAttributeText(onotes.front().noteAttachmentData.tupletStarts.front().id));
    REQUIRE(onotes.back().noteAttachmentData.tupletStops.size() == 1);
    CHECK_EQUAL("tu2", idAttributeText(onotes.back().noteAttachmentData.tupletStops.front().id));

    REQUIRE(onotes.back().tieLetRing.has_value());
    CHECK_EQUAL("lr1", idAttributeText(onotes.back().tieLetRing->id));
}

T_END;

// The <figured-bass> id.
TEST(figuredBassId, IdAttribute)
{
    auto score = idAttributeMakeScore();
    auto &staff = idAttributeMeasure(score).staves.back();

    FigureData figure;
    figure.figureNumber = "6";

    FiguredBassData figuredBass;
    figuredBass.figures.push_back(figure);
    figuredBass.id = "fb1";

    DirectionData direction;
    direction.tickTimePosition = 0;
    direction.placement = Placement::below;
    direction.figuredBasses.push_back(figuredBass);
    staff.directions.push_back(direction);

    const auto out = roundTrip(score);
    const auto &odirections = idAttributeMeasure(out).staves.back().directions;
    REQUIRE(odirections.size() == 1);
    REQUIRE(odirections.front().figuredBasses.size() == 1);
    CHECK_EQUAL("fb1", idAttributeText(odirections.front().figuredBasses.front().id));
}

T_END;

// Every opening tag named tagName in xml, e.g. each `<credit ...>`, so a test can look at one
// element's attributes without matching a child whose name starts the same way.
static std::vector<std::string> idAttributeOpeningTags(const std::string &xml, const std::string &tagName)
{
    std::vector<std::string> tags;
    const std::string open = "<" + tagName;
    auto pos = xml.find(open);
    while (pos != std::string::npos)
    {
        const auto after = pos + open.size();
        const auto end = xml.find('>', after);
        if (end == std::string::npos)
        {
            break;
        }

        const char next = xml[after];
        if (next == ' ' || next == '>' || next == '/')
        {
            tags.push_back(xml.substr(pos, end - pos + 1));
        }

        pos = xml.find(open, end);
    }
    return tags;
}

// The <credit> id lives on the credit as a whole: a text credit with a continuation and an image
// credit each carry one, and the id is written on <credit>, not on its children.
TEST(creditIds, IdAttribute)
{
    auto score = idAttributeMakeScore();

    PageTextData text;
    text.text = "Sonata";
    text.pageNumber = 1;
    text.creditTypes = {"title"};
    PageTextSegment continuation;
    continuation.text = " in C";
    text.continuations.push_back(continuation);
    text.id = "cr1";
    score.pageTextItems.push_back(text);

    PageImageData image;
    image.source = "logo.png";
    image.type = "image/png";
    image.pageNumber = 1;
    image.id = "cr2";
    score.pageImageItems.push_back(image);

    const auto xml = toXml(score);
    const auto credits = idAttributeOpeningTags(xml, "credit");
    REQUIRE(credits.size() == 2);
    CHECK(credits.at(0).find("id=\"cr1\"") != std::string::npos);
    CHECK(credits.at(1).find("id=\"cr2\"") != std::string::npos);

    const auto words = idAttributeOpeningTags(xml, "credit-words");
    REQUIRE(words.size() == 2);
    for (const auto &tag : words)
    {
        CHECK(tag.find(" id=") == std::string::npos);
    }

    const auto images = idAttributeOpeningTags(xml, "credit-image");
    REQUIRE(images.size() == 1);
    CHECK(images.front().find(" id=") == std::string::npos);

    const auto out = roundTrip(score);
    REQUIRE(out.pageTextItems.size() == 1);
    CHECK_EQUAL("cr1", idAttributeText(out.pageTextItems.front().id));
    CHECK_EQUAL(1, static_cast<int>(out.pageTextItems.front().continuations.size()));
    REQUIRE(out.pageImageItems.size() == 1);
    CHECK_EQUAL("cr2", idAttributeText(out.pageImageItems.front().id));
}

T_END;

// A credit without an id does not write an id attribute, and reads back without one.
TEST(creditWithoutIdHasNoId, IdAttribute)
{
    auto score = idAttributeMakeScore();

    PageTextData text;
    text.text = "Sonata";
    text.pageNumber = 1;
    score.pageTextItems.push_back(text);

    PageImageData image;
    image.source = "logo.png";
    image.type = "image/png";
    image.pageNumber = 1;
    score.pageImageItems.push_back(image);

    const auto xml = toXml(score);
    const auto credits = idAttributeOpeningTags(xml, "credit");
    REQUIRE(credits.size() == 2);
    for (const auto &tag : credits)
    {
        CHECK(tag.find(" id=") == std::string::npos);
    }

    const auto out = roundTrip(score);
    REQUIRE(out.pageTextItems.size() == 1);
    CHECK(!out.pageTextItems.front().id.has_value());
    REQUIRE(out.pageImageItems.size() == 1);
    CHECK(!out.pageImageItems.front().id.has_value());
}

T_END;

// Two credits that differ only by id are not equal.
TEST(creditIdTakesPartInEquality, IdAttribute)
{
    PageTextData text;
    text.text = "Sonata";
    PageTextData otherText = text;
    CHECK(text == otherText);
    otherText.id = "cr1";
    CHECK(text != otherText);

    PageImageData image;
    image.source = "logo.png";
    PageImageData otherImage = image;
    CHECK(image == otherImage);
    otherImage.id = "cr2";
    CHECK(image != otherImage);
}

T_END;

// A credit id that breaks the XML name rules is reported when the score is written.
TEST(scrubbedCreditIdIsReported, IdAttribute)
{
    auto score = idAttributeMakeScore();

    PageTextData text;
    text.text = "Sonata";
    text.pageNumber = 1;
    text.id = "1bad";
    score.pageTextItems.push_back(text);

    Diagnostics diagnostics;
    const auto result = fromScore(score, diagnostics);
    REQUIRE(result.ok());
    REQUIRE(diagnostics.all().size() == 1);
    const auto &diagnostic = diagnostics.all().front();
    CHECK(Severity::warning == diagnostic.severity);
    CHECK(DiagnosticCode::invalidValue == diagnostic.code);
    CHECK_EQUAL("id \"1bad\" is not a valid id; using \"bad\"", diagnostic.message);

    const auto out = roundTrip(score);
    REQUIRE(out.pageTextItems.size() == 1);
    CHECK_EQUAL("bad", idAttributeText(out.pageTextItems.front().id));
}

T_END;

// Reading ids straight off a MusicXML source.
TEST(idsAreReadFromSourceXml, IdAttribute)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE score-partwise PUBLIC "-//Recordare//DTD MusicXML 4.0 Partwise//EN" "http://www.musicxml.org/dtds/partwise.dtd">
<score-partwise version="4.0">
  <credit page="1" id="cr1">
    <credit-type>title</credit-type>
    <credit-words>Sonata</credit-words>
  </credit>
  <credit page="1" id="cr2">
    <credit-image source="logo.png" type="image/png"/>
  </credit>
  <part-list>
    <score-part id="P1">
      <part-name>Music</part-name>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1" id="m1">
      <attributes>
        <divisions>1</divisions>
        <key id="k1">
          <fifths>0</fifths>
        </key>
        <time id="t1">
          <beats>4</beats>
          <beat-type>4</beat-type>
        </time>
        <clef id="c1">
          <sign>G</sign>
          <line>2</line>
        </clef>
      </attributes>
      <harmony id="h1">
        <root>
          <root-step>C</root-step>
        </root>
        <kind>major</kind>
        <frame id="f1">
          <frame-strings>6</frame-strings>
          <frame-frets>4</frame-frets>
          <frame-note>
            <string>1</string>
            <fret>0</fret>
          </frame-note>
        </frame>
      </harmony>
      <note id="n1">
        <pitch>
          <step>C</step>
          <octave>4</octave>
        </pitch>
        <duration>4</duration>
        <type>whole</type>
      </note>
      <barline location="right" id="b1">
        <bar-style>light-heavy</bar-style>
      </barline>
    </measure>
  </part>
</score-partwise>)";

    const auto score = fromXml(xml);
    REQUIRE(score.parts.size() == 1);
    REQUIRE(score.pageTextItems.size() == 1);
    CHECK_EQUAL("cr1", idAttributeText(score.pageTextItems.front().id));
    REQUIRE(score.pageImageItems.size() == 1);
    CHECK_EQUAL("cr2", idAttributeText(score.pageImageItems.front().id));
    const auto &measure = score.parts.front().measures.front();

    CHECK_EQUAL("m1", idAttributeText(measure.id));
    CHECK_EQUAL("t1", idAttributeText(measure.timeSignature.id));
    REQUIRE(measure.keys.size() == 1);
    CHECK_EQUAL("k1", idAttributeText(measure.keys.front().id));
    REQUIRE(measure.staves.front().clefs.size() == 1);
    CHECK_EQUAL("c1", idAttributeText(measure.staves.front().clefs.front().id));
    REQUIRE(measure.barlines.size() == 1);
    CHECK_EQUAL("b1", idAttributeText(measure.barlines.front().id));

    const auto &notes = measure.staves.front().voices.at(0).notes;
    REQUIRE(notes.size() == 1);
    CHECK_EQUAL("n1", idAttributeText(notes.front().id));

    const auto &directions = measure.staves.front().directions;
    REQUIRE(directions.size() == 1);
    CHECK_EQUAL("h1", idAttributeText(directions.front().harmonyId));
    REQUIRE(directions.front().chords.size() == 1);
    CHECK_EQUAL("f1", idAttributeText(directions.front().chords.front().frameData.id));
}

T_END;

// The text between each <measure and the next, in file order: every measure of every part.
static std::vector<std::string> idAttributeMeasureTexts(const std::string &xml)
{
    std::vector<std::string> measures;
    auto pos = xml.find("<measure ");
    while (pos != std::string::npos)
    {
        const auto next = xml.find("<measure ", pos + 1);
        measures.push_back(xml.substr(pos, next == std::string::npos ? std::string::npos : next - pos));
        pos = next;
    }
    return measures;
}

static int idAttributeCount(const std::string &text, const std::string &what)
{
    int count = 0;
    for (auto pos = text.find(what); pos != std::string::npos; pos = text.find(what, pos + 1))
    {
        ++count;
    }
    return count;
}

// A print id is enough on its own to write a <print>.
TEST(printIdAlone, IdAttribute)
{
    auto score = idAttributeMakeScore();
    idAttributeMeasure(score).printId = "pr1";

    const auto xml = toXml(score);
    CHECK(xml.find("<print id=\"pr1\"") != std::string::npos);

    const auto out = roundTrip(score);
    CHECK_EQUAL("pr1", idAttributeText(idAttributeMeasure(out).printId));
}

T_END;

// Each part writes its own <print>, so each part keeps its own print id. The id shares the one
// <print> of the measure with the system break and the measure numbering.
TEST(printIdPerPart, IdAttribute)
{
    auto score = idAttributeMakeScore();
    {
        auto &measure = idAttributeMeasure(score);
        measure.measureNumbering = MeasureNumbering::system;
        score.parts.back().measures.push_back(measure);
    }
    score.parts.push_back(score.parts.back());
    score.parts.back().name = "P2";
    score.parts.back().uniqueId = "P2";

    for (size_t partIndex = 0; partIndex < score.parts.size(); ++partIndex)
    {
        auto &measures = score.parts.at(partIndex).measures;
        for (size_t measureIndex = 0; measureIndex < measures.size(); ++measureIndex)
        {
            measures.at(measureIndex).printId =
                "p" + std::to_string(partIndex + 1) + "m" + std::to_string(measureIndex + 1);
        }
    }

    SystemData system;
    system.firstMeasureIndex = 1;
    score.systems.push_back(system);

    const auto xml = toXml(score);
    const auto measureTexts = idAttributeMeasureTexts(xml);
    REQUIRE(measureTexts.size() == 4);
    for (const auto &measureText : measureTexts)
    {
        CHECK_EQUAL(1, idAttributeCount(measureText, "<print"));
        CHECK_EQUAL(1, idAttributeCount(measureText, "<measure-numbering"));
    }
    CHECK_EQUAL(2, idAttributeCount(xml, "new-system=\"yes\""));

    const auto out = roundTrip(score);
    REQUIRE(out.parts.size() == 2);
    for (size_t partIndex = 0; partIndex < out.parts.size(); ++partIndex)
    {
        const auto &measures = out.parts.at(partIndex).measures;
        REQUIRE(measures.size() == 2);
        for (size_t measureIndex = 0; measureIndex < measures.size(); ++measureIndex)
        {
            const auto expected = "p" + std::to_string(partIndex + 1) + "m" + std::to_string(measureIndex + 1);
            CHECK_EQUAL(expected, idAttributeText(measures.at(measureIndex).printId));
        }
    }
    REQUIRE(!out.systems.empty());
    CHECK_EQUAL(1, out.systems.back().firstMeasureIndex);
}

T_END;

// A print id that breaks the XML name rules is scrubbed and reported when it is written.
TEST(invalidPrintIdIsReported, IdAttribute)
{
    auto score = idAttributeMakeScore();
    idAttributeMeasure(score).printId = "1bad";

    Diagnostics diagnostics;
    auto docResult = fromScore(score, diagnostics);
    REQUIRE(docResult.ok());
    int invalidCount = 0;
    for (const auto &diagnostic : diagnostics.all())
    {
        if (diagnostic.code == DiagnosticCode::invalidValue)
        {
            ++invalidCount;
            CHECK(diagnostic.message.find("\"1bad\"") != std::string::npos);
        }
    }
    CHECK_EQUAL(1, invalidCount);

    const auto out = roundTrip(score);
    CHECK_EQUAL("bad", idAttributeText(idAttributeMeasure(out).printId));
}

T_END;

// The id of a multi-measure rest is the id of its <measure-style>.
TEST(multiMeasureRestId, IdAttribute)
{
    auto score = idAttributeMakeScore();
    MultiMeasureRestData rest{3};
    rest.id = "mr1";
    idAttributeMeasure(score).multiMeasureRest = rest;

    const auto xml = toXml(score);
    CHECK(xml.find("<measure-style id=\"mr1\"") != std::string::npos);

    const auto out = roundTrip(score);
    const auto &outRest = idAttributeMeasure(out).multiMeasureRest;
    REQUIRE(outRest.has_value());
    CHECK_EQUAL("mr1", idAttributeText(outRest->id));
    CHECK(outRest == rest);
}

T_END;

// A measure holds one print id. A second <print> id in the same measure is reported and not read.
TEST(earlierPrintIdIsDropped, IdAttribute)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE score-partwise PUBLIC "-//Recordare//DTD MusicXML 4.0 Partwise//EN" "http://www.musicxml.org/dtds/partwise.dtd">
<score-partwise version="4.0">
  <part-list>
    <score-part id="P1">
      <part-name>Music</part-name>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <print id="pr1"/>
      <attributes>
        <divisions>1</divisions>
      </attributes>
      <print id="pr2"/>
      <note>
        <pitch>
          <step>C</step>
          <octave>4</octave>
        </pitch>
        <duration>4</duration>
        <type>whole</type>
      </note>
    </measure>
  </part>
</score-partwise>)";

    std::istringstream iss{xml};
    auto docResult = MusicXml::fromStream(iss);
    REQUIRE(docResult.ok());
    Diagnostics diagnostics;
    const auto scoreResult = getScore(std::move(docResult).value(), diagnostics);
    REQUIRE(scoreResult.ok());
    const auto &measure = scoreResult.value().parts.front().measures.front();
    CHECK_EQUAL("pr2", idAttributeText(measure.printId));

    int droppedCount = 0;
    for (const auto &diagnostic : diagnostics.all())
    {
        if (diagnostic.code == DiagnosticCode::droppedData)
        {
            ++droppedCount;
            CHECK(diagnostic.message.find("\"pr1\"") != std::string::npos);
        }
    }
    CHECK_EQUAL(1, droppedCount);
}

T_END;

// A direction with chords holding a harmony id and a frame id, ready for a test to adjust.
static DirectionData idAttributeHarmonyDirection()
{
    DirectionData direction;
    direction.tickTimePosition = 0;
    direction.harmonyId = "h1";

    ChordData first;
    first.root = Step::c;
    first.chordKind = ChordKind::major;
    first.hasFrameData = true;
    first.frameData.id = "f1";
    direction.chords.push_back(first);

    ChordData second;
    second.root = Step::g;
    second.chordKind = ChordKind::dominant;
    direction.chords.push_back(second);

    return direction;
}

// All of a direction's chords are written into one <harmony>, so the harmony id is written once.
TEST(harmonyAndFrameIds, IdAttribute)
{
    auto score = idAttributeMakeScore();
    idAttributeMeasure(score).staves.back().directions.push_back(idAttributeHarmonyDirection());

    const auto xml = toXml(score);
    CHECK_EQUAL(1, idAttributeCount(xml, "<harmony"));
    CHECK_EQUAL(1, idAttributeCount(xml, "<harmony id=\"h1\""));
    CHECK_EQUAL(1, idAttributeCount(xml, "<frame id=\"f1\""));
    CHECK_EQUAL(0, idAttributeCount(xml, "<frame>"));

    const auto out = roundTrip(score);
    const auto &odirections = idAttributeMeasure(out).staves.back().directions;
    REQUIRE(odirections.size() == 1);
    CHECK_EQUAL("h1", idAttributeText(odirections.front().harmonyId));
    REQUIRE(odirections.front().chords.size() == 2);
    CHECK(odirections.front().chords.front().hasFrameData);
    CHECK_EQUAL("f1", idAttributeText(odirections.front().chords.front().frameData.id));
}

T_END;

// The harmony id and the frame id take part in equality.
TEST(harmonyAndFrameIdEquality, IdAttribute)
{
    const auto direction = idAttributeHarmonyDirection();

    auto otherHarmonyId = direction;
    otherHarmonyId.harmonyId = "h2";
    CHECK(direction != otherHarmonyId);

    auto otherFrameId = direction;
    otherFrameId.chords.front().frameData.id = "f2";
    CHECK(direction.chords.front().frameData != otherFrameId.chords.front().frameData);
    CHECK(direction != otherFrameId);

    CHECK(direction == idAttributeHarmonyDirection());
}

T_END;

// A <harmony> has one <frame>, so when two chords have frames that differ only by id, one id is lost.
TEST(differentFrameIdIsReported, IdAttribute)
{
    auto score = idAttributeMakeScore();
    auto direction = idAttributeHarmonyDirection();
    direction.chords.back().hasFrameData = true;
    direction.chords.back().frameData = direction.chords.front().frameData;
    direction.chords.back().frameData.id = "f2";
    idAttributeMeasure(score).staves.back().directions.push_back(direction);

    Diagnostics diagnostics;
    REQUIRE(fromScore(score, diagnostics).ok());
    REQUIRE(diagnostics.all().size() == 1);
    CHECK(DiagnosticCode::droppedData == diagnostics.all().front().code);
    CHECK_EQUAL("the chords of a harmony have different frames; only the frame of chord 2 is written",
                diagnostics.all().front().message);

    const auto xml = toXml(score);
    CHECK_EQUAL(0, idAttributeCount(xml, "<frame id=\"f1\""));
    CHECK_EQUAL(1, idAttributeCount(xml, "<frame id=\"f2\""));
}

T_END;

// A harmony id needs a <harmony> to live on, and a direction without chords does not write one.
TEST(harmonyIdWithoutChordsIsReported, IdAttribute)
{
    auto score = idAttributeMakeScore();
    DirectionData direction;
    direction.tickTimePosition = 0;
    direction.harmonyId = "h1";
    WordsData words;
    words.text = "dolce";
    direction.directionTypes.emplace_back(DirectionChoice{std::vector<WordsChoice>{WordsChoice{words}}});
    idAttributeMeasure(score).staves.back().directions.push_back(direction);

    Diagnostics diagnostics;
    auto docResult = fromScore(score, diagnostics);
    REQUIRE(docResult.ok());
    int droppedCount = 0;
    for (const auto &diagnostic : diagnostics.all())
    {
        if (diagnostic.code == DiagnosticCode::droppedData)
        {
            ++droppedCount;
            CHECK(diagnostic.message.find("\"h1\"") != std::string::npos);
        }
    }
    CHECK_EQUAL(1, droppedCount);

    const auto xml = toXml(score);
    CHECK(xml.find("h1") == std::string::npos);
}

T_END;

// A harmony id or a frame id that breaks the XML name rules is scrubbed and reported when it is
// written.
TEST(invalidHarmonyAndFrameIdsAreReported, IdAttribute)
{
    auto score = idAttributeMakeScore();
    auto direction = idAttributeHarmonyDirection();
    direction.harmonyId = "1bad";
    direction.chords.front().frameData.id = "2frame";
    idAttributeMeasure(score).staves.back().directions.push_back(direction);

    Diagnostics diagnostics;
    auto docResult = fromScore(score, diagnostics);
    REQUIRE(docResult.ok());
    int invalidCount = 0;
    bool isHarmonyReported = false;
    bool isFrameReported = false;
    for (const auto &diagnostic : diagnostics.all())
    {
        if (diagnostic.code == DiagnosticCode::invalidValue)
        {
            ++invalidCount;
            isHarmonyReported = isHarmonyReported || diagnostic.message.find("\"1bad\"") != std::string::npos;
            isFrameReported = isFrameReported || diagnostic.message.find("\"2frame\"") != std::string::npos;
        }
    }
    CHECK_EQUAL(2, invalidCount);
    CHECK(isHarmonyReported);
    CHECK(isFrameReported);

    const auto out = roundTrip(score);
    const auto &odirections = idAttributeMeasure(out).staves.back().directions;
    REQUIRE(odirections.size() == 1);
    CHECK_EQUAL("bad", idAttributeText(odirections.front().harmonyId));
    REQUIRE(!odirections.front().chords.empty());
    CHECK_EQUAL("frame", idAttributeText(odirections.front().chords.front().frameData.id));
}

T_END;

// An id that breaks the XML name rules is scrubbed as the Id is built, so the api and the file
// always hold the same text.
TEST(idsAreScrubbedWhenBuilt, IdAttribute)
{
    CHECK_EQUAL("n1", Id{"n1"}.value());
    CHECK_EQUAL("measure-1.a_b", Id{"measure-1.a_b"}.value());

    // Characters the rules do not allow are dropped.
    CHECK_EQUAL("blindmice", Id{"3 blind mice"}.value());

    // An id cannot start with a digit, a hyphen, or a dot.
    CHECK_EQUAL("abc", Id{"1abc"}.value());
    CHECK_EQUAL("abc", Id{"-abc"}.value());

    // Nothing usable left, so the id becomes "X".
    CHECK_EQUAL("X", Id{""}.value());
    CHECK_EQUAL("X", Id{"!!!"}.value());
}

T_END;

// Compare the id you built with the text you gave it to find out whether the text was legal.
TEST(scrubbingIsVisibleToTheCaller, IdAttribute)
{
    const std::string wanted = "3 blind mice";
    const auto id = Id{wanted};
    CHECK(id.value() != wanted);

    const std::string legal = "n1";
    CHECK(Id{legal}.value() == legal);
}

T_END;

// A scrubbed id reaches the file scrubbed, and reads back the same way.
TEST(scrubbedIdRoundTrips, IdAttribute)
{
    auto score = idAttributeMakeScore();
    idAttributeNote(score).id = "3 blind mice";

    const auto xml = toXml(score);
    CHECK(xml.find("id=\"blindmice\"") != std::string::npos);

    const auto out = roundTrip(score);
    CHECK_EQUAL("blindmice", idAttributeText(idAttributeNote(out).id));
}

T_END;

// Each beam keeps its own id. A beam without an id stays without one.
TEST(beamIds, IdAttribute)
{
    auto score = idAttributeMakeScore();
    auto &note = idAttributeNote(score);
    note.durationData.durationName = DurationName::eighth;
    note.durationData.durationTimeTicks = 2;

    BeamData eighthBeam{Beam::begin};
    eighthBeam.id = "b1";
    note.beams.push_back(eighthBeam);
    note.beams.push_back(Beam::forwardBroken);

    const auto xml = toXml(score);
    CHECK(xml.find("id=\"b1\">begin</beam>") != std::string::npos);

    const auto out = roundTrip(score);
    const auto &onote = idAttributeNote(out);
    REQUIRE(onote.beams.size() == 2);
    CHECK(Beam::begin == onote.beams.at(0).value);
    CHECK_EQUAL("b1", idAttributeText(onote.beams.at(0).id));
    CHECK(Beam::forwardBroken == onote.beams.at(1).value);
    CHECK(!onote.beams.at(1).id.has_value());
    CHECK(onote.beams == note.beams);
}

T_END;

// Beams listed out of order in the file are sorted by number, and each id stays with its beam.
TEST(beamIdsFollowTheBeamNumber, IdAttribute)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE score-partwise PUBLIC "-//Recordare//DTD MusicXML 4.0 Partwise//EN" "http://www.musicxml.org/dtds/partwise.dtd">
<score-partwise version="4.0">
  <part-list>
    <score-part id="P1">
      <part-name>Music</part-name>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes>
        <divisions>4</divisions>
      </attributes>
      <note>
        <pitch>
          <step>C</step>
          <octave>4</octave>
        </pitch>
        <duration>1</duration>
        <type>16th</type>
        <beam number="2" id="sixteenth">forward hook</beam>
        <beam number="1" id="eighth">begin</beam>
      </note>
    </measure>
  </part>
</score-partwise>)";

    const auto score = fromXml(xml);
    REQUIRE(score.parts.size() == 1);
    const auto &notes = score.parts.front().measures.front().staves.front().voices.at(0).notes;
    REQUIRE(notes.size() == 1);
    const auto &beams = notes.front().beams;
    REQUIRE(beams.size() == 2);
    CHECK(Beam::begin == beams.at(0).value);
    CHECK_EQUAL("eighth", idAttributeText(beams.at(0).id));
    CHECK(Beam::forwardBroken == beams.at(1).value);
    CHECK_EQUAL("sixteenth", idAttributeText(beams.at(1).id));
}

T_END;

// A beam id that breaks the XML name rules is scrubbed and reported when it is written.
TEST(invalidBeamIdIsReported, IdAttribute)
{
    auto score = idAttributeMakeScore();
    auto &note = idAttributeNote(score);
    note.durationData.durationName = DurationName::eighth;
    note.durationData.durationTimeTicks = 2;
    BeamData beam{Beam::begin};
    beam.id = "1bad";
    note.beams.push_back(beam);

    Diagnostics diagnostics;
    auto docResult = fromScore(score, diagnostics);
    REQUIRE(docResult.ok());
    int invalidCount = 0;
    for (const auto &diagnostic : diagnostics.all())
    {
        if (diagnostic.code == DiagnosticCode::invalidValue)
        {
            ++invalidCount;
            CHECK(diagnostic.message.find("\"1bad\"") != std::string::npos);
        }
    }
    CHECK_EQUAL(1, invalidCount);

    const auto out = roundTrip(score);
    const auto &onote = idAttributeNote(out);
    REQUIRE(onote.beams.size() == 1);
    CHECK_EQUAL("bad", idAttributeText(onote.beams.front().id));
}

T_END;

// Two notes whose beams differ only in id are not equal.
TEST(beamIdTakesPartInEquality, IdAttribute)
{
    NoteData first;
    first.beams.push_back(Beam::begin);
    NoteData second = first;
    CHECK(first == second);

    second.beams.front().id = "b1";
    CHECK(first != second);
    CHECK(first.beams.front() != second.beams.front());
    CHECK(first.beams.front().value == second.beams.front().value);
}

T_END;

// Id behaves like any other value: copy it, assign it, compare it, sort it, hash it.
TEST(idBehavesLikeAValue, IdAttribute)
{
    const Id first{"n1"};
    const Id copy = first;
    CHECK(first == copy);
    CHECK(!(first != copy));

    Id assigned{"other"};
    assigned = first;
    CHECK(first == assigned);
    CHECK_EQUAL("n1", assigned.value());

    // Assigning does not tie the two together.
    assigned = Id{"n2"};
    CHECK_EQUAL("n1", first.value());
    CHECK(first != assigned);

    // Equality is by text, not by where the id came from.
    CHECK(Id{"n1"} == Id{"n1"});
    CHECK(Id{"n1"} != Id{"n2"});

    // Ordering is by text.
    CHECK(Id{"a"} < Id{"b"});
    CHECK(Id{"b"} > Id{"a"});
    CHECK(Id{"a"} <= Id{"a"});
    CHECK(Id{"a"} >= Id{"a"});

    // Equal ids hash the same.
    const std::hash<Id> hasher;
    CHECK(hasher(Id{"n1"}) == hasher(copy));

    // So an Id works as a key in either kind of map.
    std::map<Id, int> ordered;
    ordered[Id{"n2"}] = 2;
    ordered[Id{"n1"}] = 1;
    REQUIRE(ordered.size() == 2);
    CHECK_EQUAL("n1", ordered.begin()->first.value());
    CHECK_EQUAL(1, ordered.at(Id{"n1"}));

    std::unordered_map<Id, int> hashed;
    hashed[Id{"n1"}] = 1;
    CHECK_EQUAL(1, hashed.at(Id{"n1"}));

    // A moved-from Id is still readable.
    Id source{"n3"};
    const Id moved = std::move(source);
    CHECK_EQUAL("n3", moved.value());
    CHECK(!source.value().empty());
}

T_END;

#endif
