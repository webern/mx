// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/MusicXml.h"
#include "mx/api/OttavaData.h"
#include "mx/api/RehearsalData.h"
#include "mx/api/ScoreData.h"
#include "mxtest/api/RoundTrip.h"
#include "mxtest/api/TestHelpers.h"
#include "mxtest/file/Path.h"

#include <algorithm>
#include <optional>
#include <utility>

using namespace std;
using namespace mx::api;
using namespace mxtest;

TEST(OutOfOrderDoesntThrow, DirectionData)
{
    ScoreData oscore;
    oscore.ticksPerQuarter = 10;
    oscore.parts.emplace_back();
    auto &opart = oscore.parts.back();
    opart.measures.emplace_back();
    auto &omeasure = opart.measures.back();
    omeasure.staves.emplace_back();
    auto &ostaff = omeasure.staves.back();
    auto &ovoice = ostaff.voices[0];
    NoteData onote{};

    onote.tickTimePosition = 0;
    onote.durationData.durationTimeTicks = 10;
    onote.durationData.durationName = DurationName::quarter;
    onote.durationData.durationName = DurationName::quarter;
    ovoice.notes.push_back(onote);

    onote.tickTimePosition = 10;
    onote.durationData.durationTimeTicks = 10;
    onote.durationData.durationName = DurationName::quarter;
    onote.durationData.durationName = DurationName::quarter;
    ovoice.notes.push_back(onote);

    onote.tickTimePosition = 20;
    onote.durationData.durationTimeTicks = 10;
    onote.durationData.durationName = DurationName::quarter;
    onote.durationData.durationName = DurationName::quarter;
    ovoice.notes.push_back(onote);

    onote.tickTimePosition = 30;
    onote.durationData.durationTimeTicks = 10;
    onote.durationData.durationName = DurationName::quarter;
    onote.durationData.durationName = DurationName::quarter;
    ovoice.notes.push_back(onote);

    DirectionData directionData{};
    MarkData mark{StandardDynamic::f};

    int tickTime = 10;
    mark.tickTimePosition = tickTime;
    directionData.tickTimePosition = tickTime;
    directionData.directionTypes.assign(1, DirectionChoice{mark});
    ostaff.directions.push_back(directionData);

    tickTime = 9;
    mark.tickTimePosition = tickTime;
    directionData.tickTimePosition = tickTime;
    directionData.directionTypes.assign(1, DirectionChoice{mark});
    ostaff.directions.push_back(directionData);

    tickTime = 8;
    mark.tickTimePosition = tickTime;
    directionData.tickTimePosition = tickTime;
    directionData.directionTypes.assign(1, DirectionChoice{mark});
    ostaff.directions.push_back(directionData);

    const auto rscore = mxtest::roundTrip(oscore);
    const auto &rpart = rscore.parts.back();
    const auto &rmeasure = rpart.measures.back();
    const auto &rstaff = rmeasure.staves.back();
    const auto &rdirections = rstaff.directions;

    // tickTimePosition is the anchor and offset is the drawn-position shift, so the direction's
    // effective (drawn) location is their sum. A mark authored between note ticks anchors to the
    // preceding note and carries the remainder as an offset.
    const auto effectiveTick = [](const DirectionData &d) {
        return d.tickTimePosition + (d.offset.has_value() ? *d.offset : 0);
    };

    CHECK_EQUAL(3, rdirections.size());
    auto rdirection = rdirections.cbegin();
    CHECK_EQUAL(8, effectiveTick(*rdirection));
    ++rdirection;
    CHECK_EQUAL(9, effectiveTick(*rdirection));
    ++rdirection;
    CHECK_EQUAL(10, effectiveTick(*rdirection));
}

T_END;

TEST(Ottava22RoundTripXml, DirectionData)
{
    ScoreData score;
    score.ticksPerQuarter = 10;
    score.parts.emplace_back();
    auto &measure = score.parts.back().measures.emplace_back();
    auto &staff = measure.staves.emplace_back();
    auto &note = staff.voices[0].notes.emplace_back();
    note.durationData.durationTimeTicks = 10;
    note.durationData.durationName = DurationName::quarter;

    OttavaStart up;
    up.ottavaType = OttavaType::o22ma;
    OttavaStart down;
    down.ottavaType = OttavaType::o22mb;

    DirectionData direction;
    direction.directionTypes.emplace_back(DirectionChoice{up});
    direction.directionTypes.emplace_back(DirectionChoice{down});
    staff.directions.emplace_back(direction);

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<octave-shift type=\"down\" size=\"22\"") != std::string::npos);
    CHECK(xml.find("<octave-shift type=\"up\" size=\"22\"") != std::string::npos);

    const auto roundTripped = mxtest::roundTrip(score);
    const auto &directionTypes =
        roundTripped.parts.front().measures.front().staves.front().directions.front().directionTypes;
    REQUIRE(directionTypes.size() == 2);
    REQUIRE(directionTypes.front().isOttavaStart());
    REQUIRE(directionTypes.back().isOttavaStart());
    CHECK(OttavaType::o22ma == directionTypes.front().ottavaStart().ottavaType);
    CHECK(OttavaType::o22mb == directionTypes.back().ottavaStart().ottavaType);
}

T_END;

TEST(OutOfOrderTorture, DirectionData)
{
    const std::vector<int> randomNumbers = {-31, 25,  -9,    21,      0, 77,  -100, 100,  0,  31, 12, 6,
                                            19,  109, 10000, -100000, 0, 231, 652,  2345, 11, 11, 1,  11};

    const auto vecSize = randomNumbers.size();

    for (int i = 0; i < 100; ++i)
    {
        const int tick0 = randomNumbers.at(static_cast<size_t>(i + 0) % vecSize);
        const int tick1 = randomNumbers.at(static_cast<size_t>(i + 1) % vecSize);
        const int tick2 = randomNumbers.at(static_cast<size_t>(i + 2) % vecSize);
        const int tick3 = randomNumbers.at(static_cast<size_t>(i + 3) % vecSize);
        const int dur0tick = randomNumbers.at(static_cast<size_t>(i + 4) % vecSize);
        const int dur1tick = randomNumbers.at(static_cast<size_t>(i + 5) % vecSize);
        const int dur2tick = randomNumbers.at(static_cast<size_t>(i + 6) % vecSize);

        ScoreData oscore;
        oscore.ticksPerQuarter = 10;
        oscore.parts.emplace_back();
        auto &opart = oscore.parts.back();
        opart.measures.emplace_back();
        auto &omeasure = opart.measures.back();
        omeasure.staves.emplace_back();
        auto &ostaff = omeasure.staves.back();
        auto &ovoice = ostaff.voices[0];
        NoteData onote{};

        onote.tickTimePosition = tick0;
        onote.durationData.durationTimeTicks = 10;
        onote.durationData.durationName = DurationName::quarter;
        onote.durationData.durationName = DurationName::quarter;
        ovoice.notes.push_back(onote);

        onote.tickTimePosition = tick1;
        onote.durationData.durationTimeTicks = 10;
        onote.durationData.durationName = DurationName::quarter;
        onote.durationData.durationName = DurationName::quarter;
        ovoice.notes.push_back(onote);

        onote.tickTimePosition = tick2;
        onote.durationData.durationTimeTicks = 10;
        onote.durationData.durationName = DurationName::quarter;
        onote.durationData.durationName = DurationName::quarter;
        ovoice.notes.push_back(onote);

        onote.tickTimePosition = tick3;
        onote.durationData.durationTimeTicks = 10;
        onote.durationData.durationName = DurationName::quarter;
        onote.durationData.durationName = DurationName::quarter;
        ovoice.notes.push_back(onote);

        DirectionData directionData{};
        MarkData mark{StandardDynamic::f};

        mark.tickTimePosition = dur0tick;
        directionData.tickTimePosition = dur0tick;
        directionData.directionTypes.assign(1, DirectionChoice{mark});
        ostaff.directions.push_back(directionData);

        mark.tickTimePosition = dur1tick;
        directionData.tickTimePosition = dur1tick;
        directionData.directionTypes.assign(1, DirectionChoice{mark});
        ostaff.directions.push_back(directionData);

        mark.tickTimePosition = dur2tick;
        directionData.tickTimePosition = dur2tick;
        directionData.directionTypes.assign(1, DirectionChoice{mark});
        ostaff.directions.push_back(directionData);

        const auto rscore = mxtest::roundTrip(oscore);
        const auto &rpart = rscore.parts.back();
        const auto &rmeasure = rpart.measures.back();
        const auto &rstaff = rmeasure.staves.back();
        const auto &rdirections = rstaff.directions;

        std::vector<int> tempTickSorter = {dur0tick, dur1tick, dur2tick};
        std::sort(std::begin(tempTickSorter), std::end(tempTickSorter));

        int expectedShift = 0;

        if (tick0 < 0)
        {
            expectedShift = (-1 * tick0);
        }

        // tickTimePosition is the anchor and offset is the drawn-position shift; their sum is the
        // effective (drawn) location, which is what was authored on each mark.
        const auto effectiveTick = [](const DirectionData &d) {
            return d.tickTimePosition + (d.offset.has_value() ? *d.offset : 0);
        };

        CHECK_EQUAL(3, rdirections.size());
        auto rdirection = rdirections.cbegin();
        CHECK_EQUAL(tempTickSorter.at(0), effectiveTick(*rdirection));
        ++rdirection;
        CHECK_EQUAL(tempTickSorter.at(1), effectiveTick(*rdirection));
        ++rdirection;
        CHECK_EQUAL(tempTickSorter.at(2), effectiveTick(*rdirection));
    }
}

T_END;

// Parse the synthetic rehearsal file and confirm that mx::api reads the text and enclosure.
// This checks the core -> api read path and would fail if parseRehearsal regresses.
TEST(RehearsalSyntheticFileRead, DirectionData)
{
    const std::string path = mxtest::getResourcesDirectoryPath() + "synthetic/rehearsal.3.1.xml";
    auto docIdResult = MusicXml::fromFile(path);
    REQUIRE(docIdResult.ok());
    const auto scoreResult = getScore(std::move(docIdResult).value());
    REQUIRE(scoreResult.ok());
    const auto &score = scoreResult.value();
    REQUIRE(score.parts.size() == 1);
    REQUIRE(score.parts.front().measures.size() == 1);
    REQUIRE(score.parts.front().measures.front().staves.size() == 1);
    const auto &directions = score.parts.front().measures.front().staves.front().directions;
    REQUIRE(directions.size() == 1);
    REQUIRE(directions.front().directionTypes.size() == 1);
    REQUIRE(directions.front().directionTypes.front().isRehearsal());
    const auto rehearsal = directions.front().directionTypes.front().rehearsal();
    CHECK_EQUAL("x", rehearsal.text);
    CHECK(Enclosure::rectangle == rehearsal.enclosure);
}

