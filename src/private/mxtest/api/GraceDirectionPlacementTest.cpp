// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// A MusicXML file says which note a direction belongs to only by where the direction is written: it
// goes with the next note in its voice. Grace notes take no time, so a grace note and the note it
// leads into start at the same moment, and a dynamic written before the grace notes means something
// different from the same dynamic written between the last grace note and the main note.
//
// These tests build small one-measure scores that put a direction, a wedge or a <harmony> in each
// place it can stand among grace notes, with one or two voices on the staff and grace notes in one
// voice or both, and send each score through the mx::api round trip. Some put the direction in the
// stream of a voice without grace notes, at the tick where the other voice has them. The written <part> is compared
// with the source <part> the way the corpus round trip compares a file (CorpusRoundtripMain.cpp): a direction may be
// written after another voice at the same time, but it may not move past a grace note at its own time
// (MovablePlacement.h).
//
// Each score is also sent through the round trip twice more, once without its directions and once
// without its grace notes. Both have to come back unchanged. When they do and the score itself does
// not, the difference comes from where the directions stand among the grace notes.
//
// Where each direction stands among the grace notes (DirectionData::graceNotePosition) is also read
// twice: from the source, and from the file mx writes. The two readings have to agree.
//
// Two grace chords in a row are left out: mx::api marks every note of a chord with isChord, so it
// cannot tell two grace chords in a row from one, and such a run does not round-trip even without
// directions.

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/MusicXml.h"
#include "mxpugi/mxpugi.hpp"
#include "mxtest/apiroundtrip/Divisions.h"
#include "mxtest/apiroundtrip/MovablePlacement.h"
#include "mxtest/apiroundtrip/NotationsOrder.h"
#include "mxtest/corert/Compare.h"

