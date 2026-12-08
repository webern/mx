// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/LineDetailData.h"
#include "mx/api/StaffTuningData.h"

#include <optional>
#include <vector>

namespace mx
{
namespace api
{
// What a staff is for, MusicXML's <staff-type>. An ossia staff shows music that can be played
// instead of the regular staff. An editorial staff also shows alternatives, added by an editor
// rather than the composer. A cue staff shows music from another part. An alternate staff shows
// the same music as the staff above it in another way, such as tablature under standard
// notation, and is not played back. regular is an ordinary staff. unspecified leaves the staff
// type as it was.
enum class StaffType
{
    unspecified,
    ossia,
    editorial,
    cue,
    alternate,
    regular
};

// Whether a tablature staff shows the fret of each note as a number (0, 1, 2) or as a letter (a, b,
// c). Lute tablature is the usual home of letters.
enum class ShowFrets
{
    unspecified,
    numbers,
    letters
};

// A change to how a staff is drawn, MusicXML's <staff-details>: how many lines it has and how they
// look, the tuning of a tablature staff, its size, and whether it is shown. Set only the settings
// that change here and leave the others empty; an empty setting keeps whatever was in effect
// before. To undo a change, add a later entry that sets the setting back, for example
// staffLines = 5 after a stretch with one line.
struct StaffDetailsData
{
    // Where in the measure the change takes effect, in ticks from the start of the measure. 0, the
    // default, is the barline. Before this tick the staff keeps the settings it had.
    int tickTimePosition = 0;

    // What the staff is for from here on. unspecified leaves it as it was.
    StaffType staffType = StaffType::unspecified;

    // How many lines the staff has.
    std::optional<int> staffLines;

    // How single lines are drawn, one entry for each line that differs from the rest. They describe
    // the lines of the staffLines in this same entry, so they are only written when staffLines is
    // set. A later entry that sets staffLines starts over with the lineDetails it carries:
    // staffLines = 5 with no lineDetails draws five plain lines.
    std::vector<LineDetailData> lineDetails;

    // What each string of a tablature staff is tuned to, one entry per string. Setting them
    // replaces the whole tuning.
    std::vector<StaffTuningData> staffTunings;

    // The fret where a capo is placed on a tablature staff. The staffTunings are still the tuning
    // of the open strings without the capo.
    std::optional<int> capo;

    // Whether the frets of a tablature staff are shown as numbers or letters. MusicXML assumes
    // numbers when it is not specified.
    ShowFrets showFrets = ShowFrets::unspecified;

    // The size of a staff space on this staff, as a percentage of the score's usual size. A cue
    // staff is often 75.
    std::optional<double> staffSize;

    // How large the notes and other symbols on the staff are drawn, as a percentage, when that
    // differs from staffSize. A percussion staff with widely spaced lines and normal-size notes
    // might have staffSize 150 and staffScaling 100. It is only written together with staffSize.
    std::optional<double> staffScaling;

    // Whether the staff is shown. no hides it, as a large score does with a part that has nothing
    // to play for a while; set it back to yes where the staff appears again.
    Bool printObject = Bool::unspecified;

    // Whether a hidden staff keeps its space on the page. yes leaves an empty gap where the staff
    // would be, which MusicXML calls a cutaway score. It matters only while printObject is no.
    Bool printSpacing = Bool::unspecified;
};

MXAPI_EQUALS_BEGIN(StaffDetailsData)
MXAPI_EQUALS_MEMBER(tickTimePosition)
MXAPI_EQUALS_MEMBER(staffType)
MXAPI_EQUALS_MEMBER(staffLines)
MXAPI_EQUALS_MEMBER(lineDetails)
MXAPI_EQUALS_MEMBER(staffTunings)
MXAPI_EQUALS_MEMBER(capo)
MXAPI_EQUALS_MEMBER(showFrets)
MXAPI_EQUALS_MEMBER(staffSize)
MXAPI_EQUALS_MEMBER(staffScaling)
MXAPI_EQUALS_MEMBER(printObject)
MXAPI_EQUALS_MEMBER(printSpacing)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(StaffDetailsData);
} // namespace api
} // namespace mx
