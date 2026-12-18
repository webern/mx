// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The groups and choices at the head of a note are flattened: a Note keeps their
// members in its own block, and its getters return views of them. These tests
// build notes through the owning classes and read them back through the views,
// on notes that are open and on notes that were parsed and packed.

#include "cpul/cpulTestHarness.h"

#include "mx/core/Emitter.h"
#include "mx/core/ParseContext.h"
#include "mx/core/generated/CueNoteGroup.h"
#include "mx/core/generated/Document.h"
#include "mx/core/generated/EditorialVoiceGroup.h"
#include "mx/core/generated/Forward.h"
#include "mx/core/generated/FullNoteGroup.h"
#include "mx/core/generated/FullNoteGroupChoice.h"
#include "mx/core/generated/Grace.h"
#include "mx/core/generated/GraceCueNoteGroup.h"
#include "mx/core/generated/GraceNormalNoteGroup.h"
#include "mx/core/generated/GraceNoteChoice.h"
#include "mx/core/generated/GraceNoteGroup.h"
#include "mx/core/generated/Level.h"
#include "mx/core/generated/MusicDataChoice.h"
#include "mx/core/generated/NormalNoteGroup.h"
#include "mx/core/generated/Note.h"
#include "mx/core/generated/NoteChoice.h"
#include "mx/core/generated/Octave.h"
#include "mx/core/generated/PartwiseMeasure.h"
#include "mx/core/generated/PartwisePart.h"
#include "mx/core/generated/Pitch.h"
#include "mx/core/generated/PositiveDivisions.h"
#include "mx/core/generated/PositiveInteger.h"
#include "mx/core/generated/Rest.h"
#include "mx/core/generated/StartStop.h"
#include "mx/core/generated/Stem.h"
#include "mx/core/generated/Step.h"
#include "mx/core/generated/Tie.h"
#include "mx/core/generated/Unpitched.h"
#include "mx/core/generated/YesNo.h"

#include <sstream>
#include <string>
#include <utility>

using namespace mx::core;

inline Pitch flattenTestPitch(Step step, int octave)
{
    Pitch pitch;
    pitch.setStep(step);
    pitch.setOctave(Octave{octave});
    return pitch;
}

inline Tie flattenTestTie(StartStop type)
{
    Tie tie;
    tie.setType(type);
    return tie;
}

inline FullNoteGroup flattenTestFullNote(FullNoteGroupChoice choice, bool chord)
{
    FullNoteGroup fullNote;
    fullNote.setChord(chord);
    fullNote.setChoice(std::move(choice));
    return fullNote;
}

// A chord note on D5, two quarters long, with a stop and a start tie.
inline NormalNoteGroup flattenTestNormal()
{
    NormalNoteGroup normal;
    normal.setFullNote(flattenTestFullNote(FullNoteGroupChoice::pitch(flattenTestPitch(Step::d(), 5)), true));
    normal.setDuration(PositiveDivisions::parse("2"));
    CHECK(normal.addTie(flattenTestTie(StartStop::stop())).ok());
    CHECK(normal.addTie(flattenTestTie(StartStop::start())).ok());
    return normal;
}

// A cue rest, three long.
inline CueNoteGroup flattenTestCue()
{
    CueNoteGroup cue;
    cue.setFullNote(flattenTestFullNote(FullNoteGroupChoice::rest(Rest{}), false));
    cue.setDuration(PositiveDivisions::parse("3"));
    return cue;
}

// A grace note with a slash, on unpitched, that is also a cue note when `isCue`.
inline GraceNoteGroup flattenTestGrace(bool isCue)
{
    Grace grace;
    grace.setSlash(YesNo::yes());
    GraceNoteGroup group;
    group.setGrace(std::move(grace));
    const FullNoteGroup fullNote = flattenTestFullNote(FullNoteGroupChoice::unpitched(Unpitched{}), false);
    if (isCue)
    {
        GraceCueNoteGroup inner;
        inner.setFullNote(fullNote);
        group.setGraceNoteChoice(GraceNoteChoice::graceCueNoteGroup(std::move(inner)));
    }
    else
    {
        GraceNormalNoteGroup inner;
        inner.setFullNote(fullNote);
        CHECK(inner.addTie(flattenTestTie(StartStop::start())).ok());
        group.setGraceNoteChoice(GraceNoteChoice::graceNormalNoteGroup(std::move(inner)));
    }
    return group;
}

