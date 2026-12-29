// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ColorData.h"
#include "mx/api/CurveData.h"
#include "mx/api/DurationData.h"
#include "mx/api/FootnoteData.h"
#include "mx/api/Id.h"
#include "mx/api/LevelData.h"
#include "mx/api/LyricData.h"
#include "mx/api/NoteAttachmentData.h"
#include "mx/api/PitchData.h"
#include "mx/api/PositionData.h"
#include "mx/api/PrintData.h"

#include <optional>
#include <string>
#include <vector>

namespace mx
{
namespace api
{
enum class Notehead
{
    slash,
    triangle,
    diamond,
    square,
    cross,
    x,
    circleX,
    invertedTriangle,
    arrowDown,
    arrowUp,
    slashed,
    backSlashed,
    normal,
    cluster,
    circleDot,
    leftTriangle,
    rectangle,
    none,
    do_,
    re,
    mi,
    fa,
    faUp,
    so,
    la,
    ti,
    circled, // MusicXML 4.0
    other    // MusicXML's 'other' notehead value
};

enum class Beam
{
    unspecified,
    begin,
    end,
    extend,
    forwardBroken,
    backwardBroken
};

// One beam through this note's stem. A note's beams are listed with the eighth-note beam first,
// then the sixteenth-note beam, and so on. value says whether the beam begins, continues, ends, or
// hooks here.
struct BeamData
{
    Beam value;

    // The <beam> element's id attribute (see Id.h).
    std::optional<Id> id;

    BeamData() : value{Beam::unspecified}, id{}
    {
    }

    // A beam with only a value, so that note.beams.push_back(Beam::begin) works.
    BeamData(Beam inValue) : value{inValue}, id{}
    {
    }
};

MXAPI_EQUALS_BEGIN(BeamData)
MXAPI_EQUALS_MEMBER(value)
MXAPI_EQUALS_MEMBER(id)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(BeamData);

enum class Stem
{
    unspecified,
    up,
    down,
    none,
    both
};

// A lone <tied type="let-ring">: no matching stop, and no sound-level <tie>
// counterpart (whose type is start/stop only). Modeled as its own struct
// rather than folding into NoteData's isTieStart / isTieStop.
struct TieLetRing
{
    // Visual attributes carried by the <tied type="let-ring"> element.
    PositionData positionData; // default-x/y, relative-x/y, placement
    CurveOrientation curveOrientation;
    bool isColorSpecified;
    ColorData colorData;

    // The <tied> element's id attribute (see Id.h).
    std::optional<Id> id;

    TieLetRing()
        : positionData{}, curveOrientation{CurveOrientation::unspecified}, isColorSpecified{false}, colorData{}, id{}
    {
    }
};

MXAPI_EQUALS_BEGIN(TieLetRing)
MXAPI_EQUALS_MEMBER(positionData)
MXAPI_EQUALS_MEMBER(curveOrientation)
MXAPI_EQUALS_MEMBER(isColorSpecified)
MXAPI_EQUALS_MEMBER(colorData)
MXAPI_EQUALS_MEMBER(id)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(TieLetRing);

// A tie drawn on one side of a note only, because the note it joins is not next to it in the
// written music. The common case is a repeat with endings: a note held from before the first
// ending into the second ending gets a short tie drawn into it from the left, and a note at the
// end of a first ending, held into the start of the repeat, gets a short tie drawn out of it to
// the right. Ties into and out of a coda are drawn the same way. See NoteData::incomingPartialTie
// and NoteData::outgoingPartialTie.
struct PartialTie
{
    // Whether the tie curves over or under the note. Leave it unspecified to let the notation
    // program decide.
    CurveOrientation curveOrientation;

    // The color of the tie. Leave it empty to draw the tie in the color of the note.
    std::optional<ColorData> color;

    PartialTie() : curveOrientation{CurveOrientation::unspecified}, color{}
    {
    }
};

MXAPI_EQUALS_BEGIN(PartialTie)
MXAPI_EQUALS_MEMBER(curveOrientation)
MXAPI_EQUALS_MEMBER(color)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(PartialTie);

class NoteData
{
  public:
    NoteData();

    bool isRest; // if isRest is true then isUnpitched can be ignored

    // Whether a rest is a measure rest, which is a rest that lasts for the whole measure in any time
    // signature. Only valid if isRest is true.
    //
    // yes: a measure rest. It does not have a note type, so durationData.durationName is not written.
    // no: an ordinary rest, even if it happens to fill the measure. Its note type is written as usual.
    // unspecified: the file does not say. Most rests are like this. Some programs also leave it out for
    // a rest that fills the measure.
    Bool isMeasureRest;

