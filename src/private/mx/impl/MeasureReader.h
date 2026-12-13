// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/MeasureData.h"
#include "mx/impl/Converter.h"
#include "mx/impl/DiagnosticsContext.h"
#include "mx/impl/DirectionPlacement.h"
#include "mx/impl/MeasureCursor.h"
#include "mx/impl/MeasureStyleFunctions.h"

#include <cstddef>
#include <map>
#include <mutex>
#include <optional>
#include <vector>

namespace mx
{
namespace core
{
class PartwiseMeasure;
class MusicDataChoice;
class Note;
class Backup;
class Forward;
class Direction;
class Attributes;
class Harmony;
class FiguredBass;
class Figure;
class Print;
class Sound;
class Barline;
class Grouping;
class Link;
class Bookmark;
class Clef;
class ForPart;
} // namespace core

namespace impl
{
class NoteReader;

class MeasureReader
{
  public:
    MeasureReader(const core::PartwiseMeasure &inPartwiseMeasureRef, const MeasureCursor &cursor,
                  const MeasureCursor &previousMeasureCursor, DiagnosticsContext diagnostics = {});

    std::pair<api::MeasureData, std::optional<api::TransposeData>> getMeasureData() const;
    impl::MeasureCursor getCursor() const;

  private:
    mutable std::mutex myMutex;
    const core::PartwiseMeasure &myPartwiseMeasure;
    const Converter myConverter;
    DiagnosticsContext myDiagnostics;

    mutable api::MeasureData myOutMeasureData;
    mutable MeasureCursor myCurrentCursor;
    mutable MeasureCursor myPreviousMeasureCursor;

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

    mutable std::vector<HistoryRecord> myHistory;

    // cross-staff bookkeeping (issue #289): for each note that belongs to a level-1 beam
    // group spanning more than one <staff> value, the staff bucket that should contain it,
    // keyed by the note's index in the measure's musicData sequence; built by
    // scanForCrossStaffBeamGroups before the parse loop runs
    mutable std::map<size_t, int> myCrossStaffHomes;

    // the staff bucket that received the previous note; <chord> members follow it so a
    // chord cannot be split across staff buckets; -1 means "no previous note"
    mutable int myPreviousNoteBucketStaffIndex;

    // For each staff, how many of its directions were read before the last <note>. The ones after
    // that count were written since then, just before the next <note>.
    mutable std::vector<std::size_t> myDirectionCountsAtLastNote;

    // For each staff, how many of its directions were read before the last element of the measure.
    // The ones after that count were written by that element.
    mutable std::vector<std::size_t> myDirectionCountsAtLastElement;

    // For each staff and each of its directions, where the file has the direction: how many grace
    // groups the staff held when it was read, at its tick and at its tick plus its <offset>, and its
    // place among the staff's directions in the file.
    mutable std::vector<std::vector<DirectionFilePlace>> myDirectionFilePlaces;

    // The last note read, when it is a grace note and no <backup> or <forward> came after it: its
    // staff, its voice bucket, its tick, and how many grace groups of the voice at that tick it ends.
    struct ReadGraceNote
    {
        int staff = 0;
        int voice = 0;
        int tick = 0;
        int gracesThrough = 0;
    };

    mutable std::optional<ReadGraceNote> myLastGraceNote;

    // The notes of one staff between two <backup>s are split into voices by the text of their
    // <voice> element (see findVoiceBucket). A group is one such voice: the <voice> text that
    // named it, empty until a note names it, and the voice bucket its notes go into.
    struct VoiceGroup
    {
        std::string name;
        int bucket = 0;
    };

    // The voice groups of one staff since the last <backup>. run is the cursor's backup count
    // when they were made; a later count means a <backup> came since, and the groups start over.
    struct StaffVoiceGroups
    {
        int run = -1;
        std::vector<VoiceGroup> groups;
        int previousNoteBucket = -1;
    };

    // keyed by staff bucket
    mutable std::map<int, StaffVoiceGroups> myVoiceGroups;

    // The measure repeat, beat repeat and slash events of the measure, applied once its voices are
    // final.
    mutable std::vector<MeasureStyleEvent> myMeasureStyleEvents;