#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace graceDirectionPlacementTest
{
// Where the direction stands in the stream of the voice that has the grace notes. The grace notes
// come in a run of two.
enum class Position
{
    // Before the first grace note of a run that leads into a main note.
    beforeRun,
    // Between the two grace notes of that run.
    betweenGraces,
    // After the last grace note, just before the main note.
    beforeMain,
    // Before grace notes that end the voice's part of the measure, with no main note after them.
    beforeTrailing,
    // After those grace notes, at the end of the voice's part of the measure.
    afterTrailing
};

// The voices on the staff and which ones have the grace notes. With two voices, voice 1 is written
// first and voice 2 comes after a <backup>. With graceInBoth, both voices have the same shape of
// grace notes at the same tick.
enum class Voices
{
    one,
    graceInFirst,
    graceInSecond,
    graceInBoth
};

// The voice that the direction names with its <voice> element: none, the voice whose stream it
// stands in, or the other voice.
enum class Named
{
    none,
    ownVoice,
    otherVoice
};

// Where the grace notes come in the stream of their voice. With grace notes that lead into a main
// note, atStart puts them first, on the downbeat, and later puts them on beat 2. With grace notes
// that end the stream, atStart means the stream holds only the grace notes, and later puts a half
// note before them.
enum class Run
{
    atStart,
    later
};

// What stands at the position. A wedge is a pair: for grace notes that lead into a main note the
// start stands at the position and the stop at the end of the stream, and for grace notes that end
// the stream the start stands at the beginning of the stream and the stop at the position.
enum class Kind
{
    dynamic,
    wedge,
    words,
    harmony
};

struct Case
{
    Position position = Position::beforeRun;
    Voices voices = Voices::one;
    // The voice whose stream the direction stands in. When that voice does not have grace notes, the
    // direction stands at the tick of the other voice's grace notes, and position only says whether
    // those grace notes lead into a main note (beforeMain) or end the stream (afterTrailing).
    int stands = 1;
    Named named = Named::none;
    Run run = Run::atStart;
    Kind kind = Kind::dynamic;
    // True when the second grace note is a two-note chord.
    bool graceChord = false;
    // With grace notes in both voices: true when a forte that names no voice also stands before the
    // first grace note of the voice the direction does not stand in.
    bool companion = false;
};

// What to leave out of a case's score.
enum class Leave
{
    nothing,
    directions,
    graceNotes
};

inline const char *positionName(Position inPosition)
{
    switch (inPosition)
    {
    case Position::beforeRun:
        return "before the grace run";
    case Position::betweenGraces:
        return "between the grace notes";
    case Position::beforeMain:
        return "before the main note";
    case Position::beforeTrailing:
        return "before trailing grace notes";
    case Position::afterTrailing:
        return "after trailing grace notes";
    }
    return "";
}

inline const char *voicesName(Voices inVoices)
{
    switch (inVoices)
    {
    case Voices::one:
        return "one voice";
    case Voices::graceInFirst:
        return "two voices, grace notes in voice 1";
    case Voices::graceInSecond:
        return "two voices, grace notes in voice 2";
    case Voices::graceInBoth:
        return "two voices, grace notes in both";
    }
    return "";
}

inline const char *namedName(Named inNamed)
{
    switch (inNamed)
    {
    case Named::none:
        return "names no voice";
    case Named::ownVoice:
        return "names its own voice";
    case Named::otherVoice:
        return "names the other voice";
    }
    return "";
}

inline const char *kindName(Kind inKind)
{
    switch (inKind)
    {
    case Kind::dynamic:
        return "dynamic";
    case Kind::wedge:
        return "wedge";
    case Kind::words:
        return "words";
    case Kind::harmony:
        return "harmony";
    }
    return "";
}

inline bool hasGraceNotes(const Case &inCase, int inVoice)
{
    switch (inCase.voices)
    {
    case Voices::one:
    case Voices::graceInFirst:
        return inVoice == 1;
    case Voices::graceInSecond:
        return inVoice == 2;
    case Voices::graceInBoth:
        return true;
    }
    return false;
}

inline std::string caseName(const Case &inCase)
{
    const bool isTrailing = inCase.position == Position::beforeTrailing || inCase.position == Position::afterTrailing;
    const char *run = inCase.run == Run::later ? "later in the stream"
                                               : (isTrailing ? "stream of grace notes only" : "start of the stream");
    const std::string where = hasGraceNotes(inCase, inCase.stands)
                                  ? positionName(inCase.position)
                                  : std::string{"at the tick of the other voice's grace notes, which "} +
                                        (isTrailing ? "end the stream" : "lead into a main note");
    return where + ", " + voicesName(inCase.voices) + ", in the stream of voice " + std::to_string(inCase.stands) +
           ", " + namedName(inCase.named) + ", " + run + ", " + kindName(inCase.kind) +
           (inCase.graceChord ? ", grace chord" : "") +
           (inCase.companion ? ", a forte before the other voice's grace notes" : "");
}

inline int otherVoiceNumber(int inVoice)
{
    return inVoice == 1 ? 2 : 1;
}

inline std::string pitch(const char *inStep, int inOctave)
{
    return "<pitch><step>" + std::string{inStep} + "</step><octave>" + std::to_string(inOctave) + "</octave></pitch>";
}

inline std::string note(const char *inStep, int inOctave, int inDuration, const char *inType, int inVoice)
{
    return "<note>" + pitch(inStep, inOctave) + "<duration>" + std::to_string(inDuration) + "</duration><voice>" +
           std::to_string(inVoice) + "</voice><type>" + inType + "</type></note>";
}

inline std::string graceNote(const char *inStep, int inOctave, bool inIsChord, int inVoice)
{
    return std::string{"<note><grace/>"} + (inIsChord ? "<chord/>" : "") + pitch(inStep, inOctave) + "<voice>" +
           std::to_string(inVoice) + "</voice><type>eighth</type></note>";
}

// The <voice> element of a direction, or nothing when it names no voice.
inline std::string directionVoice(const Case &inCase)
{
    switch (inCase.named)
    {
    case Named::none:
        return "";
    case Named::ownVoice:
        return "<voice>" + std::to_string(inCase.stands) + "</voice>";
    case Named::otherVoice:
        return "<voice>" + std::to_string(otherVoiceNumber(inCase.stands)) + "</voice>";
    }
    return "";
}

inline std::string direction(const Case &inCase, const std::string &inDirectionType)
{
    return "<direction><direction-type>" + inDirectionType + "</direction-type>" + directionVoice(inCase) +
           "</direction>";
}

inline std::string wedge(const Case &inCase, const char *inType)
{
    return direction(inCase, std::string{"<wedge type=\""} + inType + "\" number=\"1\"/>");
}

// What stands at the case's position.
inline std::string atPosition(const Case &inCase)
{
    const bool isTrailing = inCase.position == Position::beforeTrailing || inCase.position == Position::afterTrailing;
    switch (inCase.kind)
    {
    case Kind::dynamic:
        return direction(inCase, "<dynamics><p/></dynamics>");
    case Kind::wedge:
        return wedge(inCase, isTrailing ? "stop" : "crescendo");
    case Kind::words:
        return direction(inCase, "<words>dolce</words>");
    case Kind::harmony:
        return "<harmony><root><root-step>C</root-step></root><kind>major</kind></harmony>";
    }
    return "";
}

// The stream of a voice that has grace notes. The direction stands in it when inVoice is the voice
// the case puts it in.
inline std::string graceStream(const Case &inCase, int inVoice, Leave inLeave)
{
    const int voice = inVoice;
    const bool keepDirections = inLeave != Leave::directions && inCase.stands == inVoice;
    const bool keepGraceNotes = inLeave != Leave::graceNotes;
    const bool isTrailing = inCase.position == Position::beforeTrailing || inCase.position == Position::afterTrailing;
    const std::string here = keepDirections ? atPosition(inCase) : "";
    const bool isWedge = inCase.kind == Kind::wedge && keepDirections;
    // The grace notes of voice 2 are an octave lower, so that the two voices are easy to tell apart.
    const int octave = voice == 1 ? 5 : 4;

    const bool keepCompanion = inLeave != Leave::directions && inCase.companion && inCase.stands != inVoice;
    std::string first =
        keepCompanion ? "<direction><direction-type><dynamics><f/></dynamics></direction-type></direction>" : "";
    first += keepGraceNotes ? graceNote("D", octave, false, voice) : "";
    std::string second = keepGraceNotes ? graceNote("E", octave, false, voice) : "";
    if (keepGraceNotes && inCase.graceChord)
    {
        second += graceNote("G", octave, true, voice);
    }

    std::string result;
    if (!isTrailing)
    {
        std::string run;
        switch (inCase.position)
        {
        case Position::beforeRun:
            run = here + first + second;
            break;
        case Position::betweenGraces:
            run = first + here + second;
            break;
        default:
            run = first + second + here;
            break;
        }
        if (inCase.run == Run::atStart)
        {
            result = run + note("C", 5, 1, "quarter", voice) + note("A", 4, 1, "quarter", voice);
        }
        else
        {
            result = note("A", 4, 1, "quarter", voice) + run + note("C", 5, 1, "quarter", voice);
        }
        if (isWedge)
        {
            result += wedge(inCase, "stop");
        }
        return result;
    }

    if (isWedge)
    {
        result += wedge(inCase, "crescendo");
    }
    if (inCase.run == Run::later)
    {
        result += note("A", 4, 2, "half", voice);
    }
    if (inCase.position == Position::beforeTrailing)
    {
        result += here + first + second;
    }
    else
    {
        result += first + second + here;
    }
    return result;
}

// The length of the grace voice's stream, in divisions.
inline int graceStreamLength(const Case &inCase)
{
    const bool isTrailing = inCase.position == Position::beforeTrailing || inCase.position == Position::afterTrailing;
    return isTrailing && inCase.run == Run::atStart ? 0 : 2;
}

// The tick of the grace notes in the stream of a voice that has them.
inline int graceTick(const Case &inCase)
{
    const bool isTrailing = inCase.position == Position::beforeTrailing || inCase.position == Position::afterTrailing;
    if (inCase.run == Run::atStart)
    {
        return 0;
    }
    return isTrailing ? 2 : 1;
}

// The stream of a voice without grace notes: two quarter notes. When the direction stands in it, it
// stands at the tick of the other voice's grace notes. A wedge starts there and stops at the end of
// the stream, or, at grace notes that end the other stream, starts at the beginning of the stream and
// stops there.
inline std::string plainStream(const Case &inCase, int inVoice, Leave inLeave)
{
    const std::string notes[] = {note("F", 4, 1, "quarter", inVoice), note("G", 4, 1, "quarter", inVoice)};
    const bool keepDirections = inLeave != Leave::directions && inCase.stands == inVoice;
    if (!keepDirections)
    {
        return notes[0] + notes[1];
    }
    const bool isTrailing = inCase.position == Position::beforeTrailing || inCase.position == Position::afterTrailing;
    const int tick = graceTick(inCase);
    std::string result;
    if (inCase.kind == Kind::wedge && isTrailing)
    {
        result += wedge(inCase, "crescendo");
    }
    for (int index = 0; index < 2; ++index)
    {
        if (index == tick)
        {
            result += atPosition(inCase);
        }
        result += notes[index];
    }
    if (tick == 2)
    {
        result += atPosition(inCase);
    }
    if (inCase.kind == Kind::wedge && !isTrailing)
    {
        result += wedge(inCase, "stop");
    }
    return result;
}

inline std::string stream(const Case &inCase, int inVoice, Leave inLeave)
{
    return hasGraceNotes(inCase, inVoice) ? graceStream(inCase, inVoice, inLeave)
                                          : plainStream(inCase, inVoice, inLeave);
}

inline int streamLength(const Case &inCase, int inVoice)
{
    return hasGraceNotes(inCase, inVoice) ? graceStreamLength(inCase) : 2;
}

inline std::string backup(int inDuration)
{
    return inDuration > 0 ? "<backup><duration>" + std::to_string(inDuration) + "</duration></backup>" : "";
}

inline std::string score(const Case &inCase, Leave inLeave)
{
    std::string measure = stream(inCase, 1, inLeave);
    if (inCase.voices != Voices::one)
    {
        measure += backup(streamLength(inCase, 1)) + stream(inCase, 2, inLeave);
    }
    return "<score-partwise version=\"4.0\"><part-list><score-part id=\"P1\"><part-name>Music</part-name>"
           "</score-part></part-list><part id=\"P1\"><measure number=\"1\"><attributes><divisions>1</divisions>"
           "<key><fifths>0</fifths></key><time><beats>2</beats><beat-type>4</beat-type></time><clef><sign>G</sign>"
           "<line>2</line></clef></attributes>" +
           measure + "</measure></part></score-partwise>";
}

// Where each direction of the score stands among the grace notes, in the order of the staff's
// directions: its tick, and the voice and the number of grace notes before it, or "-" when it does
// not have a grace note position.
inline std::string graceNotePositions(const mx::api::ScoreData &inScore)
{
    std::string result;
    for (const auto &part : inScore.parts)
    {
        for (const auto &measure : part.measures)
        {
            for (const auto &staff : measure.staves)
            {
                for (const auto &direction : staff.directions)
                {
                    result += " " + std::to_string(direction.tickTimePosition) + ":";
                    if (direction.graceNotePosition.has_value())
                    {
                        result += "{" + std::to_string(direction.graceNotePosition->voice) + "," +
                                  std::to_string(direction.graceNotePosition->gracesBefore) + "}";
                    }
                    else
                    {
                        result += "-";
                    }
                }
            }
        }
    }
    return result;
}

// Sends the score through the api round trip and compares the written <part> with the source <part>
// the way the corpus round trip does. Empty when they compare equal, otherwise what differs and the
// written measure. When outGraceNotePositions is given, it is set to the empty string when reading the
// written file gives the directions the same grace note positions as reading the source, and
// otherwise to both readings.
inline std::string roundTripDifference(const std::string &inXml, std::string *outGraceNotePositions = nullptr)
{
    std::istringstream source{inXml};
    auto docResult = mx::api::MusicXml::fromStream(source);
    if (!docResult.ok())
    {
        return "the source did not load: " + docResult.error().message;
    }
    const auto scoreResult = mx::api::getScore(std::move(docResult).value());
    if (!scoreResult.ok())
    {
        return "getScore failed: " + scoreResult.error().message;
    }
    auto writtenResult = mx::api::fromScore(scoreResult.value());
    if (!writtenResult.ok())
    {
        return "fromScore failed: " + writtenResult.error().message;
    }
    std::ostringstream written;
    if (!std::move(writtenResult).value().writeToStream(written).ok())
    {
        return "writeToStream failed";
    }
    if (outGraceNotePositions != nullptr)
    {
        std::istringstream writtenStream{written.str()};
        auto rereadDoc = mx::api::MusicXml::fromStream(writtenStream);
        const auto reread = rereadDoc.ok() ? mx::api::getScore(std::move(rereadDoc).value())
                                           : mx::api::Result<mx::api::ScoreData>{rereadDoc.error()};
        const std::string sourcePositions = graceNotePositions(scoreResult.value());
        const std::string rereadPositions =
            reread.ok() ? graceNotePositions(reread.value()) : " the written file did not read";
        *outGraceNotePositions =
            sourcePositions == rereadPositions ? "" : "source:" + sourcePositions + "\nwritten:" + rereadPositions;
    }

    mxpugi::xml_document expected;
    mxpugi::xml_document actual;
    if (!expected.load_string(inXml.c_str()) || !actual.load_string(written.str().c_str()))
    {
        return "a document did not parse";
    }
    mxtest::corert::normalizeForComparison(expected);
    mxtest::corert::normalizeForComparison(actual);
    mxtest::apiroundtrip::normalizeDivisions(expected.document_element());

    // The written score also has an <identification> that mx adds, so the parts are compared on
    // their own, and the alignments are given the parts.
    const mxpugi::xml_node expectedPart = expected.document_element().child("part");
    const mxpugi::xml_node actualPart = actual.document_element().child("part");
    mxtest::apiroundtrip::alignMovablePlacement(expectedPart, actualPart);
    mxtest::apiroundtrip::alignNotationsChildOrder(expectedPart, actualPart);
    const auto failure = mxtest::corert::compareElements(expectedPart, actualPart);
    if (!failure.isFailure)
    {
        return "";
    }
    std::ostringstream actualText;
    actualPart.child("measure").print(actualText, "", mxpugi::format_raw);
    return failure.detail + "\nwritten: " + actualText.str();
}

// The same, remembered for each score. Many cases share the score that leaves out their directions
// or their grace notes, and each of those is sent through the round trip only once.
inline std::string cachedRoundTripDifference(const std::string &inXml)
{
    static std::map<std::string, std::string> results;
    const auto found = results.find(inXml);
    if (found != results.end())
    {
        return found->second;
    }
    return results.emplace(inXml, roundTripDifference(inXml)).first->second;
}

// Every case for one position, with the direction in the stream of a voice that has grace notes.
// Voice layout, the voice the direction stands in, the voice it names and where the grace notes come
// in their stream are fully crossed. The kind of direction, the grace chord and, with grace notes in
// both voices, a second direction before the other voice's grace notes rotate across those cases
// rather than multiplying them.
//
// A <harmony> cannot name a voice, so it only stands in cases that name none. It also stays out of
// voice 2: the writer moves a <harmony> from the stream of voice 2 to the stream of voice 1, and the
// comparison does not allow a <harmony> to move, with or without grace notes.
inline std::vector<Case> casesAt(Position inPosition)
{
    struct Layout
    {
        Voices voices;
        int stands;
        Named named;
    };

    const Layout layouts[] = {
        {Voices::one, 1, Named::none},
        {Voices::one, 1, Named::ownVoice},
        {Voices::graceInFirst, 1, Named::none},
        {Voices::graceInFirst, 1, Named::ownVoice},
        {Voices::graceInFirst, 1, Named::otherVoice},
        {Voices::graceInSecond, 2, Named::none},
        {Voices::graceInSecond, 2, Named::ownVoice},
        {Voices::graceInSecond, 2, Named::otherVoice},
        {Voices::graceInBoth, 1, Named::none},
        {Voices::graceInBoth, 1, Named::ownVoice},
        {Voices::graceInBoth, 1, Named::otherVoice},
        {Voices::graceInBoth, 2, Named::none},
        {Voices::graceInBoth, 2, Named::ownVoice},
        {Voices::graceInBoth, 2, Named::otherVoice},
    };
    const Kind anyKind[] = {Kind::dynamic, Kind::wedge, Kind::words, Kind::harmony};
    const Kind namedKind[] = {Kind::dynamic, Kind::wedge, Kind::words};
    const int position = static_cast<int>(inPosition);

    std::vector<Case> cases;
    int layoutIndex = 0;
    for (const auto &layout : layouts)
    {
        for (const Run run : {Run::atStart, Run::later})
        {
            const int turn = position * 2 + static_cast<int>(run) + layoutIndex;
            Case c;
            c.position = inPosition;
            c.voices = layout.voices;
            c.stands = layout.stands;
            c.named = layout.named;
            c.run = run;
            const bool canBeHarmony = layout.named == Named::none && layout.stands == 1;
            c.kind = canBeHarmony ? anyKind[turn % 4] : namedKind[turn % 3];
            c.graceChord = (position + layoutIndex) % 2 == 1;
            c.companion = layout.voices == Voices::graceInBoth && turn % 2 == 0;
            cases.push_back(c);
        }
        ++layoutIndex;
    }
    return cases;
}

// Every case with the direction in the stream of the voice that does not have grace notes, at the
// tick where the other voice has them. Grace notes that lead into a main note and grace notes that end
// their stream, the voice that has them, the voice the direction names and where the grace notes come
// in their stream are fully crossed; the kind and the grace chord rotate.
inline std::vector<Case> otherStreamCases()
{
    const Kind anyKind[] = {Kind::dynamic, Kind::wedge, Kind::words, Kind::harmony};
    const Kind namedKind[] = {Kind::dynamic, Kind::wedge, Kind::words};
    std::vector<Case> cases;
    int turn = 0;
    for (const Position position : {Position::beforeMain, Position::afterTrailing})
    {
        for (const Voices voices : {Voices::graceInFirst, Voices::graceInSecond})
        {
            for (const Named named : {Named::none, Named::ownVoice, Named::otherVoice})
            {
                for (const Run run : {Run::atStart, Run::later})
                {
                    Case c;
                    c.position = position;
                    c.voices = voices;
                    c.stands = voices == Voices::graceInFirst ? 2 : 1;
                    c.named = named;
                    c.run = run;
                    const bool canBeHarmony = named == Named::none && c.stands == 1;
                    c.kind = canBeHarmony ? anyKind[turn % 4] : namedKind[turn % 3];
                    c.graceChord = turn % 2 == 1;
                    cases.push_back(c);
                    ++turn;
                }
            }
        }
    }
    return cases;
}

inline void checkCases(const std::vector<Case> &inCases)
{
    for (const auto &c : inCases)
    {
        INFO(caseName(c));
        INFO("source: " << score(c, Leave::nothing));
        const std::string withoutDirections = cachedRoundTripDifference(score(c, Leave::directions));
        const std::string withoutGraceNotes = cachedRoundTripDifference(score(c, Leave::graceNotes));
        CHECK_EQUAL(std::string{}, withoutDirections);
        CHECK_EQUAL(std::string{}, withoutGraceNotes);
        if (withoutDirections.empty() && withoutGraceNotes.empty())
        {
            std::string graceNotePositionDifference;
            CHECK_EQUAL(std::string{}, roundTripDifference(score(c, Leave::nothing), &graceNotePositionDifference));
            CHECK_EQUAL(std::string{}, graceNotePositionDifference);
        }
    }
}
} // namespace graceDirectionPlacementTest

