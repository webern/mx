// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/ChordData.h"
#include "mx/api/DirectionChoice.h"
#include "mx/api/FiguredBassData.h"
#include "mx/api/FootnoteData.h"
#include "mx/api/Id.h"
#include "mx/api/LevelData.h"
#include "mx/api/SoundData.h"

#include <optional>
#include <string>

namespace mx
{
namespace api
{
// A place among the grace notes of one voice at one moment of a staff: after how many of them.
struct GraceNotePosition
{
    // The voice whose grace notes these are: its key in the voices of the staff that holds the
    // direction (StaffData::voices).
    int voice;

    // How many of the voice's grace notes at the direction's tick come before the direction. 0 is
    // before the first one, and the number of grace notes there is after the last one.
    int gracesBefore;

    GraceNotePosition() : voice{0}, gracesBefore{0}
    {
    }

    GraceNotePosition(int inVoice, int inGracesBefore) : voice{inVoice}, gracesBefore{inGracesBefore}
    {
    }
};

MXAPI_EQUALS_BEGIN(GraceNotePosition)
MXAPI_EQUALS_MEMBER(voice)
MXAPI_EQUALS_MEMBER(gracesBefore)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(GraceNotePosition);

// MusicXML Documentation: A direction is a musical indication that is not attached to a specific
// note. Two or more may be combined to indicate starts and stops of wedges, dashes, etc.
//
// By default, a series of direction-type elements and a series of child elements of a direction-
// type within a single direction element follow one another in sequence visually. For a series of
// direction-type children, non-positional formatting attributes are carried over from the
// previous element by default.
struct DirectionData
{
    int tickTimePosition;
    Placement placement;

    // The system attribute of <direction> and <harmony>: content that belongs to the whole system
    // rather than to this part alone, such as a tempo mark drawn once above the top staff. onlyTop
    // draws it only on the top part of the system, alsoTop on both this part and the top part, and
    // none states explicitly that it belongs to this part alone. One value covers the direction
    // types and the chords held here; both elements are written with it. SystemRelation::onlyBottom
    // and ::alsoBottom exist only for measure numbering; either one here does not write the
    // attribute.
    SystemRelation systemRelation;

    // Whether this direction lines up with the measure's time signature rather than with the
    // note it is anchored to. A tempo or style marking at the head of a movement is usually set
    // this way: yes puts its left edge at the left edge of the time signature, or at the first
    // note in the measure when there is no time signature. A default-x, justify, or halign on
    // the direction's content overrides it. Leave it unspecified for a direction that belongs
    // over its note. Harmony chord symbols do not carry this; MusicXML puts it on <direction>
    // alone.
    Bool directive;

    // How far the direction is drawn from its anchor, in the score's ticks
    // (ScoreData::ticksPerQuarter), like tickTimePosition; absent when there is no <offset>. It is
    // written as an <offset> under the score's <divisions>, which equals ticksPerQuarter. An offset
    // nudges only where the direction is *drawn*, shifting it away from the note it is anchored to;
    // it does not move that anchor. tickTimePosition holds the anchor -- the musical location the
    // direction belongs to -- so the drawn position is tickTimePosition + offset.
    //
    // Leave it absent when authoring and set tickTimePosition to where the direction belongs. The
    // reader fills it in from an <offset> in the file it reads.
    //
    // MusicXML Documentation: An offset is represented in terms of divisions, and indicates where
    // the direction will appear relative to the current musical location. This affects the visual
    // appearance of the direction. If an element within a direction includes a default-x
    // attribute, the offset value will be ignored when determining the appearance of that element.
    std::optional<int> offset;

    // Whether the offset moves the direction in time as well as on the page. yes: the direction
    // takes effect at tickTimePosition + offset, so a dynamic marked this way changes the volume
    // there and belongs to the note found there. no: the offset is visual only; the direction still
    // takes effect at tickTimePosition. unspecified means no, MusicXML's default. Ignored when
    // offset is absent.
    Bool offsetSound;

    // a voice value of VALUE_UNSPECIFIED means unspecified
    int voice;

    // Where the direction is written among the grace notes at its tick. Grace notes do not take
    // time, so a run of grace notes and the main note after it all start at tickTimePosition, and
    // only this says where among them a dynamic or a words direction stands.
    //
    // {voice, 0} writes the direction before the first grace note of that voice at this tick,
    // {voice, 1} between the first and the second, and so on. {voice, n}, where n is the number of
    // the voice's grace notes there, writes it after the last one: just before the voice's main
    // note, or at the end of the measure after grace notes that end it. A grace chord counts as one
    // grace note. Two grace chords in a row at one tick cannot be told apart from one chord (every
    // note of both has isChord), so they are written as one chord and count as one.
    //
    // A value above n is written as n and a value below 0 as 0, with a warning. A voice without
    // grace notes at this tick is written as if the field were absent, with a warning. Directions
    // that start or stop the same kind of line (wedges, octave shifts, brackets, dashes, pedals) are
    // written in the order of the staff's directions, unless they have different numbers and one of
    // them is at a tick with grace notes. When that order and this field disagree, the order wins
    // and a warning says so.
    //
    // Leave it absent and the direction is written where it would be if there were no grace notes,
    // with the notes of the first voice that has a note starting or ending at its tick, and after
    // any grace notes of that voice there. If that is after the voice's last note and the next
    // voice starts with grace notes at the tick, it is written after those too, so a direction
    // without a position never stands just before a grace note at its tick.
    //
    // Reading a file gives a direction the position that writes it back after as many grace notes
    // as the file has before it, keeping the place just before or after a grace note when it can,
    // and leaves it absent when that is enough. Some places in a file cannot be written back, for
    // example a direction after one voice's grace notes and before another's when the file has the
    // voices in another order. Reading such a file chooses a position that writes the direction
    // without a warning, as close to its place as it can. Directions at one tick can also come back
    // in another order after writing and reading, though each is written in the same place.
    //
    // This says where the direction is written, not which voice it belongs to: the voice field
    // above is the <voice> the direction names, and it can name another voice.
    std::optional<GraceNotePosition> graceNotePosition;