T_END;

// Verify that rehearsal marks survive a full MusicXML serialization/deserialization round trip.
// This catches the bug where DirectionWriter had no rehearsal write path and rehearsals were
// silently dropped on output.
TEST(RehearsalRoundTripXml, DirectionData)
{
    ScoreData oscore;
    oscore.ticksPerQuarter = 10;
    oscore.parts.emplace_back();
    auto &opart = oscore.parts.back();
    opart.measures.emplace_back();
    auto &omeasure = opart.measures.back();
    omeasure.staves.emplace_back();
    auto &ostaff = omeasure.staves.back();
    auto &ovoice = ostaff.voices[0];

    NoteData onote{};
    onote.tickTimePosition = 0;
    onote.durationData.durationTimeTicks = 10;
    onote.durationData.durationName = DurationName::quarter;
    ovoice.notes.push_back(onote);

    RehearsalData rehearsal;
    rehearsal.text = "B";
    rehearsal.enclosure = Enclosure::rectangle;
    rehearsal.fontData.fontFamily = {"Times New Roman"};
    rehearsal.fontData.style = FontStyle::normal;
    rehearsal.fontData.weight = FontWeight::bold;
    rehearsal.fontData.sizeType = FontSizeType::point;
    rehearsal.fontData.sizePoint = 12.0;
    rehearsal.positionData.isDefaultXSpecified = true;
    rehearsal.positionData.defaultX = 5.0;

    DirectionData directionData;
    directionData.tickTimePosition = 0;
    directionData.directionTypes.emplace_back(DirectionChoice{rehearsal});
    ostaff.directions.push_back(directionData);

    const auto rscore = mxtest::roundTrip(oscore);
    REQUIRE(rscore.parts.size() == 1);
    REQUIRE(rscore.parts.front().measures.size() == 1);
    REQUIRE(rscore.parts.front().measures.front().staves.size() == 1);
    const auto &rdirections = rscore.parts.front().measures.front().staves.front().directions;
    REQUIRE(rdirections.size() == 1);
    REQUIRE(rdirections.front().directionTypes.size() == 1);
    REQUIRE(rdirections.front().directionTypes.front().isRehearsal());
    const auto outRehearsal = rdirections.front().directionTypes.front().rehearsal();
    CHECK_EQUAL("B", outRehearsal.text);
    CHECK(Enclosure::rectangle == outRehearsal.enclosure);
    CHECK(FontWeight::bold == outRehearsal.fontData.weight);
}

T_END;

// Verify that a rehearsal with no enclosure set (Enclosure::unspecified) does not emit
// an enclosure attribute in the serialized XML, and that the field round-trips as unspecified.
TEST(RehearsalUnspecifiedEnclosureNoPhantomAttribute, DirectionData)
{
    ScoreData oscore;
    oscore.ticksPerQuarter = 10;
    oscore.parts.emplace_back();
    auto &opart = oscore.parts.back();
    opart.measures.emplace_back();
    auto &omeasure = opart.measures.back();
    omeasure.staves.emplace_back();
    auto &ostaff = omeasure.staves.back();
    auto &ovoice = ostaff.voices[0];

    NoteData onote{};
    onote.tickTimePosition = 0;
    onote.durationData.durationTimeTicks = 10;
    onote.durationData.durationName = DurationName::quarter;
    ovoice.notes.push_back(onote);

    RehearsalData rehearsal;
    rehearsal.text = "C";
    // enclosure left at default (unspecified) — must not appear in XML or round-trip as rectangle

    DirectionData directionData;
    directionData.tickTimePosition = 0;
    directionData.directionTypes.emplace_back(DirectionChoice{rehearsal});
    ostaff.directions.push_back(directionData);

    const auto xml = mxtest::toXml(oscore);
    CHECK(xml.find("enclosure") == std::string::npos);

    const auto rscore = mxtest::roundTrip(oscore);
    const auto &rdirections = rscore.parts.front().measures.front().staves.front().directions;
    REQUIRE(rdirections.size() == 1);
    REQUIRE(rdirections.front().directionTypes.size() == 1);
    REQUIRE(rdirections.front().directionTypes.front().isRehearsal());
    CHECK(Enclosure::unspecified == rdirections.front().directionTypes.front().rehearsal().enclosure);
}

T_END;

// A rehearsal mark's justify attribute round-trips and stays independent of halign, which lives in
// positionData. An unspecified justify emits no attribute.
TEST(RehearsalJustify, DirectionData)
{
    ScoreData oscore;
    oscore.ticksPerQuarter = 10;
    oscore.parts.emplace_back();
    auto &opart = oscore.parts.back();
    opart.measures.emplace_back();
    auto &omeasure = opart.measures.back();
    omeasure.staves.emplace_back();
    auto &ostaff = omeasure.staves.back();
    auto &ovoice = ostaff.voices[0];

    NoteData onote{};
    onote.tickTimePosition = 0;
    onote.durationData.durationTimeTicks = 10;
    onote.durationData.durationName = DurationName::quarter;
    ovoice.notes.push_back(onote);

    RehearsalData rehearsal;
    rehearsal.text = "D";
    rehearsal.justify = HorizontalAlignment::center;
    rehearsal.positionData.horizontalAlignment = HorizontalAlignment::right;

    DirectionData directionData;
    directionData.tickTimePosition = 0;
    directionData.directionTypes.emplace_back(DirectionChoice{rehearsal});
    ostaff.directions.push_back(directionData);

    const auto rscore = mxtest::roundTrip(oscore);
    const auto &rdirections = rscore.parts.front().measures.front().staves.front().directions;
    REQUIRE(rdirections.size() == 1);
    REQUIRE(rdirections.front().directionTypes.size() == 1);
    REQUIRE(rdirections.front().directionTypes.front().isRehearsal());
    const auto outRehearsal = rdirections.front().directionTypes.front().rehearsal();
    CHECK(HorizontalAlignment::center == outRehearsal.justify);
    CHECK(HorizontalAlignment::right == outRehearsal.positionData.horizontalAlignment);
}

T_END;

TEST(RehearsalUnspecifiedJustifyNoPhantomAttribute, DirectionData)
{
    ScoreData oscore;
    oscore.ticksPerQuarter = 10;
    oscore.parts.emplace_back();
    auto &opart = oscore.parts.back();
    opart.measures.emplace_back();
    auto &omeasure = opart.measures.back();
    omeasure.staves.emplace_back();
    auto &ostaff = omeasure.staves.back();
    auto &ovoice = ostaff.voices[0];

    NoteData onote{};
    onote.tickTimePosition = 0;
    onote.durationData.durationTimeTicks = 10;
    onote.durationData.durationName = DurationName::quarter;
    ovoice.notes.push_back(onote);

    RehearsalData rehearsal;
    rehearsal.text = "E";

    DirectionData directionData;
    directionData.tickTimePosition = 0;
    directionData.directionTypes.emplace_back(DirectionChoice{rehearsal});
    ostaff.directions.push_back(directionData);

    const auto xml = mxtest::toXml(oscore);
    CHECK(xml.find("justify") == std::string::npos);

    const auto rscore = mxtest::roundTrip(oscore);
    const auto &rdirections = rscore.parts.front().measures.front().staves.front().directions;
    REQUIRE(rdirections.size() == 1);
    REQUIRE(rdirections.front().directionTypes.size() == 1);
    REQUIRE(rdirections.front().directionTypes.front().isRehearsal());
    CHECK(HorizontalAlignment::unspecified == rdirections.front().directionTypes.front().rehearsal().justify);
}

T_END;

// Verify that a wedge with no color set (isColorSpecified == false) does not emit a color
// attribute in the serialized XML, and that the field round-trips as unspecified.
TEST(WedgeUnspecifiedColorNoPhantomAttribute, DirectionData)
{
    ScoreData oscore;
    oscore.ticksPerQuarter = 10;
    oscore.parts.emplace_back();
    auto &opart = oscore.parts.back();
    opart.measures.emplace_back();
    auto &omeasure = opart.measures.back();
    omeasure.staves.emplace_back();
    auto &ostaff = omeasure.staves.back();
    auto &ovoice = ostaff.voices[0];

    NoteData onote{};
    onote.tickTimePosition = 0;
    onote.durationData.durationTimeTicks = 10;
    onote.durationData.durationName = DurationName::quarter;
    ovoice.notes.push_back(onote);

    WedgeStart wedge;
    wedge.wedgeType = WedgeType::crescendo;
    // isColorSpecified left at default (false) -- must not appear in XML or round-trip as white

    DirectionData directionData;
    directionData.tickTimePosition = 0;
    directionData.directionTypes.emplace_back(DirectionChoice{wedge});
    ostaff.directions.push_back(directionData);

    const auto xml = mxtest::toXml(oscore);
    CHECK(xml.find("color") == std::string::npos);

    const auto rscore = mxtest::roundTrip(oscore);
    const auto &rdirections = rscore.parts.front().measures.front().staves.front().directions;
    REQUIRE(rdirections.size() == 1);
    REQUIRE(rdirections.front().directionTypes.size() == 1);
    REQUIRE(rdirections.front().directionTypes.front().isWedgeStart());
    CHECK(!rdirections.front().directionTypes.front().wedgeStart().isColorSpecified);
}

T_END;

// A note for the tests below, which use ticksPerQuarter 10.
inline NoteData directionDataTestNote(int inTick, int inTicks, DurationName inName)
{
    NoteData note{};
    note.tickTimePosition = inTick;
    note.durationData.durationTimeTicks = inTicks;
    note.durationData.durationName = inName;
    return note;
}

// A forte at inTick, drawn inOffset ticks to the right of it.
inline DirectionData directionDataTestOffsetForte(int inTick, int inOffset)
{
    MarkData mark{StandardDynamic::f};
    mark.tickTimePosition = inTick;
    DirectionData direction{};
    direction.tickTimePosition = inTick;
    direction.offset = inOffset;
    direction.directionTypes.assign(1, DirectionChoice{mark});
    return direction;
}

