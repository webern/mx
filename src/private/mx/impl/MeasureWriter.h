// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/BarlineData.h"
#include "mx/api/MeasureData.h"
#include "mx/core/generated/PartwiseMeasure.h"
#include "mx/impl/Converter.h"
#include "mx/impl/MeasureCursor.h"
#include "mx/impl/MeasureStyleFunctions.h"
#include "mx/impl/PropertiesWriter.h"
#include "mx/impl/StaffAttributesFunctions.h"
#include "mx/impl/VoicePass.h"

#include <functional>
#include <list>
#include <optional>
#include <sstream>

namespace mx
{
namespace impl
{
class ScoreWriter;

class MeasureWriter
{
  public:
    // inPreviousMeasureData is the measure before this one in the part, or nullptr for the first.
    MeasureWriter(const api::MeasureData &inMeasureData, const api::MeasureData *inPreviousMeasureData,
                  const MeasureCursor &inCursor, const ScoreWriter &inScoreWriter);
    core::PartwiseMeasure getPartwiseMeasure();

  public:
    class HistoryRecord
    {
      public:
        std::string reason;
        int amount;
        int timeBefore;
        int timeAfter;
        MeasureCursor cursorBefore;
        MeasureCursor cursorAfter;
    };

    struct History
    {
        History(const MeasureCursor &inCursor) : history{}, myCursor{inCursor}
        {
            HistoryRecord record;
            record.reason = "initialize history";
            record.amount = 0;
            record.timeBefore = myCursor.tickTimePosition;
            record.cursorBefore = myCursor;
            record.cursorAfter = myCursor;
            record.timeAfter = myCursor.tickTimePosition;
            historyPush(record);
        }

        std::vector<HistoryRecord> history;
        void advanceTickTimePosition(int amount, std::string reason);

        const MeasureCursor &getCursor() const
        {
            return myCursor;
        }

        void historyPush(const HistoryRecord &record)
        {
            history.push_back(record);
            // std::cout << "before: " << record.timeBefore << ", " << "after: " << record.timeAfter << ", reason: " <<
            // record.reason << std::endl;
        }

        void resetCursorFofStaffIterations()
        {
            HistoryRecord record;
            record.reason = "resetCursorFofStaffIterations";
            record.amount = 0;
            record.timeBefore = myCursor.tickTimePosition;
            record.cursorBefore = myCursor;

            myCursor.tickTimePosition = 0;
            myCursor.staffIndex = 0;
            myCursor.voiceIndex = 0;

            record.cursorAfter = myCursor;
            record.timeAfter = myCursor.tickTimePosition;
            historyPush(record);
        }

        void nextStaff()
        {
            HistoryRecord record;
            record.reason = "nextStaff";
            record.amount = 0;
            record.timeBefore = myCursor.tickTimePosition;
            record.cursorBefore = myCursor;

            ++myCursor.staffIndex;

            record.cursorAfter = myCursor;
            record.timeAfter = myCursor.tickTimePosition;
            historyPush(record);
        }

        void setVoiceIndex(int inVoiceIndex)
        {
            HistoryRecord record;
            record.reason = "setVoiceIndex to " + std::to_string(inVoiceIndex);
            record.amount = 0;
            record.timeBefore = myCursor.tickTimePosition;
            record.cursorBefore = myCursor;

            myCursor.voiceIndex = inVoiceIndex;

            record.cursorAfter = myCursor;
            record.timeAfter = myCursor.tickTimePosition;
            historyPush(record);
        }

        void setChord(bool isChordActive)
        {
            if (isChordActive == myCursor.isChordActive)
            {
                return;
            }

            HistoryRecord record;

            if (isChordActive)
            {
                record.reason = "set isChordActive to true";
            }
            else
            {
                record.reason = "set isChordActive to false";
            }

            record.amount = 0;
            record.timeBefore = myCursor.tickTimePosition;
            record.cursorBefore = myCursor;

            myCursor.isChordActive = isChordActive;

            record.cursorAfter = myCursor;
            record.timeAfter = myCursor.tickTimePosition;
            historyPush(record);
        }

        void setTime(int inTickTimePosition, std::string inReason)
        {
            HistoryRecord record;
            record.reason = inReason;
            record.amount = inTickTimePosition - myCursor.tickTimePosition;
            record.timeBefore = myCursor.tickTimePosition;
            record.cursorBefore = myCursor;

            myCursor.tickTimePosition = inTickTimePosition;

            record.cursorAfter = myCursor;
            record.timeAfter = myCursor.tickTimePosition;
            historyPush(record);
        }

        void log(std::string message)
        {
            HistoryRecord record;
            record.reason = message;
            record.amount = 0;
            record.timeBefore = myCursor.tickTimePosition;
            record.cursorBefore = myCursor;
            record.cursorAfter = myCursor;
            record.timeAfter = myCursor.tickTimePosition;
            historyPush(record);
        }