    // Direction elements are placed inside the StaffData object in mx api.  This would mean that
    // they are always assigned to a staff, however MusicXML makes the staff element optional.
    // in the case that we want a direction element to have no <staff> element then me must place
    // the direction on staffIndex = 0 and set isStaffValueSpecified. otherwise the we will
    // assume that the <staff> element is present with a value of staffIndex + 1. This bool is
    // only relevant for Directions placed on staff zero, it is otherwise ignored.
    bool isStaffValueSpecified;

    // The <sound> element carried by this direction. It is only meaningful when
    // isSoundDataSpecified is true. A direction whose only content is a sound round-trips as a
    // standalone <sound> within the measure; a direction with other content writes the sound as a
    // child of the <direction> element.
    bool isSoundDataSpecified;
    SoundData soundData;

    // The direction's content: one DirectionChoice per <direction-type>, in document order.
    // Order is meaningful -- consecutive direction-types read as one visual sequence, so the
    // words "più" followed by a forte dynamic are two entries in that order.
    std::vector<DirectionChoice> directionTypes;

    // Harmony chord symbols anchored at this direction's musical position. A chord symbol is not
    // direction-type content; it serializes as its own <harmony> element alongside the
    // <direction>.
    std::vector<ChordData> chords;

    // Figured-bass figures anchored at this direction's musical position. Like chords, these
    // serialize as their own <figured-bass> elements, not as direction-type content.
    std::vector<FiguredBassData> figuredBasses;

    // The editorial status of the direction's content (see LevelData), for example a dynamic the
    // editor added, drawn in brackets. MusicXML keeps it on the <direction> element, which needs at
    // least one direction type, so give the direction something in directionTypes. The chords and
    // figured bass held here carry their own.
    std::optional<LevelData> level;

    // Editorial commentary about the direction's content, printed as a footnote (see FootnoteData).
    // Like level, it is kept on the <direction> element, which needs at least one direction type.
    std::optional<FootnoteData> footnote;

    // The <direction> element's id attribute (see Id.h).
    std::optional<Id> id;

    // The id attribute of the <harmony> element that holds the chords (see Id.h). It is used only
    // when chords is not empty.
    std::optional<Id> harmonyId;

    DirectionData()
        : tickTimePosition{0}, placement{Placement::unspecified}, systemRelation{SystemRelation::unspecified},
          directive{Bool::unspecified}, offset{}, offsetSound{Bool::unspecified}, voice{VALUE_UNSPECIFIED},
          graceNotePosition{}, isStaffValueSpecified{true}, isSoundDataSpecified{false}, soundData{}, directionTypes{},
          chords{}, figuredBasses{}, level{}, footnote{}, id{}, harmonyId{}
    {
    }
};

inline bool isDirectionDataEmpty(const DirectionData &directionData)
{
    return directionData.directionTypes.empty() && directionData.chords.empty() &&
           directionData.figuredBasses.empty() && !directionData.isSoundDataSpecified;
}

MXAPI_EQUALS_BEGIN(DirectionData)
MXAPI_EQUALS_MEMBER(tickTimePosition)
MXAPI_EQUALS_MEMBER(placement)
MXAPI_EQUALS_MEMBER(systemRelation)
MXAPI_EQUALS_MEMBER(directive)
MXAPI_EQUALS_MEMBER(offset)
MXAPI_EQUALS_MEMBER(offsetSound)
MXAPI_EQUALS_MEMBER(voice)
MXAPI_EQUALS_MEMBER(graceNotePosition)
MXAPI_EQUALS_MEMBER(isStaffValueSpecified)
MXAPI_EQUALS_MEMBER(isSoundDataSpecified)
MXAPI_EQUALS_MEMBER(soundData)
MXAPI_EQUALS_MEMBER(directionTypes)
MXAPI_EQUALS_MEMBER(chords)
MXAPI_EQUALS_MEMBER(figuredBasses)
MXAPI_EQUALS_MEMBER(level)
MXAPI_EQUALS_MEMBER(footnote)
MXAPI_EQUALS_MEMBER(id)
MXAPI_EQUALS_MEMBER(harmonyId)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(DirectionData);
} // namespace api
} // namespace mx
