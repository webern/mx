// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hammer-ons and pull-offs are note-attached start/stop spanners that read and write inside a
// note's <technical>, go through the SpannerNumber identity mechanism, and carry a printed label.

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/MusicXml.h"
#include "mxpugi/mxpugi.hpp"
#include "mxtest/api/RoundTrip.h"
#include "mxtest/api/TestHelpers.h"
#include "mxtest/file/MxFileRepository.h"

using namespace mx::api;
using namespace mxtest;

inline ScoreData hammerOnPullOffApiTestScore(int inNoteCount)
{
    ScoreData score;
    score.parts.emplace_back();
    auto &part = score.parts.back();
    part.measures.emplace_back();
    auto &measure = part.measures.back();
    measure.staves.emplace_back();
    auto &voice = measure.staves.back().voices[0];
    const Step steps[] = {Step::e, Step::f, Step::g, Step::a};
    for (int i = 0; i < inNoteCount; ++i)
    {
        NoteData note;
        note.pitchData.step = steps[i % 4];
        note.pitchData.octave = 3;
        note.durationData.durationName = DurationName::quarter;
        note.durationData.durationTimeTicks = score.ticksPerQuarter;
        note.tickTimePosition = i * score.ticksPerQuarter;
        voice.notes.push_back(note);
    }
    return score;
}

inline std::vector<NoteData> &hammerOnPullOffApiTestNotes(ScoreData &score)
{
    return score.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes;
}

inline const std::vector<NoteData> &hammerOnPullOffApiTestNotes(const ScoreData &score)
{
    return score.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes;
}

TEST(startStopRoundTrip, HammerOnPullOff)
{
    auto score = hammerOnPullOffApiTestScore(2);
    auto &notes = hammerOnPullOffApiTestNotes(score);

    HammerOnPullOffStart start{HammerOnPullOffType::hammerOn};
    start.number = SpannerNumber(1);
    start.text = "H";
    start.positionData.placement = Placement::above;
    notes.at(0).noteAttachmentData.hammerOnPullOffStarts.push_back(start);

    HammerOnPullOffStop stop{HammerOnPullOffType::hammerOn};
    stop.number = SpannerNumber(1);
    notes.at(1).noteAttachmentData.hammerOnPullOffStops.push_back(stop);

    const auto roundTripped = roundTrip(score);
    const auto &outNotes = hammerOnPullOffApiTestNotes(roundTripped);
    REQUIRE(outNotes.size() == 2);

    REQUIRE(outNotes.at(0).noteAttachmentData.hammerOnPullOffStarts.size() == 1);
    CHECK(start == outNotes.at(0).noteAttachmentData.hammerOnPullOffStarts.at(0));
    CHECK(outNotes.at(0).noteAttachmentData.hammerOnPullOffStops.empty());

    REQUIRE(outNotes.at(1).noteAttachmentData.hammerOnPullOffStops.size() == 1);
    CHECK(stop == outNotes.at(1).noteAttachmentData.hammerOnPullOffStops.at(0));
    CHECK(outNotes.at(1).noteAttachmentData.hammerOnPullOffStarts.empty());
}

T_END

TEST(pullOffKeepsLabelFontAndColor, HammerOnPullOff)
{
    auto score = hammerOnPullOffApiTestScore(2);
    auto &notes = hammerOnPullOffApiTestNotes(score);

    HammerOnPullOffStart start{HammerOnPullOffType::pullOff};
    start.text = "P";
    start.printData.isColorSpecified = true;
    start.printData.color.red = 255;
    start.printData.fontData.style = FontStyle::italic;
    start.positionData.isDefaultYSpecified = true;
    start.positionData.defaultY = 20.0;
    notes.at(0).noteAttachmentData.hammerOnPullOffStarts.push_back(start);
    notes.at(1).noteAttachmentData.hammerOnPullOffStops.emplace_back(HammerOnPullOffType::pullOff);

    const auto roundTripped = roundTrip(score);
    const auto &outNotes = hammerOnPullOffApiTestNotes(roundTripped);

    REQUIRE(outNotes.at(0).noteAttachmentData.hammerOnPullOffStarts.size() == 1);
    const auto &outStart = outNotes.at(0).noteAttachmentData.hammerOnPullOffStarts.at(0);
    CHECK(outStart.hammerOnPullOffType == HammerOnPullOffType::pullOff);
    CHECK(outStart.number.kind() == SpannerNumber::Kind::unspecified);
    CHECK_EQUAL(std::string{"P"}, outStart.text);
    CHECK(outStart.printData.isColorSpecified);
    CHECK_EQUAL(255, static_cast<int>(outStart.printData.color.red));
    CHECK(outStart.printData.fontData.style == FontStyle::italic);
    CHECK(outStart.positionData.isDefaultYSpecified);
    CHECK_DOUBLES_EQUAL(20.0, outStart.positionData.defaultY, 0.00001);

    REQUIRE(outNotes.at(1).noteAttachmentData.hammerOnPullOffStops.size() == 1);
    CHECK(outNotes.at(1).noteAttachmentData.hammerOnPullOffStops.at(0).hammerOnPullOffType ==
          HammerOnPullOffType::pullOff);
}

