// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/control/CompileControl.h"

#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/MusicXml.h"
#include "mx/core/generated/Direction.h"
#include "mx/core/generated/Document.h"
#include "mx/core/generated/MusicDataChoice.h"
#include "mx/core/generated/PartwiseMeasure.h"
#include "mx/core/generated/PartwisePart.h"
#include "mxtest/api/RoundTrip.h"
#include "mxtest/api/TestHelpers.h"
#include "mxtest/api/WrittenXml.h"
#include "mxtest/file/Path.h"

using namespace std;
using namespace mx::api;
using namespace mxtest;

TEST(otherArticulation, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];
    voice.notes.emplace_back();
    auto &note = voice.notes.back();

    note.noteAttachmentData.marks.emplace_back(Placement::unspecified, MarkType::otherArticulation);
    note.noteAttachmentData.marks.back().positionData.isDefaultXSpecified = true;
    note.noteAttachmentData.marks.back().positionData.defaultX = 333.3;
    note.noteAttachmentData.marks.back().name = "october 2018";

    // round trip it through xml
    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    const std::string xml = ss.str();
    std::istringstream iss{xml};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    auto oscore = rd.value();

    // get the data after the round trip
    auto &opart = oscore.parts.back();
    auto &omeasure = opart.measures.back();
    auto &ostaff = omeasure.staves.back();
    auto &ovoice = ostaff.voices[0];
    auto &onote = ovoice.notes.back();
    auto &oattachments = onote.noteAttachmentData;
    auto &omarks = oattachments.marks;
    auto oIter = omarks.cbegin();

    auto md = *oIter;
    CHECK(md.markType == MarkType::otherArticulation);
    CHECK(md.positionData.isDefaultXSpecified);
    CHECK(!md.positionData.isDefaultYSpecified);
    CHECK_DOUBLES_EQUAL(333.3, md.positionData.defaultX, 0.00001);
    CHECK_EQUAL("october 2018", md.name);
    CHECK(md.positionData.placement == Placement::unspecified);
}

T_END;

TEST(pitchedRestDisplayStepOctave, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    score.ticksPerQuarter = 96;
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];

    NoteData rest;
    rest.isRest = true;
    rest.isDisplayStepOctaveSpecified = true;
    rest.pitchData.step = Step::e;
    rest.pitchData.octave = 4;
    rest.durationData.durationName = DurationName::quarter;
    rest.durationData.durationTimeTicks = 96;
    voice.notes.push_back(rest);

    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    const auto xml = ss.str();
    CHECK(xml.find("<display-step>E</display-step>") != std::string::npos);
    CHECK(xml.find("<display-octave>4</display-octave>") != std::string::npos);

    std::istringstream iss{xml};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    const auto outScore = rd.value();

    const auto &outRest = outScore.parts.back().measures.back().staves.back().voices.begin()->second.notes.back();
    CHECK(outRest.isRest);
    CHECK(outRest.isDisplayStepOctaveSpecified);
    CHECK(outRest.pitchData.step == Step::e);
    CHECK_EQUAL(4, outRest.pitchData.octave);
}

TEST(customErrorUnknown, MarkData)
{
    const auto expectedMark = mx::api::MarkType::customErrorUnknown;
    const std::string expectedString = mx::api::markStringCustomErrorUnknown;

    const auto isCustom = mx::api::isMarkCustom(expectedMark);
    CHECK(!isCustom);
    const auto actualString = mx::api::getCustomMarkName(expectedMark);
    CHECK_EQUAL(expectedString, actualString);
    const auto actualMark = mx::api::getMarkTypeFromCustomString(actualString);
    CHECK(expectedMark == actualMark);
}

TEST(customArticulation, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];
    voice.notes.emplace_back();
    auto &note = voice.notes.back();

    note.noteAttachmentData.marks.emplace_back(Placement::unspecified, MarkType::customAccentTenuto);
    note.noteAttachmentData.marks.back().positionData.isDefaultXSpecified = true;
    note.noteAttachmentData.marks.back().positionData.defaultX = 333.3;

    // round trip it through xml
    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    const std::string xml = ss.str();
    std::istringstream iss{xml};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    auto oscore = rd.value();

    // get the data after the round trip
    auto &opart = oscore.parts.back();
    auto &omeasure = opart.measures.back();
    auto &ostaff = omeasure.staves.back();
    auto &ovoice = ostaff.voices[0];
    auto &onote = ovoice.notes.back();
    auto &oattachments = onote.noteAttachmentData;
    auto &omarks = oattachments.marks;
    auto oIter = omarks.cbegin();

    auto md = *oIter;
    CHECK(md.markType == MarkType::customAccentTenuto);
    CHECK(md.positionData.isDefaultXSpecified);
    CHECK(!md.positionData.isDefaultYSpecified);
    CHECK_DOUBLES_EQUAL(333.3, md.positionData.defaultX, 0.00001);
    CHECK_EQUAL(mx::api::markStringCustomAccentTenuto, md.name);
    CHECK(md.positionData.placement == Placement::unspecified);
}

T_END;

TEST(otherOrnament, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];
    voice.notes.emplace_back();
    auto &note = voice.notes.back();

    note.noteAttachmentData.marks.emplace_back(Placement::unspecified, MarkType::otherOrnament);
    note.noteAttachmentData.marks.back().positionData.isDefaultXSpecified = true;
    note.noteAttachmentData.marks.back().positionData.defaultX = 333.3;
    note.noteAttachmentData.marks.back().name = "**()00))&</>";

    // round trip it through xml
    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    const std::string xml = ss.str();
    std::istringstream iss{xml};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    auto oscore = rd.value();

    // get the data after the round trip
    auto &opart = oscore.parts.back();
    auto &omeasure = opart.measures.back();
    auto &ostaff = omeasure.staves.back();
    auto &ovoice = ostaff.voices[0];
    auto &onote = ovoice.notes.back();
    auto &oattachments = onote.noteAttachmentData;
    auto &omarks = oattachments.marks;
    auto oIter = omarks.cbegin();

    auto md = *oIter;
    CHECK(md.markType == MarkType::otherOrnament);
    CHECK(md.positionData.isDefaultXSpecified);
    CHECK(!md.positionData.isDefaultYSpecified);
    CHECK_DOUBLES_EQUAL(333.3, md.positionData.defaultX, 0.00001);
    CHECK_EQUAL("**()00))&</>", md.name);
    CHECK(md.positionData.placement == Placement::unspecified);
}

T_END;

TEST(technical, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];
    voice.notes.emplace_back();
    auto &note = voice.notes.back();

    note.noteAttachmentData.marks.emplace_back(Placement::above, MarkType::upBow);
    note.noteAttachmentData.marks.back().positionData.isDefaultXSpecified = true;
    note.noteAttachmentData.marks.back().positionData.defaultX = 123.0;

    note.noteAttachmentData.marks.emplace_back(Placement::above, MarkType::otherTechnical);
    note.noteAttachmentData.marks.back().positionData.isDefaultYSpecified = true;
    note.noteAttachmentData.marks.back().positionData.defaultY = -456.0;
    note.noteAttachmentData.marks.back().name = "Bob";

    // round trip it through xml
    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    const std::string xml = ss.str();
    std::istringstream iss{xml};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    auto oscore = rd.value();

    // get the data after the round trip
    auto &opart = oscore.parts.back();
    auto &omeasure = opart.measures.back();
    auto &ostaff = omeasure.staves.back();
    auto &ovoice = ostaff.voices[0];
    auto &onote = ovoice.notes.back();
    auto &oattachments = onote.noteAttachmentData;
    auto &omarks = oattachments.marks;
    auto oIter = omarks.cbegin();

    auto md = *oIter;
    CHECK(md.markType == MarkType::upBow);
    CHECK(md.positionData.isDefaultXSpecified);
    CHECK(!md.positionData.isDefaultYSpecified);
    CHECK_DOUBLES_EQUAL(123.0, md.positionData.defaultX, 0.00001);

    ++oIter;
    md = *oIter;
    CHECK(md.markType == MarkType::otherTechnical);
    CHECK(!md.positionData.isDefaultXSpecified);
    CHECK(md.positionData.isDefaultYSpecified);
    CHECK_DOUBLES_EQUAL(-456.0, md.positionData.defaultY, 0.00001);
    CHECK_EQUAL("Bob", md.name);
}

T_END;

// Issue #185: technical marks with text payloads. <fingering> carries text
// (e.g. "1", "2-3") plus substitution/alternate attributes; <pluck> carries
// text (e.g. "p", "i", "m", "a"). Both must survive an XML round trip.
TEST(technical_fingering_pluck_roundtrip, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];
    voice.notes.emplace_back();
    auto &note = voice.notes.back();

    // a plain fingering "1"
    note.noteAttachmentData.marks.emplace_back(Placement::above, MarkType::fingering);
    note.noteAttachmentData.marks.back().name = "1";

    // a fingering "2-3" with substitution=yes and alternate=no
    note.noteAttachmentData.marks.emplace_back(Placement::below, MarkType::fingering);
    note.noteAttachmentData.marks.back().name = "2-3";
    note.noteAttachmentData.marks.back().fingeringSubstitution = Bool::yes;
    note.noteAttachmentData.marks.back().fingeringAlternate = Bool::no;

    // a pluck "p"
    note.noteAttachmentData.marks.emplace_back(Placement::above, MarkType::pluck);
    note.noteAttachmentData.marks.back().name = "p";

    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    std::istringstream iss{ss.str()};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    const auto oscore = rd.value();

    const auto &omarks =
        oscore.parts.back().measures.back().staves.back().voices.at(0).notes.back().noteAttachmentData.marks;
    REQUIRE(omarks.size() == 3);

    auto oIter = omarks.cbegin();
    auto md = *oIter;
    CHECK(md.markType == MarkType::fingering);
    CHECK_EQUAL("1", md.name);
    CHECK(md.positionData.placement == Placement::above);
    CHECK(md.fingeringSubstitution == Bool::unspecified);
    CHECK(md.fingeringAlternate == Bool::unspecified);

    ++oIter;
    md = *oIter;
    CHECK(md.markType == MarkType::fingering);
    CHECK_EQUAL("2-3", md.name);
    CHECK(md.positionData.placement == Placement::below);
    CHECK(md.fingeringSubstitution == Bool::yes);
    CHECK(md.fingeringAlternate == Bool::no);

    ++oIter;
    md = *oIter;
    CHECK(md.markType == MarkType::pluck);
    CHECK_EQUAL("p", md.name);
    CHECK(md.positionData.placement == Placement::above);
}

T_END;

TEST(technical_import_file, NoteData)
{
    const auto path = std::string{mxtest::getResourcesDirectoryPath()} + std::string{"/ksuite/k004a_Technical.xml"};
    auto r = MusicXml::fromFile(path);
    REQUIRE(r.ok());
    const auto rd = getScore(std::move(r).value());
    REQUIRE(rd.ok());
    const auto score = rd.value();

    const auto &part = score.parts.at(0);

    const auto &fingernailsMark =
        part.measures.at(19).staves.at(0).voices.at(0).notes.at(0).noteAttachmentData.marks.at(0);
    CHECK(fingernailsMark.markType == MarkType::fingernails);
    CHECK_EQUAL("fingernails", fingernailsMark.name);

    const auto &holeMark = part.measures.at(20).staves.at(0).voices.at(0).notes.at(0).noteAttachmentData.marks.at(0);
    CHECK(holeMark.markType == MarkType::hole);
    CHECK_EQUAL("windOpenHole", holeMark.name);

    const auto &arrowMark = part.measures.at(21).staves.at(0).voices.at(0).notes.at(0).noteAttachmentData.marks.at(0);
    CHECK(arrowMark.markType == MarkType::arrow);
    CHECK_EQUAL("arrowOpenUp", arrowMark.name);

    const auto &handbellMark =
        part.measures.at(22).staves.at(0).voices.at(0).notes.at(0).noteAttachmentData.marks.at(0);
    CHECK(handbellMark.markType == MarkType::handbell);
    CHECK_EQUAL("handbellsDamp3", handbellMark.name);
}