        std::string toString() const
        {
            std::stringstream ss;
            for (const auto &record : history)
            {
                ss << record.timeBefore << " " << record.reason << std::endl;
            }
            return ss.str();
        }

      private:
        MeasureCursor myCursor;
    };

  private:
    using NoteIter = std::vector<api::NoteData>::const_iterator;
    const api::MeasureData &myMeasureData;
    const api::MeasureData *myPreviousMeasureData;
    core::PartwiseMeasure myOutMeasure;
    MeasureCursor myPreviousCursor;
    const ScoreWriter &myScoreWriter;

    // Reports a mid-measure key whose staff is dropped because it is written for all staves.
    void reportMidMeasureKeyStaff() const;
    std::unique_ptr<PropertiesWriter> myPropertiesWriter;
    const Converter myConverter;
    std::vector<api::BarlineData>::const_iterator myBarlinesIter;
    std::vector<api::BarlineData>::const_iterator myBarlinesEnd;

    // Middle barlines that the write position passed without stopping at their ticks, because a
    // note holds through them, in tick order. A later pass that stops at one writes it there;
    // writePassedMiddleBarlines writes the rest at the end of the measure.
    std::vector<const api::BarlineData *> myPassedMiddleBarlines;
    std::vector<api::KeyData>::const_iterator myMeasureKeysIter;
    const std::vector<api::KeyData>::const_iterator myMeasureKeysEnd;
    std::vector<api::TransposeData>::const_iterator myMeasureTransposeIter;
    const std::vector<api::TransposeData>::const_iterator myMeasureTransposeEnd;
    std::vector<api::ForPartData>::const_iterator myMeasureForPartIter;
    const std::vector<api::ForPartData>::const_iterator myMeasureForPartEnd;
    History myHistory;

    // The <measure-style> elements of the measure, by staff and then by tick, and the next one to
    // write.
    std::vector<MeasureStyleWrite> myMeasureStyleWrites;
    std::vector<MeasureStyleWrite>::const_iterator myMeasureStyleIter;

    // How many <backup> elements the measure has so far.
    int myBackupCount = 0;

    // The directions of the current staff that could not be written at their own ticks where they
    // came up, in the staff's order. A later pass or the end of the staff writes them; see
    // writeDirection.
    // layoutPass is the pass that the direction waits for because its layout voice is there (see
    // DirectionData::layoutVoice), or -1 when any pass may write it.
    struct HeldDirection
    {
        const api::DirectionData *direction = nullptr;
        int layoutPass = -1;
    };

    std::vector<HeldDirection> myHeldDirections;

    // The current staff's voice passes and the index of the one being written. The index is past the
    // last pass once the staff's notes are written.
    const std::vector<VoicePass> *myVoicePasses = nullptr;
    int myPassIndex = 0;

    // The clef and staff-details changes of each staff, one list per staff, in tick order.
    std::vector<std::vector<StaffAttributesChange>> myStaffAttributesChanges;

  private:
    void writeMeasureGlobals();
    // Writes the <measure-style> elements of the current staff whose tick is at or before
    // inTickTimePosition.
    void writeMeasureStyles(int inTickTimePosition);
    // Writes the clefs and staff-details of one change of the staff inStaffIndex into the pending
    // <attributes>.
    void writeStaffAttributesChange(const StaffAttributesChange &inChange, int inStaffIndex);
    // Write the <print> layout that ScoreWriter::getPartLayout gives this part's measure: the
    // breaks, and the system, page and staff layout. It is the first part of the <print> written.
    void writePrintLayout();
    void writeMeasureNumbering();
    void writePartNameDisplays();
    void writeStaves();
    void writeVoices(const api::StaffData &inStaff);
    void writeForwardOrBackupIfNeeded(const api::NoteData &currentNote);
    void backup(const int ticks);
    void forward(const int ticks);
    bool isAdvanceNeeded(const api::NoteData &currentNote, const NoteIter &inIter, const NoteIter &inEnd);
    void advanceCursorIfNeeded(const api::NoteData &currentNote, const NoteIter &inIter, const NoteIter &inEnd);
    void writeBarlines(int tickTimePosition);
    // Writes the middle barlines at the write position. One that the write position has already
    // passed is kept, for a later pass that stops at its tick or for writePassedMiddleBarlines.
    void writeMidMeasureBarlines();