inline std::string flattenTestToXml(const Note &note)
{
    SerializeOptions options;
    options.write.flags = mx::xml::SaveFlags::raw;
    std::ostringstream text;
    Emitter out{text, options, DiagnosticHandler{}};
    serializeNote(note, out, "note");
    CHECK(out.finish());
    return text.str();
}

inline Document flattenTestParse(const std::string &measureContent)
{
    const std::string xml = "<score-partwise version=\"4.0\"><part-list><score-part id=\"P1\"><part-name>Music"
                            "</part-name></score-part></part-list><part id=\"P1\"><measure number=\"1\">" +
                            measureContent + "</measure></part></score-partwise>";
    auto result = parseString(xml, ParseContext{});
    REQUIRE(result.ok());
    return std::move(result).value();
}

// What every test checks of a normal note made by flattenTestNormal.
inline void flattenTestCheckNormal(NoteChoiceView choice)
{
    REQUIRE(choice.isNormalNoteGroup());
    CHECK(choice.kind() == NoteChoice::Kind::normalNoteGroup);
    const NormalNoteGroupView normal = choice.asNormalNoteGroup();
    CHECK(normal.fullNote().chord());
    REQUIRE(normal.fullNote().choice().isPitch());
    CHECK(Step::d() == normal.fullNote().choice().asPitch().step());
    CHECK_EQUAL(5, normal.fullNote().choice().asPitch().octave().value());
    CHECK(PositiveDivisions::parse("2") == normal.duration());
    REQUIRE(normal.tie().size() == 2);
    CHECK(StartStop::stop() == normal.tie()[0].type());
    CHECK(StartStop::start() == normal.tie()[1].type());
}

TEST(NormalNoteReadsBackThroughViews, Flatten)
{
    Note note;
    note.setChoice(NoteChoice::normalNoteGroup(flattenTestNormal()));
    flattenTestCheckNormal(note.choice());

    // The owning class reads the same through its own view.
    const NoteChoice owning = NoteChoice::normalNoteGroup(flattenTestNormal());
    flattenTestCheckNormal(owning);
}

TEST(CueNoteReadsBackThroughViews, Flatten)
{
    Note note;
    note.setChoice(NoteChoice::cueNoteGroup(flattenTestCue()));
    const NoteChoiceView choice = note.choice();
    REQUIRE(choice.isCueNoteGroup());
    CHECK(!choice.asCueNoteGroup().fullNote().chord());
    CHECK(choice.asCueNoteGroup().fullNote().choice().isRest());
    CHECK(PositiveDivisions::parse("3") == choice.asCueNoteGroup().duration());
}

TEST(GraceNotesReadBackThroughViews, Flatten)
{
    Note normal;
    normal.setChoice(NoteChoice::graceNoteGroup(flattenTestGrace(false)));
    REQUIRE(normal.choice().isGraceNoteGroup());
    const GraceNoteGroupView graceNormal = normal.choice().asGraceNoteGroup();
    REQUIRE(graceNormal.grace().slash().has_value());
    CHECK(YesNo::yes() == *graceNormal.grace().slash());
    REQUIRE(graceNormal.graceNoteChoice().isGraceNormalNoteGroup());
    CHECK(graceNormal.graceNoteChoice().asGraceNormalNoteGroup().fullNote().choice().isUnpitched());
    CHECK_EQUAL(1u, graceNormal.graceNoteChoice().asGraceNormalNoteGroup().tie().size());

    Note cue;
    cue.setChoice(NoteChoice::graceNoteGroup(flattenTestGrace(true)));
    REQUIRE(cue.choice().isGraceNoteGroup());
    const GraceNoteChoiceView graceCue = cue.choice().asGraceNoteGroup().graceNoteChoice();
    REQUIRE(graceCue.isGraceCueNoteGroup());
    CHECK(graceCue.asGraceCueNoteGroup().fullNote().choice().isUnpitched());
    CHECK(graceCue.asGraceNormalNoteGroup().tie().empty());
}