T_END;

// Exposes the missing write path: hole, arrow, and handbell are classified as
// isMarkTechnical but NotationsWriter::addTechnical has no branches for them,
// so they silently emit the wrong default element on round-trip. PR $146 Fixup
TEST(technical_hole_arrow_handbell_roundtrip, NoteData)
{
    auto makeScore = [](MarkType markType) {
        ScoreData score;
        score.parts.emplace_back();
        score.ticksPerQuarter = 96;
        auto &part = score.parts.back();
        part.measures.emplace_back();
        auto &measure = part.measures.back();
        measure.staves.emplace_back();
        auto &staff = measure.staves.back();
        auto &voice = staff.voices[0];
        NoteData note;
        note.durationData.durationName = DurationName::quarter;
        note.durationData.durationTimeTicks = 96;
        note.noteAttachmentData.marks.emplace_back(markType);
        voice.notes.push_back(std::move(note));
        return score;
    };

    for (const auto markType : {MarkType::hole, MarkType::arrow, MarkType::handbell})
    {
        auto r1 = fromScore(makeScore(markType));
        REQUIRE(r1.ok());
        std::stringstream ss;
        std::move(r1).value().writeToStream(ss);

        std::istringstream iss{ss.str()};
        auto r2 = MusicXml::fromStream(iss);
        REQUIRE(r2.ok());
        const auto rd = getScore(std::move(r2).value());
        REQUIRE(rd.ok());
        const auto outScore = rd.value();

        const auto &outMarks = outScore.parts.back()
                                   .measures.back()
                                   .staves.back()
                                   .voices.begin()
                                   ->second.notes.back()
                                   .noteAttachmentData.marks;
        CHECK_EQUAL(1, outMarks.size());
        CHECK(outMarks.front().markType == markType);
    }
}

T_END;

TEST(words, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &directions = staff.directions;

    DirectionData direction;
    WordsData words;
    words.positionData.isDefaultXSpecified = true;
    words.positionData.defaultX = 1.1;
    words.text = "Hello";
    direction.directionTypes.emplace_back(DirectionChoice{std::vector<WordsChoice>{WordsChoice{words}}});
    directions.push_back(direction);

    direction = DirectionData{};
    std::vector<WordsChoice> run;
    words = WordsData{};
    words.fontData.style = FontStyle::italic;
    words.text = "One";
    run.emplace_back(words);
    words = WordsData{};
    words.isColorSpecified = true;
    words.text = "Two";
    run.emplace_back(words);
    direction.directionTypes.emplace_back(DirectionChoice{run});
    directions.push_back(direction);

    // round trip it through xml
    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    const std::string xml = ss.str();
    std::istringstream iss{xml};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    auto oscore = rd.value();

    // get the data after the round trip
    const auto &opart = oscore.parts.back();
    const auto &omeasure = opart.measures.back();
    const auto &ostaff = omeasure.staves.back();
    const auto &odirections = ostaff.directions;
    CHECK_EQUAL(2, odirections.size());
    const auto &firstDirection = odirections.front();
    REQUIRE(firstDirection.directionTypes.size() == 1);
    REQUIRE(firstDirection.directionTypes.front().isWordsRun());
    const auto firstWordVec = firstDirection.directionTypes.front().wordsRun();
    CHECK_EQUAL(1, firstWordVec.size());
    const auto firstWords = firstWordVec.front().words();
    CHECK_EQUAL("Hello", firstWords.text);
    CHECK(firstWords.positionData.isDefaultXSpecified);
    CHECK_DOUBLES_EQUAL(1.1, firstWords.positionData.defaultX, 0.0001);

    const auto &secondDirection = odirections.at(1);
    REQUIRE(secondDirection.directionTypes.size() == 1);
    REQUIRE(secondDirection.directionTypes.front().isWordsRun());
    const auto secondRun = secondDirection.directionTypes.front().wordsRun();
    CHECK_EQUAL(2, secondRun.size());
    const auto wordsOne = secondRun.at(0).words();
    const auto wordsTwo = secondRun.at(1).words();

    CHECK_EQUAL("One", wordsOne.text);
    CHECK(wordsOne.fontData.style == mx::api::FontStyle::italic);

    CHECK_EQUAL("Two", wordsTwo.text);

    // TODO - oops bug opened for this
    //    CHECK( wordsTwo.isColorSpecified );
}

T_END;

TEST(tremolos, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];
    voice.notes.emplace_back();
    auto &note = voice.notes.back();
    auto &attachments = note.noteAttachmentData;
    auto &marks = attachments.marks;

    MarkData mark{MarkType::tremoloSingleOne};
    marks.emplace_back(mark);
    mark = MarkData{MarkType::tremoloSingleTwo};
    marks.emplace_back(mark);
    mark = MarkData{MarkType::tremoloSingleThree};
    marks.emplace_back(mark);
    mark = MarkData{MarkType::tremoloSingleFour};
    marks.emplace_back(mark);
    mark = MarkData{MarkType::tremoloSingleFive};
    marks.emplace_back(mark);
    mark = MarkData{MarkType::tremoloSingleSix};
    marks.emplace_back(mark);
    mark = MarkData{MarkType::tremoloSingleSeven};
    marks.emplace_back(mark);
    mark = MarkData{MarkType::tremoloSingleEight};
    marks.emplace_back(mark);

    // round trip it through xml
    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    const std::string xml = ss.str();
    std::istringstream iss{xml};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    auto oscore = rd.value();

    // get the data after the round trip
    const auto &opart = oscore.parts.back();
    const auto &omeasure = opart.measures.back();
    const auto &ostaff = omeasure.staves.back();
    const auto &ovoice = ostaff.voices.at(0);
    const auto &onote = ovoice.notes.back();
    const auto &omarks = onote.noteAttachmentData.marks;

    // MusicXML's tremolo-marks type allows 1 through 8 slashes.
    REQUIRE(8 == omarks.size());

    for (int i = 1; i <= 8; ++i)
    {
        const auto &markData = omarks.at(static_cast<size_t>(i - 1));
        CHECK_EQUAL(i, numTremoloSlashes(markData.markType));
    }
}

T_END;

TEST(measuredTremolo, NoteData)
{
    ScoreData score;
    score.ticksPerQuarter = 1;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];

    voice.notes.emplace_back();
    auto &firstNote = voice.notes.back();
    firstNote.durationData.durationName = DurationName::quarter;
    firstNote.durationData.durationTimeTicks = 1;
    firstNote.tickTimePosition = 0;
    MarkData startMark{MarkType::tremoloStart};
    startMark.choice = TremoloMarkData{3};
    firstNote.noteAttachmentData.marks.emplace_back(startMark);

    voice.notes.emplace_back();
    auto &secondNote = voice.notes.back();
    secondNote.durationData.durationName = DurationName::quarter;
    secondNote.durationData.durationTimeTicks = 1;
    secondNote.tickTimePosition = 1;
    MarkData stopMark{MarkType::tremoloStop};
    stopMark.choice = TremoloMarkData{3};
    secondNote.noteAttachmentData.marks.emplace_back(stopMark);

    const auto out = mxtest::roundTrip(score);

    const auto &ovoice = out.parts.back().measures.back().staves.back().voices.at(0);
    REQUIRE(2 == ovoice.notes.size());

    const auto &oFirstMarks = ovoice.notes.at(0).noteAttachmentData.marks;
    REQUIRE(1 == oFirstMarks.size());
    CHECK(MarkType::tremoloStart == oFirstMarks.at(0).markType);
    REQUIRE(oFirstMarks.at(0).choice.isTremolo());
    REQUIRE(oFirstMarks.at(0).choice.tremolo().tremoloMarks.has_value());
    CHECK_EQUAL(3, *oFirstMarks.at(0).choice.tremolo().tremoloMarks);

    const auto &oSecondMarks = ovoice.notes.at(1).noteAttachmentData.marks;
    REQUIRE(1 == oSecondMarks.size());
    CHECK(MarkType::tremoloStop == oSecondMarks.at(0).markType);
    REQUIRE(oSecondMarks.at(0).choice.isTremolo());
    REQUIRE(oSecondMarks.at(0).choice.tremolo().tremoloMarks.has_value());
    CHECK_EQUAL(3, *oSecondMarks.at(0).choice.tremolo().tremoloMarks);
}

T_END;

// Parse the synthetic tremolo file (a <tremolo type="start"> with one slash) and confirm mx::api
// surfaces it as a tremoloStart mark. This checks the core -> api read path for measured tremolos.
TEST(measuredTremoloFromSyntheticFile, NoteData)
{
    const std::string path = mxtest::getResourcesDirectoryPath() + "synthetic/tremolo.3.0.xml";
    auto docResult = MusicXml::fromFile(path);
    REQUIRE(docResult.ok());
    const auto scoreResult = getScore(std::move(docResult).value());
    REQUIRE(scoreResult.ok());
    const auto &score = scoreResult.value();

    const auto &marks =
        score.parts.back().measures.back().staves.back().voices.at(0).notes.back().noteAttachmentData.marks;
    REQUIRE(1 == marks.size());
    CHECK(MarkType::tremoloStart == marks.at(0).markType);
    REQUIRE(marks.at(0).choice.isTremolo());
    REQUIRE(marks.at(0).choice.tremolo().tremoloMarks.has_value());
    CHECK_EQUAL(1, *marks.at(0).choice.tremolo().tremoloMarks);
}

T_END;

TEST(unmeasuredTremolo, NoteData)
{
    ScoreData score;
    score.ticksPerQuarter = 1;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];

    voice.notes.emplace_back();
    auto &note = voice.notes.back();
    note.durationData.durationName = DurationName::quarter;
    note.durationData.durationTimeTicks = 1;
    note.tickTimePosition = 0;
    MarkData mark{MarkType::tremoloUnmeasured};
    TremoloMarkData tremoloData;
    tremoloData.smufl = "pendereckiTremolo";
    mark.choice = tremoloData;
    note.noteAttachmentData.marks.emplace_back(mark);

    const auto out = mxtest::roundTrip(score);

    const auto &omarks =
        out.parts.back().measures.back().staves.back().voices.at(0).notes.back().noteAttachmentData.marks;
    REQUIRE(1 == omarks.size());
    CHECK(MarkType::tremoloUnmeasured == omarks.at(0).markType);
    REQUIRE(omarks.at(0).choice.isTremolo());
    CHECK(!omarks.at(0).choice.tremolo().tremoloMarks.has_value());
    REQUIRE(omarks.at(0).choice.tremolo().smufl.has_value());
    CHECK_EQUAL("pendereckiTremolo", *omarks.at(0).choice.tremolo().smufl);
}

T_END;

// Parse the synthetic unmeasured-tremolo file and confirm mx::api surfaces it as a
// tremoloUnmeasured mark carrying the file's smufl glyph name. This checks the core -> api read path
// for unmeasured tremolos, which were previously dropped.
TEST(unmeasuredTremoloFromSyntheticFile, NoteData)
{
    const std::string path = mxtest::getResourcesDirectoryPath() + "synthetic/tremolo.unmeasured.3.1.xml";
    auto docResult = MusicXml::fromFile(path);
    REQUIRE(docResult.ok());
    const auto scoreResult = getScore(std::move(docResult).value());
    REQUIRE(scoreResult.ok());
    const auto &score = scoreResult.value();

    const auto &marks =
        score.parts.back().measures.back().staves.back().voices.at(0).notes.back().noteAttachmentData.marks;
    REQUIRE(1 == marks.size());
    CHECK(MarkType::tremoloUnmeasured == marks.at(0).markType);
    REQUIRE(marks.at(0).choice.isTremolo());
    CHECK(!marks.at(0).choice.tremolo().tremoloMarks.has_value());
    REQUIRE(marks.at(0).choice.tremolo().smufl.has_value());
    CHECK_EQUAL("pendereckiTremolo", *marks.at(0).choice.tremolo().smufl);
}