// A chord symbol after a <forward> in a measure without notes keeps its tick. Its <offset> only moves
// where it is drawn, so the writer must reach the tick with a <forward>.
TEST(OffsetHarmonyInMeasureWithoutNotesKeepsTick, DirectionData)
{
    ScoreData score;
    score.ticksPerQuarter = 10;
    score.parts.emplace_back();
    auto &measure = score.parts.back().measures.emplace_back();
    auto &staff = measure.staves.emplace_back();

    DirectionData direction{};
    direction.tickTimePosition = 10;
    direction.offset = 3;
    auto &chord = direction.chords.emplace_back();
    chord.root = Step::c;
    chord.chordKind = ChordKind::major;
    staff.directions.push_back(direction);

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<forward>") != std::string::npos);

    const auto rscore = mxtest::roundTrip(score);
    const auto &rdirections = rscore.parts.front().measures.front().staves.front().directions;
    REQUIRE(rdirections.size() == 1);
    CHECK_EQUAL(10, rdirections.front().tickTimePosition);
    REQUIRE(rdirections.front().offset.has_value());
    CHECK_EQUAL(3, *rdirections.front().offset);
    CHECK_EQUAL(1, rdirections.front().chords.size());
}

T_END;

TEST(OffsetDirectionAfterLastNoteKeepsTick, DirectionData)
{
    ScoreData score;
    score.ticksPerQuarter = 10;
    score.parts.emplace_back();
    auto &measure = score.parts.back().measures.emplace_back();
    auto &staff = measure.staves.emplace_back();
    staff.voices[0].notes.push_back(directionDataTestNote(0, 10, DurationName::quarter));
    staff.directions.push_back(directionDataTestOffsetForte(30, 2));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaff = rscore.parts.front().measures.front().staves.front();
    REQUIRE(rstaff.directions.size() == 1);
    CHECK_EQUAL(30, rstaff.directions.front().tickTimePosition);
    REQUIRE(rstaff.directions.front().offset.has_value());
    CHECK_EQUAL(2, *rstaff.directions.front().offset);
    REQUIRE(rstaff.voices.size() == 1);
    REQUIRE(rstaff.voices.cbegin()->second.notes.size() == 1);
    CHECK_EQUAL(0, rstaff.voices.cbegin()->second.notes.front().tickTimePosition);
}

T_END;

TEST(OffsetDirectionBeforeFirstNoteKeepsTick, DirectionData)
{
    ScoreData score;
    score.ticksPerQuarter = 10;
    score.parts.emplace_back();
    auto &measure = score.parts.back().measures.emplace_back();
    auto &staff = measure.staves.emplace_back();
    auto &notes = staff.voices[0].notes;
    notes.push_back(directionDataTestNote(20, 10, DurationName::quarter));
    notes.push_back(directionDataTestNote(30, 10, DurationName::quarter));
    staff.directions.push_back(directionDataTestOffsetForte(10, 2));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaff = rscore.parts.front().measures.front().staves.front();
    REQUIRE(rstaff.directions.size() == 1);
    CHECK_EQUAL(10, rstaff.directions.front().tickTimePosition);
    REQUIRE(rstaff.directions.front().offset.has_value());
    CHECK_EQUAL(2, *rstaff.directions.front().offset);
    REQUIRE(rstaff.voices.size() == 1);
    const auto &rnotes = rstaff.voices.cbegin()->second.notes;
    REQUIRE(rnotes.size() == 2);
    CHECK_EQUAL(20, rnotes.front().tickTimePosition);
    CHECK_EQUAL(30, rnotes.back().tickTimePosition);
}

T_END;

// The second staff has only a direction. The first staff's whole note leaves the write position at
// the end of the measure, so the writer backs up to reach the direction's tick.
TEST(OffsetDirectionOnStaffWithoutNotesKeepsTick, DirectionData)
{
    ScoreData score;
    score.ticksPerQuarter = 10;
    score.parts.emplace_back();
    auto &measure = score.parts.back().measures.emplace_back();
    auto &upper = measure.staves.emplace_back();
    upper.voices[0].notes.push_back(directionDataTestNote(0, 40, DurationName::whole));
    auto &lower = measure.staves.emplace_back();
    lower.directions.push_back(directionDataTestOffsetForte(0, 5));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaves = rscore.parts.front().measures.front().staves;
    REQUIRE(rstaves.size() == 2);
    CHECK(rstaves.front().directions.empty());
    REQUIRE(rstaves.back().directions.size() == 1);
    CHECK_EQUAL(0, rstaves.back().directions.front().tickTimePosition);
    REQUIRE(rstaves.back().directions.front().offset.has_value());
    CHECK_EQUAL(5, *rstaves.back().directions.front().offset);
}

T_END;

// The first voice ends on beat 2 and the direction is on beat 3. The writer reaches it with a
// <forward> after the first voice, and the second voice's <backup> starts from there.
TEST(OffsetDirectionAfterFirstOfTwoVoicesKeepsTick, DirectionData)
{
    ScoreData score;
    score.ticksPerQuarter = 10;
    score.parts.emplace_back();
    auto &measure = score.parts.back().measures.emplace_back();
    auto &staff = measure.staves.emplace_back();
    staff.voices[0].notes.push_back(directionDataTestNote(0, 10, DurationName::quarter));
    staff.voices[1].notes.push_back(directionDataTestNote(0, 40, DurationName::whole));
    staff.directions.push_back(directionDataTestOffsetForte(20, 2));

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<forward>") != std::string::npos);

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaff = rscore.parts.front().measures.front().staves.front();
    REQUIRE(rstaff.directions.size() == 1);
    CHECK_EQUAL(20, rstaff.directions.front().tickTimePosition);
    REQUIRE(rstaff.directions.front().offset.has_value());
    CHECK_EQUAL(2, *rstaff.directions.front().offset);
    REQUIRE(rstaff.voices.size() == 2);
    const auto &rfirst = rstaff.voices.cbegin()->second.notes;
    const auto &rsecond = std::next(rstaff.voices.cbegin())->second.notes;
    REQUIRE(rfirst.size() == 1);
    CHECK_EQUAL(0, rfirst.front().tickTimePosition);
    CHECK_EQUAL(10, rfirst.front().durationData.durationTimeTicks);
    REQUIRE(rsecond.size() == 1);
    CHECK_EQUAL(0, rsecond.front().tickTimePosition);
    CHECK_EQUAL(40, rsecond.front().durationData.durationTimeTicks);
}

T_END;

// Each direction after the last note moves the write position on from the one before, whether it has
// an offset or not.
TEST(SeveralOffsetDirectionsAfterLastNoteKeepTicks, DirectionData)
{
    ScoreData score;
    score.ticksPerQuarter = 10;
    score.parts.emplace_back();
    auto &measure = score.parts.back().measures.emplace_back();
    auto &staff = measure.staves.emplace_back();
    staff.voices[0].notes.push_back(directionDataTestNote(0, 10, DurationName::quarter));
    staff.directions.push_back(directionDataTestOffsetForte(20, 0));
    staff.directions.push_back(directionDataTestOffsetForte(30, 2));
    auto plain = directionDataTestOffsetForte(35, 0);
    plain.offset.reset();
    staff.directions.push_back(plain);

    const auto rscore = mxtest::roundTrip(score);
    const auto &rdirections = rscore.parts.front().measures.front().staves.front().directions;
    REQUIRE(rdirections.size() == 3);
    CHECK_EQUAL(20, rdirections.at(0).tickTimePosition);
    CHECK_EQUAL(30, rdirections.at(1).tickTimePosition);
    REQUIRE(rdirections.at(1).offset.has_value());
    CHECK_EQUAL(2, *rdirections.at(1).offset);
    CHECK_EQUAL(35, rdirections.at(2).tickTimePosition);
    CHECK(!rdirections.at(2).offset.has_value());
}

T_END;

// The middle staff has only a direction. The writer backs up to it from the end of the first staff,
// and the third staff, which starts at the same tick, follows without a <backup> of its own.
TEST(OffsetDirectionOnMiddleStaffWithoutNotesRoundTrips, DirectionData)
{
    ScoreData score;
    score.ticksPerQuarter = 10;
    score.parts.emplace_back();
    auto &measure = score.parts.back().measures.emplace_back();
    measure.staves.resize(3);
    measure.staves.at(0).voices[0].notes.push_back(directionDataTestNote(0, 40, DurationName::whole));
    measure.staves.at(1).directions.push_back(directionDataTestOffsetForte(10, 3));
    measure.staves.at(2).voices[0].notes.push_back(directionDataTestNote(10, 30, DurationName::half));

    const auto rscore = mxtest::roundTrip(score);
    REQUIRE(rscore.parts.size() == 1);
    CHECK(rscore.parts.front().measures == score.parts.front().measures);
}

T_END;

// A middle barline between the last note and the direction is written where it stands, so the
// <forward> to the direction is split in two around it.
TEST(MiddleBarlineBeforeOffsetDirectionKeepsTick, DirectionData)
{
    ScoreData score;
    score.ticksPerQuarter = 10;
    score.parts.emplace_back();
    auto &measure = score.parts.back().measures.emplace_back();
    auto &staff = measure.staves.emplace_back();
    staff.voices[0].notes.push_back(directionDataTestNote(0, 10, DurationName::quarter));
    staff.directions.push_back(directionDataTestOffsetForte(30, 3));
    BarlineData barline{};
    barline.tickTimePosition = 20;
    barline.location = HorizontalAlignment::center;
    barline.barlineType = BarlineType::dashed;
    measure.barlines.push_back(barline);

    const auto rscore = mxtest::roundTrip(score);
    const auto &rmeasure = rscore.parts.front().measures.front();
    REQUIRE(rmeasure.barlines.size() == 1);
    CHECK_EQUAL(20, rmeasure.barlines.front().tickTimePosition);
    REQUIRE(rmeasure.staves.size() == 1);
    REQUIRE(rmeasure.staves.front().directions.size() == 1);
    CHECK_EQUAL(30, rmeasure.staves.front().directions.front().tickTimePosition);
    CHECK(rscore.parts.front().measures == score.parts.front().measures);
}

T_END;

// Whether each voice of the first staff has its notes at the same ticks, with the same durations, in
// both scores.
inline bool directionDataTestSameNoteTimes(const ScoreData &inExpected, const ScoreData &inActual)
{
    const auto &expected = inExpected.parts.front().measures.front().staves.front().voices;
    const auto &actual = inActual.parts.front().measures.front().staves.front().voices;
    const auto isSameTime = [](const NoteData &lhs, const NoteData &rhs) {
        return lhs.tickTimePosition == rhs.tickTimePosition &&
               lhs.durationData.durationTimeTicks == rhs.durationData.durationTimeTicks;
    };
    const auto isSameVoice = [&](const auto &lhs, const auto &rhs) {
        return std::equal(lhs.second.notes.cbegin(), lhs.second.notes.cend(), rhs.second.notes.cbegin(),
                          rhs.second.notes.cend(), isSameTime);
    };
    return std::equal(expected.cbegin(), expected.cend(), actual.cbegin(), actual.cend(), isSameVoice);
}