    bool isUnpitched;                  // only relevant if isRest is false
    bool isDisplayStepOctaveSpecified; // MusicXML can optionally specify display step and octave for rests and
                                       // unpitched notes

    // This does *not* indicate the presence of absence of a <chord> tag.  Instead isChord
    // denotes whether or not the note is a member of a chord.  This is translated from/to
    // MusicXML's <chord> usage rules (the first note of a chord does *not* have a <chord>
    // tag, but subsequent chord notes do have the tag).
    bool isChord;

    // One field, two encodings: MusicXML states a tie twice, once for sound
    // (<tie>) and once for notation (<tied>), so setting one of these emits
    // both and the two can never contradict each other. On a cue or grace-cue
    // note only the notation is emitted -- those notes are silent, and the
    // schema gives them no <tie> -- so the tie is visible but not played.
    bool isTieStart;
    bool isTieStop;

    // A laissez-vibrer / let-ring tie on this note (a lone <tied type="let-ring">
    // with no matching stop). Independent of isTieStart / isTieStop. See TieLetRing.
    std::optional<TieLetRing> tieLetRing;

    // A tie that arrives at this note from a note that is not just before it, drawn as a short
    // tie into the note from the left. The note is held. For example, the first
    // note of a second ending, held from a note before the first ending. In MusicXML this is a
    // <tie type="stop"> and a <tied type="start"> followed by a <tied type="stop">. It can be set
    // along with isTieStart, for a note that is also tied on to the next note. Do not also set
    // isTieStop: a note is held from only one place. If both are set, both ties are drawn and
    // the note is held once. On a cue note only the drawn tie is written, because a cue note is
    // not played.
    std::optional<PartialTie> incomingPartialTie;

    // A tie that leaves this note for a note that is not just after it, drawn as a short tie out
    // of the note to the right. For example, the last note of a first ending, held into the first
    // note of the repeat. In MusicXML this is a <tie type="start"> and a <tied type="start">
    // followed by a <tied type="stop">. It can be set along with isTieStop, for a note that is
    // also tied from the note before it. Do not also set isTieStart: a note is held into only one
    // place. If both are set, both ties are drawn and the note is held once. On a cue note only
    // the drawn tie is written, because a cue note is not played. This is not a let-ring tie (see
    // tieLetRing), which does not join two notes.
    std::optional<PartialTie> outgoingPartialTie;

    // MusicXML's four <note> flavors -- normal, grace, cue, and grace-cue --
    // are the four combinations of these two independent flags. Schema facts:
    // a grace note carries no <duration> on the wire (durationTimeTicks reads
    // as 0 and is ignored on write), and cue notes -- including grace-cue
    // notes -- cannot carry <tie>, so a tie on one is notation only (see
    // isTieStart / isTieStop).
    bool isGrace;
    // <grace>'s slash attribute. Only meaningful when isGrace is true.
    Bool graceSlash;

    // A grace note does not have a written duration, so a player takes its time from a neighboring
    // note or adds time of its own. The next three fields say how much. Leave them empty to let the
    // player decide. They can be set alone or together, along with graceSlash, and like graceSlash
    // they are ignored when isGrace is false. A steal time outside 0 to 100 is written as the
    // nearer of 0 and 100, and a steal time that is not a number is not written.

    // How much of the previous note's time this grace note takes, as a percentage from 0 to 100.
    // The previous note is cut short by that share and the grace note sounds in its place.
    std::optional<double> graceStealTimePrevious;

    // How much of the following note's time this grace note takes, as a percentage from 0 to 100.
    // The following note starts late by that share, as with an appoggiatura.
    std::optional<double> graceStealTimeFollowing;

    // Time this grace note adds instead of taking it from a neighbor, in ticks (see
    // ScoreData::ticksPerQuarter). Neither neighboring note is cut short.
    std::optional<int> graceMakeTimeTicks;

    bool isCue;

    Notehead notehead;

    // The <notehead> element's filled attribute: whether the notehead shape is drawn solid or
    // hollow. Leave it unspecified to get MusicXML's default, which follows the note's duration
    // (hollow for a half note and longer, solid for shorter). Set yes or no to override that,
    // for example a solid whole note in a rhythm-notation part.
    Bool noteheadFilled;