T_END;

// SlurTieNumberLevel tests: build a score with a note that has a tie/slur using
// mx::api directly, round-trip it, then check that the number is unspecified (absent).

TEST(SlurTieNumberLevelA, NoteData)
{
    // Build a score with a note that has a tie start (no number level specified)
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];
    NoteData note;
    note.durationData.durationName = DurationName::quarter;
    note.durationData.durationTimeTicks = 1;
    CurveStart curveStart{CurveType::tie};
    note.noteAttachmentData.curveStarts.push_back(curveStart);
    voice.notes.push_back(note);

    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    std::istringstream iss{ss.str()};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    const auto scoreData = rd.value();

    const auto &noteData = scoreData.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes.front();
    const auto &cs = noteData.noteAttachmentData.curveStarts.front();
    CHECK(cs.number.isUnspecified());
    CHECK(cs.curveType == mx::api::CurveType::tie);
}

T_END;

TEST(SlurTieNumberLevelB, NoteData)
{
    // Build a score with a note that has a tie continuation (no number level specified)
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];
    NoteData note;
    note.durationData.durationName = DurationName::quarter;
    note.durationData.durationTimeTicks = 1;
    CurveContinue curveContinue{CurveType::tie};
    note.noteAttachmentData.curveContinuations.push_back(curveContinue);
    voice.notes.push_back(note);

    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    std::istringstream iss{ss.str()};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    const auto scoreData = rd.value();

    const auto &noteData = scoreData.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes.front();
    const auto &cc = noteData.noteAttachmentData.curveContinuations.front();
    CHECK(cc.number.isUnspecified());
    CHECK(cc.curveType == mx::api::CurveType::tie);
}

T_END;

TEST(SlurTieNumberLevelC, NoteData)
{
    // Build a score with a note that has a tie stop (no number level specified)
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];
    NoteData note;
    note.durationData.durationName = DurationName::quarter;
    note.durationData.durationTimeTicks = 1;
    CurveStop curveStop{CurveType::tie};
    note.noteAttachmentData.curveStops.push_back(curveStop);
    voice.notes.push_back(note);

    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    std::istringstream iss{ss.str()};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    const auto scoreData = rd.value();

    const auto &noteData = scoreData.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes.front();
    const auto &cs = noteData.noteAttachmentData.curveStops.front();
    CHECK(cs.number.isUnspecified());
    CHECK(cs.curveType == mx::api::CurveType::tie);
}

T_END;

TEST(ornaments, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];
    voice.notes.emplace_back();
    auto &note = voice.notes.back();

    note.noteAttachmentData.marks.emplace_back(Placement::above, MarkType::trillMark);
    note.noteAttachmentData.marks.back().positionData.isDefaultXSpecified = true;
    note.noteAttachmentData.marks.back().positionData.defaultX = 123.0;

    note.noteAttachmentData.marks.emplace_back(Placement::above, MarkType::shake);
    note.noteAttachmentData.marks.back().positionData.isDefaultYSpecified = true;
    note.noteAttachmentData.marks.back().positionData.defaultY = -456.0;

    // round trip it through xml
    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    const std::string xml = ss.str();
    std::istringstream iss{xml};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    auto oscore = rd.value();

    // get the data after the round trip
    auto &opart = oscore.parts.back();
    auto &omeasure = opart.measures.back();
    auto &ostaff = omeasure.staves.back();
    auto &ovoice = ostaff.voices[0];
    auto &onote = ovoice.notes.back();
    auto &oattachments = onote.noteAttachmentData;
    auto &omarks = oattachments.marks;
    auto oIter = omarks.cbegin();

    auto md = *oIter;
    CHECK(md.markType == MarkType::trillMark);
    CHECK(md.positionData.isDefaultXSpecified);
    CHECK(!md.positionData.isDefaultYSpecified);
    CHECK_DOUBLES_EQUAL(123.0, md.positionData.defaultX, 0.00001);

    ++oIter;
    md = *oIter;
    CHECK(md.markType == MarkType::shake);
    CHECK(!md.positionData.isDefaultXSpecified);
    CHECK(md.positionData.isDefaultYSpecified);
    CHECK_DOUBLES_EQUAL(-456.0, md.positionData.defaultY, 0.00001);
}

T_END;

TEST(pedalStart, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];
    voice.notes.emplace_back();

    staff.directions.emplace_back();
    auto &direction = staff.directions.back();
    direction.directionTypes.emplace_back(DirectionChoice{MarkData{Placement::below, MarkType::pedal}});
    direction.tickTimePosition = 7;

    // round trip it through xml
    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    const std::string xml = ss.str();
    std::istringstream iss{xml};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    auto oscore = rd.value();

    // get the data after the round trip
    auto &opart = oscore.parts.back();
    auto &omeasure = opart.measures.back();
    auto &ostaff = omeasure.staves.back();
    auto &odirections = ostaff.directions;
    auto &odirection = odirections.back();
    REQUIRE(odirection.directionTypes.size() == 1);
    REQUIRE(odirection.directionTypes.back().isMark());
    const auto omark = odirection.directionTypes.back().mark();

    CHECK(omark.markType == MarkType::pedal);
    CHECK_EQUAL(odirection.tickTimePosition, odirection.tickTimePosition);
}

T_END;

TEST(pedalStop, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];
    voice.notes.emplace_back();

    staff.directions.emplace_back();
    auto &direction = staff.directions.back();
    direction.directionTypes.emplace_back(DirectionChoice{MarkData{Placement::below, MarkType::damp}});
    direction.tickTimePosition = 70342;

    // round trip it through xml
    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    const std::string xml = ss.str();
    std::istringstream iss{xml};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    auto oscore = rd.value();

    // get the data after the round trip
    auto &opart = oscore.parts.back();
    auto &omeasure = opart.measures.back();
    auto &ostaff = omeasure.staves.back();
    auto &odirections = ostaff.directions;
    auto &odirection = odirections.back();
    REQUIRE(odirection.directionTypes.size() == 1);
    REQUIRE(odirection.directionTypes.back().isMark());
    const auto omark = odirection.directionTypes.back().mark();

    CHECK(omark.markType == MarkType::damp);
    CHECK_EQUAL(odirection.tickTimePosition, odirection.tickTimePosition);
}

T_END;

TEST(directionOrder, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    score.ticksPerQuarter = 120;
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];

    NoteData note;
    note.durationData.durationName = DurationName::quarter;
    note.durationData.durationTimeTicks = 120;
    note.tickTimePosition = 0;
    voice.notes.push_back(note);

    note.tickTimePosition = 120;
    note.pitchData.step = Step::d;
    voice.notes.push_back(note);

    note.tickTimePosition = 240;
    note.pitchData.step = Step::e;
    voice.notes.push_back(note);

    note.tickTimePosition = 360;
    note.pitchData.step = Step::e;
    voice.notes.push_back(note);

    DirectionData direction;
    direction.tickTimePosition = 0;
    MarkData mark{Placement::below, MarkType::damp};
    mark.tickTimePosition = direction.tickTimePosition;
    direction.directionTypes.assign(1, DirectionChoice{mark});
    staff.directions.push_back(direction);

    direction.tickTimePosition = 120;
    mark.tickTimePosition = direction.tickTimePosition;
    direction.directionTypes.assign(1, DirectionChoice{mark});
    staff.directions.push_back(direction);

    direction.tickTimePosition = 240;
    mark.tickTimePosition = direction.tickTimePosition;
    direction.directionTypes.assign(1, DirectionChoice{mark});
    staff.directions.push_back(direction);

    direction.tickTimePosition = 360;
    mark.tickTimePosition = direction.tickTimePosition;
    direction.directionTypes.assign(1, DirectionChoice{mark});
    staff.directions.push_back(direction);

    direction.tickTimePosition = 480;
    mark.tickTimePosition = direction.tickTimePosition;
    direction.directionTypes.assign(1, DirectionChoice{mark});
    staff.directions.push_back(direction);

    // round trip it through xml
    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    const auto doc = std::move(r1).value();
    std::stringstream ss;
    doc.writeToStream(ss);

    const auto &docPtr = doc.getCoreDocument();
    REQUIRE(docPtr.isScorePartwise());
    const auto &partwise = docPtr.asScorePartwise();
    const auto partwiseParts = partwise.part();
    REQUIRE(!partwiseParts.empty());
    const auto &partwisePart = partwiseParts[0];
    const auto partwiseMeasures = partwisePart.measure();
    REQUIRE(!partwiseMeasures.empty());
    const auto &partwiseMeasure = partwiseMeasures[0];
    const auto mdcSpan = partwiseMeasure.musicData();

    size_t idx = 0;
    REQUIRE(mdcSpan.size() > idx);
    CHECK(mdcSpan[idx].isAttributes());

    ++idx;
    REQUIRE(mdcSpan.size() > idx);
    CHECK(mdcSpan[idx].isDirection());
    CHECK(!mdcSpan[idx].asDirection().offset().has_value());

    ++idx;
    REQUIRE(mdcSpan.size() > idx);
    CHECK(mdcSpan[idx].isNote());

    ++idx;
    REQUIRE(mdcSpan.size() > idx);
    CHECK(mdcSpan[idx].isDirection());
    CHECK(!mdcSpan[idx].asDirection().offset().has_value());

    ++idx;
    REQUIRE(mdcSpan.size() > idx);
    CHECK(mdcSpan[idx].isNote());

    ++idx;
    REQUIRE(mdcSpan.size() > idx);
    CHECK(mdcSpan[idx].isDirection());
    CHECK(!mdcSpan[idx].asDirection().offset().has_value());

    ++idx;
    REQUIRE(mdcSpan.size() > idx);
    CHECK(mdcSpan[idx].isNote());

    ++idx;
    REQUIRE(mdcSpan.size() > idx);
    CHECK(mdcSpan[idx].isDirection());
    CHECK(!mdcSpan[idx].asDirection().offset().has_value());

    ++idx;
    REQUIRE(mdcSpan.size() > idx);
    CHECK(mdcSpan[idx].isNote());

    ++idx;
    REQUIRE(mdcSpan.size() > idx);
    CHECK(mdcSpan[idx].isDirection());
    CHECK(!mdcSpan[idx].asDirection().offset().has_value());
}

T_END;

