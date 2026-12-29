// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/LyricData.h"
#include "mx/core/generated/AccidentalValue.h"
#include "mx/core/generated/Beam.h"
#include "mx/core/generated/FullNoteGroup.h"
#include "mx/core/generated/Note.h"
#include "mx/core/generated/NoteChoice.h"
#include "mx/core/generated/NoteTypeValue.h"
#include "mx/core/generated/NoteheadValue.h"
#include "mx/core/generated/StemValue.h"
#include "mx/core/generated/Step.h"
#include "mx/core/generated/Tie.h"
#include "mx/core/generated/YesNo.h"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace mx
{
namespace impl
{

class NoteReader
{
  public:
    NoteReader(const core::Note &mxNote);
    ~NoteReader() = default;
    NoteReader(const NoteReader &) = delete;
    NoteReader(NoteReader &&) = delete;
    NoteReader &operator=(const NoteReader &) = delete;
    NoteReader &operator=(NoteReader &&) = delete;

    inline const core::Note &getMxNote() const
    {
        return myNote;
    }

    inline core::NoteChoiceView getMxNoteChoice() const
    {
        return myNoteChoice;
    }

    inline core::FullNoteGroupView getMxFullNoteGroup() const
    {
        return myFullNoteGroup;
    }

    inline bool getIsNormal() const
    {
        return myIsNormal;
    }

    inline bool getIsGrace() const
    {
        return myIsGrace;
    }

    inline bool getIsCue() const
    {
        return myIsCue;
    }

    inline bool getIsRest() const
    {
        return myIsRest;
    }

    // careful - this only means that the MusicXML <note> has a <chord> tag
    // in fact a note is part of a chord if the subsequent note has a <chord> tag
    inline bool getIsChord() const
    {
        return myIsChord;
    }

    // the measure attribute of the <rest>, which is empty when the attribute is absent
    inline const std::optional<core::YesNo> &getMeasureRest() const
    {
        return myMeasureRest;
    }

    inline bool getIsUnpitched() const
    {
        return myIsUnpitched;
    }

    inline bool getIsPitch() const
    {
        return myIsPitch;
    }

    inline bool getIsDisplayStepOctaveSpecified() const
    {
        return myIsDisplayStepOctaveSpecified;
    }

    inline double getDurationValue() const
    {
        return myDurationValue;
    }

    inline core::Step getStep() const
    {
        return myStep;
    }

    inline int getAlter() const
    {
        return myAlter;
    }

    inline double getCents() const
    {
        return myCents;
    }

    inline int getOctave() const
    {
        return myOctave;
    }

    inline int getStaffNumber() const
    {
        return myStaffNumber;
    }

    inline bool getIsStaffSpecified() const
    {
        return myIsStaffSpecified;
    }

    inline int getVoiceNumber() const
    {
        return myVoiceNumber;
    }

    // The text of the note's <voice> element, empty when it had none. A voice name does not have
    // to be a number, so getVoiceNumber above cannot stand in for it.
    inline const std::string &getVoiceLabel() const
    {
        return myVoiceLabel;
    }

    inline core::NoteheadValue getNoteheadValue() const
    {
        return myNoteheadValue;
    }

    inline const std::optional<core::YesNo> &getNoteheadFilled() const
    {
        return myNoteheadFilled;
    }

    inline const std::optional<std::string> &getNoteheadSmufl() const
    {
        return myNoteheadSmufl;
    }

    inline const std::optional<core::YesNo> &getNoteheadParentheses() const
    {
        return myNoteheadParentheses;
    }

    inline const std::optional<api::ColorData> &getNoteheadColor() const
    {
        return myNoteheadColor;
    }

    inline core::NoteTypeValue getDurationType() const
    {
        return myDurationType;
    }

    inline bool getIsDurationTypeSpecified() const
    {
        return myIsDurationTypeSpecified;
    }

    inline int getNumDots() const
    {
        return myNumDots;
    }

    inline const std::vector<core::Beam> &getBeams() const
    {
        return myBeams;
    }

    inline int getTimeModificationActualNotes() const
    {
        return myTimeModificationActualNotes;
    }

    inline int getTimeModificationNormalNotes() const
    {
        return myTimeModificationNormalNotes;
    }

    inline core::NoteTypeValue getTimeModificationNormalType() const
    {
        return myTimeModificationNormalType;
    }

    inline int getTimeModificationNormalTypeDots() const
    {
        return myTimeModificationNormalTypeDots;
    }

    // True when the <time-modification> carried a <normal-type> element. When false, the
    // normal type getters return a default derived from the note's own type.
    inline bool getIsTimeModificationNormalTypeSpecified() const
    {
        return myIsTimeModificationNormalTypeSpecified;
    }

    inline bool getHasAccidental() const
    {
        return myHasAccidental;
    }

    inline core::AccidentalValue getAccidental() const
    {
        return myAccidental;
    }

    inline bool getIsAccidentalParenthetical() const
    {
        return myIsAccidentalParenthetical;
    }

    inline bool getIsAccidentalCautionary() const
    {
        return myIsAccidentalCautionary;
    }

    inline bool getIsAccidentalEditorial() const
    {
        return myIsAccidentalEditorial;
    }

    inline bool getIsAccidentalBracketed() const
    {
        return myIsAccidentalBracketed;
    }

    inline const std::optional<std::string> &getAccidentalSmufl() const
    {
        return myAccidentalSmufl;
    }

    inline bool getIsStemSpecified() const
    {
        return myIsStemSpecified;
    }

    inline core::StemValue getStem() const
    {
        return myStem;
    }

    inline bool getIsGraceSlashSpecified() const
    {
        return myIsGraceSlashSpecified;
    }

    inline core::YesNo getGraceSlash() const
    {
        return myGraceSlash;
    }

    inline std::optional<double> getGraceStealTimePrevious() const
    {
        return myGraceStealTimePrevious;
    }

    inline std::optional<double> getGraceStealTimeFollowing() const
    {
        return myGraceStealTimeFollowing;
    }

    // The make-time attribute in the measure's own divisions, not yet scaled to the score's ticks.
    inline std::optional<double> getGraceMakeTime() const
    {
        return myGraceMakeTime;
    }

    bool getIsTieStart() const
    {
        return myIsTieStart;
    }

    bool getIsTieStop() const
    {
        return myIsTieStop;
    }

    inline const std::vector<api::LyricData> &getLyrics() const
    {
        return myLyrics;
    }

  private:
    const core::Note &myNote;
    // Views of the note's own block, so they are held by value.
    const core::NoteChoiceView myNoteChoice;
    const core::FullNoteGroupView myFullNoteGroup;
    bool myIsNormal;
    bool myIsGrace;
    bool myIsCue;
    bool myIsRest;
    bool myIsChord;
    std::optional<core::YesNo> myMeasureRest;
    bool myIsUnpitched;
    bool myIsPitch;
    bool myIsDisplayStepOctaveSpecified;
    double myDurationValue;
    core::Step myStep;
    int myAlter;
    double myCents;
    int myOctave;
    int myStaffNumber;
    bool myIsStaffSpecified;
    int myVoiceNumber;
    std::string myVoiceLabel;
    core::NoteheadValue myNoteheadValue;
    std::optional<core::YesNo> myNoteheadFilled;
    std::optional<std::string> myNoteheadSmufl;
    std::optional<core::YesNo> myNoteheadParentheses;
    std::optional<api::ColorData> myNoteheadColor;
    core::NoteTypeValue myDurationType;
    bool myIsDurationTypeSpecified;
    int myNumDots;
    std::vector<core::Beam> myBeams;
    int myTimeModificationActualNotes;
    int myTimeModificationNormalNotes;
    core::NoteTypeValue myTimeModificationNormalType;
    int myTimeModificationNormalTypeDots;
    bool myIsTimeModificationNormalTypeSpecified;
    bool myHasAccidental;
    core::AccidentalValue myAccidental;
    bool myIsAccidentalParenthetical;
    bool myIsAccidentalCautionary;
    bool myIsAccidentalEditorial;
    bool myIsAccidentalBracketed;
    std::optional<std::string> myAccidentalSmufl;
    bool myIsStemSpecified;
    core::StemValue myStem;
    bool myIsGraceSlashSpecified;
    core::YesNo myGraceSlash;
    std::optional<double> myGraceStealTimePrevious;
    std::optional<double> myGraceStealTimeFollowing;
    std::optional<double> myGraceMakeTime;
    bool myIsTieStart;
    bool myIsTieStop;
    bool myHasLyric;
    std::vector<api::LyricData> myLyrics;

  private:
    core::FullNoteGroupView findFullNoteGroup(core::NoteChoiceView noteChoice) const;
    void setNormalGraceCueItems();
    void setRestPitchUnpitchedItems();
    void setChord();
    void setStaffNumber();
    void setVoiceNumber();
    void setNoteheadItems();
    void setDurationType();
    void setNumDots();
    void setBeams();
    void setTimeModification();
    void setAccidental();
    void setStem();
    void setTie(std::span<const core::Tie> tieSet);
    void setTieFromNotations();
    void setLyric();
};
} // namespace impl
} // namespace mx
