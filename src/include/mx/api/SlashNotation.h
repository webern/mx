// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/ColorData.h"
#include "mx/api/DurationData.h"
#include "mx/api/FontData.h"

#include <optional>
#include <variant>
#include <vector>

namespace mx
{
namespace api
{

// Slash notation: beats drawn as slashes instead of noteheads. Without stems there is one slash
// per beat, and the player chooses pitch and rhythm, as in a comping part. With stems the slashes
// show the rhythm but not the pitch, which is called rhythmic notation.
class SlashData
{
  public:
    // yes draws stemmed slashes that show the rhythm. no, or unspecified, draws one stemless slash
    // per beat.
    Bool useStems = Bool::unspecified;
};

MXAPI_EQUALS_BEGIN(SlashData)
MXAPI_EQUALS_MEMBER(useStems)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(SlashData);

// Beat repeats: each beat drawn as a slash sign meaning "play the previous beat again". The notes
// being repeated are still written out; the sign only changes how they are displayed.
class BeatRepeatData
{
  public:
    // The number of slashes in the beat-repeat sign. Leave it absent for the usual sign. Values
    // below 1 are written as 1.
    std::optional<int> slashes;
};

MXAPI_EQUALS_BEGIN(BeatRepeatData)
MXAPI_EQUALS_MEMBER(slashes)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(BeatRepeatData);

// A stretch of one staff drawn as slashes (SlashData) or as beat repeats (BeatRepeatData). The
// notes of the stretch are still written out in the staff's voices; this only changes how they are
// displayed.
//
// Each entry covers the ticks from tickTimePosition up to stopTickTimePosition. An entry without a
// stop tick runs to the barline. It continues into the next measure when that measure's first
// entry starts at tick 0 and is equal to it apart from the ticks; otherwise the stretch ends at the
// barline. A stretch that lasts several measures therefore has one entry in each of them:
//
//   measure 1:  { slash, tick 8 }            stems off from the third beat to the barline
//   measure 2:  { slash, tick 0 }            the whole measure
//   measure 3:  { slash, tick 0, stop 4 }    the first beat only
//
// A staff can hold several entries in one measure, in tick order and not overlapping. For example,
// a 4/4 measure where beats 2 and 4 repeat the beat before them:
//
//   { BeatRepeatData{}, tick 4, stop 8 }, { BeatRepeatData{}, tick 12 }   (4 ticks per quarter)
//
// Defaults to stemless slash notation starting at tick 0.
class SlashNotationChoice
{
  public:
    enum class Kind
    {
        slash,
        beatRepeat
    };

    // Where the stretch begins, in ticks from the start of the measure.
    int tickTimePosition = 0;

    // Where the stretch ends, in ticks from the start of the measure: the first tick drawn in
    // normal notation again. Leave it absent for a stretch that runs to the barline. A stop at or
    // before tickTimePosition is written at tickTimePosition.
    std::optional<int> stopTickTimePosition;

    // The note value that one slash or one beat repeat stands for, with beatDots dots. Leave it
    // unspecified to use the beat of the time signature. beatDots is only written along with a
    // beatDurationName.
    DurationName beatDurationName = DurationName::unspecified;
    int beatDots = 0;

    // yes draws the dots of a dotted beat on the slashes or beat-repeat signs. Stemmed slashes
    // (SlashData::useStems yes) do not use it.
    Bool useDots = Bool::unspecified;

    // Voices of this staff that stay in normal notation while the rest of the staff is drawn as
    // slashes or beat repeats, given by their keys in StaffData::voices.
    std::vector<int> exceptVoices;

    // The font and color of the slashes or beat-repeat signs. Leave them at their defaults to let
    // the notation program choose. Only the font family, style, size and weight are used.
    FontData fontData;
    std::optional<ColorData> color;

    // Stemless slash notation.
    SlashNotationChoice();

    SlashNotationChoice(SlashData value);
    SlashNotationChoice(BeatRepeatData value);

    Kind kind() const;
    bool isSlash() const;
    bool isBeatRepeat() const;

    // Returns a copy of the SlashData. Check isSlash() first: for beat repeats a default SlashData
    // is returned.
    SlashData slash() const;

    // Returns a copy of the BeatRepeatData. Check isBeatRepeat() first: for slash notation a
    // default BeatRepeatData is returned.
    BeatRepeatData beatRepeat() const;

    bool operator==(const SlashNotationChoice &other) const;

  private:
    std::variant<SlashData, BeatRepeatData> myValue;
};

MXAPI_NOT_EQUALS_AND_VECTORS(SlashNotationChoice);

} // namespace api
} // namespace mx