TEST(directionOrderRoundTrip, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    score.ticksPerQuarter = 120;
    auto &part = score.parts.back();
    part.uniqueId = "BONES";
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];

    NoteData note;
    note.userRequestedVoiceNumber = 1;
    note.durationData.durationName = DurationName::quarter;
    note.durationData.durationTimeTicks = 120;
    note.tickTimePosition = 0;
    voice.notes.push_back(note);

    note.tickTimePosition = 120;
    note.pitchData.step = Step::d;
    voice.notes.push_back(note);

    note.tickTimePosition = 240;
    note.pitchData.step = Step::e;
    voice.notes.push_back(note);

    note.tickTimePosition = 360;
    note.pitchData.step = Step::e;
    voice.notes.push_back(note);

    auto placement = Placement::above;
    DirectionData direction;
    direction.placement = placement;
    MarkData mark{direction.placement, MarkType::damp};
    direction.tickTimePosition = 0;
    mark.tickTimePosition = direction.tickTimePosition;
    direction.directionTypes.assign(1, DirectionChoice{mark});
    staff.directions.push_back(direction);

    placement = Placement::unspecified;
    direction.placement = placement;
    mark.positionData.placement = placement;
    mark.positionData.isDefaultXSpecified = false;
    mark.positionData.defaultX = 0.0;
    mark.positionData.isDefaultYSpecified = true;
    mark.positionData.defaultY = 1.1;
    direction.tickTimePosition = 120;
    mark.tickTimePosition = direction.tickTimePosition;
    direction.directionTypes.assign(1, DirectionChoice{mark});
    staff.directions.push_back(direction);

    placement = Placement::unspecified;
    direction.placement = placement;
    mark.positionData.placement = placement;
    mark.positionData.isDefaultXSpecified = true;
    mark.positionData.defaultX = 2.2;
    mark.positionData.isDefaultYSpecified = false;
    mark.positionData.defaultY = 0.0;
    direction.tickTimePosition = 240;
    mark.tickTimePosition = direction.tickTimePosition;
    direction.directionTypes.assign(1, DirectionChoice{mark});
    staff.directions.push_back(direction);

    placement = Placement::unspecified;
    direction.placement = placement;
    mark.positionData.placement = placement;
    mark.positionData.isDefaultXSpecified = true;
    mark.positionData.defaultX = 3.3;
    mark.positionData.isDefaultYSpecified = true;
    mark.positionData.defaultY = 3.3;
    direction.tickTimePosition = 360;
    mark.tickTimePosition = direction.tickTimePosition;
    direction.directionTypes.assign(1, DirectionChoice{mark});
    staff.directions.push_back(direction);

    placement = Placement::unspecified;
    direction.placement = placement;
    mark.positionData.isDefaultXSpecified = false;
    mark.positionData.defaultX = 0.0;
    mark.positionData.isDefaultYSpecified = false;
    mark.positionData.defaultY = 0.0;
    mark.positionData.placement = placement;
    direction.tickTimePosition = 480;
    mark.tickTimePosition = direction.tickTimePosition;
    direction.directionTypes.assign(1, DirectionChoice{mark});
    staff.directions.push_back(direction);

    // round trip it through xml
    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    const std::string xml = ss.str();
    std::istringstream iss{xml};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    auto oscore = rd.value();
    // The write side always emits version="4.0"; normalize so version fields
    // do not cause a false mismatch when the original score was built from scratch.
    score.musicXmlVersion = oscore.musicXmlVersion;
    score.declaredMusicXmlVersion = oscore.declaredMusicXmlVersion;
    CHECK(score == oscore);
}

T_END;

TEST(notePositionRoundTrip, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    score.ticksPerQuarter = 120;
    auto &part = score.parts.back();
    part.uniqueId = "BISH";
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];

    NoteData note;
    note.userRequestedVoiceNumber = 1;
    note.durationData.durationName = DurationName::quarter;
    note.durationData.durationTimeTicks = 120;
    note.tickTimePosition = 0;
    note.positionData.isDefaultXSpecified = true;
    note.positionData.defaultX = 1.0;
    note.positionData.isDefaultYSpecified = true;
    note.positionData.defaultY = -2.0;
    voice.notes.push_back(note);

    // round trip it through xml
    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    const std::string xml = ss.str();
    std::istringstream iss{xml};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    auto oscore = rd.value();
    // The write side always emits version="4.0"; normalize so version fields
    // do not cause a false mismatch when the original score was built from scratch.
    score.musicXmlVersion = oscore.musicXmlVersion;
    score.declaredMusicXmlVersion = oscore.declaredMusicXmlVersion;
    CHECK(score == oscore);
}

T_END;

TEST(noteheadFaUpRoundtrip, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    score.ticksPerQuarter = 96;
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];

    NoteData note;
    note.durationData.durationName = DurationName::quarter;
    note.durationData.durationTimeTicks = 96;
    note.notehead = Notehead::faUp;
    voice.notes.push_back(note);

    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    const std::string xml = ss.str();

    CHECK(xml.find("fa up") != std::string::npos);

    std::istringstream iss{xml};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    const auto outScore = rd.value();

    const auto &outNote = outScore.parts.back().measures.back().staves.back().voices.at(0).notes.back();
    CHECK(outNote.notehead == Notehead::faUp);
}

T_END;

// #183 - notehead circled (MusicXML 4.0) and the 'other' catch-all were
// missing from noteheadMap, so they read back as Notehead::none (data loss).
TEST(noteheadCircledRoundtrip, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    score.ticksPerQuarter = 96;
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];

    NoteData note;
    note.durationData.durationName = DurationName::quarter;
    note.durationData.durationTimeTicks = 96;
    note.notehead = Notehead::circled;
    voice.notes.push_back(note);

    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    const std::string xml = ss.str();

    std::istringstream iss{xml};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    const auto outScore = rd.value();

    const auto &outNote = outScore.parts.back().measures.back().staves.back().voices.at(0).notes.back();
    CHECK(outNote.notehead == Notehead::circled);
}

T_END;

TEST(noteheadOtherRoundtrip, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    score.ticksPerQuarter = 96;
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];

    NoteData note;
    note.durationData.durationName = DurationName::quarter;
    note.durationData.durationTimeTicks = 96;
    note.notehead = Notehead::other;
    voice.notes.push_back(note);

    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    const std::string xml = ss.str();

    std::istringstream iss{xml};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    const auto outScore = rd.value();

    const auto &outNote = outScore.parts.back().measures.back().staves.back().voices.at(0).notes.back();
    CHECK(outNote.notehead == Notehead::other);
}

T_END;

// A one-note score whose single quarter note is ready for notehead fields to be set on it.
ScoreData makeNoteheadScore()
{
    ScoreData score;
    score.ticksPerQuarter = 96;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];

    NoteData note;
    note.durationData.durationName = DurationName::quarter;
    note.durationData.durationTimeTicks = 96;
    voice.notes.push_back(note);

    return score;
}

const NoteData &firstNoteheadNote(const ScoreData &score)
{
    return score.parts.front().measures.front().staves.front().voices.begin()->second.notes.front();
}

// filled="no" on an otherwise normal notehead: the <notehead> element has to be written even
// though the notehead value itself is the default.
TEST(noteheadFilledRoundtrip, NoteData)
{
    auto score = makeNoteheadScore();
    score.parts.back().measures.back().staves.back().voices.at(0).notes.back().noteheadFilled = Bool::no;

    const std::string xml = mxtest::toXml(score);
    CHECK(xml.find(R"(<notehead filled="no">normal</notehead>)") != std::string::npos);

    const auto outScore = mxtest::fromXml(xml);
    CHECK(Bool::no == firstNoteheadNote(outScore).noteheadFilled);
    CHECK(Notehead::normal == firstNoteheadNote(outScore).notehead);
}

T_END;

// filled="yes" alongside a non-default notehead value.
TEST(noteheadFilledYesWithShapeRoundtrip, NoteData)
{
    auto score = makeNoteheadScore();
    auto &note = score.parts.back().measures.back().staves.back().voices.at(0).notes.back();
    note.notehead = Notehead::diamond;
    note.noteheadFilled = Bool::yes;

    const std::string xml = mxtest::toXml(score);
    CHECK(xml.find(R"(<notehead filled="yes">diamond</notehead>)") != std::string::npos);

    const auto outScore = mxtest::fromXml(xml);
    CHECK(Bool::yes == firstNoteheadNote(outScore).noteheadFilled);
    CHECK(Notehead::diamond == firstNoteheadNote(outScore).notehead);
}

T_END;

// The smufl attribute names a glyph that MusicXML has no notehead value for; it pairs with the
// 'other' notehead value.
TEST(noteheadSmuflRoundtrip, NoteData)
{
    auto score = makeNoteheadScore();
    auto &note = score.parts.back().measures.back().staves.back().voices.at(0).notes.back();
    note.notehead = Notehead::other;
    note.noteheadSmufl = "noteheadSlashHorizontalEnds";

    const std::string xml = mxtest::toXml(score);
    CHECK(xml.find(R"(smufl="noteheadSlashHorizontalEnds")") != std::string::npos);

    const auto outScore = mxtest::fromXml(xml);
    const auto &outNote = firstNoteheadNote(outScore);
    CHECK(Notehead::other == outNote.notehead);
    REQUIRE(outNote.noteheadSmufl.has_value());
    CHECK_EQUAL("noteheadSlashHorizontalEnds", *outNote.noteheadSmufl);
}

T_END;

// Both attributes at once, refining a notehead value that MusicXML names only broadly.
TEST(noteheadFilledAndSmuflRoundtrip, NoteData)
{
    auto score = makeNoteheadScore();
    auto &note = score.parts.back().measures.back().staves.back().voices.at(0).notes.back();
    note.notehead = Notehead::cluster;
    note.noteheadFilled = Bool::yes;
    note.noteheadSmufl = "noteheadClusterSquareBlack";

    const auto outScore = mxtest::fromXml(mxtest::toXml(score));
    const auto &outNote = firstNoteheadNote(outScore);
    CHECK(Notehead::cluster == outNote.notehead);
    CHECK(Bool::yes == outNote.noteheadFilled);
    REQUIRE(outNote.noteheadSmufl.has_value());
    CHECK_EQUAL("noteheadClusterSquareBlack", *outNote.noteheadSmufl);
}

T_END;

// A ghost note: parentheses around an otherwise plain notehead still need the <notehead> element.
TEST(noteheadParenthesesRoundtrip, NoteData)
{
    auto score = makeNoteheadScore();
    auto &note = score.parts.back().measures.back().staves.back().voices.at(0).notes.back();
    note.notehead = Notehead::normal;
    note.noteheadParentheses = Bool::yes;

    const std::string xml = mxtest::toXml(score);
    CHECK(xml.find("<notehead parentheses=\"yes\">normal</notehead>") != std::string::npos);

    const auto outScore = mxtest::fromXml(xml);
    const auto &outNote = firstNoteheadNote(outScore);
    CHECK(Notehead::normal == outNote.notehead);
    CHECK(Bool::yes == outNote.noteheadParentheses);
}

T_END;

// An explicit no is written, even on a normal notehead, and kept apart from unspecified.
TEST(noteheadParenthesesNoRoundtrip, NoteData)
{
    auto score = makeNoteheadScore();
    auto &note = score.parts.back().measures.back().staves.back().voices.at(0).notes.back();
    note.notehead = Notehead::normal;
    note.noteheadParentheses = Bool::no;

    const std::string xml = mxtest::toXml(score);
    CHECK(xml.find("<notehead parentheses=\"no\">normal</notehead>") != std::string::npos);

    const auto outScore = mxtest::fromXml(xml);
    const auto &outNote = firstNoteheadNote(outScore);
    CHECK(Notehead::normal == outNote.notehead);
    CHECK(Bool::no == outNote.noteheadParentheses);
}

T_END;

TEST(noteheadColorRoundtrip, NoteData)
{
    auto score = makeNoteheadScore();
    auto &note = score.parts.back().measures.back().staves.back().voices.at(0).notes.back();
    ColorData color;
    color.red = 255;
    color.green = 0;
    color.blue = 0;
    note.noteheadColor = color;

    const std::string xml = mxtest::toXml(score);
    CHECK(xml.find("<notehead color=\"#FF0000\">normal</notehead>") != std::string::npos);

    const auto outScore = mxtest::fromXml(xml);
    const auto &outNote = firstNoteheadNote(outScore);
    REQUIRE(outNote.noteheadColor.has_value());
    CHECK(color == *outNote.noteheadColor);
}

T_END;

TEST(noteheadColorWithAlphaRoundtrip, NoteData)
{
    auto score = makeNoteheadScore();
    auto &note = score.parts.back().measures.back().staves.back().voices.at(0).notes.back();
    ColorData color;
    color.red = 0;
    color.green = 128;
    color.blue = 255;
    color.isAlphaSpecified = true;
    color.alpha = 128;
    note.noteheadColor = color;

    const auto outScore = mxtest::fromXml(mxtest::toXml(score));
    const auto &outNote = firstNoteheadNote(outScore);
    REQUIRE(outNote.noteheadColor.has_value());
    CHECK(outNote.noteheadColor->isAlphaSpecified);
    CHECK_EQUAL(128, outNote.noteheadColor->alpha);
    CHECK(color == *outNote.noteheadColor);
}

T_END;

