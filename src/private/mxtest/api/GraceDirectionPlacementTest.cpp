// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// A MusicXML file says which note a direction belongs to only by where the direction is written: it
// goes with the next note in its voice. Grace notes take no time, so a grace note and the note it
// leads into start at the same moment, and a dynamic written before the grace notes means something
// different from the same dynamic written between the last grace note and the main note.
//
// These tests build small one-measure scores that put a direction, a wedge or a <harmony> in each
// place it can stand among grace notes, with one or two voices on the staff, and send each score
// through the mx::api round trip. The written <part> is compared with the source <part> the way the
// corpus round trip compares a file (CorpusRoundtripMain.cpp): a direction may be written after
// another voice at the same time, but it may not move past a grace note at its own time
// (MovablePlacement.h).
//
// Each score is also sent through the round trip twice more, once without its directions and once
// without its grace notes. Both have to come back unchanged. When they do and the score itself does
// not, the difference comes from where the directions stand among the grace notes.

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

// The voices on the staff and which one has the grace notes. With two voices, voice 1 is written
// first and voice 2 comes after a <backup>.
enum class Voices
{
    one,
    graceInFirst,
    graceInSecond
};

// The voice that the direction names with its <voice> element.
enum class Named
{
    none,
    graceVoice,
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
    Named named = Named::none;
    Run run = Run::atStart;
    Kind kind = Kind::dynamic;
    // True when the second grace note is a two-note chord.
    bool graceChord = false;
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
    }
    return "";
}

