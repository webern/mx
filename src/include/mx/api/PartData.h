// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/MeasureData.h"
#include "mx/api/NameDisplayData.h"
#include "mx/api/SoloOrEnsemble.h"
#include "mx/api/SoundID.h"
#include "mx/api/TransposeData.h"

#include <optional>
#include <string>
#include <vector>

namespace mx
{
namespace api
{
struct MidiData
{
    std::string virtualLibrary;
    std::string virtualName;

    // Most users can ignore this; leave it false. MusicXML can name a virtual instrument with an
    // empty element that gives neither a library nor a sound. Set this to write that empty element
    // when virtualLibrary and virtualName are both empty. Ignored when either name is set. Reading a
    // file sets it when the file has one.
    bool writeEmptyVirtualInstrument;

    // The name of the playback device or sound bank for this instrument, for example the name of a
    // MIDI output device, or a sound or bank label. This is often left empty.
    std::string device;

    // An optional port (or cable) number, from 1 to 16, that says which output the device uses. It
    // is empty when the file doesn't specify one, and most files leave it unset; you only need
    // it when you are aiming at a particular MIDI port. You don't have to attach the device to this
    // instrument yourself; the library keeps them together automatically when the music is
    // written out.
    std::optional<int> devicePort;

    // Most users can ignore this; leave it unspecified. It only controls whether the saved file
    // spells out the link that ties the playback device to this instrument. unspecified (the
    // default) does the sensible thing on its own: it leaves the link out for the part's
    // instrument, where it is implied, and writes it for an additional instrument, because without
    // it MusicXML applies the device to every instrument of the part. yes/no force it to be written
    // or left out. You never have to set this when you are creating music. When the library reads
    // a file, it sets this to match the file, so that saving the file writes the link the same way.
    Bool writeDeviceId;

    std::string name;

    // VALUE_UNSPECIFIED indicates absence of value
    int bank;

    // VALUE_UNSPECIFIED indicates absence of value
    int channel;

    // VALUE_UNSPECIFIED indicates absence of value
    int program;

    // VALUE_UNSPECIFIED indicates absence of value
    int unpitched;

    // percent, valid range 0.0 to 100.0
    double volume;
    bool isVolumeSpecified;

    // rotation degrees, valid range -180.0 to +180.0
    double pan;
    bool isPanSpecified;

    // rotation degrees, valid range -180.0 to +180.0
    double elevation;
    bool isElevationSpecified;

    MidiData()
        : virtualLibrary{}, virtualName{}, writeEmptyVirtualInstrument{false}, device{}, devicePort{},
          writeDeviceId{Bool::unspecified}, name{}, bank{VALUE_UNSPECIFIED}, channel{VALUE_UNSPECIFIED},
          program{VALUE_UNSPECIFIED}, unpitched{VALUE_UNSPECIFIED}, volume{0.0}, isVolumeSpecified{false}, pan{0.0},
          isPanSpecified{false}, elevation{0.0}, isElevationSpecified{false}
    {
    }
};

// Describes an instrument that plays a part: its name, its sound, and its playback settings
// (midiData). Most parts have one instrument, and that is PartData::instrumentData.
//
// Some parts are played by several instruments. A drum kit is the common case: the bass drum, the
// snare and the hi-hat are separate instruments that share one staff. A shared line such as
// "Clarinet 1 & 2" is another. Put the first instrument in PartData::instrumentData and the others
// in PartData::additionalInstruments.
//
// A note says which of its part's instruments play it by listing their uniqueIds in
// NoteData::instruments. A note that leaves that list empty is played by the part's instrument.
//
// What you set here is in effect from the start of the part. When the player switches to another
// instrument partway through, as in a doubling, use SoundData::instrumentChange for the new sound
// and MeasureData::partNameDisplay for the new name.
struct InstrumentData
{
    // Identifies the instrument within the score. Notes name their instruments by this id (see
    // NoteData::instruments). You can leave it empty when no note names the instrument: the library
    // then gives the instrument a stable id of its own and keeps the part's playback pointed at it.
    std::string uniqueId;
    std::string name;
    std::string abbreviation;
    SoundID soundID;
    SoloOrEnsemble soloOrEnsemble;
    MidiData midiData;

    InstrumentData()
        : uniqueId{}, name{}, abbreviation{}, soundID{SoundID::unspecified},
          soloOrEnsemble{SoloOrEnsemble::unspecified}, midiData{}
    {
    }
};

class PartData
{
  public:
    // The part's ID, which MusicXML writes as the id of its <score-part> and <part>. Other parts of
    // the score name this part by it, such as SystemData::staffDistances, so give every part an ID
    // that no other part has, for example "P1", "P2" and so on. An ID must start with a letter or an
    // underscore and must not have spaces. When it is empty or not valid, mx writes a valid ID in its
    // place and reports it as a diagnostic. When the file is read back, the part has the written ID.
    std::string uniqueId;

