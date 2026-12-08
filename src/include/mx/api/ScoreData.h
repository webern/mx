// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/DefaultsData.h"
#include "mx/api/EncodingData.h"
#include "mx/api/LayoutData.h"
#include "mx/api/PageData.h"
#include "mx/api/PageImageData.h"
#include "mx/api/PageTextData.h"
#include "mx/api/PartData.h"
#include "mx/api/PartGroupData.h"
#include "mx/api/SystemData.h"

#include <map>
#include <optional>
#include <vector>

namespace mx
{
namespace api
{
// Frozen for source compatibility; read-side informational only. The reader
// sets ThreePointZero iff the parsed document's declared version string is
// exactly "3.0". This field no longer influences output: mx writes MusicXML
// 4.0 documents, and the written root version attribute is always "4.0".
enum class MusicXmlVersion
{
    unspecified,
    ThreePointZero,
};

// A copyright or other rights notice for the score, such as a public-domain release or a notice
// that covers only the words or only the music. MusicXML calls this <rights>.
class RightsData
{
  public:
    // The statement as it should be printed, for example "Copyright © 2006 Douglas Anderson".
    std::string text;

    // What the statement covers. MusicXML suggests "music", "words" and "arrangement" and allows
    // any other word. Unset by default, which means the statement does not say. MusicXML only
    // asks for a type when a score has more than one statement.
    std::optional<std::string> type;
};

MXAPI_EQUALS_BEGIN(RightsData)
MXAPI_EQUALS_MEMBER(text)
MXAPI_EQUALS_MEMBER(type)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(RightsData);

// A person credited for the score, such as its composer, a poet or a translator. MusicXML calls
// this <creator>.
class CreatorData
{
  public:
    // The person's name as it should be credited, for example "Walter Scott".
    std::string name;

    // What they did for the score. MusicXML suggests "composer", "lyricist" and "arranger" and
    // allows any other word, such as "poet", "translator" or "transcriber". Unset by default,
    // which means the credit does not say.
    std::optional<std::string> type;
};

MXAPI_EQUALS_BEGIN(CreatorData)
MXAPI_EQUALS_MEMBER(name)
MXAPI_EQUALS_MEMBER(type)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(CreatorData);

// ScoreData is the root of mx::api's data model: a parsed MusicXML score,
// exposed as score-level metadata (title, composer, encoding, layout
// defaults, etc.) plus the parts that make up the music itself.
//
// The path down to notes and their timing: ScoreData::parts (PartData) ->
// PartData::measures (MeasureData) -> MeasureData::staves (StaffData) ->
// StaffData::voices (VoiceData, keyed by voice number) -> VoiceData::notes
// (NoteData). For a worked example of walking this hierarchy and computing
// each note's absolute tick position, see
// src/private/mx/examples/IterateNotesAndTiming.cpp in the mx repo.
class ScoreData
{
  public:
    ScoreData();
    MusicXmlVersion musicXmlVersion;

    // Read side, verbatim preservation: exactly what the parsed root's
    // version attribute carried, empty if absent. Not used when writing.
    std::string declaredMusicXmlVersion;
    std::string musicXmlType;
    std::string workTitle;
    std::string workNumber;
    std::string movementTitle;
    std::string movementNumber;

    // The people credited for the score as its composer, lyricist, arranger and publisher, each
    // written as a <creator> of that type. When a score credits several people in one role, these
    // hold the first. When no one is credited as composer, the first credit that does not name its
    // role counts as the composer. Leave a field empty when the score does not credit anyone in
    // that role.
    std::string composer;
    std::string lyricist;
    std::string arranger;
    std::string publisher;

    // Everyone else credited for the score, in order: for example a poet, a translator, a
    // transcriber, or a second arranger. Empty when the four fields above say it all, which is
    // the usual case. Fill those four fields first: an entry here in one of their roles is still
    // written when its field is empty, but when the file is read again it fills that field. An
    // entry with no role does the same for composer when no one is credited as composer.
    std::vector<CreatorData> additionalCreators;

    // The score's rights statement, usually its copyright notice. When a score has several, this is
    // the first one, whatever it covers. Leave it empty when the score does not have one. MusicXML
    // calls this <rights>.
    std::string copyright;

    // What kind of statement `copyright` is, or what it covers: "copyright" (the default), or for
    // example "music" or "words". Unset when the statement does not say.
    std::optional<std::string> copyrightType;

    // The rights statements that follow `copyright`, in order: for example separate notices for
    // the words and the music, or a later public-domain release. Empty when the score has one
    // statement, which is the usual case. Set `copyright` first: if it is empty, these are still
    // written, but when the file is read again the first of them becomes `copyright`.
    std::vector<RightsData> additionalRights;

    // Where the music came from: the edition, manuscript, or other publication this score was
    // made from. This is MusicXML's <source> element. It names the origin of the music, not of
    // the file. Leave it empty when the score does not name one.
    std::optional<std::string> source;