// One staff with two voices: a quarter note on beat 1, and a whole note. inDirection is added to the
// staff.
inline ScoreData directionDataTestTwoVoices(const DirectionData &inDirection)
{
    ScoreData score;
    score.ticksPerQuarter = 10;
    score.parts.emplace_back();
    auto &measure = score.parts.back().measures.emplace_back();
    auto &staff = measure.staves.emplace_back();
    staff.voices[0].notes.push_back(directionDataTestNote(0, 10, DurationName::quarter));
    staff.voices[1].notes.push_back(directionDataTestNote(0, 40, DurationName::whole));
    staff.directions.push_back(inDirection);
    return score;
}

// The first voice ends on beat 2 and the second voice ends at the end of the measure, where the
// direction is. The direction is written after the second voice, so no <forward> is needed to reach
// it.
TEST(OffsetDirectionAfterVoiceThatReachesItsTick, DirectionData)
{
    const auto score = directionDataTestTwoVoices(directionDataTestOffsetForte(40, -30));

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<forward>") == std::string::npos);
    CHECK(xml.rfind("<note") < xml.find("<direction"));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaff = rscore.parts.front().measures.front().staves.front();
    REQUIRE(rstaff.directions.size() == 1);
    CHECK_EQUAL(40, rstaff.directions.front().tickTimePosition);
    REQUIRE(rstaff.directions.front().offset.has_value());
    CHECK_EQUAL(-30, *rstaff.directions.front().offset);
    CHECK(directionDataTestSameNoteTimes(score, rscore));
}

T_END;

// A direction without an offset goes after the voice that reaches its tick too, so it does not need
// an <offset> to get there.
TEST(DirectionWithoutOffsetAfterVoiceThatReachesItsTick, DirectionData)
{
    auto direction = directionDataTestOffsetForte(40, 0);
    direction.offset.reset();
    const auto score = directionDataTestTwoVoices(direction);

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<forward>") == std::string::npos);
    CHECK(xml.find("<offset") == std::string::npos);
    CHECK(xml.rfind("<note") < xml.find("<direction"));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaff = rscore.parts.front().measures.front().staves.front();
    REQUIRE(rstaff.directions.size() == 1);
    CHECK_EQUAL(40, rstaff.directions.front().tickTimePosition);
    CHECK(!rstaff.directions.front().offset.has_value());
    CHECK(directionDataTestSameNoteTimes(score, rscore));
}

T_END;

// Two later voices end at the direction's tick. It is written after the first of them, ahead of the
// <backup> into the last voice.
TEST(OffsetDirectionAfterFirstVoiceThatReachesItsTick, DirectionData)
{
    auto score = directionDataTestTwoVoices(directionDataTestOffsetForte(40, -30));
    auto &staff = score.parts.front().measures.front().staves.front();
    staff.voices[2].notes.push_back(directionDataTestNote(0, 40, DurationName::whole));

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<forward>") == std::string::npos);
    CHECK(xml.find("<direction") < xml.rfind("<backup>"));
    CHECK(xml.find("<direction") > xml.find("<backup>"));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaff = rscore.parts.front().measures.front().staves.front();
    REQUIRE(rstaff.directions.size() == 1);
    CHECK_EQUAL(40, rstaff.directions.front().tickTimePosition);
    CHECK(directionDataTestSameNoteTimes(score, rscore));
}

T_END;

// The second voice ends before the direction, so the direction waits for the third voice, which ends
// at its tick.
TEST(OffsetDirectionWaitsPastVoiceThatEndsBeforeIt, DirectionData)
{
    auto score = directionDataTestTwoVoices(directionDataTestOffsetForte(40, -30));
    auto &staff = score.parts.front().measures.front().staves.front();
    staff.voices[1].notes.front().durationData.durationTimeTicks = 20;
    staff.voices[1].notes.front().durationData.durationName = DurationName::half;
    staff.voices[2].notes.push_back(directionDataTestNote(0, 40, DurationName::whole));

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<forward>") == std::string::npos);
    CHECK(xml.rfind("<note") < xml.find("<direction"));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaff = rscore.parts.front().measures.front().staves.front();
    REQUIRE(rstaff.directions.size() == 1);
    CHECK_EQUAL(40, rstaff.directions.front().tickTimePosition);
    CHECK(directionDataTestSameNoteTimes(score, rscore));
}

T_END;

// The second voice ends at the first direction's tick, so that direction is written after it. No note
// starts or ends at the second direction's tick, and the first voice reaches it with a <forward>
// after its last note.
TEST(TwoOffsetDirectionsAfterVoiceThatReachesTheFirst, DirectionData)
{
    auto score = directionDataTestTwoVoices(directionDataTestOffsetForte(30, -20));
    auto &staff = score.parts.front().measures.front().staves.front();
    staff.voices[1].notes.front().durationData.durationTimeTicks = 30;
    staff.voices[1].notes.front().durationData.durationName = DurationName::half;
    staff.voices[1].notes.front().durationData.durationDots = 1;
    staff.directions.push_back(directionDataTestOffsetForte(35, 2));

    const auto xml = mxtest::toXml(score);
    const auto forward = xml.find("<forward>");
    REQUIRE(forward != std::string::npos);
    CHECK(xml.find("<forward>", forward + 1) == std::string::npos);
    CHECK(forward < xml.find("<direction"));
    CHECK(xml.find("<direction") < xml.find("<backup>"));
    CHECK(xml.rfind("<note") < xml.rfind("<direction"));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaff = rscore.parts.front().measures.front().staves.front();
    REQUIRE(rstaff.directions.size() == 2);
    CHECK_EQUAL(30, rstaff.directions.at(0).tickTimePosition);
    CHECK_EQUAL(35, rstaff.directions.at(1).tickTimePosition);
    CHECK(directionDataTestSameNoteTimes(score, rscore));
}

T_END;

// The rule works one staff at a time: the direction on the upper staff waits for its second voice,
// and the lower staff is written after it as usual.
TEST(OffsetDirectionAfterVoiceThatReachesItsTickWithTwoStaves, DirectionData)
{
    auto score = directionDataTestTwoVoices(directionDataTestOffsetForte(40, -30));
    auto &measure = score.parts.front().measures.front();
    auto &lower = measure.staves.emplace_back();
    lower.voices[0].notes.push_back(directionDataTestNote(0, 40, DurationName::whole));

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<forward>") == std::string::npos);

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaves = rscore.parts.front().measures.front().staves;
    REQUIRE(rstaves.size() == 2);
    REQUIRE(rstaves.front().directions.size() == 1);
    CHECK_EQUAL(40, rstaves.front().directions.front().tickTimePosition);
    CHECK(rstaves.back().directions.empty());
    CHECK(directionDataTestSameNoteTimes(score, rscore));
    REQUIRE(rstaves.back().voices.size() == 1);
    REQUIRE(rstaves.back().voices.cbegin()->second.notes.size() == 1);
    CHECK_EQUAL(0, rstaves.back().voices.cbegin()->second.notes.front().tickTimePosition);
}

T_END;

// The second voice ends on a chord whose first note is longer than its last. Its last note ends at
// the direction's tick, but its first note goes past it, so the direction does not wait for that
// voice. It is reached with a <forward> after the first voice, and keeps its tick.
TEST(OffsetDirectionDoesNotWaitForChordThatGoesPastIt, DirectionData)
{
    auto score = directionDataTestTwoVoices(directionDataTestOffsetForte(30, 2));
    auto &notes = score.parts.front().measures.front().staves.front().voices[1].notes;
    notes.clear();
    notes.push_back(directionDataTestNote(0, 20, DurationName::half));
    auto longNote = directionDataTestNote(20, 20, DurationName::half);
    longNote.isChord = true;
    notes.push_back(longNote);
    auto shortNote = directionDataTestNote(20, 10, DurationName::quarter);
    shortNote.isChord = true;
    shortNote.pitchData.step = Step::e;
    notes.push_back(shortNote);

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<forward>") != std::string::npos);

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaff = rscore.parts.front().measures.front().staves.front();
    REQUIRE(rstaff.directions.size() == 1);
    CHECK_EQUAL(30, rstaff.directions.front().tickTimePosition);
    REQUIRE(rstaff.directions.front().offset.has_value());
    CHECK_EQUAL(2, *rstaff.directions.front().offset);
}

T_END;

// A middle barline between the first voice's end and the direction is written at its own tick, so
// the direction does not wait for the second voice; it is reached with a <forward> that stops at the
// barline.
TEST(MiddleBarlineBeforeDirectionThatCouldWait, DirectionData)
{
    auto score = directionDataTestTwoVoices(directionDataTestOffsetForte(40, -30));
    auto &measure = score.parts.front().measures.front();
    BarlineData barline{};
    barline.tickTimePosition = 20;
    barline.location = HorizontalAlignment::center;
    barline.barlineType = BarlineType::dashed;
    measure.barlines.push_back(barline);

    const auto rscore = mxtest::roundTrip(score);
    const auto &rmeasure = rscore.parts.front().measures.front();
    REQUIRE(rmeasure.barlines.size() == 1);
    CHECK_EQUAL(20, rmeasure.barlines.front().tickTimePosition);
    REQUIRE(rmeasure.staves.size() == 1);
    REQUIRE(rmeasure.staves.front().directions.size() == 1);
    CHECK_EQUAL(40, rmeasure.staves.front().directions.front().tickTimePosition);
    CHECK(directionDataTestSameNoteTimes(score, rscore));
}

T_END;

// One staff with one voice of four quarter notes. inDirections are added to the staff.
inline ScoreData directionDataTestFourQuarters(std::vector<DirectionData> inDirections)
{
    ScoreData score;
    score.ticksPerQuarter = 10;
    score.parts.emplace_back();
    auto &measure = score.parts.back().measures.emplace_back();
    auto &staff = measure.staves.emplace_back();
    for (int tick = 0; tick < 40; tick += 10)
    {
        staff.voices[0].notes.push_back(directionDataTestNote(tick, 10, DurationName::quarter));
    }
    staff.directions = std::move(inDirections);
    return score;
}

// The direction is in the middle of the first note, and the second note's start is already past it.
TEST(OffsetDirectionInsideFirstNoteKeepsTick, DirectionData)
{
    const auto score = directionDataTestFourQuarters({directionDataTestOffsetForte(5, 3)});
    const auto rscore = mxtest::roundTrip(score);
    CHECK(rscore.parts.front().measures == score.parts.front().measures);
}

T_END;