    // ---------------------------------------------------------------------
    // Part name / abbreviation, and the MusicXML "two places" problem
    // ---------------------------------------------------------------------
    //
    // MusicXML can express how a part is named in two overlapping ways, and
    // that overlap is a perennial source of confusion. mx::api deliberately
    // collapses it into a single, simpler model. The reasoning:
    //
    //   1. <part-name> (and <part-abbreviation>) carry the canonical, plain-
    //      text name. <part-name> is REQUIRED by the schema, so mx always
    //      writes it (even when empty). Its *formatting* attributes -- font,
    //      color, justify and the print-style position attributes -- were
    //      deprecated in MusicXML 2.0 in favor of the *-display elements.
    //
    //   2. <part-name-display> (and <part-abbreviation-display>) are the
    //      modern, non-deprecated home for a formatted rendering of the name.
    //
    // So the same *formatting* has two possible homes. mx::api keeps exactly
    // one -- the display* fields below -- and follows these rules:
    //
    //   * On read, formatting is taken from wherever it lives. Formatting
    //     found on the deprecated <part-name> attributes is migrated into the
    //     display* model. If a *-display element is also present it WINS over
    //     the deprecated attributes (the non-deprecated location is canonical).
    //   * On write, formatting is emitted ONLY to the non-deprecated *-display
    //     elements. mx never writes the deprecated formatting attributes back
    //     onto <part-name>. A document that used the deprecated attributes is
    //     therefore normalized to the modern form; by design this does not
    //     round-trip byte-for-byte.
    //
    // This is purely about *formatting*. The two name strings are not pure
    // duplicates: <part-name> is the canonical text, while <part-name-display>
    // may hold a different, richer rendering (e.g. with accidental glyphs).
    // That is why both `name` and `displayName` are retained.

    // The canonical part name: the text of the required <part-name> element.
    // May be empty; see effectiveName() for the "fall back to the display
    // name when this is empty" convenience.
    std::string name;

    // The canonical part abbreviation: the text of <part-abbreviation>. The
    // element is optional, so this is only written when non-empty.
    std::string abbreviation;

    // Visibility of <part-name> / <part-abbreviation> via the print-object
    // attribute. print-object is NOT part of the 2.0 formatting deprecation:
    // it is an independent property controlling whether the name is rendered,
    // and mx round-trips it faithfully:
    //   unspecified -> no print-object attribute is written (defaults to shown)
    //   yes / no    -> print-object="yes" / "no" is written verbatim
    // (Historically mx force-wrote print-object="no" on every part, silently
    // hiding otherwise-visible names. That conflated print-object with the
    // formatting deprecation; it was incorrect and has been removed.)
    Bool namePrintObject = Bool::unspecified;
    Bool abbreviationPrintObject = Bool::unspecified;

    // The displayed name, or its first piece of text when the name has more than one piece; see
    // displayNameContinuations. displayNamePrintData and displayNamePositionData format this piece.
    std::string displayName;
    PrintData displayNamePrintData;
    PositionData displayNamePositionData;

    // The pieces of the displayed name that follow displayName, in order, such as the flat of
    // "Clarinet in Bb". Empty for a name that is one piece of text, which is the usual case.
    std::vector<NameDisplaySegment> displayNameContinuations;

    // The displayed abbreviation, or its first piece of text when the abbreviation has more than
    // one piece; see displayAbbreviationContinuations.
    std::string displayAbbreviation;
    PrintData displayAbbreviationPrintData;
    PositionData displayAbbreviationPositionData;

    // The pieces of the displayed abbreviation that follow displayAbbreviation, in order, such as
    // the flat and the " Cl." of "Bb Cl.".
    std::vector<NameDisplaySegment> displayAbbreviationContinuations;

    // Names of this <score-part>'s repeatable <group> elements. MusicXML documentation:
    // "The group element allows the use of different versions of the part for different
    // purposes. Typical values include score, parts, sound, and data." In practice this is
    // an implementation detail of some notation software (e.g. Finale), which uses it to
    // tag which exported/extracted version of a part a <score-part> entry represents.
    //
    // This is NOT the "real"/visual part grouping mechanism -- braces and brackets tying
    // staves together on the page are PartGroupData (see ScoreData::partGroups), a
    // completely different element (<part-group>, declared in <part-list> around a run of
    // <score-part> entries, not inside one).
    std::vector<std::string> groups;

    // The instrument that plays the part. See InstrumentData.
    InstrumentData instrumentData;

    // More instruments that play this part alongside instrumentData, such as the separate drums of a
    // drum kit. Give each one a uniqueId so that notes can name it in NoteData::instruments. Most
    // parts leave this empty.
    std::vector<InstrumentData> additionalInstruments;

    /// The initial transposition for the part. If the music entered into the part is not in
    /// concert pitch, then this field is used to specify the transposition that is in-
    /// effect. Note, MusicXML encodes transposition in the measure data, not in the part
    /// data. Here we offer a convenient way to set the transposition in the first measure of
    /// the part. Subsequent transposition changes are not currently supported by mx::api.
    std::optional<TransposeData> transposition;