TEST(noteheadParenthesesColorFilledSmuflRoundtrip, NoteData)
{
    auto score = makeNoteheadScore();
    auto &note = score.parts.back().measures.back().staves.back().voices.at(0).notes.back();
    ColorData color;
    color.red = 10;
    color.green = 20;
    color.blue = 30;
    note.notehead = Notehead::slash;
    note.noteheadFilled = Bool::yes;
    note.noteheadSmufl = "noteheadSlashHorizontalEnds";
    note.noteheadParentheses = Bool::yes;
    note.noteheadColor = color;

    const auto outScore = mxtest::fromXml(mxtest::toXml(score));
    const auto &outNote = firstNoteheadNote(outScore);
    CHECK(Notehead::slash == outNote.notehead);
    CHECK(Bool::yes == outNote.noteheadFilled);
    REQUIRE(outNote.noteheadSmufl.has_value());
    CHECK_EQUAL("noteheadSlashHorizontalEnds", *outNote.noteheadSmufl);
    CHECK(Bool::yes == outNote.noteheadParentheses);
    REQUIRE(outNote.noteheadColor.has_value());
    CHECK(color == *outNote.noteheadColor);
}

T_END;

// A note that sets none of the extra attributes writes no <notehead> element at all.
TEST(noteheadAttributesDefaultToAbsent, NoteData)
{
    const auto score = makeNoteheadScore();

    const std::string xml = mxtest::toXml(score);
    CHECK(xml.find("<notehead") == std::string::npos);

    const auto outScore = mxtest::fromXml(xml);
    const auto &outNote = firstNoteheadNote(outScore);
    CHECK(Bool::unspecified == outNote.noteheadFilled);
    CHECK(!outNote.noteheadSmufl.has_value());
    CHECK(Bool::unspecified == outNote.noteheadParentheses);
    CHECK(!outNote.noteheadColor.has_value());
}

T_END;

// Parse the synthetic notehead file and confirm mx::api surfaces both attributes. This checks the
// core -> api read path independently of what the writer emits.
TEST(noteheadSyntheticFileRead, NoteData)
{
    const std::string path = mxtest::getResourcesDirectoryPath() + "synthetic/notehead.3.1.xml";
    auto docResult = MusicXml::fromFile(path);
    REQUIRE(docResult.ok());
    const auto scoreResult = getScore(std::move(docResult).value());
    REQUIRE(scoreResult.ok());
    const auto &score = scoreResult.value();
    REQUIRE(score.parts.size() == 1);
    REQUIRE(score.parts.front().measures.size() == 1);

    const auto &outNote = firstNoteheadNote(score);
    CHECK(Notehead::slash == outNote.notehead);
    CHECK(Bool::yes == outNote.noteheadFilled);
    REQUIRE(outNote.noteheadSmufl.has_value());
    CHECK_EQUAL("noteheadBlack", *outNote.noteheadSmufl);
    CHECK(Bool::yes == outNote.noteheadParentheses);
    REQUIRE(outNote.noteheadColor.has_value());
    CHECK_EQUAL(0, outNote.noteheadColor->red);
    CHECK_EQUAL(0, outNote.noteheadColor->green);
    CHECK_EQUAL(0, outNote.noteheadColor->blue);
    CHECK(outNote.noteheadColor->isAlphaSpecified);
    CHECK_EQUAL(255, outNote.noteheadColor->alpha);
}

T_END;

TEST(printObjectNo, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];

    NoteData note;
    note.isRest = true;
    note.isMeasureRest = Bool::yes;
    note.durationData.durationTimeTicks = score.ticksPerQuarter * 4;
    note.printData.printObject = Bool::no;
    voice.notes.push_back(note);

    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    const std::string xml = ss.str();
    CHECK(xml.find(R"(print-object="no")") != std::string::npos);

    std::istringstream iss{xml};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    const auto outScore = rd.value();

    const auto &outNote = outScore.parts.back().measures.back().staves.back().voices.at(0).notes.back();
    CHECK(outNote.printData.printObject == Bool::no);
}

T_END;

inline ScoreData measureRestTestScore(const std::string &note)
{
    return fromXml(R"(<?xml version="1.0" encoding="UTF-8"?>
<score-partwise version="4.0">
  <part-list><score-part id="P1"><part-name>Flute</part-name></score-part></part-list>
  <part id="P1">
    <measure number="1">
      <attributes><divisions>1</divisions></attributes>
      )" + note + R"(
    </measure>
  </part>
</score-partwise>)");
}

inline const NoteData &measureRestTestNote(const ScoreData &score)
{
    return score.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes.at(0);
}

TEST(restMeasureYes, NoteData)
{
    const auto score =
        measureRestTestScore(R"(<note><rest measure="yes"/><duration>4</duration><voice>1</voice></note>)");
    REQUIRE(score.parts.size() == 1);
    CHECK(measureRestTestNote(score).isRest);
    CHECK(Bool::yes == measureRestTestNote(score).isMeasureRest);

    const WrittenXml written{toXml(score)};
    CHECK_EQUAL(1, written.countEmpty("rest", {{"measure", "yes"}}));
    CHECK(!written.find("type").has_value());
    CHECK(Bool::yes == measureRestTestNote(roundTrip(score)).isMeasureRest);
}

T_END;

TEST(restMeasureNo, NoteData)
{
    const auto score = measureRestTestScore(
        R"(<note><rest measure="no"/><duration>4</duration><voice>1</voice><type>whole</type></note>)");
    REQUIRE(score.parts.size() == 1);
    CHECK(measureRestTestNote(score).isRest);
    CHECK(Bool::no == measureRestTestNote(score).isMeasureRest);
    CHECK(DurationName::whole == measureRestTestNote(score).durationData.durationName);

    const WrittenXml written{toXml(score)};
    CHECK_EQUAL(1, written.countEmpty("rest", {{"measure", "no"}}));
    CHECK(written.findWithText("type", {}, "whole").has_value());
    CHECK(Bool::no == measureRestTestNote(roundTrip(score)).isMeasureRest);
}

T_END;

TEST(restMeasureAbsent, NoteData)
{
    const auto score =
        measureRestTestScore(R"(<note><rest/><duration>4</duration><voice>1</voice><type>whole</type></note>)");
    REQUIRE(score.parts.size() == 1);
    CHECK(measureRestTestNote(score).isRest);
    CHECK(Bool::unspecified == measureRestTestNote(score).isMeasureRest);

    const WrittenXml written{toXml(score)};
    CHECK_EQUAL(1, written.countEmpty("rest"));
    CHECK(written.findWithText("type", {}, "whole").has_value());
    CHECK(Bool::unspecified == measureRestTestNote(roundTrip(score)).isMeasureRest);
}

T_END;

// A score that is made in code, where the note type is set for every rest. Only a measure rest
// leaves it out.
TEST(authoredMeasureRestDoesNotHaveAType, NoteData)
{
    for (const auto isMeasureRest : {Bool::unspecified, Bool::yes, Bool::no})
    {
        ScoreData score;
        auto &measure = score.parts.emplace_back().measures.emplace_back();
        auto &note = measure.staves.emplace_back().voices[0].notes.emplace_back();
        note.isRest = true;
        note.isMeasureRest = isMeasureRest;
        note.durationData.durationName = DurationName::whole;
        note.durationData.durationTimeTicks = score.ticksPerQuarter * 4;

        const WrittenXml written{toXml(score)};
        CHECK_EQUAL(isMeasureRest != Bool::yes, written.findWithText("type", {}, "whole").has_value());
    }
}

T_END;

TEST(strongAccentDirection, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];

    NoteData upNote;
    upNote.tickTimePosition = 0;
    upNote.durationData.durationTimeTicks = score.ticksPerQuarter;
    upNote.durationData.durationName = DurationName::quarter;
    upNote.noteAttachmentData.marks.emplace_back(MarkType::strongAccentUp);
    voice.notes.push_back(upNote);

    NoteData downNote;
    downNote.tickTimePosition = score.ticksPerQuarter;
    downNote.durationData.durationTimeTicks = score.ticksPerQuarter;
    downNote.durationData.durationName = DurationName::quarter;
    downNote.noteAttachmentData.marks.emplace_back(MarkType::strongAccentDown);
    voice.notes.push_back(downNote);

    NoteData plainNote;
    plainNote.tickTimePosition = score.ticksPerQuarter * 2;
    plainNote.durationData.durationTimeTicks = score.ticksPerQuarter;
    plainNote.durationData.durationName = DurationName::quarter;
    plainNote.noteAttachmentData.marks.emplace_back(MarkType::strongAccent);
    voice.notes.push_back(plainNote);

    auto r1 = fromScore(score);
    REQUIRE(r1.ok());
    std::stringstream ss;
    std::move(r1).value().writeToStream(ss);
    const std::string xml = ss.str();
    const WrittenXml written{xml};
    CHECK_EQUAL(1, written.countEmpty("strong-accent", {{"type", "up"}}));
    CHECK_EQUAL(1, written.countEmpty("strong-accent", {{"type", "down"}}));
    CHECK_EQUAL(1, written.countEmpty("strong-accent"));

    std::istringstream iss{xml};
    auto r2 = MusicXml::fromStream(iss);
    REQUIRE(r2.ok());
    const auto rd = getScore(std::move(r2).value());
    REQUIRE(rd.ok());
    const auto outScore = rd.value();

    const auto &outNotes = outScore.parts.back().measures.back().staves.back().voices.at(0).notes;
    REQUIRE(outNotes.size() == static_cast<size_t>(3));
    CHECK(outNotes.at(0).noteAttachmentData.marks.at(0).markType == MarkType::strongAccentUp);
    CHECK(outNotes.at(1).noteAttachmentData.marks.at(0).markType == MarkType::strongAccentDown);
    CHECK(outNotes.at(2).noteAttachmentData.marks.at(0).markType == MarkType::strongAccent);
}

T_END;

TEST(explicitStaffOnSingleStaffPartRoundTrips, NoteData)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<score-partwise version="3.0">
  <part-list>
    <score-part id="P1">
      <part-name>x</part-name>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes>
        <divisions>1</divisions>
      </attributes>
      <note>
        <pitch><step>C</step><octave>4</octave></pitch>
        <duration>1</duration>
        <voice>1</voice>
        <type>quarter</type>
        <staff>1</staff>
      </note>
    </measure>
  </part>
</score-partwise>
)";

    const auto score = fromXml(xml);
    const auto &notes = score.parts.back().measures.back().staves.back().voices.at(0).notes;
    REQUIRE(notes.size() == 1);
    CHECK(notes.at(0).writeStaffNumber == Bool::yes);

    const auto outXml = toXml(score);
    CHECK(outXml.find("<staff>1</staff>") != std::string::npos);
}

T_END;

TEST(omittedStaffOnMultiStaffPartRoundTrips, NoteData)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<score-partwise version="3.0">
  <part-list>
    <score-part id="P1">
      <part-name>x</part-name>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes>
        <divisions>1</divisions>
        <staves>2</staves>
      </attributes>
      <note>
        <pitch><step>C</step><octave>5</octave></pitch>
        <duration>1</duration>
        <voice>1</voice>
        <type>quarter</type>
      </note>
      <backup><duration>1</duration></backup>
      <note>
        <pitch><step>C</step><octave>3</octave></pitch>
        <duration>1</duration>
        <voice>1</voice>
        <type>quarter</type>
        <staff>2</staff>
      </note>
    </measure>
  </part>
</score-partwise>
)";

    const auto score = fromXml(xml);
    const auto &staves = score.parts.back().measures.back().staves;
    REQUIRE(staves.size() == 2);
    const auto &firstStaffNotes = staves.at(0).voices.at(0).notes;
    const auto &secondStaffNotes = staves.at(1).voices.at(0).notes;
    REQUIRE(firstStaffNotes.size() == 1);
    REQUIRE(secondStaffNotes.size() == 1);
    CHECK(firstStaffNotes.at(0).writeStaffNumber == Bool::no);
    CHECK(secondStaffNotes.at(0).writeStaffNumber == Bool::unspecified);

    const auto outXml = toXml(score);
    CHECK(outXml.find("<staff>1</staff>") == std::string::npos);
    CHECK(outXml.find("<staff>2</staff>") != std::string::npos);
}