// The direction is in the middle of the second note, where a <forward> before that note would split
// the voice.
TEST(OffsetDirectionInsideLaterNoteKeepsTick, DirectionData)
{
    for (const auto sound : {Bool::unspecified, Bool::yes, Bool::no})
    {
        auto direction = directionDataTestOffsetForte(15, -3);
        direction.offsetSound = sound;
        const auto score = directionDataTestFourQuarters({direction});
        const auto rscore = mxtest::roundTrip(score);
        CHECK(rscore.parts.front().measures == score.parts.front().measures);
    }
}

T_END;

// The first staff leaves the write position at the end of the measure, past the direction in the
// middle of the second staff's only note. The third staff still starts where it should.
TEST(OffsetDirectionInsideOnlyNoteOfMiddleStaffKeepsTick, DirectionData)
{
    auto score = directionDataTestFourQuarters({});
    auto &staves = score.parts.front().measures.front().staves;
    staves.resize(3);
    staves.at(1).voices[0].notes.push_back(directionDataTestNote(0, 40, DurationName::whole));
    staves.at(1).directions.push_back(directionDataTestOffsetForte(15, 3));
    staves.at(2).voices[0].notes.push_back(directionDataTestNote(20, 20, DurationName::half));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaves = rscore.parts.front().measures.front().staves;
    REQUIRE(rstaves.size() == 3);
    CHECK(rstaves.at(1).directions == staves.at(1).directions);
    for (std::size_t i = 0; i < staves.size(); ++i)
    {
        REQUIRE(rstaves.at(i).voices.size() == 1);
        const auto &notes = staves.at(i).voices.cbegin()->second.notes;
        const auto &rnotes = rstaves.at(i).voices.cbegin()->second.notes;
        REQUIRE(rnotes.size() == notes.size());
        for (std::size_t n = 0; n < notes.size(); ++n)
        {
            CHECK_EQUAL(notes.at(n).tickTimePosition, rnotes.at(n).tickTimePosition);
        }
    }
}

T_END;

// A note with a negative tick is written where the write position stands, which here is the end of
// the first staff. The direction still goes to its own tick.
TEST(OffsetDirectionBeforeNoteWithNegativeTickKeepsTick, DirectionData)
{
    auto score = directionDataTestFourQuarters({});
    auto &staves = score.parts.front().measures.front().staves;
    staves.resize(2);
    staves.at(1).voices[0].notes.push_back(directionDataTestNote(-1, 10, DurationName::quarter));
    staves.at(1).directions.push_back(directionDataTestOffsetForte(15, 3));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaves = rscore.parts.front().measures.front().staves;
    REQUIRE(rstaves.size() == 2);
    CHECK(rstaves.at(1).directions == staves.at(1).directions);
}

T_END;

// The direction is in the middle of a note of both voices. Both voices keep their notes.
TEST(OffsetDirectionInsideNotesOfTwoVoicesKeepsTick, DirectionData)
{
    auto score = directionDataTestFourQuarters({directionDataTestOffsetForte(15, 3)});
    auto &voices = score.parts.front().measures.front().staves.front().voices;
    voices[1].notes.push_back(directionDataTestNote(0, 20, DurationName::half));
    voices[1].notes.push_back(directionDataTestNote(20, 20, DurationName::half));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaff = rscore.parts.front().measures.front().staves.front();
    CHECK(rstaff.directions == score.parts.front().measures.front().staves.front().directions);
    CHECK(directionDataTestSameNoteTimes(score, rscore));
}

T_END;

// A hairpin ends in the middle of a note, with an offset, and another begins on the next note. The
// stop is still written before the next start, so a reader does not pair it with the wrong hairpin.
TEST(OffsetWedgeStopInsideNoteStaysBeforeNextStart, DirectionData)
{
    const auto makeDirection = [](int inTick, const DirectionChoice &inChoice) {
        DirectionData direction{};
        direction.tickTimePosition = inTick;
        direction.directionTypes.push_back(inChoice);
        return direction;
    };
    WedgeStart start{};
    start.wedgeType = WedgeType::crescendo;
    auto firstStop = makeDirection(15, DirectionChoice{WedgeStop{}});
    firstStop.offset = 2;
    const auto score = directionDataTestFourQuarters({makeDirection(0, DirectionChoice{start}), firstStop,
                                                      makeDirection(20, DirectionChoice{start}),
                                                      makeDirection(40, DirectionChoice{WedgeStop{}})});

    const auto rscore = mxtest::roundTrip(score);
    const auto &rdirections = rscore.parts.front().measures.front().staves.front().directions;
    REQUIRE(rdirections.size() == 4);
    CHECK(rdirections.at(0).directionTypes.front().isWedgeStart());
    CHECK(rdirections.at(1).directionTypes.front().isWedgeStop());
    CHECK(rdirections.at(2).directionTypes.front().isWedgeStart());
    CHECK(rdirections.at(3).directionTypes.front().isWedgeStop());
    CHECK_EQUAL(15, rdirections.at(1).tickTimePosition);
    CHECK_EQUAL(20, rdirections.at(2).tickTimePosition);
    CHECK_EQUAL(40, rdirections.at(3).tickTimePosition);
    CHECK(rdirections.at(1).offset == std::optional<int>{2});
    CHECK(!rdirections.at(2).offset.has_value());
}

T_END;

// Octave shifts, pedal lines and pedal marks keep their order the way hairpins do.
TEST(OffsetSpannerStopInsideNoteStaysBeforeNextStart, DirectionData)
{
    OttavaStart ottavaStart{};
    ottavaStart.ottavaType = OttavaType::o8va;
    const std::vector<std::pair<DirectionChoice, DirectionChoice>> lines{
        {DirectionChoice{ottavaStart}, DirectionChoice{OttavaStop{}}},
        {DirectionChoice{PedalLineData{PedalLineKind::start}}, DirectionChoice{PedalLineData{PedalLineKind::stop}}},
        {DirectionChoice{MarkData{MarkType::pedal}}, DirectionChoice{MarkData{MarkType::damp}}},
    };

    for (const auto &[start, stop] : lines)
    {
        std::vector<DirectionData> directions(4);
        directions.at(0).directionTypes.push_back(start);
        directions.at(1).tickTimePosition = 15;
        directions.at(1).offset = 2;
        directions.at(1).directionTypes.push_back(stop);
        directions.at(2).tickTimePosition = 20;
        directions.at(2).directionTypes.push_back(start);
        directions.at(3).tickTimePosition = 40;
        directions.at(3).directionTypes.push_back(stop);

        const auto rscore = mxtest::roundTrip(directionDataTestFourQuarters(directions));
        const auto &rdirections = rscore.parts.front().measures.front().staves.front().directions;
        REQUIRE(rdirections.size() == directions.size());
        for (std::size_t i = 0; i < directions.size(); ++i)
        {
            CHECK_EQUAL(directions.at(i).tickTimePosition, rdirections.at(i).tickTimePosition);
            CHECK(directions.at(i).offset == rdirections.at(i).offset);
            REQUIRE(rdirections.at(i).directionTypes.size() == 1);
            CHECK(directions.at(i).directionTypes.front().kind() == rdirections.at(i).directionTypes.front().kind());
        }
    }
}

T_END;

// The first staff's direction is written after its notes, with a <backup> into the middle of them.
// The second staff's direction, which does not have an offset, is not affected.
TEST(OffsetDirectionInsideNoteDoesNotMoveNextStaffsDirection, DirectionData)
{
    auto score = directionDataTestFourQuarters({directionDataTestOffsetForte(15, 3)});
    auto &staves = score.parts.front().measures.front().staves;
    staves.resize(2);
    staves.at(1).voices[0].notes.push_back(directionDataTestNote(20, 20, DurationName::half));
    auto direction = directionDataTestOffsetForte(20, 0);
    direction.offset.reset();
    staves.at(1).directions.push_back(direction);

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaves = rscore.parts.front().measures.front().staves;
    REQUIRE(rstaves.size() == 2);
    CHECK(rstaves.at(0).directions == staves.at(0).directions);
    CHECK(rstaves.at(1).directions == staves.at(1).directions);
    REQUIRE(rstaves.at(1).voices.size() == 1);
    REQUIRE(rstaves.at(1).voices.cbegin()->second.notes.size() == 1);
    CHECK_EQUAL(20, rstaves.at(1).voices.cbegin()->second.notes.front().tickTimePosition);
}

T_END;

// A measure whose last direction is written with a <backup> still ends where its notes end.
TEST(OffsetDirectionInsideNoteKeepsMeasureEnd, DirectionData)
{
    const auto xml = mxtest::toXml(directionDataTestFourQuarters({directionDataTestOffsetForte(15, 3)}));
    const auto direction = xml.find("<direction");
    REQUIRE(direction != std::string::npos);
    const auto forward = xml.find("<forward>", direction);
    REQUIRE(forward != std::string::npos);
    CHECK(xml.find("<duration>25</duration>", forward) != std::string::npos);
}

T_END;

// Four quarter notes in the first voice and eight eighth notes in the second. inDirections are added
// to the staff.
inline ScoreData directionDataTestQuartersOverEighths(std::vector<DirectionData> inDirections)
{
    auto score = directionDataTestFourQuarters(std::move(inDirections));
    auto &voices = score.parts.front().measures.front().staves.front().voices;
    for (int tick = 0; tick < 40; tick += 5)
    {
        voices[1].notes.push_back(directionDataTestNote(tick, 5, DurationName::eighth));
    }
    return score;
}

// How many times inPart appears in inText.
inline std::size_t directionDataTestCount(const std::string &inText, const std::string &inPart)
{
    std::size_t count = 0;
    for (auto pos = inText.find(inPart); pos != std::string::npos; pos = inText.find(inPart, pos + 1))
    {
        ++count;
    }
    return count;
}

// The direction is in the middle of a note of the first voice and on a note of the second. It is
// written among the second voice's notes, before the note at its tick, so the measure needs only the
// one <backup> into the second voice.
TEST(OffsetDirectionInLaterVoiceIsWrittenAmongItsNotes, DirectionData)
{
    const auto score = directionDataTestQuartersOverEighths({directionDataTestOffsetForte(25, 2)});
    const auto xml = mxtest::toXml(score);
    CHECK_EQUAL(1, directionDataTestCount(xml, "<backup>"));
    CHECK_EQUAL(0, directionDataTestCount(xml, "<forward>"));
    const auto backup = xml.find("<backup>");
    const auto direction = xml.find("<direction");
    REQUIRE(direction != std::string::npos);
    CHECK(backup < direction);
    CHECK_EQUAL(5, directionDataTestCount(xml.substr(backup, direction - backup), "<note"));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaff = rscore.parts.front().measures.front().staves.front();
    CHECK(rstaff.directions == score.parts.front().measures.front().staves.front().directions);
    CHECK(directionDataTestSameNoteTimes(score, rscore));
}

