// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/BarlineData.h"
#include "mx/api/MeasureData.h"
#include "mx/core/generated/PartwiseMeasure.h"
#include "mx/core/generated/Print.h"
#include "mx/impl/Converter.h"
#include "mx/impl/DirectionPlacement.h"
#include "mx/impl/MeasureCursor.h"
#include "mx/impl/MeasureStyleFunctions.h"
#include "mx/impl/PropertiesWriter.h"
#include "mx/impl/StaffAttributesFunctions.h"
#include "mx/impl/VoicePass.h"

#include <functional>
#include <list>
#include <optional>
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

class MeasureWriter
{
  public:
    // inPreviousMeasureData is the measure before this one in the part, or nullptr for the first.
    MeasureWriter(const api::MeasureData &inMeasureData, const api::MeasureData *inPreviousMeasureData,
                  const MeasureCursor &inCursor, const ScoreWriter &inScoreWriter);
    core::PartwiseMeasure getPartwiseMeasure();

  public:
    // The writer's cursor, and the ways the writer moves it.
    struct CursorState
    {
        CursorState(const MeasureCursor &inCursor) : myCursor{inCursor}
        {
        }

        void advanceTickTimePosition(int amount)
        {
            myCursor.tickTimePosition += amount;
        }

        const MeasureCursor &getCursor() const
        {
            return myCursor;
        }

        void resetCursorForStaffIterations()
        {
            myCursor.tickTimePosition = 0;
            myCursor.staffIndex = 0;
            myCursor.voiceIndex = 0;
        }

        void nextStaff()
        {
            ++myCursor.staffIndex;
        }

        void setVoiceIndex(int inVoiceIndex)
        {
            myCursor.voiceIndex = inVoiceIndex;
        }

        void setChord(bool isChordActive)
        {
            myCursor.isChordActive = isChordActive;
        }

        void setTime(int inTickTimePosition)
        {
            myCursor.tickTimePosition = inTickTimePosition;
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
    core::PackContext &myPackContext;

    // Reports a mid-measure key whose staff is dropped because it is written for all staves.
    void reportMidMeasureKeyStaff() const;
    // Reports each direction of the staff that placeDirections does not write at its grace note
    // position.
    void reportGraceNotePositionAdjustments(const api::StaffData &inStaff,
                                            const std::vector<DirectionSlot> &inSlots) const;
    std::unique_ptr<PropertiesWriter> myPropertiesWriter;
    const Converter myConverter;
    std::vector<api::BarlineData>::const_iterator myBarlinesIter;
    std::vector<api::BarlineData>::const_iterator myBarlinesEnd;
    std::vector<api::KeyData>::const_iterator myMeasureKeysIter;
    const std::vector<api::KeyData>::const_iterator myMeasureKeysEnd;
    std::vector<api::TransposeData>::const_iterator myMeasureTransposeIter;
    const std::vector<api::TransposeData>::const_iterator myMeasureTransposeEnd;
    std::vector<api::ForPartData>::const_iterator myMeasureForPartIter;
    const std::vector<api::ForPartData>::const_iterator myMeasureForPartEnd;
    CursorState myCursorState;

    // The <measure-style> elements of the measure, by staff and then by tick, and the next one to
    // write.
    std::vector<MeasureStyleWrite> myMeasureStyleWrites;
    std::vector<MeasureStyleWrite>::const_iterator myMeasureStyleIter;

    // How many <backup> elements the measure has so far.
    int myBackupCount = 0;

    // The durations of the figured basses written since the write position last moved, added up. The
    // next figured bass starts this long after the write position.
    int myFiguredBassTicks = 0;

    // Which of the measure's barlines are written, by index in MeasureData::barlines.
    std::vector<bool> myIsBarlineWritten;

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
    // Apply inEdit to the measure's one <print>, adding the <print> if the measure does not have
    // one yet. Each part of the <print> that is written after the layout goes through here, so they
    // all end up in the same element.
    void editPrint(const std::function<void(core::Print &)> &inEdit);
    void writeMeasureNumbering();
    void writePartNameDisplays();
    void writePrintId();
    void writeStaves();
    void writeVoices(const api::StaffData &inStaff);
    void writeForwardOrBackupIfNeeded(const api::NoteData &currentNote);
    void backup(const int ticks);
    void forward(const int ticks);
    bool isAdvanceNeeded(const api::NoteData &currentNote, const NoteIter &inIter, const NoteIter &inEnd);
    void advanceCursorIfNeeded(const api::NoteData &currentNote, const NoteIter &inIter, const NoteIter &inEnd);
    void writeBarlines(int tickTimePosition);
    void writeMidMeasureBarlines();
    void writeBarline(const api::BarlineData &barline);
    // Writes a <backup> to the start of the measure and a <forward> to where a pass starts, for a pass
    // that names a voice already written on the staff since the last <backup>. inFirstDirectionTick is
    // the tick of the pass's first direction, if it has one.
    void backupForRepeatedVoiceName(const std::vector<api::NoteData> &inNotes, std::optional<int> inFirstDirectionTick);

    // A direction and the tick at which the write position stands when it is written; see
    // DirectionSlot.
    struct SlottedDirection
    {
        int tick = 0;
        // How many grace groups of the pass at tick are written before the direction.
        int graces = 0;
        const api::DirectionData *direction = nullptr;
    };

    // Writes the directions that no pass writes, each at its own tick, after the staff's last note,
    // where a <backup> does not split a voice. The write position ends up at inStaffEndTick, where the
    // staff's notes end, or later.
    void writeDirectionsAtStaffEnd(const std::vector<SlottedDirection> &inDirections, int inStaffEndTick);

    // Adds a direction's elements to the measure at the write position, which is at its slot's tick.
    void addDirection(const SlottedDirection &inDirection);

    // Moves the write position away from its tick and back, so that the next figured bass starts at the
    // write position and not when the one before it ends.
    void separateFiguredBasses();

    // Adds the durations of the figured basses that inDirection just wrote to myFiguredBassTicks, and
    // reports each one that a reader will not find at the direction's tick.
    void countFiguredBassTicks(const api::DirectionData &inDirection);

    // Writes the middle barlines that no pass reached, each at its own tick, after the last staff.
    void writeUnreachedMiddleBarlines();

    // Moves the write position to inTick with a <backup> or <forward>. Middle barlines passed on the
    // way are written at their own ticks.
    void moveTo(int inTick);

    // Moves the write position forward to inTick with <forward> elements. Middle barlines passed on
    // the way are written at their own ticks.
    void moveForwardTo(int inTick);

    inline const MeasureCursor &cursor() const
    {
        return myCursorState.getCursor();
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