    // Most users can ignore this; leave it false. MusicXML states a part's staff count in
    // <staves>, which it needs only when the part has more than one staff. A part with no
    // <staves> has one. mx writes the element whenever the part has more than one staff, so
    // this only controls the redundant <staves>1</staves> on a single-staff part. Reading a
    // file sets it when the source spelled that out. Ignored when there is more than one staff.
    bool writeSingleStaffCount = false;

    std::vector<MeasureData> measures;

    // The displayed name as plain text, with any accidental signs written as letters, such as
    // "Clarinet in Bb". See toPlainText in NameDisplayData.h.
    inline std::string displayNameText() const
    {
        return toPlainText(displayName, displayNameContinuations);
    }

    // The displayed abbreviation as plain text, such as "Bb Cl.".
    inline std::string displayAbbreviationText() const
    {
        return toPlainText(displayAbbreviation, displayAbbreviationContinuations);
    }

    // MusicXML requires <part-name>, but real files often leave it empty and place the
    // human-readable name only in <part-name-display>. These return the name to show: `name` when
    // it is not empty, otherwise the displayed name as plain text (and likewise for the
    // abbreviation).
    inline std::string effectiveName() const
    {
        return !name.empty() ? name : displayNameText();
    }

    inline std::string effectiveAbbreviation() const
    {
        return !abbreviation.empty() ? abbreviation : displayAbbreviationText();
    }

    inline int getNumStaves() const
    {
        int numStaves = 0;

        for (const auto &measure : measures)
        {
            int temp = static_cast<int>(measure.staves.size());
            if (temp > numStaves)
            {
                numStaves = temp;
            }
        }

        return numStaves;
    }

    inline int getMaxVoice() const
    {
        int maxVoice = 0;

        for (const auto &measure : measures)
        {
            for (const auto &staff : measure.staves)
            {
                for (const auto &voice : staff.voices)
                {
                    int temp = static_cast<int>(voice.first);
                    if (temp > maxVoice)
                    {
                        maxVoice = temp;
                    }
                }
            }
        }

        return maxVoice;
    }
};

MXAPI_EQUALS_BEGIN(MidiData)
MXAPI_EQUALS_MEMBER(virtualLibrary)
MXAPI_EQUALS_MEMBER(virtualName)
MXAPI_EQUALS_MEMBER(writeEmptyVirtualInstrument)
MXAPI_EQUALS_MEMBER(device)
MXAPI_EQUALS_MEMBER(devicePort)
MXAPI_EQUALS_MEMBER(writeDeviceId)
MXAPI_EQUALS_MEMBER(name)
MXAPI_EQUALS_MEMBER(bank)
MXAPI_EQUALS_MEMBER(channel)
MXAPI_EQUALS_MEMBER(program)
MXAPI_EQUALS_MEMBER(unpitched)
MXAPI_EQUALS_MEMBER(volume)
MXAPI_EQUALS_MEMBER(isVolumeSpecified)
MXAPI_EQUALS_MEMBER(pan)
MXAPI_EQUALS_MEMBER(isPanSpecified)
MXAPI_EQUALS_MEMBER(elevation)
MXAPI_EQUALS_MEMBER(isElevationSpecified)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(MidiData);

MXAPI_EQUALS_BEGIN(InstrumentData)
MXAPI_EQUALS_MEMBER(uniqueId)
MXAPI_EQUALS_MEMBER(name)
MXAPI_EQUALS_MEMBER(abbreviation)
MXAPI_EQUALS_MEMBER(soundID)
MXAPI_EQUALS_MEMBER(soloOrEnsemble)
MXAPI_EQUALS_MEMBER(midiData)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(InstrumentData);

MXAPI_EQUALS_BEGIN(PartData)
MXAPI_EQUALS_MEMBER(uniqueId)
MXAPI_EQUALS_MEMBER(name)
MXAPI_EQUALS_MEMBER(abbreviation)
MXAPI_EQUALS_MEMBER(namePrintObject)
MXAPI_EQUALS_MEMBER(abbreviationPrintObject)
MXAPI_EQUALS_MEMBER(displayName)
MXAPI_EQUALS_MEMBER(displayNamePrintData)
MXAPI_EQUALS_MEMBER(displayNamePositionData)
MXAPI_EQUALS_MEMBER(displayNameContinuations)
MXAPI_EQUALS_MEMBER(displayAbbreviation)
MXAPI_EQUALS_MEMBER(displayAbbreviationPrintData)
MXAPI_EQUALS_MEMBER(displayAbbreviationPositionData)
MXAPI_EQUALS_MEMBER(displayAbbreviationContinuations)
MXAPI_EQUALS_MEMBER(groups)
MXAPI_EQUALS_MEMBER(instrumentData)
MXAPI_EQUALS_MEMBER(additionalInstruments)
MXAPI_EQUALS_MEMBER(transposition)
MXAPI_EQUALS_MEMBER(writeSingleStaffCount)
MXAPI_EQUALS_MEMBER(measures)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(PartData);
} // namespace api
} // namespace mx