TEST(InactiveAlternativesReadDefaults, Flatten)
{
    Note note;
    note.setChoice(NoteChoice::normalNoteGroup(flattenTestNormal()));
    const NoteChoiceView choice = note.choice();

    // The cue group shares the duration and the pitch with the normal group, and
    // still reads as an empty cue group.
    CHECK(PositiveDivisions{} == choice.asCueNoteGroup().duration());
    CHECK(!choice.asCueNoteGroup().fullNote().chord());
    CHECK(choice.asCueNoteGroup().fullNote().choice().isPitch());
    CHECK(Pitch{} == choice.asCueNoteGroup().fullNote().choice().asPitch());
    CHECK(Grace{} == choice.asGraceNoteGroup().grace());
    CHECK(GraceNoteGroup{} == GraceNoteGroup{choice.asGraceNoteGroup()});

    // An alternative that is not flattened is absent when another one is active.
    CHECK(Rest{} == choice.asNormalNoteGroup().fullNote().choice().asRest());
    CHECK(Unpitched{} == choice.asNormalNoteGroup().fullNote().choice().asUnpitched());
}

TEST(OwningCopyOfAViewRoundTrips, Flatten)
{
    Note note;
    note.setChoice(NoteChoice::graceNoteGroup(flattenTestGrace(false)));

    const NoteChoice copy{note.choice()};
    CHECK(copy == NoteChoice::graceNoteGroup(flattenTestGrace(false)));
    const GraceNoteGroup group{note.choice().asGraceNoteGroup()};
    CHECK(group == flattenTestGrace(false));

    Note other;
    other.setChoice(copy);
    CHECK(other == note);
    CHECK(flattenTestToXml(other) == flattenTestToXml(note));

    // A group that is inside the choice comes out on its own, too.
    Note normal;
    normal.setChoice(NoteChoice::normalNoteGroup(flattenTestNormal()));
    const FullNoteGroup fullNote{normal.choice().asNormalNoteGroup().fullNote()};
    CHECK(fullNote.chord());
    CHECK(fullNote.choice().isPitch());
    CHECK(FullNoteGroupChoice{fullNote.choice()} == FullNoteGroupChoice::pitch(flattenTestPitch(Step::d(), 5)));
}

TEST(NewChoiceLeavesNothingOfTheOldOne, Flatten)
{
    Note fresh;
    fresh.setChoice(NoteChoice::cueNoteGroup(flattenTestCue()));

    // The normal note has ties and a chord, and the grace note a grace element.
    Note fromNormal;
    fromNormal.setChoice(NoteChoice::normalNoteGroup(flattenTestNormal()));
    fromNormal.setChoice(NoteChoice::cueNoteGroup(flattenTestCue()));
    CHECK(fromNormal == fresh);
    CHECK(fromNormal.choice().asNormalNoteGroup().tie().empty());
    CHECK(!fromNormal.choice().asCueNoteGroup().fullNote().chord());

    Note fromGrace;
    fromGrace.setChoice(NoteChoice::graceNoteGroup(flattenTestGrace(false)));
    fromGrace.setChoice(NoteChoice::cueNoteGroup(flattenTestCue()));
    CHECK(fromGrace == fresh);

    // And the other way, from a cue note to a normal note.
    Note toNormal;
    toNormal.setChoice(NoteChoice::cueNoteGroup(flattenTestCue()));
    toNormal.setChoice(NoteChoice::normalNoteGroup(flattenTestNormal()));
    Note normal;
    normal.setChoice(NoteChoice::normalNoteGroup(flattenTestNormal()));
    CHECK(toNormal == normal);
    flattenTestCheckNormal(toNormal.choice());

    // Inside a group: a rest replaces a pitch.
    FullNoteGroup fullNote = flattenTestFullNote(FullNoteGroupChoice::pitch(flattenTestPitch(Step::e(), 4)), true);
    fullNote.setChoice(FullNoteGroupChoice::rest(Rest{}));
    CHECK(fullNote == flattenTestFullNote(FullNoteGroupChoice::rest(Rest{}), true));
}