    // The <notehead> element's smufl attribute: the canonical SMuFL glyph name to draw for this
    // notehead, for example "noteheadSlashHorizontalEnds". It names a glyph directly, so a
    // notation program can draw a notehead that MusicXML does not have a value for -- pair it with
    // Notehead::other -- or narrow one that MusicXML names only broadly, such as
    // Notehead::cluster. Note-name noteheads (the SMuFL ranges U+E150-U+E1AF and U+EEE0-U+EEFF)
    // are not written this way; MusicXML spells those out in <notehead-text>. An empty string
    // does not name a glyph and is written the same as leaving this empty.
    std::optional<std::string> noteheadSmufl;

    // The <notehead> element's parentheses attribute: whether the notehead is drawn inside
    // parentheses, the usual way to mark a ghost note or an optional pitch. Leave it unspecified
    // for MusicXML's default, which is no parentheses.
    Bool noteheadParentheses;

    // The <notehead> element's color attribute: a color for the notehead alone, for example a red
    // notehead on an otherwise black note. Leave it empty to draw the notehead in the same color
    // as the rest of the note.
    std::optional<ColorData> noteheadColor;

    PitchData pitchData; // step, alter, octave, accidental, etc

    // The <accidental> element's smufl attribute: the canonical SMuFL glyph name to draw for this
    // note's accidental, for example "accidentalFlatThreeArrowsUp". It names a glyph directly, so a
    // notation program can draw an accidental that MusicXML does not have a value for -- pair it
    // with Accidental::other -- or say exactly which glyph to use for one that MusicXML does name.
    // The name must be a SMuFL accidental glyph, one starting with acc, medRenFla, medRenNatura,
    // medRenShar or kievanAccidental; any other name is not written and the write reports an error
    // diagnostic. It is ignored when pitchData.accidental is none. An empty string does not name a
    // glyph and is written the same as leaving this empty.
    std::optional<std::string> accidentalSmufl;

    // How hard this note is struck on playback, as a percentage of the default forte level: 100
    // is that default and 50 is half as hard. This is MusicXML's dynamics attribute on <note>,
    // and MIDI's Note On velocity. It describes one performance of this note. The dynamic
    // marking printed above the staff is a separate thing -- a MarkData in noteAttachmentData --
    // so leave this empty and playback follows the printed marking.
    std::optional<double> velocityStart;

    // How hard this note is released on playback, on the same percentage scale as velocityStart.
    // This is MusicXML's end-dynamics attribute on <note>, and MIDI's Note Off velocity. Few
    // instruments respond to it, so leave it empty unless the release really matters.
    std::optional<double> velocityStop;

    // Which instruments of the note's part play it, named by their InstrumentData::uniqueId. Leave
    // it empty for a note played by the part's instrument, which is the usual case. In a drum kit
    // part, name the drum that plays the note. Name more than one when several instruments of the
    // part play the note in unison. An id that is not one of the part's instruments is not written
    // and the write reports an error diagnostic. This is the <instrument> element of <note>.
    std::vector<std::string> instruments;

    int userRequestedVoiceNumber;

    // Most users can ignore this; leave it unspecified. It only controls whether the note's
    // optional <staff> element is written. unspecified (the default) applies the right rule
    // automatically: omit <staff> on a single-staff part (where 1 is implied) and include it
    // otherwise. yes/no force the element on or off, except that no is ignored for a note that
    // is not on the first staff (omitting <staff> there would move the note to staff 1). It
    // exists for round-trip fidelity - reading a file sets yes/no only when the source diverged
    // from the automatic rule. Same convention as ClefData::writeStaffNumber.
    Bool writeStaffNumber;

    // The zero-based index of the staff on which this note is displayed, for the rare case
    // that it differs from the staff that contains the note (cross-staff notation, e.g. a
    // beamed piano run or a chord that dips onto the other staff, or a grace note drawn on a
    // different staff than the main note it leads into). The note stays in its home staff's
    // voice - containment still governs voice membership, timing, and beam adjacency - and
    // the writer emits this value in the note's <staff> element instead of the containing
    // staff's number.
    //
    // Leave it empty for normal notes; only set it to the index of another existing staff in
    // the same part. The reader sets it only for notes whose <staff> diverges from their beam
    // group's or chord's home staff, or, for a grace note, from the staff that contains its
    // main note.
    std::optional<int> crossStaffIndex;

    Stem stem;
    PositionData stemPositionData;