TEST(beforeRun, GraceDirectionPlacement)
{
    graceDirectionPlacementTest::checkCases(
        graceDirectionPlacementTest::casesAt(graceDirectionPlacementTest::Position::beforeRun));
}

T_END

TEST(betweenGraces, GraceDirectionPlacement)
{
    graceDirectionPlacementTest::checkCases(
        graceDirectionPlacementTest::casesAt(graceDirectionPlacementTest::Position::betweenGraces));
}

T_END

TEST(beforeMain, GraceDirectionPlacement)
{
    graceDirectionPlacementTest::checkCases(
        graceDirectionPlacementTest::casesAt(graceDirectionPlacementTest::Position::beforeMain));
}

T_END

TEST(beforeTrailing, GraceDirectionPlacement)
{
    graceDirectionPlacementTest::checkCases(
        graceDirectionPlacementTest::casesAt(graceDirectionPlacementTest::Position::beforeTrailing));
}

T_END

TEST(afterTrailing, GraceDirectionPlacement)
{
    graceDirectionPlacementTest::checkCases(
        graceDirectionPlacementTest::casesAt(graceDirectionPlacementTest::Position::afterTrailing));
}

T_END

TEST(inVoiceWithoutGraceNotes, GraceDirectionPlacement)
{
    graceDirectionPlacementTest::checkCases(graceDirectionPlacementTest::otherStreamCases());
}

T_END

#endif