T_END;

// A direction without an offset goes to the voice that has a note at its tick too, so it does not
// need an <offset> to get there.
TEST(DirectionWithoutOffsetInLaterVoiceIsWrittenAmongItsNotes, DirectionData)
{
    auto direction = directionDataTestOffsetForte(25, 0);
    direction.offset.reset();
    const auto score = directionDataTestQuartersOverEighths({direction});
    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<offset") == std::string::npos);
    const auto backup = xml.find("<backup>");
    const auto directionPos = xml.find("<direction");
    REQUIRE(directionPos != std::string::npos);
    CHECK(backup < directionPos);
    CHECK_EQUAL(5, directionDataTestCount(xml.substr(backup, directionPos - backup), "<note"));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaff = rscore.parts.front().measures.front().staves.front();
    CHECK(rstaff.directions == score.parts.front().measures.front().staves.front().directions);
}

T_END;

// A hairpin stop in the middle of a note of the first voice is written in the second voice. The
// hairpin start and stop after it, and the words at the start's tick, are written there too, after
// it, so that a reader pairs each stop with its own start and keeps the order of the directions.
TEST(SpannersAfterOneInLaterVoiceAreWrittenThereInOrder, DirectionData)
{
    const auto makeDirection = [](int inTick, const DirectionChoice &inChoice) {
        DirectionData direction{};
        direction.tickTimePosition = inTick;
        direction.directionTypes.push_back(inChoice);
        return direction;
    };
    WedgeStart start{};
    start.wedgeType = WedgeType::crescendo;
    auto firstStop = makeDirection(25, DirectionChoice{WedgeStop{}});
    firstStop.offset = 2;
    WordsData words{};
    words.text = "dolce";
    const std::vector<DirectionData> directions{
        makeDirection(0, DirectionChoice{start}), firstStop, makeDirection(30, DirectionChoice{start}),
        makeDirection(30, DirectionChoice{std::vector<WordsChoice>{WordsChoice{words}}}),
        makeDirection(40, DirectionChoice{WedgeStop{}})};
    const auto score = directionDataTestQuartersOverEighths(directions);

    const auto xml = mxtest::toXml(score);
    CHECK_EQUAL(1, directionDataTestCount(xml, "<backup>"));
    CHECK_EQUAL(0, directionDataTestCount(xml, "<forward>"));
    CHECK(xml.find("<backup>") < xml.find("<wedge type=\"stop\""));
    CHECK(xml.find("<wedge type=\"stop\"") < xml.find("dolce"));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rdirections = rscore.parts.front().measures.front().staves.front().directions;
    REQUIRE(rdirections.size() == directions.size());
    for (std::size_t i = 0; i < directions.size(); ++i)
    {
        CHECK_EQUAL(directions.at(i).tickTimePosition, rdirections.at(i).tickTimePosition);
        CHECK(directions.at(i).offset == rdirections.at(i).offset);
        REQUIRE(rdirections.at(i).directionTypes.size() == 1);
        CHECK(directions.at(i).directionTypes.front().kind() == rdirections.at(i).directionTypes.front().kind());
    }
    CHECK(rdirections.at(1).directionTypes.front().wedgeStop().number ==
          rdirections.at(0).directionTypes.front().wedgeStart().number);
    CHECK(rdirections.at(4).directionTypes.front().wedgeStop().number ==
          rdirections.at(2).directionTypes.front().wedgeStart().number);
    CHECK(directionDataTestSameNoteTimes(score, rscore));
}

T_END;

// The second voice has a chord at the direction's tick. The direction goes before the chord, not
// between its notes.
TEST(OffsetDirectionInLaterVoiceDoesNotSplitChord, DirectionData)
{
    auto score = directionDataTestFourQuarters({directionDataTestOffsetForte(25, 2)});
    auto &voices = score.parts.front().measures.front().staves.front().voices;
    voices[1].notes.push_back(directionDataTestNote(0, 20, DurationName::half));
    voices[1].notes.push_back(directionDataTestNote(20, 5, DurationName::eighth));
    for (const auto step : {Step::c, Step::e})
    {
        auto note = directionDataTestNote(25, 5, DurationName::eighth);
        note.pitchData.step = step;
        note.isChord = true;
        voices[1].notes.push_back(note);
    }
    voices[1].notes.push_back(directionDataTestNote(30, 10, DurationName::quarter));

    const auto xml = mxtest::toXml(score);
    const auto direction = xml.find("<direction");
    REQUIRE(direction != std::string::npos);
    CHECK_EQUAL(1, directionDataTestCount(xml.substr(direction), "<chord"));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaff = rscore.parts.front().measures.front().staves.front();
    CHECK(rstaff.directions == score.parts.front().measures.front().staves.front().directions);
    CHECK(directionDataTestSameNoteTimes(score, rscore));
    REQUIRE(rstaff.voices.count(1) == 1);
    const auto &rnotes = rstaff.voices.at(1).notes;
    REQUIRE(rnotes.size() == 5);
    CHECK(rnotes.at(2).isChord);
    CHECK(rnotes.at(3).isChord);
}

T_END;

// The voice starts with a chord, and a direction without an offset is in the middle of it. The
// direction goes before the chord, with an <offset> that reaches its tick, not between the chord's
// notes.
TEST(DirectionInsideFirstChordDoesNotSplitIt, DirectionData)
{
    auto direction = directionDataTestOffsetForte(5, 0);
    direction.offset.reset();
    auto score = directionDataTestFourQuarters({direction});
    auto &notes = score.parts.front().measures.front().staves.front().voices.at(0).notes;
    auto chordNote = notes.front();
    chordNote.pitchData.step = Step::e;
    notes.front().isChord = true;
    chordNote.isChord = true;
    notes.insert(notes.begin() + 1, chordNote);

    const auto xml = mxtest::toXml(score);
    const auto directionPos = xml.find("<direction");
    REQUIRE(directionPos != std::string::npos);
    CHECK(directionPos < xml.find("<note"));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaff = rscore.parts.front().measures.front().staves.front();
    REQUIRE(rstaff.directions.size() == 1);
    REQUIRE(rstaff.directions.front().offset.has_value());
    CHECK_EQUAL(5, rstaff.directions.front().tickTimePosition + *rstaff.directions.front().offset);
    const auto &rnotes = rstaff.voices.at(0).notes;
    REQUIRE(rnotes.size() == 5);
    CHECK(rnotes.at(0).isChord);
    CHECK(rnotes.at(1).isChord);
    CHECK_EQUAL(0, rnotes.at(1).tickTimePosition);
}

T_END;

// A direction at the tick of a grace note without a grace note position goes between the grace note
// and the main note. A position with no grace notes before the direction puts it before the grace
// note.
TEST(DirectionAtGraceNoteGoesBeforeMainNote, DirectionData)
{
    auto direction = directionDataTestOffsetForte(10, 0);
    direction.offset.reset();
    auto score = directionDataTestFourQuarters({direction});
    auto &notes = score.parts.front().measures.front().staves.front().voices.at(0).notes;
    auto grace = directionDataTestNote(10, 0, DurationName::eighth);
    grace.isGrace = true;
    notes.insert(notes.begin() + 1, grace);

    const auto xml = mxtest::toXml(score);
    const auto gracePos = xml.find("<grace");
    const auto directionPos = xml.find("<direction");
    REQUIRE(gracePos != std::string::npos);
    REQUIRE(directionPos != std::string::npos);
    CHECK(gracePos < directionPos);
    CHECK(directionPos < xml.find("<note", gracePos));
    CHECK(xml.find("<offset") == std::string::npos);

    auto &staffDirections = score.parts.front().measures.front().staves.front().directions;
    const auto unpositioned = mxtest::roundTrip(score);
    const auto &readDirections = unpositioned.parts.front().measures.front().staves.front().directions;
    REQUIRE(readDirections.size() == 1);
    CHECK(readDirections.front().graceNotePosition == std::optional<GraceNotePosition>{GraceNotePosition{0, 1}});

    staffDirections.front().graceNotePosition = GraceNotePosition{0, 0};
    const auto beforeGraceXml = mxtest::toXml(score);
    CHECK(beforeGraceXml.find("<direction") < beforeGraceXml.find("<grace"));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rstaff = rscore.parts.front().measures.front().staves.front();
    CHECK(rstaff.directions == score.parts.front().measures.front().staves.front().directions);
}

T_END;

// A file can write a later direction in the first voice and an earlier one after the <backup> into
// the second. The reader puts them in tick order.
TEST(DirectionsAreReadInTickOrder, DirectionData)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<!DOCTYPE score-partwise PUBLIC "-//Recordare//DTD MusicXML 4.0 Partwise//EN" "http://www.musicxml.org/dtds/partwise.dtd">
<score-partwise version="4.0">
  <part-list><score-part id="P1"><part-name>P</part-name></score-part></part-list>
  <part id="P1">
    <measure number="1">
      <attributes><divisions>1</divisions></attributes>
      <note><pitch><step>C</step><octave>5</octave></pitch><duration>3</duration><voice>1</voice><type>half</type><dot/></note>
      <direction><direction-type><words>late</words></direction-type></direction>
      <note><pitch><step>C</step><octave>5</octave></pitch><duration>1</duration><voice>1</voice><type>quarter</type></note>
      <backup><duration>4</duration></backup>
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>1</duration><voice>2</voice><type>quarter</type></note>
      <direction><direction-type><words>early</words></direction-type></direction>
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>3</duration><voice>2</voice><type>half</type><dot/></note>
    </measure>
  </part>
</score-partwise>)";

    const auto score = mxtest::fromXml(xml);
    const auto &directions = score.parts.front().measures.front().staves.front().directions;
    REQUIRE(directions.size() == 2);
    CHECK_EQUAL(1, directions.at(0).tickTimePosition);
    CHECK_EQUAL(3, directions.at(1).tickTimePosition);
}

T_END;

// A dashed middle barline at inTick.
inline BarlineData directionDataTestMiddleBarline(int inTick)
{
    BarlineData barline{};
    barline.tickTimePosition = inTick;
    barline.location = HorizontalAlignment::center;
    barline.barlineType = BarlineType::dashed;
    return barline;
}