TEST(ViewsOnParsedAndOpenNotes, Flatten)
{
    const Document document =
        flattenTestParse("<note><chord/><pitch><step>D</step><octave>5</octave></pitch><duration>2</duration>"
                         "<tie type=\"stop\"/><tie type=\"start\"/><voice>2</voice></note>"
                         "<note><grace slash=\"yes\"/><cue/><unpitched/><voice>1</voice></note>"
                         "<note><cue/><rest/><duration>3</duration></note>");
    const auto musicData = document.asScorePartwise().part().front().measure().front().musicData();
    REQUIRE(musicData.size() == 3);

    const Note &parsed = musicData[0].asNote();
    flattenTestCheckNormal(parsed.choice());
    REQUIRE(parsed.editorialVoice().voice().has_value());
    CHECK_EQUAL(std::string{"2"}, std::string{*parsed.editorialVoice().voice()});

    // A copy is open. It reads the same, and it is equal to one built by setters.
    const Note open{parsed};
    flattenTestCheckNormal(open.choice());
    CHECK(open == parsed);
    Note built;
    built.setChoice(NoteChoice::normalNoteGroup(flattenTestNormal()));
    EditorialVoiceGroup voice;
    voice.setVoice(CompactString{"2"});
    built.setEditorialVoice(std::move(voice));
    CHECK(built == parsed);
    CHECK(flattenTestToXml(built) == flattenTestToXml(parsed));

    const NoteChoiceView graceCue = musicData[1].asNote().choice();
    REQUIRE(graceCue.isGraceNoteGroup());
    CHECK(graceCue.asGraceNoteGroup().graceNoteChoice().isGraceCueNoteGroup());
    CHECK(YesNo::yes() == *graceCue.asGraceNoteGroup().grace().slash());

    const NoteChoiceView cue = musicData[2].asNote().choice();
    REQUIRE(cue.isCueNoteGroup());
    CHECK(cue.asCueNoteGroup().fullNote().choice().isRest());
    CHECK(PositiveDivisions::parse("3") == cue.asCueNoteGroup().duration());
    CHECK(!musicData[2].asNote().editorialVoice().voice().has_value());

    // Setting a member of an open note does not disturb the others.
    Note edited{parsed};
    edited.setStaff(PositiveInteger{2});
    flattenTestCheckNormal(edited.choice());
}

TEST(ForwardEditorialVoice, Flatten)
{
    Forward forward;
    CHECK(!forward.editorialVoice().voice().has_value());
    EditorialVoiceGroup voice;
    voice.setVoice(CompactString{"3"});
    voice.setLevel(Level{});
    forward.setDuration(PositiveDivisions::parse("4"));
    forward.setEditorialVoice(voice);
    REQUIRE(forward.editorialVoice().voice().has_value());
    CHECK_EQUAL(std::string{"3"}, std::string{*forward.editorialVoice().voice()});
    CHECK(forward.editorialVoice().level().has_value());
    CHECK(!forward.editorialVoice().footnote().has_value());
    CHECK(EditorialVoiceGroup{forward.editorialVoice()} == voice);
    CHECK(PositiveDivisions::parse("4") == forward.duration());

    const Document document = flattenTestParse("<forward><duration>4</duration><voice>3</voice></forward>");
    const auto musicData = document.asScorePartwise().part().front().measure().front().musicData();
    REQUIRE(musicData.size() == 1);
    const Forward &parsed = musicData[0].asForward();
    REQUIRE(parsed.editorialVoice().voice().has_value());
    CHECK_EQUAL(std::string{"3"}, std::string{*parsed.editorialVoice().voice()});
    CHECK(!parsed.editorialVoice().level().has_value());
}
