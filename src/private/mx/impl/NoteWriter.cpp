// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/NoteWriter.h"
#include "mx/core/Decimal.h"
#include "mx/core/Error.h"
#include "mx/core/Lexical.h"
#include "mx/core/NameToken.h"
#include "mx/core/Token.h"
#include "mx/core/generated/Accidental.h"
#include "mx/core/generated/Beam.h"
#include "mx/core/generated/BeamLevel.h"
#include "mx/core/generated/CueNoteGroup.h"
#include "mx/core/generated/DisplayStepOctaveGroup.h"
#include "mx/core/generated/Divisions.h"
#include "mx/core/generated/EditorialGroup.h"
#include "mx/core/generated/EditorialVoiceGroup.h"
#include "mx/core/generated/Elision.h"
#include "mx/core/generated/ElisionSyllabicGroup.h"
#include "mx/core/generated/Empty.h"
#include "mx/core/generated/EmptyPlacement.h"
#include "mx/core/generated/Extend.h"
#include "mx/core/generated/FullNoteGroup.h"
#include "mx/core/generated/FullNoteGroupChoice.h"
#include "mx/core/generated/Grace.h"
#include "mx/core/generated/GraceCueNoteGroup.h"
#include "mx/core/generated/GraceNormalNoteGroup.h"
#include "mx/core/generated/GraceNoteChoice.h"
#include "mx/core/generated/GraceNoteGroup.h"
#include "mx/core/generated/Instrument.h"
#include "mx/core/generated/Lyric.h"
#include "mx/core/generated/LyricChoice.h"
#include "mx/core/generated/LyricSyllableGroup.h"
#include "mx/core/generated/LyricTextGroup.h"
#include "mx/core/generated/NonNegativeDecimal.h"
#include "mx/core/generated/NonNegativeInteger.h"
#include "mx/core/generated/NormalNoteGroup.h"
#include "mx/core/generated/Note.h"
#include "mx/core/generated/NoteChoice.h"
#include "mx/core/generated/NoteType.h"
#include "mx/core/generated/Notehead.h"
#include "mx/core/generated/Octave.h"
#include "mx/core/generated/Percent.h"
#include "mx/core/generated/Pitch.h"
#include "mx/core/generated/PositiveDivisions.h"
#include "mx/core/generated/PositiveInteger.h"
#include "mx/core/generated/Rest.h"
#include "mx/core/generated/Semitones.h"
#include "mx/core/generated/SmuflAccidentalGlyphName.h"
#include "mx/core/generated/SmuflGlyphName.h"
#include "mx/core/generated/SmuflLyricsGlyphName.h"
#include "mx/core/generated/StartStop.h"
#include "mx/core/generated/StartStopContinue.h"
#include "mx/core/generated/Stem.h"
#include "mx/core/generated/Syllabic.h"
#include "mx/core/generated/Tenths.h"
#include "mx/core/generated/TextElementData.h"
#include "mx/core/generated/Tie.h"
#include "mx/core/generated/TimeModification.h"
#include "mx/core/generated/TimeModificationGroup.h"
#include "mx/core/generated/Unpitched.h"
#include "mx/core/generated/YesNo.h"
#include "mx/impl/EditorialFunctions.h"
#include "mx/impl/IdFunctions.h"
#include "mx/impl/NotationsWriter.h"
#include "mx/impl/PositionFunctions.h"
#include "mx/impl/PrintFunctions.h"
#include "mx/impl/ScoreWriter.h"
#include "mx/impl/WriteRefusal.h"

#include <algorithm>
#include <cmath>