    // The next voice bucket to hand out. Buckets count up through the measure, so on each staff
    // they sort by backup run first and by order of appearance within the run.
    mutable int myNextVoiceBucket;

  private:
    static api::FigureData parseFigure(const core::Figure &figure);
    static int figuredBassStaffIndex(const MeasureCursor &cursor, const api::MeasureData &measure,
                                     const core::Note *nextNotePtr);

    void addStavesToOutMeasure() const;
    void parseTimeSignature() const;

    /// Parses the contents of the measure and writes data to myOutMeasureData. In mx::api,
    /// the first transposition at the zero position of the first measure is considered a
    /// property of the part (not the measure). Since we don't have access to the part in
    /// this function (as far as I can tell), the transpose info is returned up the call
    /// stack if measure index is zero and time index is zero.
    std::optional<api::TransposeData> parseMusicDataChoice(const core::MusicDataChoice &mdc,
                                                           const core::Note *nextNotePtr, size_t inMdcIndex) const;

    void parseNote(const core::Note &inMxNote, const core::Note *nextNotePtr, size_t inMdcIndex) const;
    void scanForCrossStaffBeamGroups() const;
    void parseBackup(const core::Backup &inMxBackup) const;
    void parseForward(const core::Forward &inMxForward) const;
    void parseDirection(const core::Direction &inDirection) const;

    /// Parses the measure 'attributes' (i.e. the `<attributes>` element) and writes data to
    /// myOutMeasureData. In mx::api, the first transposition at the zero position of the
    /// first measure is considered a property of the part (not the measure). Since we don't
    /// have access to the part in this function (as far as I can tell), the transpose info
    /// is returned up the call stack if measure index is zero and time index is zero.
    std::optional<api::TransposeData> parseAttributes(const core::Attributes &inMxAttributes) const;
    void importForPart(const core::ForPart &inForPart) const;

    void parseHarmony(const core::Harmony &inHarmony) const;
    void parseFiguredBass(const core::FiguredBass &inMxFiguredBass, const core::Note *nextNotePtr) const;
    void parsePrint(const core::Print &inMxPrint) const;
    void parseSound(const core::Sound &inMxSound) const;
    void parseBarline(const core::Barline &inMxBarline) const;
    void parseGrouping(const core::Grouping &inMxGrouping) const;
    void parseLink(const core::Link &inMxLink) const;
    void parseBookmark(const core::Bookmark &inMxBookmark) const;
    void importStaffDetails(const core::Attributes &inMxAttributes) const;
    void importClefs(std::span<const core::Clef> inClefs) const;
    void importClef(const core::Clef &inClef) const;
    int findVoiceBucket(int staff, bool isChordContinuation, const std::string &voiceText) const;
    void insertNoteData(api::NoteData &&noteData, int staff, int voice, const std::string &voiceLabel) const;
    void insertClef(api::ClefData &&clefData, int staff) const;
    int countGraceGroupsBefore(const api::NoteData &inNoteData, int inStaff, int inVoice) const;
    void positionDirectionsBeforeGraceNote(const api::NoteData &inNoteData, int inStaff, int inVoice,
                                           int inGracesBefore) const;
    void positionDirectionsAfterGraceNote() const;
    static int countGraceGroupsAt(const api::StaffData &inStaff, int inTick);
    static void renumberGraceNotePositions(api::StaffData &staff, const std::map<int, int> &inNewVoiceKeys);
    void consolidateVoicesForAllStaves() const;
    void dropRedundantVoiceLabels() const;
    void takeUserRequestedVoiceNumbers(api::StaffData &staff) const;
    void collapseVoicesAutomatically(api::StaffData &staff) const;
    bool isUserRequestedVoiceNumberConsistent(const api::VoiceData &voiceData) const;
    bool isUserRequestedVoiceNumberConsistentAcrossAllVoices(const api::StaffData &staff) const;
    int getUserRequestedVoiceNumber(const api::VoiceData &voiceData) const;
    void advanceTickTimePosition(int amount, std::string reason) const;
    void reportRoundedDuration(const char *element, double duration, api::Location location) const;
    void reportBeamRepairs(const core::Note &inMxNote, const NoteReader &noteReader,
                           const api::Location &location) const;
};
} // namespace impl
} // namespace mx