T_END

// Hammer-ons and pull-offs are written inside <technical>, ahead of marks such as fret.
TEST(writesFirstInsideTechnical, HammerOnPullOff)
{
    auto score = hammerOnPullOffApiTestScore(2);
    auto &notes = hammerOnPullOffApiTestNotes(score);

    auto &fret = notes.at(0).noteAttachmentData.marks.emplace_back(MarkType::fret);
    fret.name = "4";
    HammerOnPullOffStart start{HammerOnPullOffType::pullOff};
    start.text = "P";
    notes.at(0).noteAttachmentData.hammerOnPullOffStarts.push_back(start);
    notes.at(1).noteAttachmentData.hammerOnPullOffStops.emplace_back(HammerOnPullOffType::pullOff);

    const auto xml = toXml(score);
    mxpugi::xml_document xdoc;
    REQUIRE(xdoc.load_string(xml.c_str()));

    const auto technical =
        xdoc.document_element().child("part").child("measure").child("note").child("notations").child("technical");
    REQUIRE(technical);
    const auto first = technical.first_child();
    REQUIRE(first);
    CHECK_EQUAL(std::string{"pull-off"}, std::string{first.name()});
    CHECK_EQUAL(std::string{"start"}, std::string{first.attribute("type").value()});
    CHECK_EQUAL(std::string{"P"}, std::string{first.child_value()});
    const auto second = first.next_sibling();
    REQUIRE(second);
    CHECK_EQUAL(std::string{"fret"}, std::string{second.name()});
}

T_END

// A note that ends one hammer-on and begins the next writes the stop before the start, whatever
// order the api vectors hold them in.
TEST(stopPrecedesStartOnAChainedNote, HammerOnPullOff)
{
    auto score = hammerOnPullOffApiTestScore(3);
    auto &notes = hammerOnPullOffApiTestNotes(score);

    notes.at(0).noteAttachmentData.hammerOnPullOffStarts.emplace_back(HammerOnPullOffType::hammerOn);
    notes.at(1).noteAttachmentData.hammerOnPullOffStarts.emplace_back(HammerOnPullOffType::hammerOn);
    notes.at(1).noteAttachmentData.hammerOnPullOffStops.emplace_back(HammerOnPullOffType::hammerOn);
    notes.at(2).noteAttachmentData.hammerOnPullOffStops.emplace_back(HammerOnPullOffType::hammerOn);

    const auto xml = toXml(score);
    mxpugi::xml_document xdoc;
    REQUIRE(xdoc.load_string(xml.c_str()));

    auto noteIter = xdoc.document_element().child("part").child("measure").children("note").begin();
    ++noteIter;
    const auto technical = noteIter->child("notations").child("technical");
    REQUIRE(technical);
    auto iter = technical.children("hammer-on").begin();
    REQUIRE(iter != technical.children("hammer-on").end());
    CHECK_EQUAL(std::string{"stop"}, std::string{iter->attribute("type").value()});
    ++iter;
    REQUIRE(iter != technical.children("hammer-on").end());
    CHECK_EQUAL(std::string{"start"}, std::string{iter->attribute("type").value()});

    const auto roundTripped = roundTrip(score);
    const auto &outNotes = hammerOnPullOffApiTestNotes(roundTripped);
    CHECK_EQUAL(1, static_cast<int>(outNotes.at(1).noteAttachmentData.hammerOnPullOffStarts.size()));
    CHECK_EQUAL(1, static_cast<int>(outNotes.at(1).noteAttachmentData.hammerOnPullOffStops.size()));
}

T_END