T_END;

TEST(writeStaffNumberNoIsIgnoredOffFirstStaff, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    measure.staves.emplace_back();

    NoteData note;
    note.tickTimePosition = 0;
    note.durationData.durationTimeTicks = score.ticksPerQuarter;
    note.durationData.durationName = DurationName::quarter;
    note.writeStaffNumber = Bool::no;
    measure.staves.at(1).voices[0].notes.push_back(note);

    const auto xml = toXml(score);
    CHECK(xml.find("<staff>2</staff>") != std::string::npos);
}

T_END;

TEST(implicitStaffOnSingleStaffPartOmitsElement, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &voice = measure.staves.back().voices[0];

    NoteData note;
    note.tickTimePosition = 0;
    note.durationData.durationTimeTicks = score.ticksPerQuarter;
    note.durationData.durationName = DurationName::quarter;
    voice.notes.push_back(note);

    const auto xml = toXml(score);
    CHECK(xml.find("<staff>") == std::string::npos);
}

T_END;

// issue #452: a <tuplet> on a dotted note whose <time-modification> does not restate the
// normal figure guesses that figure from the note, dots included. The guess repeats what the
// note already says, so it stays out of the file unless the writer is told to state it.
TEST(guessedTupletNormalKeepsTheNoteDots, NoteData)
{
    const std::string xml = R"(<score-partwise version="3.0">
  <part-list>
    <score-part id="P1">
      <part-name>MusicXML Part</part-name>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes>
        <divisions>2</divisions>
      </attributes>
      <note>
        <pitch>
          <step>C</step>
          <octave>4</octave>
        </pitch>
        <duration>1</duration>
        <voice>1</voice>
        <type>quarter</type>
        <dot/>
        <time-modification>
          <actual-notes>3</actual-notes>
          <normal-notes>2</normal-notes>
        </time-modification>
        <notations>
          <tuplet type="start" number="1"/>
        </notations>
      </note>
    </measure>
  </part>
</score-partwise>
)";

    const auto score = mxtest::fromXml(xml);
    const auto &starts =
        score.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes.at(0).noteAttachmentData.tupletStarts;
    REQUIRE(1 == starts.size());
    CHECK(DurationName::quarter == starts.at(0).normalDurationName);
    CHECK_EQUAL(1, starts.at(0).normalDots);

    // the source stated no portions, so neither is written back
    const auto written = mxtest::toXml(score);
    CHECK(written.find("<tuplet-normal>") == std::string::npos);

    // reading the written document back reports the same dotted normal figure
    const auto reread = mxtest::fromXml(written);
    const auto &rereread =
        reread.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes.at(0).noteAttachmentData.tupletStarts;
    REQUIRE(1 == rereread.size());
    CHECK(DurationName::quarter == rereread.at(0).normalDurationName);
    CHECK_EQUAL(1, rereread.at(0).normalDots);

    // asking for the portion spells the dotted figure out
    auto forced = score;
    forced.parts.at(0)
        .measures.at(0)
        .staves.at(0)
        .voices.at(0)
        .notes.at(0)
        .noteAttachmentData.tupletStarts.at(0)
        .writeNormal = Bool::yes;
    const auto forcedXml = mxtest::toXml(forced);
    const auto normalPos = forcedXml.find("<tuplet-normal>");
    REQUIRE(normalPos != std::string::npos);
    const auto normalEnd = forcedXml.find("</tuplet-normal>", normalPos);
    REQUIRE(normalEnd != std::string::npos);
    CHECK(forcedXml.substr(normalPos, normalEnd - normalPos).find("<tuplet-dot") != std::string::npos);
}

// issue #443: the position attributes of a <tuplet> were read into TupletStart and TupletStop and
// never written, so the placement of a tuplet bracket was lost on write.
TEST(tupletPositionDataSurvivesWriteAndRead, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];
    voice.notes.emplace_back();
    auto &note = voice.notes.back();

    TupletStart start;
    start.positionData.isDefaultXSpecified = true;
    start.positionData.defaultX = 12.5;
    start.positionData.isDefaultYSpecified = true;
    start.positionData.defaultY = -3.5;
    start.positionData.isRelativeXSpecified = true;
    start.positionData.relativeX = 1.5;
    start.positionData.isRelativeYSpecified = true;
    start.positionData.relativeY = 2.5;
    start.positionData.placement = Placement::above;
    note.noteAttachmentData.tupletStarts.push_back(start);

    TupletStop stop;
    stop.positionData.isDefaultXSpecified = true;
    stop.positionData.defaultX = 44.5;
    note.noteAttachmentData.tupletStops.push_back(stop);

    const auto written = toXml(score);
    CHECK(written.find("default-x=\"12.5\"") != std::string::npos);
    CHECK(written.find("default-y=\"-3.5\"") != std::string::npos);
    CHECK(written.find("relative-x=\"1.5\"") != std::string::npos);
    CHECK(written.find("relative-y=\"2.5\"") != std::string::npos);
    CHECK(written.find("placement=\"above\"") != std::string::npos);
    CHECK(written.find("default-x=\"44.5\"") != std::string::npos);

    const auto out = roundTrip(score);
    const auto &outStarts =
        out.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes.at(0).noteAttachmentData.tupletStarts;
    REQUIRE(1 == outStarts.size());
    CHECK(outStarts.at(0).positionData.isDefaultXSpecified);
    CHECK(outStarts.at(0).positionData.isDefaultYSpecified);
    CHECK(outStarts.at(0).positionData.isRelativeXSpecified);
    CHECK(outStarts.at(0).positionData.isRelativeYSpecified);
    CHECK_DOUBLES_EQUAL(12.5, outStarts.at(0).positionData.defaultX, 0.00001);
    CHECK_DOUBLES_EQUAL(-3.5, outStarts.at(0).positionData.defaultY, 0.00001);
    CHECK_DOUBLES_EQUAL(1.5, outStarts.at(0).positionData.relativeX, 0.00001);
    CHECK_DOUBLES_EQUAL(2.5, outStarts.at(0).positionData.relativeY, 0.00001);
    CHECK(Placement::above == outStarts.at(0).positionData.placement);

    const auto &outStops =
        out.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes.at(0).noteAttachmentData.tupletStops;
    REQUIRE(1 == outStops.size());
    CHECK(outStops.at(0).positionData.isDefaultXSpecified);
    CHECK_DOUBLES_EQUAL(44.5, outStops.at(0).positionData.defaultX, 0.00001);
}

T_END;

// issue #443: accidental marks were read into MarkData and never written back.
TEST(accidentalMarkSurvivesWriteAndRead, NoteData)
{
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &staff = measure.staves.back();
    auto &voice = staff.voices[0];
    voice.notes.emplace_back();
    auto &note = voice.notes.back();

    MarkData mark{MarkType::accidentalMarkSharp};
    mark.positionData.isDefaultXSpecified = true;
    mark.positionData.defaultX = 7.5;
    mark.positionData.placement = Placement::above;
    note.noteAttachmentData.marks.push_back(mark);

    const auto written = toXml(score);
    CHECK(written.find("<accidental-mark") != std::string::npos);
    CHECK(written.find(">sharp<") != std::string::npos);
    CHECK(written.find("default-x=\"7.5\"") != std::string::npos);

    const auto out = roundTrip(score);
    const auto &marks = out.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes.at(0).noteAttachmentData.marks;
    REQUIRE(1 == marks.size());
    CHECK(MarkType::accidentalMarkSharp == marks.at(0).markType);
    CHECK(marks.at(0).positionData.isDefaultXSpecified);
    CHECK_DOUBLES_EQUAL(7.5, marks.at(0).positionData.defaultX, 0.00001);
    CHECK(Placement::above == marks.at(0).positionData.placement);
}

T_END;

// Parse the synthetic accidental-mark file, a trill with a sharp that sets every attribute
// accidental-mark has, and confirm the trill's accidental carries all of them.
TEST(readsSyntheticAccidentalMarkFixture, NoteData)
{
    const std::string path = mxtest::getResourcesDirectoryPath() + "synthetic/accidental-mark.3.1.xml";
    auto docResult = MusicXml::fromFile(path);
    REQUIRE(docResult.ok());
    const auto scoreResult = getScore(std::move(docResult).value());
    REQUIRE(scoreResult.ok());
    const auto &score = scoreResult.value();

    const auto &marks =
        score.parts.back().measures.back().staves.back().voices.at(0).notes.back().noteAttachmentData.marks;
    REQUIRE(1 == marks.size());
    CHECK(MarkType::trillMark == marks.at(0).markType);
    REQUIRE(marks.at(0).choice.isOrnament());
    const auto accidentals = marks.at(0).choice.ornament().accidentals;
    REQUIRE(1 == accidentals.size());
    const auto &sharp = accidentals.at(0);

    CHECK(Accidental::sharp == sharp.accidental);
    CHECK(Bool::yes == sharp.parentheses);
    CHECK(Bool::yes == sharp.bracket);
    CHECK(SymbolSize::full == sharp.size);
    REQUIRE(sharp.smufl.has_value());
    CHECK("accidentalSharp" == *sharp.smufl);
    REQUIRE(sharp.id.has_value());
    CHECK("id3" == sharp.id->value());

    CHECK(sharp.positionData.isDefaultXSpecified);
    CHECK_DOUBLES_EQUAL(1.0, sharp.positionData.defaultX, 0.00001);
    CHECK(sharp.positionData.isDefaultYSpecified);
    CHECK_DOUBLES_EQUAL(1.0, sharp.positionData.defaultY, 0.00001);
    CHECK(sharp.positionData.isRelativeXSpecified);
    CHECK_DOUBLES_EQUAL(1.0, sharp.positionData.relativeX, 0.00001);
    CHECK(sharp.positionData.isRelativeYSpecified);
    CHECK_DOUBLES_EQUAL(1.0, sharp.positionData.relativeY, 0.00001);
    CHECK(Placement::above == sharp.positionData.placement);

    REQUIRE(1 == sharp.printData.fontData.fontFamily.size());
    CHECK("x" == sharp.printData.fontData.fontFamily.at(0));
    CHECK(FontStyle::normal == sharp.printData.fontData.style);
    CHECK(FontWeight::normal == sharp.printData.fontData.weight);
    CHECK(FontSizeType::point == sharp.printData.fontData.sizeType);
    CHECK_DOUBLES_EQUAL(1.0, sharp.printData.fontData.sizePoint, 0.00001);
    CHECK(sharp.printData.isColorSpecified);
    CHECK(sharp.printData.color.isAlphaSpecified);
    CHECK(255 == sharp.printData.color.alpha);
    CHECK(0 == sharp.printData.color.red);
    CHECK(0 == sharp.printData.color.green);
    CHECK(0 == sharp.printData.color.blue);
}

T_END;

// Builds a one-note score whose note carries the given <notations> content.
inline std::string noteDataTestOneNoteXml(const std::string &notations)
{
    return R"(<score-partwise version="3.0">
  <part-list>
    <score-part id="P1">
      <part-name>MusicXML Part</part-name>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <note>
        <pitch>
          <step>C</step>
          <octave>4</octave>
        </pitch>
        <duration>1</duration>
        <voice>1</voice>
        <type>quarter</type>
        <notations>
)" + notations +
           R"(
        </notations>
      </note>
    </measure>
  </part>
</score-partwise>
)";
}

inline const std::vector<MarkData> &noteDataTestFirstNoteMarks(const ScoreData &score)
{
    return score.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes.at(0).noteAttachmentData.marks;
}