inline const char *namedName(Named inNamed)
{
    switch (inNamed)
    {
    case Named::none:
        return "names no voice";
    case Named::graceVoice:
        return "names the grace voice";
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

inline std::string caseName(const Case &inCase)
{
    const bool isTrailing = inCase.position == Position::beforeTrailing || inCase.position == Position::afterTrailing;
    const char *run = inCase.run == Run::later ? "later in the stream"
                                               : (isTrailing ? "stream of grace notes only" : "start of the stream");
    return std::string{positionName(inCase.position)} + ", " + voicesName(inCase.voices) + ", " +
           namedName(inCase.named) + ", " + run + ", " + kindName(inCase.kind) +
           (inCase.graceChord ? ", grace chord" : "");
}

inline int graceVoiceNumber(const Case &inCase)
{
    return inCase.voices == Voices::graceInSecond ? 2 : 1;
}

inline int otherVoiceNumber(const Case &inCase)
{
    return inCase.voices == Voices::graceInSecond ? 1 : 2;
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
    case Named::graceVoice:
        return "<voice>" + std::to_string(graceVoiceNumber(inCase)) + "</voice>";
    case Named::otherVoice:
        return "<voice>" + std::to_string(otherVoiceNumber(inCase)) + "</voice>";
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

// The stream of the voice that has the grace notes.
inline std::string graceStream(const Case &inCase, Leave inLeave)
{
    const int voice = graceVoiceNumber(inCase);
    const bool keepDirections = inLeave != Leave::directions;
    const bool keepGraceNotes = inLeave != Leave::graceNotes;
    const bool isTrailing = inCase.position == Position::beforeTrailing || inCase.position == Position::afterTrailing;
    const std::string here = keepDirections ? atPosition(inCase) : "";
    const bool isWedge = inCase.kind == Kind::wedge && keepDirections;

    std::string first = keepGraceNotes ? graceNote("D", 5, false, voice) : "";
    std::string second = keepGraceNotes ? graceNote("E", 5, false, voice) : "";
    if (keepGraceNotes && inCase.graceChord)
    {
        second += graceNote("G", 5, true, voice);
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

inline std::string otherStream(const Case &inCase)
{
    const int voice = otherVoiceNumber(inCase);
    return note("F", 4, 1, "quarter", voice) + note("G", 4, 1, "quarter", voice);
}

inline std::string backup(int inDuration)
{
    return inDuration > 0 ? "<backup><duration>" + std::to_string(inDuration) + "</duration></backup>" : "";
}

inline std::string score(const Case &inCase, Leave inLeave)
{
    std::string measure;
    switch (inCase.voices)
    {
    case Voices::one:
        measure = graceStream(inCase, inLeave);
        break;
    case Voices::graceInFirst:
        measure = graceStream(inCase, inLeave) + backup(graceStreamLength(inCase)) + otherStream(inCase);
        break;
    case Voices::graceInSecond:
        measure = otherStream(inCase) + backup(2) + graceStream(inCase, inLeave);
        break;
    }
    return "<score-partwise version=\"4.0\"><part-list><score-part id=\"P1\"><part-name>Music</part-name>"
           "</score-part></part-list><part id=\"P1\"><measure number=\"1\"><attributes><divisions>1</divisions>"
           "<key><fifths>0</fifths></key><time><beats>2</beats><beat-type>4</beat-type></time><clef><sign>G</sign>"
           "<line>2</line></clef></attributes>" +
           measure + "</measure></part></score-partwise>";
}

// Sends the score through the api round trip and compares the written <part> with the source <part>
// the way the corpus round trip does. Empty when they compare equal, otherwise what differs and the
// written measure.
inline std::string roundTripDifference(const std::string &inXml)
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

// Every case for one position. Voice layout, the voice the direction names and where the grace notes
// come in their stream are fully crossed. The kind of direction and the grace chord rotate across
// those cases rather than multiplying them.
//
// A <harmony> cannot name a voice, so it only stands in cases that name none. It also stays out of
// voice 2: the writer moves a <harmony> from the stream of voice 2 to the stream of voice 1, and the
// comparison does not allow a <harmony> to move, with or without grace notes.
inline std::vector<Case> casesAt(Position inPosition)
{
    struct Layout
    {
        Voices voices;
        Named named;
    };

    const Layout layouts[] = {
        {Voices::one, Named::none},
        {Voices::one, Named::graceVoice},
        {Voices::graceInFirst, Named::none},
        {Voices::graceInFirst, Named::graceVoice},
        {Voices::graceInFirst, Named::otherVoice},
        {Voices::graceInSecond, Named::none},
        {Voices::graceInSecond, Named::graceVoice},
        {Voices::graceInSecond, Named::otherVoice},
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
            c.named = layout.named;
            c.run = run;
            const bool canBeHarmony = layout.named == Named::none && layout.voices != Voices::graceInSecond;
            c.kind = canBeHarmony ? anyKind[turn % 4] : namedKind[turn % 3];
            c.graceChord = (position + layoutIndex) % 2 == 1;
            cases.push_back(c);
        }
        ++layoutIndex;
    }
    return cases;
}

inline void checkPosition(Position inPosition)
{
    for (const auto &c : casesAt(inPosition))
    {
        INFO(caseName(c));
        INFO("source: " << score(c, Leave::nothing));
        const std::string withoutDirections = cachedRoundTripDifference(score(c, Leave::directions));
        const std::string withoutGraceNotes = cachedRoundTripDifference(score(c, Leave::graceNotes));
        CHECK_EQUAL(std::string{}, withoutDirections);
        CHECK_EQUAL(std::string{}, withoutGraceNotes);
        if (withoutDirections.empty() && withoutGraceNotes.empty())
        {
            CHECK_EQUAL(std::string{}, roundTripDifference(score(c, Leave::nothing)));
        }
    }
}
} // namespace graceDirectionPlacementTest

TEST(beforeRun, GraceDirectionPlacement)
{
    graceDirectionPlacementTest::checkPosition(graceDirectionPlacementTest::Position::beforeRun);
}

T_END

TEST(betweenGraces, GraceDirectionPlacement)
{
    graceDirectionPlacementTest::checkPosition(graceDirectionPlacementTest::Position::betweenGraces);
}

T_END

TEST(beforeMain, GraceDirectionPlacement)
{
    graceDirectionPlacementTest::checkPosition(graceDirectionPlacementTest::Position::beforeMain);
}

T_END

TEST(beforeTrailing, GraceDirectionPlacement)
{
    graceDirectionPlacementTest::checkPosition(graceDirectionPlacementTest::Position::beforeTrailing);
}

T_END

TEST(afterTrailing, GraceDirectionPlacement)
{
    graceDirectionPlacementTest::checkPosition(graceDirectionPlacementTest::Position::afterTrailing);
}

T_END

#endif