// Identity spanners get their numbers from the writer, and hammer-on and pull-off draw from
// separate pools even when both are open at once.
TEST(identityNumbersAssignedPerElementPool, HammerOnPullOff)
{
    auto score = hammerOnPullOffApiTestScore(4);
    auto &notes = hammerOnPullOffApiTestNotes(score);

    HammerOnPullOffStart hammerStart{HammerOnPullOffType::hammerOn};
    hammerStart.number = SpannerNumber("h");
    notes.at(0).noteAttachmentData.hammerOnPullOffStarts.push_back(hammerStart);

    HammerOnPullOffStart pullStart{HammerOnPullOffType::pullOff};
    pullStart.number = SpannerNumber("p");
    notes.at(1).noteAttachmentData.hammerOnPullOffStarts.push_back(pullStart);

    HammerOnPullOffStop hammerStop{HammerOnPullOffType::hammerOn};
    hammerStop.number = SpannerNumber("h");
    notes.at(2).noteAttachmentData.hammerOnPullOffStops.push_back(hammerStop);

    HammerOnPullOffStop pullStop{HammerOnPullOffType::pullOff};
    pullStop.number = SpannerNumber("p");
    notes.at(3).noteAttachmentData.hammerOnPullOffStops.push_back(pullStop);

    const auto roundTripped = roundTrip(score);
    const auto &outNotes = hammerOnPullOffApiTestNotes(roundTripped);

    REQUIRE(outNotes.at(0).noteAttachmentData.hammerOnPullOffStarts.size() == 1);
    REQUIRE(outNotes.at(1).noteAttachmentData.hammerOnPullOffStarts.size() == 1);
    CHECK(SpannerNumber(1) == outNotes.at(0).noteAttachmentData.hammerOnPullOffStarts.at(0).number);
    CHECK(SpannerNumber(1) == outNotes.at(1).noteAttachmentData.hammerOnPullOffStarts.at(0).number);

    REQUIRE(outNotes.at(2).noteAttachmentData.hammerOnPullOffStops.size() == 1);
    REQUIRE(outNotes.at(3).noteAttachmentData.hammerOnPullOffStops.size() == 1);
    CHECK(SpannerNumber(1) == outNotes.at(2).noteAttachmentData.hammerOnPullOffStops.at(0).number);
    CHECK(SpannerNumber(1) == outNotes.at(3).noteAttachmentData.hammerOnPullOffStops.at(0).number);
}

T_END

TEST(hammerOnAndPullOffAreNotMarks, HammerOnPullOff)
{
    const auto score = mxtest::MxFileRepository::loadFile("k004a_Technical.xml");
    int starts = 0;
    int stops = 0;
    for (const auto &measure : score.parts.at(0).measures)
    {
        for (const auto &staff : measure.staves)
        {
            for (const auto &voice : staff.voices)
            {
                for (const auto &note : voice.second.notes)
                {
                    const auto &attachments = note.noteAttachmentData;
                    starts += static_cast<int>(attachments.hammerOnPullOffStarts.size());
                    stops += static_cast<int>(attachments.hammerOnPullOffStops.size());

                    // In this file each hammer-on and pull-off is the only thing in its
                    // <technical>, so none of it may also show up as a mark.
                    if (!attachments.hammerOnPullOffStarts.empty() || !attachments.hammerOnPullOffStops.empty())
                    {
                        CHECK(attachments.marks.empty());
                    }
                }
            }
        }
    }
    CHECK_EQUAL(4, starts);
    CHECK_EQUAL(4, stops);
}

T_END

TEST(readsSyntheticHammerOnFixture, HammerOnPullOff)
{
    const auto score = mxtest::MxFileRepository::loadFile("hammer-on.3.0.xml");
    REQUIRE(score.parts.size() == 1);
    const auto &note = score.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes.at(0);
    REQUIRE(note.noteAttachmentData.hammerOnPullOffStarts.size() == 1);
    const auto &start = note.noteAttachmentData.hammerOnPullOffStarts.at(0);
    CHECK(start.hammerOnPullOffType == HammerOnPullOffType::hammerOn);
    CHECK(SpannerNumber(1) == start.number);
    CHECK_EQUAL(std::string{"x"}, start.text);
    CHECK(start.positionData.placement == Placement::above);
    CHECK(start.printData.isColorSpecified);
}

T_END

TEST(readsSyntheticPullOffFixture, HammerOnPullOff)
{
    const auto score = mxtest::MxFileRepository::loadFile("pull-off.3.0.xml");
    REQUIRE(score.parts.size() == 1);
    const auto &note = score.parts.at(0).measures.at(0).staves.at(0).voices.at(0).notes.at(0);
    REQUIRE(note.noteAttachmentData.hammerOnPullOffStarts.size() == 1);
    const auto &start = note.noteAttachmentData.hammerOnPullOffStarts.at(0);
    CHECK(start.hammerOnPullOffType == HammerOnPullOffType::pullOff);
    CHECK_EQUAL(std::string{"x"}, start.text);
}

T_END

#endif