// issue #443: an accidental-mark inside <ornaments> belongs to the ornament before it, so the sharp
// over a trill is read as part of the trill and written back inside <ornaments> after it.
TEST(accidentalMarkOnAnOrnamentBelongsToTheOrnament, NoteData)
{
    const auto xml = noteDataTestOneNoteXml(R"(          <ornaments>
            <trill-mark/>
            <accidental-mark placement="above">sharp</accidental-mark>
          </ornaments>)");

    const auto score = fromXml(xml);
    const auto &marks = noteDataTestFirstNoteMarks(score);
    REQUIRE(1 == marks.size());
    CHECK(MarkType::trillMark == marks.at(0).markType);
    REQUIRE(marks.at(0).choice.isOrnament());
    CHECK(MarkDataChoice::Kind::ornament == marks.at(0).choice.kind());
    const auto accidentals = marks.at(0).choice.ornament().accidentals;
    REQUIRE(1 == accidentals.size());
    CHECK(Accidental::sharp == accidentals.at(0).accidental);
    CHECK(Placement::above == accidentals.at(0).positionData.placement);

    const auto written = toXml(score);
    const auto ornamentsPos = written.find("<ornaments>");
    const auto trillPos = written.find("<trill-mark");
    const auto accidentalPos = written.find("<accidental-mark");
    const auto ornamentsEndPos = written.find("</ornaments>");
    REQUIRE(ornamentsPos != std::string::npos);
    REQUIRE(trillPos != std::string::npos);
    REQUIRE(accidentalPos != std::string::npos);
    REQUIRE(ornamentsEndPos != std::string::npos);
    CHECK(ornamentsPos < trillPos);
    CHECK(trillPos < accidentalPos);
    CHECK(accidentalPos < ornamentsEndPos);

    const auto reread = fromXml(written);
    CHECK(marks == noteDataTestFirstNoteMarks(reread));
}

T_END;

// A turn may carry one accidental above it and another below it; both stay with the turn, in
// order.
TEST(turnKeepsItsAccidentalsInOrder, NoteData)
{
    const auto xml = noteDataTestOneNoteXml(R"(          <ornaments>
            <turn/>
            <accidental-mark placement="above">sharp</accidental-mark>
            <accidental-mark placement="below">three-quarters-flat</accidental-mark>
          </ornaments>)");

    const auto score = fromXml(xml);
    const auto &marks = noteDataTestFirstNoteMarks(score);
    REQUIRE(1 == marks.size());
    CHECK(MarkType::turn == marks.at(0).markType);
    const auto accidentals = marks.at(0).choice.ornament().accidentals;
    REQUIRE(2 == accidentals.size());
    CHECK(Accidental::sharp == accidentals.at(0).accidental);
    CHECK(Placement::above == accidentals.at(0).positionData.placement);
    CHECK(Accidental::threeQuartersFlat == accidentals.at(1).accidental);
    CHECK(Placement::below == accidentals.at(1).positionData.placement);

    const auto written = toXml(score);
    const auto sharpPos = written.find(">sharp<");
    const auto flatPos = written.find(">three-quarters-flat<");
    REQUIRE(sharpPos != std::string::npos);
    REQUIRE(flatPos != std::string::npos);
    CHECK(written.find("<turn") < sharpPos);
    CHECK(sharpPos < flatPos);
    CHECK(flatPos < written.find("</ornaments>"));
    CHECK(marks == noteDataTestFirstNoteMarks(fromXml(written)));
}

T_END;

// Each ornament keeps its own accidentals when one <ornaments> element holds several ornaments.
TEST(eachOrnamentKeepsItsOwnAccidentals, NoteData)
{
    const auto xml = noteDataTestOneNoteXml(R"(          <ornaments>
            <trill-mark/>
            <accidental-mark>flat</accidental-mark>
            <mordent/>
            <accidental-mark>natural</accidental-mark>
          </ornaments>)");

    const auto score = fromXml(xml);
    const auto &marks = noteDataTestFirstNoteMarks(score);
    REQUIRE(2 == marks.size());
    CHECK(MarkType::trillMark == marks.at(0).markType);
    REQUIRE(1 == marks.at(0).choice.ornament().accidentals.size());
    CHECK(Accidental::flat == marks.at(0).choice.ornament().accidentals.at(0).accidental);
    CHECK(MarkType::mordent == marks.at(1).markType);
    REQUIRE(1 == marks.at(1).choice.ornament().accidentals.size());
    CHECK(Accidental::natural == marks.at(1).choice.ornament().accidentals.at(0).accidental);
    CHECK(marks == noteDataTestFirstNoteMarks(fromXml(toXml(score))));
}

T_END;

// Reads the XML and returns the score, collecting the diagnostics the read reported.
inline ScoreData noteDataTestReadWithDiagnostics(const std::string &xml, Diagnostics &outDiagnostics)
{
    std::istringstream iss{xml};
    auto document = MusicXml::fromStream(iss);
    if (!document.ok())
        return {};
    auto scoreResult = getScore(document.value(), outDiagnostics);
    if (!scoreResult.ok())
        return {};
    return scoreResult.value();
}

// Returns the diagnostics carrying exactly the given message.
inline std::vector<Diagnostic> noteDataTestDiagnosticsWithMessage(const Diagnostics &diagnostics,
                                                                  const std::string &message)
{
    std::vector<Diagnostic> out;
    for (const auto &diagnostic : diagnostics.all())
    {
        if (diagnostic.message == message)
        {
            out.push_back(diagnostic);
        }
    }
    return out;
}

// A tremolo cannot hold accidentals, so an accidental after one is read as a standalone accidental
// mark, after the ornament marks, and the read says so.
TEST(accidentalMarkAfterTremoloIsStandalone, NoteData)
{
    const auto xml = noteDataTestOneNoteXml(R"(          <ornaments>
            <tremolo type="single">3</tremolo>
            <accidental-mark placement="below">flat</accidental-mark>
            <trill-mark/>
          </ornaments>)");

    Diagnostics diagnostics;
    const auto score = noteDataTestReadWithDiagnostics(xml, diagnostics);
    const auto &marks = noteDataTestFirstNoteMarks(score);
    REQUIRE(3 == marks.size());
    CHECK(MarkType::tremoloSingleThree == marks.at(0).markType);
    CHECK(MarkType::trillMark == marks.at(1).markType);
    CHECK(marks.at(1).choice.isNone());
    CHECK(MarkType::accidentalMarkFlat == marks.at(2).markType);
    CHECK(Placement::below == marks.at(2).positionData.placement);

    const auto fallbacks = noteDataTestDiagnosticsWithMessage(
        diagnostics, "an accidental-mark after a tremolo is read as a standalone accidental mark");
    REQUIRE(1 == fallbacks.size());
    CHECK(Severity::warning == fallbacks.front().severity);
    CHECK(DiagnosticCode::valueAdjusted == fallbacks.front().code);
}

T_END;

// An other-ornament and a wavy line cannot hold accidentals either; theirs are read as standalone
// accidental marks too, one diagnostic each.
TEST(accidentalMarkAfterOtherOrnamentOrWavyLineIsStandalone, NoteData)
{
    const auto xml = noteDataTestOneNoteXml(R"(          <ornaments>
            <other-ornament>x</other-ornament>
            <accidental-mark>sharp</accidental-mark>
            <wavy-line type="start"/>
            <accidental-mark>natural</accidental-mark>
          </ornaments>)");

    Diagnostics diagnostics;
    const auto score = noteDataTestReadWithDiagnostics(xml, diagnostics);
    const auto &note = score.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes.at(0);
    const auto &marks = note.noteAttachmentData.marks;
    REQUIRE(3 == marks.size());
    CHECK(MarkType::otherOrnament == marks.at(0).markType);
    CHECK(MarkType::accidentalMarkSharp == marks.at(1).markType);
    CHECK(MarkType::accidentalMarkNatural == marks.at(2).markType);
    CHECK(1 == note.noteAttachmentData.wavyLineStarts.size());

    CHECK(1 == noteDataTestDiagnosticsWithMessage(
                   diagnostics, "an accidental-mark after an other-ornament is read as a standalone accidental mark")
                   .size());
    CHECK(1 == noteDataTestDiagnosticsWithMessage(
                   diagnostics, "an accidental-mark after a wavy-line is read as a standalone accidental mark")
                   .size());
}

T_END;

// An ornament's accidentals do not take MusicXML's "other" value, so an ornament's "other"
// accidental is left out, the read says so, and the ornament's other accidentals are kept.
TEST(otherAccidentalOnAnOrnamentIsDropped, NoteData)
{
    const auto xml = noteDataTestOneNoteXml(R"(          <ornaments>
            <turn/>
            <accidental-mark>other</accidental-mark>
            <accidental-mark>flat</accidental-mark>
          </ornaments>)");

    Diagnostics diagnostics;
    const auto score = noteDataTestReadWithDiagnostics(xml, diagnostics);
    const auto &marks = noteDataTestFirstNoteMarks(score);
    REQUIRE(1 == marks.size());
    CHECK(MarkType::turn == marks.at(0).markType);
    const auto accidentals = marks.at(0).choice.ornament().accidentals;
    REQUIRE(1 == accidentals.size());
    CHECK(Accidental::flat == accidentals.at(0).accidental);

    const auto dropped = noteDataTestDiagnosticsWithMessage(
        diagnostics, "an ornament's accidental-mark \"other\" is not supported and is not read");
    REQUIRE(1 == dropped.size());
    CHECK(Severity::error == dropped.front().severity);
    CHECK(DiagnosticCode::droppedData == dropped.front().code);
}

T_END;

// A note may have both an accidental of its own in <notations> and an ornament with an accidental;
// each keeps its place on write.
TEST(standaloneAndOrnamentAccidentalsOnOneNote, NoteData)
{
    const auto xml = noteDataTestOneNoteXml(R"(          <accidental-mark placement="below">flat</accidental-mark>
          <ornaments>
            <trill-mark/>
            <accidental-mark placement="above">sharp</accidental-mark>
          </ornaments>)");

    const auto score = fromXml(xml);
    const auto &marks = noteDataTestFirstNoteMarks(score);
    REQUIRE(2 == marks.size());
    CHECK(MarkType::accidentalMarkFlat == marks.at(0).markType);
    CHECK(MarkType::trillMark == marks.at(1).markType);
    REQUIRE(1 == marks.at(1).choice.ornament().accidentals.size());

    const auto written = toXml(score);
    const auto flatPos = written.find(">flat<");
    const auto ornamentsPos = written.find("<ornaments>");
    const auto sharpPos = written.find(">sharp<");
    REQUIRE(flatPos != std::string::npos);
    REQUIRE(ornamentsPos != std::string::npos);
    REQUIRE(sharpPos != std::string::npos);
    CHECK(flatPos < ornamentsPos);
    CHECK(ornamentsPos < sharpPos);
    CHECK(marks == noteDataTestFirstNoteMarks(fromXml(written)));
}

T_END;