namespace mx
{
namespace impl
{
core::Syllabic convertLyricSyllabicForNoteWriter(api::LyricSyllabic value)
{
    switch (value)
    {
    case api::LyricSyllabic::unspecified:
        break;
    case api::LyricSyllabic::single:
        return core::Syllabic::single();
    case api::LyricSyllabic::begin:
        return core::Syllabic::begin();
    case api::LyricSyllabic::end:
        return core::Syllabic::end();
    case api::LyricSyllabic::middle:
        return core::Syllabic::middle();
    }

    return core::Syllabic::single();
}

// The refusal sites below know where they are: the core error says why the
// note was refused, and the cursor says where in the score the note sits.
// Together they make an error a caller can act on -- the core error alone
// does not say which note was the problem.
WriteRefusal writeRefusalAt(const MeasureCursor &cursor, const core::Error &error)
{
    api::Location location;
    location.xmlPath = error.path;
    location.partIndex = cursor.partIndex;
    location.measureIndex = cursor.measureIndex;
    location.staffIndex = cursor.staffIndex;
    location.voiceIndex = cursor.voiceIndex;
    location.tickTimePosition = cursor.tickTimePosition;
    return WriteRefusal{api::ApiError{api::ResultCode::tooManyElements, location, "NoteWriter: " + error.message}};
}

NoteWriter::NoteWriter(const api::NoteData &inNoteData, const MeasureCursor &inCursor, const ScoreWriter &inScoreWriter,
                       bool isPreviousNoteAChordMember, const std::vector<mx::api::NoteData> &inSiblingNotes,
                       int inNumVoices, const std::string &inVoiceLabel)
    : myNoteData{inNoteData}, myCursor{inCursor}, myScoreWriter{inScoreWriter},
      myPackContext{inScoreWriter.getPackContext()}, myConverter{},
      myIsPreviousNoteAChordMember{isPreviousNoteAChordMember}, mySiblingNotes{inSiblingNotes},
      myNumVoices{inNumVoices}, myVoiceLabel{inVoiceLabel}, myOutNote{}, myOutFullNoteGroup{}, myOutEditorialVoice{},
      myOutTies{}
{
}

core::Note NoteWriter::getNote(bool isStartOfChord) const
{
    myOutNote = core::Note{myPackContext};
    myOutFullNoteGroup = core::FullNoteGroup{myPackContext};
    myOutEditorialVoice = core::EditorialVoiceGroup{myPackContext};
    myOutTies.clear();

    setNoteChoiceAndFullNoteGroup(isStartOfChord);
    setFullNoteTypeChoice();
    assembleNoteChoice();
    setStaffAndVoice();
    setDurationNameAndDots();
    setNotehead();
    setStemDirection();
    setEditorial();
    setInstruments();
    impl::setId(myNoteData.id, myOutNote, myScoreWriter.getDiagnostics(), cursorLocation(myCursor));
    NotationsWriter notationsWriter{myNoteData, myCursor, myScoreWriter};
    impl::setAttributesFromPositionData(myNoteData.positionData, myOutNote);
    if (myNoteData.printData.printObject != api::Bool::unspecified)
    {
        myOutNote.setPrintObject(myConverter.convert(myNoteData.printData.printObject));
    }

    if (myNoteData.printLeger != api::Bool::unspecified)
    {
        myOutNote.setPrintLeger(myConverter.convert(myNoteData.printLeger));
    }

    if (myNoteData.velocityStart.has_value())
    {
        myOutNote.setDynamics(core::NonNegativeDecimal{core::Decimal{*myNoteData.velocityStart}});
    }

    if (myNoteData.velocityStop.has_value())
    {
        myOutNote.setEndDynamics(core::NonNegativeDecimal{core::Decimal{*myNoteData.velocityStop}});
    }

    auto notations = notationsWriter.getNotations();
    if (notations.choice().size() > 0)
    {
        myOutNote.addNotations(std::move(notations));
    }

    if (myNoteData.pitchData.accidental != api::Accidental::none)
    {
        core::Accidental accidental{myPackContext};
        accidental.setValue(myConverter.convert(myNoteData.pitchData.accidental));
        if (myNoteData.pitchData.isAccidentalParenthetical)
        {
            accidental.setParentheses(core::YesNo::yes());
        }
        if (myNoteData.pitchData.isAccidentalCautionary)
        {
            accidental.setCautionary(core::YesNo::yes());
        }
        if (myNoteData.pitchData.isAccidentalEditorial)
        {
            accidental.setEditorial(core::YesNo::yes());
        }
        if (myNoteData.pitchData.isAccidentalBracketed)
        {
            accidental.setBracket(core::YesNo::yes());
        }
        // An empty glyph name names no glyph, so it is treated the same as no smufl at all.
        if (myNoteData.accidentalSmufl.has_value() && !myNoteData.accidentalSmufl->empty())
        {
            // The strict parse: the lenient one would repair a wrong name into some other glyph.
            core::SmuflAccidentalGlyphName glyph;
            if (core::SmuflAccidentalGlyphName::tryParse(*myNoteData.accidentalSmufl, glyph))
            {
                accidental.setSmufl(std::move(glyph));
            }
            else
            {
                myScoreWriter.getDiagnostics().report(api::Severity::error, api::DiagnosticCode::droppedData,
                                                      cursorLocation(myCursor),
                                                      "accidental smufl \"" + *myNoteData.accidentalSmufl +
                                                          "\" is not a SMuFL accidental glyph name and is not written");
            }
        }
        myOutNote.setAccidental(std::move(accidental));
    }

    auto beamIndex = 0;
    for (const auto &beam : myNoteData.beams)
    {
        core::Beam mxBeam{myPackContext};
        mxBeam.setNumber(core::BeamLevel{beamIndex + 1});
        if (beam.value == api::Beam::unspecified)
        {
            myScoreWriter.getDiagnostics().report(api::Severity::warning, api::DiagnosticCode::missingValueDefaulted,
                                                  cursorLocation(myCursor), "beam type is unspecified; using begin");
        }
        mxBeam.setValue(myConverter.convert(beam.value));
        impl::setId(beam.id, mxBeam, myScoreWriter.getDiagnostics(), cursorLocation(myCursor));
        const auto added = myOutNote.addBeam(std::move(mxBeam));
        if (!added)
        {
            // Refuse, don't drop: the core caps
            // beams at 8; silently discarding the ninth would lose data.
            throw writeRefusalAt(myCursor, added.error());
        }
        ++beamIndex;
    }

    // 1/1 is NoteReader's "no time modification" sentinel -- writing it back would fabricate
    // a <time-modification> on every plain note, so it is skipped here.
    if (myNoteData.durationData.timeModificationNormalNotes > 0 &&
        myNoteData.durationData.timeModificationActualNotes > 0 &&
        (myNoteData.durationData.timeModificationNormalNotes > 1 ||
         myNoteData.durationData.timeModificationActualNotes > 1))
    {
        core::TimeModification timeMod{myPackContext};
        timeMod.setActualNotes(core::NonNegativeInteger{myNoteData.durationData.timeModificationActualNotes});
        timeMod.setNormalNotes(core::NonNegativeInteger{myNoteData.durationData.timeModificationNormalNotes});

        // <normal-type> is the author's statement, taken straight from DurationData. When it
        // is unspecified it is omitted, and MusicXML reads the absence as the note's own
        // <type> (#428).
        if (myNoteData.durationData.timeModificationNormalType != api::DurationName::unspecified)
        {
            core::TimeModificationGroup group{myPackContext};
            group.setNormalType(myConverter.convert(myNoteData.durationData.timeModificationNormalType));

            std::vector<core::Empty> normalDots;
            for (int i = 0; i < myNoteData.durationData.timeModificationNormalTypeDots; ++i)
            {
                normalDots.emplace_back();
            }
            group.setNormalDot(std::move(normalDots));
            timeMod.setGroup(std::move(group));
        }

        myOutNote.setTimeModification(std::move(timeMod));
    }

    setLyrics();

    // Every call starts with a new myOutNote, so the finished one can be moved out.
    return std::move(myOutNote);
}

// Records the sound-level <tie> (for the note choice). The matching <tied> notations are written
// by NotationsWriter, which puts all of the note's ties in score order.
void NoteWriter::addTie(bool isStart) const
{
    // <tie> lives inside the note choice, and the schema gives it a slot in only
    // two of the four note flavors: normal and grace-normal. Cue and grace-cue
    // notes are silent, so a sound-level tie is meaningless on them.
    if (!myNoteData.isCue)
    {
        core::Tie tie{myPackContext};
        tie.setType(isStart ? core::StartStop::start() : core::StartStop::stop());
        myOutTies.push_back(std::move(tie));
    }
}

void NoteWriter::setNoteChoiceAndFullNoteGroup(bool isStartOfChord) const
{
    myOutFullNoteGroup.setChord(myCursor.isChordActive && myIsPreviousNoteAChordMember && !isStartOfChord);

    // An incoming partial tie sounds like the stop of an ordinary tie, and an outgoing one like
    // the start, so each sound is written once even when both kinds are set.
    if (myNoteData.isTieStop || myNoteData.incomingPartialTie.has_value())
    {
        addTie(false);
    }

    if (myNoteData.isTieStart || myNoteData.outgoingPartialTie.has_value())
    {
        addTie(true);
    }
}

// Installs the assembled full-note group, duration, and ties into the note's
// choice. (The old writer mutated co-allocated members through shared
// pointers; under value semantics the alternative is built and installed.)
// This is the last use of myOutFullNoteGroup for this note, so it is moved.
void NoteWriter::assembleNoteChoice() const
{
    const auto duration =
        core::PositiveDivisions{core::Decimal{static_cast<double>(myNoteData.durationData.durationTimeTicks)}};
    if (!myNoteData.isGrace)
    {
        reportAdjusted(myScoreWriter.getDiagnostics(), cursorLocation(myCursor), "note duration",
                       static_cast<double>(myNoteData.durationData.durationTimeTicks), duration.value().value());
    }

    if (myNoteData.isGrace)
    {
        // Grace notes have no wire <duration>; durationTimeTicks is ignored.
        core::GraceNoteGroup choiceObj{myPackContext};
        choiceObj.setGrace(makeGrace());
        if (myNoteData.isCue)
        {
            // <grace/> + <cue/>: the grace-cue group has no <tie> slot, so
            // myOutTies is empty here; the tie survives as a <tied> notation.
            core::GraceCueNoteGroup inner{myPackContext};
            inner.setFullNote(std::move(myOutFullNoteGroup));
            choiceObj.setGraceNoteChoice(core::GraceNoteChoice::graceCueNoteGroup(std::move(inner)));
        }
        else
        {
            core::GraceNormalNoteGroup inner{myPackContext};
            inner.setFullNote(std::move(myOutFullNoteGroup));
            for (const auto &tie : myOutTies)
            {
                const auto added = inner.addTie(tie);
                if (!added)
                {
                    throw writeRefusalAt(myCursor, added.error());
                }
            }
            choiceObj.setGraceNoteChoice(core::GraceNoteChoice::graceNormalNoteGroup(std::move(inner)));
        }
        myOutNote.setChoice(core::NoteChoice::graceNoteGroup(std::move(choiceObj)));
    }
    else if (myNoteData.isCue)
    {
        core::CueNoteGroup choiceObj{myPackContext};
        choiceObj.setFullNote(std::move(myOutFullNoteGroup));
        choiceObj.setDuration(duration);
        myOutNote.setChoice(core::NoteChoice::cueNoteGroup(std::move(choiceObj)));
    }
    else
    {
        core::NormalNoteGroup choiceObj{myPackContext};
        choiceObj.setFullNote(std::move(myOutFullNoteGroup));
        choiceObj.setDuration(duration);
        for (const auto &tie : myOutTies)
        {
            const auto added = choiceObj.addTie(tie);
            if (!added)
            {
                throw writeRefusalAt(myCursor, added.error());
            }
        }
        myOutNote.setChoice(core::NoteChoice::normalNoteGroup(std::move(choiceObj)));
    }
}

core::Grace NoteWriter::makeGrace() const
{
    core::Grace grace{myPackContext};
    if (myNoteData.graceSlash != api::Bool::unspecified)
    {
        grace.setSlash(myConverter.convert(myNoteData.graceSlash));
    }

    grace.setStealTimePrevious(stealTimePercent(myNoteData.graceStealTimePrevious, "grace steal-time-previous"));
    grace.setStealTimeFollowing(stealTimePercent(myNoteData.graceStealTimeFollowing, "grace steal-time-following"));

    // <divisions> is written as ScoreData::ticksPerQuarter, so ticks are written unchanged. The
    // schema's divisions type has no lower bound, so a negative value is written as it is.
    if (myNoteData.graceMakeTimeTicks.has_value())
    {
        grace.setMakeTime(core::Divisions{core::Decimal{static_cast<double>(*myNoteData.graceMakeTimeTicks)}});
    }

    return grace;
}

std::optional<core::Percent> NoteWriter::stealTimePercent(const std::optional<double> &stealTime,
                                                          const std::string &name) const
{
    if (!stealTime.has_value())
    {
        return std::nullopt;
    }

    const auto &diagnostics = myScoreWriter.getDiagnostics();
    if (std::isnan(*stealTime))
    {
        diagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, cursorLocation(myCursor),
                           "a " + name + " that is not a number is not written");
        return std::nullopt;
    }

