// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/NoteData.h"
#include "mx/core/generated/EditorialVoiceGroup.h"
#include "mx/core/generated/FullNoteGroup.h"
#include "mx/core/generated/Grace.h"
#include "mx/core/generated/Notations.h"
#include "mx/core/generated/NotationsChoice.h"
#include "mx/core/generated/Note.h"
#include "mx/core/generated/Octave.h"
#include "mx/core/generated/Percent.h"
#include "mx/core/generated/Tie.h"
#include "mx/impl/Converter.h"
#include "mx/impl/MeasureCursor.h"

#include <optional>
#include <string>
#include <vector>

namespace mx
{
namespace core
{
class PackContext;
} // namespace core

namespace impl
{
class ScoreWriter;

class NoteWriter
{
  public:
    NoteWriter(const api::NoteData &inNoteData, const MeasureCursor &inCursor, const ScoreWriter &inScoreWriter,
               bool isPreviousNoteAChordMember, const std::vector<mx::api::NoteData> &inSiblingNotes, int inNumVoices,
               const std::string &inVoiceLabel);

    core::Note getNote(bool isStartOfChord) const;

  private:
    const api::NoteData &myNoteData;
    const impl::MeasureCursor &myCursor;
    const impl::ScoreWriter &myScoreWriter;
    core::PackContext &myPackContext;
    const Converter myConverter;
    const bool myIsPreviousNoteAChordMember;
    const std::vector<mx::api::NoteData> &mySiblingNotes;
    const int myNumVoices;
    const std::string &myVoiceLabel;
    mutable core::Note myOutNote;
    mutable core::FullNoteGroup myOutFullNoteGroup;
    // The note's voice, level and footnote. It is built here and moved into the note once, because
    // the note keeps these in its own block, and changing them there takes a copy.
    mutable core::EditorialVoiceGroup myOutEditorialVoice;
    mutable std::vector<core::Tie> myOutTies;

  private:
    void addTie(bool isStart) const;
    void setNoteChoiceAndFullNoteGroup(bool isStartOfChord) const;
    void assembleNoteChoice() const;
    // The <grace> element of a grace note.
    core::Grace makeGrace() const;
    // A steal time clamped into 0 to 100, reporting a clamp; empty, and reported, when it is not a
    // number.
    std::optional<core::Percent> stealTimePercent(const std::optional<double> &stealTime,
                                                  const std::string &name) const;
    // The note's octave, reporting a clamp and an unspecified step, which the caller writes as C.
    core::Octave writtenOctave() const;
    void setFullNoteTypeChoice() const;
    // Sets the note's <staff>, and the <voice> of myOutEditorialVoice, which setEditorial moves
    // into the note.
    void setStaffAndVoice() const;
    void setDurationNameAndDots() const;
    void setNotehead() const;
    void setStemDirection() const;
    void setLyrics() const;
    // Writes an <instrument> for each of the note's instruments that is one of the part's, and
    // reports each one that is not.
    void setInstruments() const;
    // Adds the note's level and footnote to the <voice> that setStaffAndVoice wrote, and moves the
    // group into the note.
    void setEditorial() const;
};
} // namespace impl
} // namespace mx