    // the time location of the note, within the measure, denominated in ticksPerQuarter which
    // is defined in ScoreData. in each measure, the note with tickTimePosition 0 is located at
    // the start of the measure. if ScoreData defines ticksPerQuarter as N, then the note
    // located at tickTimePosition N will be located one quarter note after the start of the
    // measure. MusicXML's <forward> and <backup> tags will be automatically placed into the
    // MusicXML as required to facilitate the correct timing of notes based on their
    // tickTimePosition values.
    // See ScoreData::ticksPerQuarter for the tick scale.
    int tickTimePosition;
    DurationData durationData;

    // The beams through this note's stem, the eighth-note beam first (see BeamData). A note with
    // two entries is beamed as a sixteenth. Leave it empty for a note without beams.
    std::vector<BeamData> beams;
    PositionData positionData;
    PrintData printData;

    // Whether leger lines are drawn for a note above or below the staff. no hides them, for
    // example to show a note's pitch without its leger lines, or when another staff already
    // shows them. yes draws them even where a program might leave them out. Leave it unspecified
    // for MusicXML's default, which is to draw them. This is the print-leger attribute of <note>.
    Bool printLeger;

    NoteAttachmentData noteAttachmentData;
    std::vector<LyricData> lyrics;

    // The editorial status of this note or rest (see LevelData), for example a rest the editor
    // added, drawn in parentheses. Parentheses around a rest go here, because a rest does not have
    // a notehead. Leave it absent for a note that is not marked as editorial.
    std::optional<LevelData> level;

    // Editorial commentary about this note or rest, printed as a footnote (see FootnoteData).
    std::optional<FootnoteData> footnote;

    // The <note> element's id attribute (see Id.h).
    std::optional<Id> id;
};

MXAPI_EQUALS_BEGIN(NoteData)
MXAPI_EQUALS_MEMBER(isRest)
MXAPI_EQUALS_MEMBER(isMeasureRest)
MXAPI_EQUALS_MEMBER(isUnpitched)
MXAPI_EQUALS_MEMBER(isDisplayStepOctaveSpecified)
MXAPI_EQUALS_MEMBER(isChord)
MXAPI_EQUALS_MEMBER(isTieStart)
MXAPI_EQUALS_MEMBER(isTieStop)
MXAPI_EQUALS_MEMBER(tieLetRing)
MXAPI_EQUALS_MEMBER(incomingPartialTie)
MXAPI_EQUALS_MEMBER(outgoingPartialTie)
MXAPI_EQUALS_MEMBER(isGrace)
MXAPI_EQUALS_MEMBER(isCue)
MXAPI_EQUALS_MEMBER(graceSlash)
MXAPI_EQUALS_MEMBER(graceStealTimePrevious)
MXAPI_EQUALS_MEMBER(graceStealTimeFollowing)
MXAPI_EQUALS_MEMBER(graceMakeTimeTicks)
MXAPI_EQUALS_MEMBER(notehead)
MXAPI_EQUALS_MEMBER(noteheadFilled)
MXAPI_EQUALS_MEMBER(noteheadSmufl)
MXAPI_EQUALS_MEMBER(noteheadParentheses)
MXAPI_EQUALS_MEMBER(noteheadColor)
MXAPI_EQUALS_MEMBER(pitchData)
MXAPI_EQUALS_MEMBER(accidentalSmufl)
MXAPI_EQUALS_MEMBER(velocityStart)
MXAPI_EQUALS_MEMBER(velocityStop)
MXAPI_EQUALS_MEMBER(instruments)
MXAPI_EQUALS_MEMBER(userRequestedVoiceNumber)
MXAPI_EQUALS_MEMBER(writeStaffNumber)
MXAPI_EQUALS_MEMBER(crossStaffIndex)
MXAPI_EQUALS_MEMBER(stem)
MXAPI_EQUALS_MEMBER(stemPositionData)
MXAPI_EQUALS_MEMBER(tickTimePosition)
MXAPI_EQUALS_MEMBER(durationData)
MXAPI_EQUALS_MEMBER(beams)
MXAPI_EQUALS_MEMBER(positionData)
MXAPI_EQUALS_MEMBER(printData)
MXAPI_EQUALS_MEMBER(printLeger)
MXAPI_EQUALS_MEMBER(noteAttachmentData)
MXAPI_EQUALS_MEMBER(lyrics)
MXAPI_EQUALS_MEMBER(level)
MXAPI_EQUALS_MEMBER(footnote)
MXAPI_EQUALS_MEMBER(id)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(NoteData);
} // namespace api
} // namespace mx