// A standalone accidental-mark reads how it is drawn into AccidentalMarkData and MarkData::printData
// and writes each attribute back. One without these attributes has no payload and no print data.
TEST(standaloneAccidentalMarkKeepsHowItIsDrawn, NoteData)
{
    const auto xml = noteDataTestOneNoteXml(
        R"(          <accidental-mark parentheses="no" bracket="yes" size="grace-cue" font-size="10" color="#00FF00" placement="below" smufl="accidentalNaturalSmall" id="nat1">natural</accidental-mark>
          <accidental-mark>flat</accidental-mark>)");

    const auto score = fromXml(xml);
    const auto &marks = noteDataTestFirstNoteMarks(score);
    REQUIRE(2 == marks.size());

    const auto &natural = marks.at(0);
    CHECK(MarkType::accidentalMarkNatural == natural.markType);
    CHECK(Placement::below == natural.positionData.placement);
    CHECK(FontSizeType::point == natural.printData.fontData.sizeType);
    CHECK_DOUBLES_EQUAL(10.0, natural.printData.fontData.sizePoint, 0.00001);
    CHECK(natural.printData.isColorSpecified);
    CHECK(0 == natural.printData.color.red);
    CHECK(255 == natural.printData.color.green);
    CHECK(0 == natural.printData.color.blue);
    REQUIRE(natural.choice.isAccidentalMark());
    const auto payload = natural.choice.accidentalMark();
    CHECK(Bool::no == payload.parentheses);
    CHECK(Bool::yes == payload.bracket);
    CHECK(SymbolSize::graceCue == payload.size);
    REQUIRE(payload.smufl.has_value());
    CHECK("accidentalNaturalSmall" == *payload.smufl);
    REQUIRE(payload.id.has_value());
    CHECK("nat1" == payload.id->value());

    const auto &flat = marks.at(1);
    CHECK(MarkType::accidentalMarkFlat == flat.markType);
    CHECK(flat.choice.isNone());
    CHECK(PrintData{} == flat.printData);

    const auto written = toXml(score);
    for (const std::string attribute :
         {"parentheses=\"no\"", "bracket=\"yes\"", "size=\"grace-cue\"", "font-size=\"10\"", "color=\"#00FF00\"",
          "smufl=\"accidentalNaturalSmall\"", "id=\"nat1\""})
    {
        CHECK(written.find(attribute) != std::string::npos);
    }
    CHECK(written.find("<accidental-mark>flat</accidental-mark>") != std::string::npos);
    CHECK(marks == noteDataTestFirstNoteMarks(fromXml(written)));
}

T_END;

// A one-measure score with two quarter notes, for the print-leger tests.
ScoreData noteDataTestPrintLegerScore()
{
    ScoreData score;
    score.ticksPerQuarter = 4;
    score.parts.emplace_back();
    auto &staff = score.parts.back().measures.emplace_back().staves.emplace_back();
    auto &voice = staff.voices[0];
    for (int tick = 0; tick < 8; tick += 4)
    {
        auto &note = voice.notes.emplace_back();
        note.pitchData.step = Step::c;
        note.pitchData.octave = 6;
        note.durationData.durationName = DurationName::quarter;
        note.durationData.durationTimeTicks = 4;
        note.tickTimePosition = tick;
    }
    return score;
}

// Leger lines forced off and forced on are both written and read back.
TEST(printLegerRoundTrips, NoteData)
{
    auto score = noteDataTestPrintLegerScore();
    auto &notes = score.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes;
    notes.at(0).printLeger = Bool::no;
    notes.at(1).printLeger = Bool::yes;

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("print-leger=\"no\"") != std::string::npos);
    CHECK(xml.find("print-leger=\"yes\"") != std::string::npos);

    const auto out = mxtest::roundTrip(score);
    const auto &outNotes = out.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes;
    REQUIRE(outNotes.size() == 2);
    CHECK(outNotes.at(0).printLeger == Bool::no);
    CHECK(outNotes.at(1).printLeger == Bool::yes);
    CHECK(out.parts.at(0).measures == score.parts.at(0).measures);
}

T_END;

TEST(printLegerReadsFromXml, NoteData)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<!DOCTYPE score-partwise PUBLIC "-//Recordare//DTD MusicXML 4.0 Partwise//EN" "http://www.musicxml.org/dtds/partwise.dtd">
<score-partwise version="4.0">
  <part-list><score-part id="P1"><part-name>P</part-name></score-part></part-list>
  <part id="P1">
    <measure number="1">
      <attributes><divisions>1</divisions></attributes>
      <note print-leger="no"><pitch><step>C</step><octave>6</octave></pitch><duration>1</duration><type>quarter</type></note>
      <note print-leger="yes"><pitch><step>D</step><octave>6</octave></pitch><duration>1</duration><type>quarter</type></note>
      <note><pitch><step>E</step><octave>6</octave></pitch><duration>2</duration><type>half</type></note>
    </measure>
  </part>
</score-partwise>)";

    const auto score = mxtest::fromXml(xml);
    const auto &notes = score.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes;
    REQUIRE(notes.size() == 3);
    CHECK(notes.at(0).printLeger == Bool::no);
    CHECK(notes.at(1).printLeger == Bool::yes);
    CHECK(notes.at(2).printLeger == Bool::unspecified);
}

T_END;

// A note that leaves printLeger unspecified does not write the attribute.
TEST(printLegerUnspecifiedWritesNothing, NoteData)
{
    const auto score = noteDataTestPrintLegerScore();
    CHECK(mxtest::toXml(score).find("print-leger") == std::string::npos);

    const auto out = mxtest::roundTrip(score);
    const auto &outNotes = out.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes;
    REQUIRE(outNotes.size() == 2);
    CHECK(outNotes.at(0).printLeger == Bool::unspecified);
    CHECK(outNotes.at(1).printLeger == Bool::unspecified);
}

T_END;

// An accidental that MusicXML does not have a value for is written as other with its SMuFL glyph
// name, and both are read back.
TEST(accidentalOtherWithSmuflRoundTrips, NoteData)
{
    auto score = makeNoteheadScore();
    auto &note = score.parts.back().measures.back().staves.back().voices.at(0).notes.back();
    note.pitchData.alter = -1;
    note.pitchData.accidental = Accidental::other;
    note.accidentalSmufl = "accidentalFlatThreeArrowsUp";

    const std::string xml = mxtest::toXml(score);
    CHECK(xml.find(R"(<accidental smufl="accidentalFlatThreeArrowsUp">other</accidental>)") != std::string::npos);

    const auto outScore = mxtest::fromXml(xml);
    const auto &outNote = firstNoteheadNote(outScore);
    CHECK(Accidental::other == outNote.pitchData.accidental);
    REQUIRE(outNote.accidentalSmufl.has_value());
    CHECK_EQUAL("accidentalFlatThreeArrowsUp", *outNote.accidentalSmufl);
    CHECK(outScore.parts.front().measures == score.parts.front().measures);
}

T_END;

// The glyph name is read for other and for an accidental that MusicXML names, and stays empty
// when the file does not give one.
TEST(accidentalSmuflReadsFromXml, NoteData)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<!DOCTYPE score-partwise PUBLIC "-//Recordare//DTD MusicXML 4.0 Partwise//EN" "http://www.musicxml.org/dtds/partwise.dtd">
<score-partwise version="4.0">
  <part-list><score-part id="P1"><part-name>P</part-name></score-part></part-list>
  <part id="P1">
    <measure number="1">
      <attributes><divisions>1</divisions></attributes>
      <note><pitch><step>B</step><alter>-1</alter><octave>4</octave></pitch><duration>1</duration><type>quarter</type><accidental smufl="accidentalFlatThreeArrowsUp">other</accidental></note>
      <note><pitch><step>C</step><alter>1</alter><octave>5</octave></pitch><duration>1</duration><type>quarter</type><accidental smufl="accidentalSharpOneArrowUp">sharp</accidental></note>
      <note><pitch><step>D</step><alter>-1</alter><octave>5</octave></pitch><duration>2</duration><type>half</type><accidental>flat</accidental></note>
    </measure>
  </part>
</score-partwise>)";

    const auto score = mxtest::fromXml(xml);
    const auto &notes = score.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes;
    REQUIRE(notes.size() == 3);
    CHECK(Accidental::other == notes.at(0).pitchData.accidental);
    REQUIRE(notes.at(0).accidentalSmufl.has_value());
    CHECK_EQUAL("accidentalFlatThreeArrowsUp", *notes.at(0).accidentalSmufl);
    CHECK(Accidental::sharp == notes.at(1).pitchData.accidental);
    REQUIRE(notes.at(1).accidentalSmufl.has_value());
    CHECK_EQUAL("accidentalSharpOneArrowUp", *notes.at(1).accidentalSmufl);
    CHECK(Accidental::flat == notes.at(2).pitchData.accidental);
    CHECK(!notes.at(2).accidentalSmufl.has_value());
}

T_END;

// other without a glyph name is still written and read back, as Notehead::other is.
TEST(accidentalOtherWithoutSmuflIsWritten, NoteData)
{
    auto score = makeNoteheadScore();
    auto &note = score.parts.back().measures.back().staves.back().voices.at(0).notes.back();
    note.pitchData.accidental = Accidental::other;

    const std::string xml = mxtest::toXml(score);
    CHECK(xml.find("<accidental>other</accidental>") != std::string::npos);

    const auto outScore = mxtest::fromXml(xml);
    const auto &outNote = firstNoteheadNote(outScore);
    CHECK(Accidental::other == outNote.pitchData.accidental);
    CHECK(!outNote.accidentalSmufl.has_value());
}

T_END;

// An absent or empty glyph name does not write a smufl attribute, and a glyph name on a note
// without an accidental does not write an accidental.
TEST(accidentalSmuflAbsentOrEmptyWritesNothing, NoteData)
{
    auto score = makeNoteheadScore();
    auto &note = score.parts.back().measures.back().staves.back().voices.at(0).notes.back();
    note.pitchData.accidental = Accidental::sharp;
    std::string xml = mxtest::toXml(score);
    CHECK(xml.find("<accidental>sharp</accidental>") != std::string::npos);
    const auto outScore = mxtest::fromXml(xml);
    CHECK(!firstNoteheadNote(outScore).accidentalSmufl.has_value());

    note.accidentalSmufl = "";
    xml = mxtest::toXml(score);
    CHECK(xml.find("<accidental>sharp</accidental>") != std::string::npos);

    note.pitchData.accidental = Accidental::none;
    note.accidentalSmufl = "accidentalSharp";
    xml = mxtest::toXml(score);
    CHECK(xml.find("<accidental") == std::string::npos);
}

T_END;

// A name that is not a SMuFL accidental glyph is not written, and the write reports it. The
// accidental itself is still written.
TEST(accidentalSmuflNotAnAccidental, NoteData)
{
    auto score = makeNoteheadScore();
    auto &note = score.parts.back().measures.back().staves.back().voices.at(0).notes.back();
    note.pitchData.accidental = Accidental::other;
    note.accidentalSmufl = "noteheadBlack";

    Diagnostics diagnostics;
    const auto document = fromScore(score, diagnostics);
    REQUIRE(document.ok());
    std::ostringstream xml;
    REQUIRE(document.value().writeToStream(xml).ok());
    CHECK(xml.str().find("<accidental>other</accidental>") != std::string::npos);

    const auto dropped = noteDataTestDiagnosticsWithMessage(
        diagnostics, "accidental smufl \"noteheadBlack\" is not a SMuFL accidental glyph name and is not written");
    REQUIRE(1 == dropped.size());
    CHECK(Severity::error == dropped.front().severity);
    CHECK(DiagnosticCode::droppedData == dropped.front().code);
}

T_END;

// An ornament's accidentals do not take other, so one set to other is not written and the write
// says so. The ornament's other accidentals are written.
TEST(otherAccidentalOnAnOrnamentIsNotWritten, NoteData)
{
    auto score = makeNoteheadScore();
    auto &note = score.parts.back().measures.back().staves.back().voices.at(0).notes.back();
    OrnamentAccidental other;
    other.accidental = Accidental::other;
    OrnamentAccidental flat;
    flat.accidental = Accidental::flat;
    MarkData turn{Placement::unspecified, MarkType::turn};
    turn.choice = OrnamentMarkData{{other, flat}};
    note.noteAttachmentData.marks.push_back(turn);

    Diagnostics diagnostics;
    const auto document = fromScore(score, diagnostics);
    REQUIRE(document.ok());
    std::ostringstream xml;
    REQUIRE(document.value().writeToStream(xml).ok());
    CHECK(xml.str().find("<accidental-mark>flat</accidental-mark>") != std::string::npos);
    CHECK(xml.str().find("other") == std::string::npos);

    const auto dropped = noteDataTestDiagnosticsWithMessage(
        diagnostics, "an ornament accidental of other is not supported and is not written");
    REQUIRE(1 == dropped.size());
    CHECK(Severity::error == dropped.front().severity);
    CHECK(DiagnosticCode::droppedData == dropped.front().code);
}

T_END;

#endif