    EncodingData encoding;
    std::vector<PageTextData> pageTextItems;

    /// `<credit-image>` items. Each corresponds to a `<credit>` whose
    /// content is an image rather than text.
    std::vector<PageImageData> pageImageItems;

    /// Specifies the scaling factor (`tenths` and `millimeters`), the default page sizes and margins, and the
    /// default system spacing and margins. Corresponds to the `<defaults>` MusicXML element. (Note this field
    /// used to be named `layout` and was renamed to `defaults` in v0.5.0.)
    DefaultsData defaults;

    /// True when the score is written in concert pitch, with every instrument shown at the pitch it
    /// sounds, even though the players read transposed parts. MusicXML calls this
    /// `<concert-score>`. In a concert score, a transposing instrument's part is described by the
    /// ForPartData entries on its measures rather than by TransposeData. TransposeData is only used
    /// for octave transpositions, such as a piccolo's, which a concert score still shows; the writer
    /// reports any other transposition as a diagnostic, without changing it.
    ///
    /// A score that has any ForPartData is always written as a concert score, so you only need to
    /// set this for a concert score without transposing instruments.
    bool concertScore;

    std::vector<PartData> parts;
    std::vector<PartGroupData> partGroups;

    /// The score's time resolution: how many ticks make up one quarter note. Every
    /// `tickTimePosition` and duration in the score uses this one scale. MusicXML's `<divisions>`
    /// is per part and can change within a part, even mid-measure; when reading, mx uses the
    /// least common multiple of every `<divisions>` in the file and converts each part to it.
    /// When writing, every part gets this one value. A file whose parts use different
    /// `<divisions>` therefore reads and writes back with one `<divisions>` and rescaled
    /// durations and offsets; the music is the same.
    ///
    /// Choose a value with enough factors for the durations you need (the default accommodates
    /// tuplets through septuplets). Zero means the score does not have a time resolution: no
    /// durations exist anywhere, and no `<divisions>` is written.
    int ticksPerQuarter;

    /// Specifies page breaks, system breaks, and changes to system and page layout. Global/default page and
    /// system layout settings should be set in `defaults`. MeasureIndex is the index of the measure in which
    /// the layout/break is applied. For example, a newPage at MeasureIndex 10 indicates that measure index 10
    /// will be the first measure on a new page. `layout` corresponds to the `<print>` MusicXML element. (Note:
    /// prior to v0.5.0 we had `std::set<SystemData> systems`. The `layout` map replaces `systems`.)
    ///
    /// Following MusicXML convention, system and page breaks apply to every part. Spacing and page settings
    /// belong to the whole score, so they are written once, in the top part.
    /// The space between staves belongs to each part and is set on its staves: see
    /// StaffData::staffDistance.
    std::map<MeasureIndex, LayoutData> layout;

    int getNumMeasures() const;
    int getNumStavesPerSystem() const;

    /// sorts all of the events, directions, etc.
    /// it is good to call this before writing to xml.
    void sort();
};

std::vector<PartData>::iterator findPart(std::vector<PartData> &inParts, const std::string &inPartId);

MXAPI_EQUALS_BEGIN(ScoreData)
MXAPI_EQUALS_MEMBER(musicXmlVersion)
MXAPI_EQUALS_MEMBER(declaredMusicXmlVersion)
MXAPI_EQUALS_MEMBER(musicXmlType)
MXAPI_EQUALS_MEMBER(workTitle)
MXAPI_EQUALS_MEMBER(workNumber)
MXAPI_EQUALS_MEMBER(movementTitle)
MXAPI_EQUALS_MEMBER(movementNumber)
MXAPI_EQUALS_MEMBER(composer)
MXAPI_EQUALS_MEMBER(lyricist)
MXAPI_EQUALS_MEMBER(arranger)
MXAPI_EQUALS_MEMBER(publisher)
MXAPI_EQUALS_MEMBER(additionalCreators)
MXAPI_EQUALS_MEMBER(copyright)
MXAPI_EQUALS_MEMBER(copyrightType)
MXAPI_EQUALS_MEMBER(additionalRights)
MXAPI_EQUALS_MEMBER(source)
MXAPI_EQUALS_MEMBER(encoding)
MXAPI_EQUALS_MEMBER(pageTextItems)
MXAPI_EQUALS_MEMBER(pageImageItems)
MXAPI_EQUALS_MEMBER(defaults)
MXAPI_EQUALS_MEMBER(concertScore)
MXAPI_EQUALS_MEMBER(parts)
MXAPI_EQUALS_MEMBER(partGroups)
MXAPI_EQUALS_MEMBER(ticksPerQuarter)
MXAPI_EQUALS_MEMBER(layout)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(ScoreData);
} // namespace api
} // namespace mx