    const core::Percent percent{core::Decimal{*stealTime}};
    reportAdjusted(diagnostics, cursorLocation(myCursor), name, *stealTime, percent.value().value());
    return percent;
}

core::Octave NoteWriter::writtenOctave() const
{
    const auto &diagnostics = myScoreWriter.getDiagnostics();
    if (myNoteData.pitchData.step == api::Step::unspecified)
    {
        diagnostics.report(api::Severity::warning, api::DiagnosticCode::missingValueDefaulted, cursorLocation(myCursor),
                           "note step is unspecified; using C");
    }
    const core::Octave octave{myNoteData.pitchData.octave};
    reportAdjusted(diagnostics, cursorLocation(myCursor), "note octave", myNoteData.pitchData.octave, octave.value());
    return octave;
}

void NoteWriter::setFullNoteTypeChoice() const
{
    if (myNoteData.isRest)
    {
        core::Rest rest{myPackContext};
        if (myNoteData.isDisplayStepOctaveSpecified)
        {
            core::DisplayStepOctaveGroup pitch{myPackContext};
            pitch.setDisplayStep(myConverter.convert(myNoteData.pitchData.step));
            pitch.setDisplayOctave(writtenOctave());
            rest.setDisplayStepOctave(std::move(pitch));
        }

        if (api::isSpecified(myNoteData.isMeasureRest))
        {
            rest.setMeasure(myConverter.convert(myNoteData.isMeasureRest));
        }

        myOutFullNoteGroup.setChoice(core::FullNoteGroupChoice::rest(std::move(rest)));
    }
    else if (myNoteData.isUnpitched)
    {
        core::Unpitched unpitched{myPackContext};
        if (myNoteData.isDisplayStepOctaveSpecified)
        {
            core::DisplayStepOctaveGroup pitch{myPackContext};
            pitch.setDisplayStep(myConverter.convert(myNoteData.pitchData.step));
            pitch.setDisplayOctave(writtenOctave());
            unpitched.setDisplayStepOctave(std::move(pitch));
        }

        myOutFullNoteGroup.setChoice(core::FullNoteGroupChoice::unpitched(std::move(unpitched)));
    }
    else
    {
        core::Pitch pitch{myPackContext};
        pitch.setStep(myConverter.convert(myNoteData.pitchData.step));
        if (myNoteData.pitchData.alter != 0 || myNoteData.pitchData.cents != 0.0)
        {
            const auto alter = Converter::convertToAlter(myNoteData.pitchData.alter, myNoteData.pitchData.cents);
            pitch.setAlter(core::Semitones{core::Decimal{alter}});
        }
        pitch.setOctave(writtenOctave());
        myOutFullNoteGroup.setChoice(core::FullNoteGroupChoice::pitch(std::move(pitch)));
    }
}

void NoteWriter::setStaffAndVoice() const
{
    const bool isCrossStaff = myNoteData.crossStaffIndex.has_value() && *myNoteData.crossStaffIndex >= 0;

    if (isCrossStaff)
    {
        // cross-staff note: the containing staff governs voice membership and stream
        // position, but the displayed staff comes from the override (NoteData.h)
        myOutNote.setStaff(core::PositiveInteger{*myNoteData.crossStaffIndex + 1});
    }
    else if (myCursor.staffIndex >= 0)
    {
        // Auto rule: <staff> is structurally required on a multi-staff part and implied (1) on a
        // single-staff part. writeStaffNumber forces the decision either way (round-trip
        // fidelity), except that no cannot suppress <staff> off the first staff - MusicXML would
        // read the omission as staff 1.
        bool includeStaff = myCursor.getNumStaves() > 1;
        if (myNoteData.writeStaffNumber == api::Bool::yes)
        {
            includeStaff = true;
        }
        else if (myNoteData.writeStaffNumber == api::Bool::no && myCursor.staffIndex == 0)
        {
            includeStaff = false;
        }
        if (includeStaff)
        {
            myOutNote.setStaff(core::PositiveInteger{myCursor.staffIndex + 1});
        }
    }

    // VoiceData::label decides what goes in the <voice> element, replacing the voice's number
    // when the number cannot express its name. Which notes get the element is otherwise
    // unchanged, so a source that left <voice> off a chord member still does. The exception is a
    // voice where no note carried a number: there the label is the only thing asking for the
    // element, so it is what puts one there.
    const bool hasVoiceLabel = !myVoiceLabel.empty();
    const bool sourceHadVoice = myNoteData.userRequestedVoiceNumber != api::VALUE_UNSPECIFIED;
    const bool isNonDefaultVoice = myCursor.voiceIndex > 0;
    const bool isMultiVoiceStaff = myNumVoices > 1;
    const bool isVoiceNumbered = std::any_of(mySiblingNotes.cbegin(), mySiblingNotes.cend(), [](const auto &note) {
        return note.userRequestedVoiceNumber != api::VALUE_UNSPECIFIED;
    });
    const bool labelAsksForVoice = hasVoiceLabel && !isVoiceNumbered;

    if (myCursor.voiceIndex >= 0 && (sourceHadVoice || isNonDefaultVoice || isMultiVoiceStaff || labelAsksForVoice))
    {
        myOutEditorialVoice.setVoice(hasVoiceLabel ? myVoiceLabel : std::to_string(myCursor.voiceIndex + 1));
    }
}

void NoteWriter::setDurationNameAndDots() const
{
    const bool isMeasureRest = myNoteData.isRest && myNoteData.isMeasureRest == api::Bool::yes;
    if (myNoteData.durationData.isDurationNameSpecified && !isMeasureRest)
    {
        if (myNoteData.durationData.durationName == api::DurationName::unspecified)
        {
            myScoreWriter.getDiagnostics().report(api::Severity::warning, api::DiagnosticCode::missingValueDefaulted,
                                                  cursorLocation(myCursor), "note type is unspecified; using maxima");
        }
        core::NoteType noteType{myPackContext};
        noteType.setValue(myConverter.convert(myNoteData.durationData.durationName));
        myOutNote.setType(std::move(noteType));
    }

    for (int d = 0; d < static_cast<int>(myNoteData.durationData.durationDots); ++d)
    {
        myOutNote.addDot(core::EmptyPlacement{myPackContext});
    }
}

void NoteWriter::setNotehead() const
{
    const bool isFilledSpecified = myNoteData.noteheadFilled != api::Bool::unspecified;
    // An empty glyph name names no glyph, so it is treated the same as no smufl at all.
    const bool isSmuflSpecified = myNoteData.noteheadSmufl.has_value() && !myNoteData.noteheadSmufl->empty();

    const bool isParenthesesSpecified = myNoteData.noteheadParentheses != api::Bool::unspecified;
    const bool isColorSpecified = myNoteData.noteheadColor.has_value();

    // <notehead> stays out of the file for a plain notehead, but filled, smufl, parentheses or
    // color still needs the element even when the value itself is 'normal'.
    if (myNoteData.notehead == api::Notehead::normal && !isFilledSpecified && !isSmuflSpecified &&
        !isParenthesesSpecified && !isColorSpecified)
    {
        return;
    }

    core::Notehead notehead{myPackContext};
    notehead.setValue(myConverter.convert(myNoteData.notehead));

    if (isFilledSpecified)
    {
        notehead.setFilled(myConverter.convert(myNoteData.noteheadFilled));
    }

    if (isSmuflSpecified)
    {
        notehead.setSmufl(core::SmuflGlyphName{*myNoteData.noteheadSmufl});
    }

    if (isParenthesesSpecified)
    {
        notehead.setParentheses(myConverter.convert(myNoteData.noteheadParentheses));
    }

    if (isColorSpecified)
    {
        setAttributesFromColorData(*myNoteData.noteheadColor, notehead);
    }

    myOutNote.setNotehead(std::move(notehead));
}

void NoteWriter::setStemDirection() const
{
    if (myNoteData.stem == api::Stem::unspecified)
    {
        return;
    }

    core::Stem stem{myPackContext};
    stem.setValue(myConverter.convert(myNoteData.stem));
    impl::setAttributesFromPositionData(myNoteData.stemPositionData, stem);
    myOutNote.setStem(std::move(stem));
}

void NoteWriter::setLyrics() const
{
    for (const auto &lyricData : myNoteData.lyrics)
    {
        core::Lyric lyric{myPackContext};
        if (!lyricData.verseNumber.empty())
        {
            core::ValueParseOutcome outcome = core::ValueParseOutcome::valid;
            auto number = core::NameToken::parse(lyricData.verseNumber, outcome);
            if (outcome != core::ValueParseOutcome::valid)
            {
                myScoreWriter.getDiagnostics().report(
                    api::Severity::warning, api::DiagnosticCode::invalidValue, cursorLocation(myCursor),
                    "lyric number \"" + lyricData.verseNumber + "\" is not a valid name token; using \"" +
                        number.toString() + "\"");
            }
            lyric.setNumber(std::move(number));
        }

        if (!lyricData.verseName.empty())
        {
            lyric.setName(lyricData.verseName);
        }

        impl::setAttributesFromPositionData(lyricData.positionData, lyric);
        impl::setId(lyricData.id, lyric, myScoreWriter.getDiagnostics(), cursorLocation(myCursor));
        auto lyricEditorial = lyric.editorial();
        impl::setEditorial(lyricData.level, lyricData.footnote, lyricEditorial);
        lyric.setEditorial(std::move(lyricEditorial));
        if (lyricData.positionData.horizontalAlignment != api::HorizontalAlignment::unspecified)
        {
            lyric.setJustify(myConverter.convert(lyricData.positionData.horizontalAlignment));
        }

        if (lyricData.printData.printObject != api::Bool::unspecified)
        {
            lyric.setPrintObject(myConverter.convert(lyricData.printData.printObject));
        }
        if (lyricData.printData.isColorSpecified)
        {
            setAttributesFromColorData(lyricData.printData.color, lyric);
        }

        if (lyricData.text.empty() && lyricData.hasExtend)
        {
            core::Extend extend{myPackContext};
            switch (lyricData.extendType)
            {
            case api::LyricExtendType::unspecified:
                break;
            case api::LyricExtendType::start:
                extend.setType(core::StartStopContinue::start());
                break;
            case api::LyricExtendType::continue_:
                extend.setType(core::StartStopContinue::continue_());
                break;
            case api::LyricExtendType::stop:
                extend.setType(core::StartStopContinue::stop());
                break;
            }
            lyric.setChoice(core::LyricChoice::extend(std::move(extend)));
        }
        else
        {
            core::TextElementData text{myPackContext};
            text.setValue(lyricData.text);
            setAttributesFromFontData(lyricData.printData.fontData, text);

            core::LyricTextGroup textGroup{myPackContext};
            if (lyricData.syllabic != api::LyricSyllabic::unspecified)
            {
                textGroup.setSyllabic(convertLyricSyllabicForNoteWriter(lyricData.syllabic));
            }
            textGroup.setText(std::move(text));
            for (const auto &segment : lyricData.continuations)
            {
                core::Elision elision{myPackContext};
                if (segment.elisionText.has_value())
                {
                    elision.setValue(*segment.elisionText);
                }
                if (segment.elisionSmufl.has_value())
                {
                    elision.setSmufl(core::SmuflLyricsGlyphName::parse(*segment.elisionSmufl));
                }

                core::ElisionSyllabicGroup elisionSyllabicGroup{myPackContext};
                elisionSyllabicGroup.setElision(std::move(elision));
                if (segment.syllabic != api::LyricSyllabic::unspecified)
                {
                    elisionSyllabicGroup.setSyllabic(convertLyricSyllabicForNoteWriter(segment.syllabic));
                }

                core::TextElementData segmentText{myPackContext};
                segmentText.setValue(segment.text);
                setAttributesFromFontData(lyricData.printData.fontData, segmentText);

                core::LyricSyllableGroup syllableGroup{myPackContext};
                syllableGroup.setElisionSyllabicGroup(std::move(elisionSyllabicGroup));
                syllableGroup.setText(std::move(segmentText));
                textGroup.addLyricSyllableGroup(std::move(syllableGroup));
            }
            if (lyricData.hasExtend)
            {
                core::Extend extend{myPackContext};
                switch (lyricData.extendType)
                {
                case api::LyricExtendType::unspecified:
                    break;
                case api::LyricExtendType::start:
                    extend.setType(core::StartStopContinue::start());
                    break;
                case api::LyricExtendType::continue_:
                    extend.setType(core::StartStopContinue::continue_());
                    break;
                case api::LyricExtendType::stop:
                    extend.setType(core::StartStopContinue::stop());
                    break;
                }
                textGroup.setExtend(std::move(extend));
            }

            lyric.setChoice(core::LyricChoice::lyricTextGroup(std::move(textGroup)));
        }

        myOutNote.addLyric(std::move(lyric));
    }
}

void NoteWriter::setInstruments() const
{
    const auto &partIds = myCursor.partInstrumentIds;
    for (const auto &id : myNoteData.instruments)
    {
        if (id.empty() || std::find(partIds.cbegin(), partIds.cend(), id) == partIds.cend())
        {
            myScoreWriter.getDiagnostics().report(
                api::Severity::error, api::DiagnosticCode::droppedData, cursorLocation(myCursor),
                "note instrument \"" + id + "\" is not one of the part's instruments; it is not written");
            continue;
        }

        // The part's instruments are written with the same id, so the reference resolves.
        core::ValueParseOutcome outcome = core::ValueParseOutcome::valid;
        core::Instrument instrument{myPackContext};
        instrument.setID(core::Token::parse(id, outcome));
        myOutNote.addInstrument(std::move(instrument));
    }
}

void NoteWriter::setEditorial() const
{
    impl::setEditorial(myNoteData.level, myNoteData.footnote, myOutEditorialVoice);
    myOutNote.setEditorialVoice(std::move(myOutEditorialVoice));
}
} // namespace impl
} // namespace mx