// A middle barline in a gap between two notes is written where it stands, so the <forward> over the
// gap is split in two around it.
TEST(MiddleBarlineInGapKeepsTick, DirectionData)
{
    ScoreData score;
    score.ticksPerQuarter = 10;
    score.parts.emplace_back();
    auto &measure = score.parts.back().measures.emplace_back();
    auto &staff = measure.staves.emplace_back();
    staff.voices[0].notes.push_back(directionDataTestNote(0, 10, DurationName::quarter));
    staff.voices[0].notes.push_back(directionDataTestNote(20, 20, DurationName::half));
    measure.barlines.push_back(directionDataTestMiddleBarline(15));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rmeasure = rscore.parts.front().measures.front();
    REQUIRE(rmeasure.barlines.size() == 1);
    CHECK_EQUAL(15, rmeasure.barlines.front().tickTimePosition);
    CHECK(directionDataTestSameNoteTimes(score, rscore));
}

T_END;

// The first voice holds a whole note through the middle barline, and the second voice has a note
// there, so the barline is written among the second voice's notes.
TEST(MiddleBarlineInLaterVoiceKeepsTick, DirectionData)
{
    auto score = directionDataTestQuartersOverEighths({});
    auto &measure = score.parts.front().measures.front();
    auto &voices = measure.staves.front().voices;
    voices[0].notes.assign(1, directionDataTestNote(0, 40, DurationName::whole));
    measure.barlines.push_back(directionDataTestMiddleBarline(25));

    const auto xml = mxtest::toXml(score);
    CHECK_EQUAL(1, directionDataTestCount(xml, "<backup>"));
    CHECK_EQUAL(0, directionDataTestCount(xml, "<forward>"));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rmeasure = rscore.parts.front().measures.front();
    REQUIRE(rmeasure.barlines.size() == 1);
    CHECK_EQUAL(25, rmeasure.barlines.front().tickTimePosition);
    CHECK(directionDataTestSameNoteTimes(score, rscore));
}

T_END;

// No note ends at the middle barline's tick, so it is written after the measure's last note, with a
// <backup> to its tick.
TEST(MiddleBarlineInsideNoteKeepsTick, DirectionData)
{
    auto score = directionDataTestFourQuarters({});
    auto &measure = score.parts.front().measures.front();
    measure.staves.front().voices[0].notes.assign(1, directionDataTestNote(0, 40, DurationName::whole));
    measure.barlines.push_back(directionDataTestMiddleBarline(25));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rmeasure = rscore.parts.front().measures.front();
    REQUIRE(rmeasure.barlines.size() == 1);
    CHECK_EQUAL(25, rmeasure.barlines.front().tickTimePosition);
    CHECK(directionDataTestSameNoteTimes(score, rscore));
}

T_END;

// The first voice reaches the later middle barline between its two half notes, and the second voice
// reaches the earlier one, so the file has them out of order. They are read back in tick order.
TEST(MiddleBarlinesAreReadInTickOrder, DirectionData)
{
    ScoreData score;
    score.ticksPerQuarter = 10;
    score.parts.emplace_back();
    auto &measure = score.parts.back().measures.emplace_back();
    auto &staff = measure.staves.emplace_back();
    staff.voices[0].notes.push_back(directionDataTestNote(0, 20, DurationName::half));
    staff.voices[0].notes.push_back(directionDataTestNote(20, 20, DurationName::half));
    for (int tick = 0; tick < 40; tick += 10)
    {
        staff.voices[1].notes.push_back(directionDataTestNote(tick, 10, DurationName::quarter));
    }
    measure.barlines.push_back(directionDataTestMiddleBarline(10));
    measure.barlines.push_back(directionDataTestMiddleBarline(20));
    measure.barlines.back().barlineType = BarlineType::dotted;

    const auto xml = mxtest::toXml(score);
    REQUIRE(xml.find("dotted") != std::string::npos);
    CHECK(xml.find("dotted") < xml.find("dashed"));

    const auto rscore = mxtest::roundTrip(score);
    const auto &rmeasure = rscore.parts.front().measures.front();
    REQUIRE(rmeasure.barlines.size() == 2);
    CHECK_EQUAL(10, rmeasure.barlines.at(0).tickTimePosition);
    CHECK(rmeasure.barlines.at(0).barlineType == BarlineType::dashed);
    CHECK_EQUAL(20, rmeasure.barlines.at(1).tickTimePosition);
    CHECK(rmeasure.barlines.at(1).barlineType == BarlineType::dotted);
}

T_END;

// An offset that sounds moves the direction in time, one that does not only moves where it is drawn.
// Both are written with their sound attribute and read back the same, as is one that says neither.
TEST(OffsetSoundRoundTrips, DirectionData)
{
    ScoreData score;
    score.ticksPerQuarter = 10;
    score.parts.emplace_back();
    auto &measure = score.parts.back().measures.emplace_back();
    auto &staff = measure.staves.emplace_back();
    for (int tick = 0; tick < 40; tick += 10)
    {
        staff.voices[0].notes.push_back(directionDataTestNote(tick, 10, DurationName::quarter));
    }
    staff.directions.push_back(directionDataTestOffsetForte(0, 10));
    staff.directions.back().offsetSound = Bool::yes;
    staff.directions.push_back(directionDataTestOffsetForte(10, 10));
    staff.directions.back().offsetSound = Bool::no;
    staff.directions.push_back(directionDataTestOffsetForte(20, 10));

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<offset sound=\"yes\">10</offset>") != std::string::npos);
    CHECK(xml.find("<offset sound=\"no\">10</offset>") != std::string::npos);
    CHECK(xml.find("<offset>10</offset>") != std::string::npos);

    const auto rscore = mxtest::roundTrip(score);
    const auto &rdirections = rscore.parts.front().measures.front().staves.front().directions;
    REQUIRE(rdirections.size() == 3);
    CHECK(rdirections.at(0).offsetSound == Bool::yes);
    CHECK(rdirections.at(1).offsetSound == Bool::no);
    CHECK(rdirections.at(2).offsetSound == Bool::unspecified);
    CHECK(rscore.parts.front().measures == score.parts.front().measures);
}

T_END;

// A chord symbol's offset keeps its sound attribute too.
TEST(HarmonyOffsetSoundReads, DirectionData)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<!DOCTYPE score-partwise PUBLIC "-//Recordare//DTD MusicXML 4.0 Partwise//EN" "http://www.musicxml.org/dtds/partwise.dtd">
<score-partwise version="4.0">
  <part-list><score-part id="P1"><part-name>P</part-name></score-part></part-list>
  <part id="P1">
    <measure number="1">
      <attributes><divisions>1</divisions></attributes>
      <harmony><root><root-step>C</root-step></root><kind>major</kind><offset sound="yes">1</offset></harmony>
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>4</duration><type>whole</type></note>
    </measure>
  </part>
</score-partwise>)";

    const auto score = mxtest::fromXml(xml);
    const auto &directions = score.parts.front().measures.front().staves.front().directions;
    REQUIRE(directions.size() == 1);
    REQUIRE(directions.front().offset.has_value());
    CHECK(directions.front().offsetSound == Bool::yes);
    CHECK(mxtest::toXml(score).find("<offset sound=\"yes\">") != std::string::npos);
}

T_END;

// A chord symbol in the middle of a note, which the writer cannot back up to, is written with an
// offset it makes up. That offset stands in for the chord symbol's time, so it sounds and the chord
// symbol reads back at the same tick.
TEST(MidNoteHarmonyOffsetSounds, DirectionData)
{
    ScoreData score;
    score.ticksPerQuarter = 10;
    score.parts.emplace_back();
    auto &measure = score.parts.back().measures.emplace_back();
    auto &staff = measure.staves.emplace_back();
    staff.voices[0].notes.push_back(directionDataTestNote(0, 40, DurationName::whole));
    DirectionData direction{};
    direction.tickTimePosition = 20;
    auto &chord = direction.chords.emplace_back();
    chord.root = Step::g;
    chord.chordKind = ChordKind::major;
    staff.directions.push_back(direction);

    const auto xml = mxtest::toXml(score);
    CHECK(xml.find("<offset>") == std::string::npos);
    CHECK(xml.find("<offset sound=\"yes\">") != std::string::npos);

    const auto rscore = mxtest::roundTrip(score);
    const auto &rdirections = rscore.parts.front().measures.front().staves.front().directions;
    REQUIRE(rdirections.size() == 1);
    REQUIRE(rdirections.front().offset.has_value());
    CHECK(rdirections.front().offsetSound == Bool::yes);
    CHECK_EQUAL(20, rdirections.front().tickTimePosition + *rdirections.front().offset);
    CHECK_EQUAL(1, rdirections.front().chords.size());
}

T_END;

// A one-measure score of four quarter notes with a wedge start on beat 1 and its stop on beat 4.
inline ScoreData directionDataTestHairpin(const WedgeStart &inStart, const WedgeStop &inStop)
{
    ScoreData score;
    score.ticksPerQuarter = 10;
    score.parts.emplace_back();
    auto &measure = score.parts.back().measures.emplace_back();
    auto &staff = measure.staves.emplace_back();
    for (int tick = 0; tick < 40; tick += 10)
    {
        staff.voices[0].notes.push_back(directionDataTestNote(tick, 10, DurationName::quarter));
    }
    DirectionData start{};
    start.tickTimePosition = 0;
    start.directionTypes.emplace_back(DirectionChoice{inStart});
    staff.directions.push_back(start);
    DirectionData stop{};
    stop.tickTimePosition = 30;
    stop.directionTypes.emplace_back(DirectionChoice{inStop});
    staff.directions.push_back(stop);
    return score;
}

// The text of each <wedge> element in inXml, in document order.
inline std::vector<std::string> directionDataTestWedgeTags(const std::string &inXml)
{
    std::vector<std::string> tags;
    for (auto begin = inXml.find("<wedge"); begin != std::string::npos; begin = inXml.find("<wedge", begin + 1))
    {
        tags.push_back(inXml.substr(begin, inXml.find('>', begin) - begin + 1));
    }
    return tags;
}

// The wedge start and stop of a score made by directionDataTestHairpin, after writing and reading it.
inline std::pair<WedgeStart, WedgeStop> directionDataTestHairpinRoundTrip(const ScoreData &inScore)
{
    const auto rscore = mxtest::roundTrip(inScore);
    const auto &rdirections = rscore.parts.front().measures.front().staves.front().directions;
    REQUIRE(rdirections.size() == 2);
    REQUIRE(rdirections.front().directionTypes.size() == 1);
    REQUIRE(rdirections.back().directionTypes.size() == 1);
    REQUIRE(rdirections.front().directionTypes.front().isWedgeStart());
    REQUIRE(rdirections.back().directionTypes.front().isWedgeStop());
    return {rdirections.front().directionTypes.front().wedgeStart(),
            rdirections.back().directionTypes.front().wedgeStop()};
}