    // Writes the middle barlines that the write position passed, each at its own tick, after
    // everything else in the measure. No note follows, so a <backup> there does not split a voice.
    void writePassedMiddleBarlines();
    void writeBarline(const api::BarlineData &barline);
    using dirs = std::vector<api::DirectionData>;
    using dIter = dirs::const_iterator;
    // Writes a <backup> to the start of the measure and a <forward> to where a pass starts, for a pass
    // that names a voice already written on the staff since the last <backup>.
    void backupForRepeatedVoiceName(const std::vector<api::NoteData> &inNotes, const dIter &directionIter,
                                    const dIter &directionEnd);
    void backupToLeadingDirection(const dIter &directionIter, const dIter &directionEnd, const NoteIter &firstNote,
                                  const NoteIter &notesEnd);
    void writeDirections(dIter &directionIter, const dIter &directionEnd, const NoteIter &inNoteIter,
                         const NoteIter &inNotesBegin, const NoteIter &inNoteEnd);

    using VoicePassIter = std::vector<VoicePass>::const_iterator;

    // Whether the staff's next direction waits for a later pass of the staff, instead of being
    // written at the end of the pass that just finished. It waits when the first later pass that
    // reaches its tick ends exactly there. inLaterPass is the pass after the one that just finished.
    bool isNextDirectionForLaterPass(const dIter &directionIter, const dIter &directionEnd, VoicePassIter inLaterPass,
                                     VoicePassIter inPassesEnd) const;

    // Writes a direction, after moving the write position to it when moveToDirection allows. A
    // direction that cannot be written here at its own time is held until a later pass reaches it
    // (writeHeldDirectionsBeforeNote, writeHeldDirectionsAfterPass) or the staff ends
    // (writeHeldDirections).
    // inNextNoteTick is the tick of the voice's next note still to be written, or nullopt when no
    // note of the voice follows.
    void writeDirection(const api::DirectionData &inDirectionData, std::optional<int> inNextNoteTick);

    // Writes the staff's held directions, each at its own tick. Called after the staff's last note,
    // where a <backup> does not split a voice. The write position ends up at inStaffEndTick, where the
    // staff's notes end, or later.
    void writeHeldDirections(int inStaffEndTick);

    // Writes the held directions that can go before a note at inNoteTick without splitting a voice,
    // each at its own tick.
    void writeHeldDirectionsBeforeNote(int inNoteTick);

    // Writes the held directions that can go after a pass's last note and that no later pass, from
    // inLaterPass to inPassesEnd, can write among its own notes or after them.
    void writeHeldDirectionsAfterPass(VoicePassIter inLaterPass, VoicePassIter inPassesEnd);

    // Writes the held directions whose ticks inIsReachable accepts, given the write position at the
    // time, in tick order. Line endpoints keep the staff's order.
    void writeHeldDirectionsWhere(const std::function<bool(const HeldDirection &)> &inIsReachable);

    // The tick a held direction is written at.
    static int heldTick(const HeldDirection &inHeld);

    // The index of the pass that writes the direction's layout voice, when that pass can write the
    // direction at its tick; otherwise -1.
    int findLayoutPass(const api::DirectionData &inDirectionData) const;

    // Whether no note of inPass holds through inTick, so the pass could write a direction there.
    static bool isTickOutsideNotes(const VoicePass &inPass, int inTick);

    // Adds a direction's elements to the measure at the write position.
    void addDirection(const api::DirectionData &inDirectionData);

    // Whether a direction starts or stops a line, such as a hairpin or a pedal line.
    static bool isLineEndpoint(const api::DirectionData &inDirectionData);

    // Moves the write position to a direction's tick when the direction has its own <offset>.
    // Returns false, without moving, when the move would fall between two notes of one voice. Middle
    // barlines passed on the way are written at their own ticks.
    bool moveToDirection(const api::DirectionData &inDirectionData, std::optional<int> inNextNoteTick);

    // Moves the write position to inTick with a <backup> or <forward>. Middle barlines passed on the
    // way are written at their own ticks.
    void moveTo(int inTick);

    // Moves the write position forward to inTick with <forward> elements. Middle barlines passed on
    // the way are written at their own ticks.
    void moveForwardTo(int inTick);

    inline const MeasureCursor &cursor() const
    {
        return myHistory.getCursor();
    }

    // A clef carries a staff number only in a multi-staff part; for a single-staff part the
    // number is omitted (1 is assumed). Centralizes the rule so measure-start and mid-measure
    // clef writes agree and single-staff parts do not emit a spurious number="1".
    inline int clefStaffIndex(int staffIndex) const
    {
        return cursor().getNumStaves() > 1 ? staffIndex : api::INDEX_UNSPECIFIED;
    }

    template <typename T> std::vector<T> findItemsAtTimePosition(const std::vector<T> &inItems, int inTickTimePosition)
    {
        std::vector<T> outVector;
        for (const auto &item : inItems)
        {
            if (item.tickTimePosition == inTickTimePosition)
            {
                outVector.push_back(item);
            }
        }
        return outVector;
    }
};

} // namespace impl
} // namespace mx