// A crescendo that grows out of nothing has its circle on the start.
TEST(WedgeNienteCircleOnCrescendoStart, DirectionData)
{
    WedgeStart start;
    start.wedgeType = WedgeType::crescendo;
    start.nienteCircle = Bool::yes;
    const auto score = directionDataTestHairpin(start, WedgeStop{});

    const auto tags = directionDataTestWedgeTags(mxtest::toXml(score));
    REQUIRE(tags.size() == 2);
    CHECK(tags.front().find("type=\"crescendo\"") != std::string::npos);
    CHECK(tags.front().find("niente=\"yes\"") != std::string::npos);
    CHECK(tags.back().find("niente") == std::string::npos);

    const auto [rstart, rstop] = directionDataTestHairpinRoundTrip(score);
    CHECK(rstart.nienteCircle == Bool::yes);
    CHECK(rstop.nienteCircle == Bool::unspecified);
}

T_END;

// A diminuendo that fades away to nothing has its circle on the stop.
TEST(WedgeNienteCircleOnDiminuendoStop, DirectionData)
{
    WedgeStart start;
    start.wedgeType = WedgeType::diminuendo;
    WedgeStop stop;
    stop.nienteCircle = Bool::yes;
    const auto score = directionDataTestHairpin(start, stop);

    const auto tags = directionDataTestWedgeTags(mxtest::toXml(score));
    REQUIRE(tags.size() == 2);
    CHECK(tags.front().find("niente") == std::string::npos);
    CHECK(tags.back().find("type=\"stop\"") != std::string::npos);
    CHECK(tags.back().find("niente=\"yes\"") != std::string::npos);

    const auto [rstart, rstop] = directionDataTestHairpinRoundTrip(score);
    CHECK(rstart.nienteCircle == Bool::unspecified);
    CHECK(rstop.nienteCircle == Bool::yes);
}

T_END;

// no says outright that the point is plain, on either end.
TEST(WedgeNienteCircleNo, DirectionData)
{
    WedgeStart start;
    start.wedgeType = WedgeType::crescendo;
    start.nienteCircle = Bool::no;
    WedgeStop stop;
    stop.nienteCircle = Bool::no;
    const auto score = directionDataTestHairpin(start, stop);

    const auto tags = directionDataTestWedgeTags(mxtest::toXml(score));
    REQUIRE(tags.size() == 2);
    CHECK(tags.front().find("niente=\"no\"") != std::string::npos);
    CHECK(tags.back().find("niente=\"no\"") != std::string::npos);

    const auto [rstart, rstop] = directionDataTestHairpinRoundTrip(score);
    CHECK(rstart.nienteCircle == Bool::no);
    CHECK(rstop.nienteCircle == Bool::no);
}

T_END;

TEST(WedgeNienteCircleUnspecifiedDoesNotWriteAttribute, DirectionData)
{
    WedgeStart start;
    start.wedgeType = WedgeType::diminuendo;
    const auto score = directionDataTestHairpin(start, WedgeStop{});

    CHECK(mxtest::toXml(score).find("niente") == std::string::npos);

    const auto [rstart, rstop] = directionDataTestHairpinRoundTrip(score);
    CHECK(rstart.nienteCircle == Bool::unspecified);
    CHECK(rstop.nienteCircle == Bool::unspecified);
}

T_END;

TEST(WedgeNienteCircleReads, DirectionData)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<!DOCTYPE score-partwise PUBLIC "-//Recordare//DTD MusicXML 4.0 Partwise//EN" "http://www.musicxml.org/dtds/partwise.dtd">
<score-partwise version="4.0">
  <part-list><score-part id="P1"><part-name>P</part-name></score-part></part-list>
  <part id="P1">
    <measure number="1">
      <attributes><divisions>1</divisions></attributes>
      <direction><direction-type><wedge type="crescendo" niente="yes"/></direction-type></direction>
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>2</duration><type>half</type></note>
      <direction><direction-type><wedge type="stop"/></direction-type></direction>
      <direction><direction-type><wedge type="diminuendo"/></direction-type></direction>
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>2</duration><type>half</type></note>
      <direction><direction-type><wedge type="stop" niente="no"/></direction-type></direction>
    </measure>
  </part>
</score-partwise>)";

    const auto score = mxtest::fromXml(xml);
    const auto &directions = score.parts.front().measures.front().staves.front().directions;
    REQUIRE(directions.size() == 4);
    for (const auto &direction : directions)
    {
        REQUIRE(direction.directionTypes.size() == 1);
    }
    REQUIRE(directions.at(0).directionTypes.front().isWedgeStart());
    CHECK(directions.at(0).directionTypes.front().wedgeStart().nienteCircle == Bool::yes);
    REQUIRE(directions.at(1).directionTypes.front().isWedgeStop());
    CHECK(directions.at(1).directionTypes.front().wedgeStop().nienteCircle == Bool::unspecified);
    REQUIRE(directions.at(2).directionTypes.front().isWedgeStart());
    CHECK(directions.at(2).directionTypes.front().wedgeStart().nienteCircle == Bool::unspecified);
    REQUIRE(directions.at(3).directionTypes.front().isWedgeStop());
    CHECK(directions.at(3).directionTypes.front().wedgeStop().nienteCircle == Bool::no);
}

T_END;

TEST(WedgeNienteCircleEquality, DirectionData)
{
    WedgeStart start;
    auto circledStart = start;
    circledStart.nienteCircle = Bool::yes;
    CHECK(start != circledStart);
    circledStart.nienteCircle = Bool::unspecified;
    CHECK(start == circledStart);

    WedgeStop stop;
    auto circledStop = stop;
    circledStop.nienteCircle = Bool::yes;
    CHECK(stop != circledStop);
    circledStop.nienteCircle = Bool::unspecified;
    CHECK(stop == circledStop);
}

T_END;

// A part at 1 division and a part at 3 give the score 3 ticks per quarter. An <offset> in the first
// part is in its own divisions, so it reads as three times as many ticks, and it is written that
// way under the score's <divisions>.
TEST(OffsetIsInScoreTicks, DirectionData)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<score-partwise version="4.0">
  <part-list>
    <score-part id="P1"><part-name>P1</part-name></score-part>
    <score-part id="P2"><part-name>P2</part-name></score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes><divisions>1</divisions></attributes>
      <harmony><root><root-step>C</root-step></root><kind>major</kind><offset>1</offset></harmony>
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>2</duration><type>half</type></note>
      <direction><direction-type><words>a</words></direction-type><offset>-1</offset></direction>
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>2</duration><type>half</type></note>
    </measure>
  </part>
  <part id="P2">
    <measure number="1">
      <attributes><divisions>3</divisions></attributes>
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>12</duration><type>whole</type></note>
    </measure>
  </part>
</score-partwise>)";

    const auto offsetsOf = [](const ScoreData &score) {
        const auto &directions = score.parts.front().measures.front().staves.front().directions;
        std::optional<int> harmonyOffset;
        std::optional<int> wordsOffset;
        for (const auto &direction : directions)
        {
            if (!direction.chords.empty())
            {
                harmonyOffset = direction.offset;
            }
            else if (!direction.directionTypes.empty())
            {
                wordsOffset = direction.offset;
            }
        }
        return std::make_pair(harmonyOffset, wordsOffset);
    };

    const auto score = mxtest::fromXml(xml);
    CHECK_EQUAL(3, score.ticksPerQuarter);
    const auto read = offsetsOf(score);
    REQUIRE(read.first.has_value());
    CHECK_EQUAL(3, *read.first);
    REQUIRE(read.second.has_value());
    CHECK_EQUAL(-3, *read.second);

    const auto written = mxtest::toXml(score);
    CHECK(written.find("<divisions>3</divisions>") != std::string::npos);
    CHECK(written.find("<divisions>1</divisions>") == std::string::npos);
    CHECK(written.find("<offset>3</offset>") != std::string::npos);
    CHECK(written.find("<offset>-3</offset>") != std::string::npos);
    CHECK(written.find("<offset>1</offset>") == std::string::npos);
    CHECK(written.find("<offset>-1</offset>") == std::string::npos);

    const auto reread = mxtest::fromXml(written);
    CHECK_EQUAL(3, reread.ticksPerQuarter);
    const auto rereadOffsets = offsetsOf(reread);
    REQUIRE(rereadOffsets.first.has_value());
    CHECK_EQUAL(3, *rereadOffsets.first);
    REQUIRE(rereadOffsets.second.has_value());
    CHECK_EQUAL(-3, *rereadOffsets.second);
}

T_END;

// A part that changes <divisions> converts each <offset> by the divisions in effect where it
// stands. The first part starts at 1 division and changes to 2 in measure 2, then back to 1 in the
// middle of measure 3; the second part is at 2, so the score has 2 ticks per quarter.
TEST(OffsetFollowsDivisionsChange, DirectionData)
{
    const std::string xml = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<score-partwise version="4.0">
  <part-list>
    <score-part id="P1"><part-name>P1</part-name></score-part>
    <score-part id="P2"><part-name>P2</part-name></score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes><divisions>1</divisions></attributes>
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>4</duration><type>whole</type></note>
    </measure>
    <measure number="2">
      <attributes><divisions>2</divisions></attributes>
      <direction><direction-type><words>a</words></direction-type><offset>1</offset></direction>
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>8</duration><type>whole</type></note>
    </measure>
    <measure number="3">
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>4</duration><type>half</type></note>
      <attributes><divisions>1</divisions></attributes>
      <direction><direction-type><words>b</words></direction-type><offset>1</offset></direction>
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>2</duration><type>half</type></note>
    </measure>
  </part>
  <part id="P2">
    <measure number="1">
      <attributes><divisions>2</divisions></attributes>
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>8</duration><type>whole</type></note>
    </measure>
    <measure number="2">
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>8</duration><type>whole</type></note>
    </measure>
    <measure number="3">
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>8</duration><type>whole</type></note>
    </measure>
  </part>
</score-partwise>)";

    const auto score = mxtest::fromXml(xml);
    CHECK_EQUAL(2, score.ticksPerQuarter);
    const auto &measures = score.parts.front().measures;
    REQUIRE(measures.size() == 3);

    const auto &second = measures.at(1).staves.front().directions;
    REQUIRE(second.size() == 1);
    REQUIRE(second.front().offset.has_value());
    CHECK_EQUAL(1, *second.front().offset);

    const auto &third = measures.at(2).staves.front().directions;
    REQUIRE(third.size() == 1);
    CHECK_EQUAL(4, third.front().tickTimePosition);
    REQUIRE(third.front().offset.has_value());
    CHECK_EQUAL(2, *third.front().offset);
}

T_END;

#endif
