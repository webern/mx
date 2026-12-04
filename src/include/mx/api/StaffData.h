// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/ClefData.h"
#include "mx/api/DirectionData.h"
#include "mx/api/KeyData.h"
#include "mx/api/LineDetailData.h"
#include "mx/api/MeasureRepeatData.h"
#include "mx/api/SlashNotation.h"
#include "mx/api/StaffTuningData.h"
#include "mx/api/VoiceData.h"

#include <optional>
#include <vector>

namespace mx
{
namespace api
{
// Whether a tablature staff shows the fret of each note as a number (0, 1, 2) or as a letter (a, b,
// c). Lute tablature is the usual home of letters.
enum class ShowFrets
{
    unspecified,
    numbers,
    letters
};

class StaffData
{
  public:
    int staffLines = VALUE_UNSPECIFIED;

    // How individual staff lines are drawn, one entry for each line that differs from the rest, in
    // the order they are written. MusicXML only allows these alongside a line count, so set
    // staffLines on the same measure; without it the entries are not written. Like staffLines, set
    // it on the measure where the change takes effect and leave it empty on the measures after it.
    std::vector<LineDetailData> lineDetails;

    // What each string of a tablature staff is tuned to, one entry per string, written in this order.
    // Like staffLines, set it on the measure where the tuning takes effect (usually the first) and
    // leave it empty on the measures after it.
    std::vector<StaffTuningData> staffTunings;

    // The fret where a capo is placed on a tablature staff. The staffTunings are still the tuning of
    // the open strings without the capo. Like staffLines, set it on the measure where the capo is
    // placed and leave it empty on the measures after it.
    std::optional<int> capo;

    // Whether the frets of this tablature staff are shown as numbers or letters. MusicXML assumes
    // numbers when it is not specified. Like staffLines, set it on the measure where it takes effect
    // and leave it unspecified on the measures after it.
    ShowFrets showFrets = ShowFrets::unspecified;

    // Specifies the staff space size relative the the global staff space size
    double staffSize = DOUBLE_UNSPECIFIED;

    // Specifies the scaling of the notation. The MusicXml spec calls out the case
    // of percussion staves with wider spaced lines as an example where this differs
    // from staffSize. For example it might be staffSize=150, staffScaling = 100.
    double staffScaling = DOUBLE_UNSPECIFIED;

    // Where in the measure the changes to the staff settings above, from staffLines to
    // staffScaling, take effect, in ticks from the start of the measure. 0, the default, puts the
    // change at the barline. A later tick changes the staff partway through the measure, for
    // example a staff that drops to zero lines on beat 3; before that tick the staff keeps the
    // settings it had in the previous measure. These changes all happen together at this one
    // position.
    //
    // This is a simplified subset of what MusicXML allows. A staff can have only one staff-details
    // change per measure, and all of these settings share this one tick. So a staff that changes
    // these settings at different points in a measure, or more than once in a measure, cannot be
    // represented. When reading such a file, the later change wins and the earlier one is reported
    // as dropped. We chose this because we have not seen exporters or real scores do either: our
    // test files have three changes partway through a measure, in two files, and none changes twice
    // in one measure. WARNING: this behavior may change in the future if more comprehensive support
    // is requested.
    int staffDetailsTickTimePosition = 0;

    std::vector<ClefData> clefs;

    // for the use case where key signatures
    // must differ per staff, use this vector.
    // otherwise use the keys vector in
    // MeasureData to apply a key to all staves
    std::vector<KeyData> keys;
    std::vector<DirectionData> directions;
    std::map<int, VoiceData> voices;

    // Present when this measure of the staff is drawn as a repeat sign (%) instead of its notes.
    // Set it on every measure the sign covers; see MeasureRepeatData.
    std::optional<MeasureRepeatData> measureRepeat;

    // The stretches of this measure of the staff that are drawn as slashes or as beat repeats, in
    // tick order. A stretch that continues from the previous measure starts at tick 0; see
    // SlashNotationChoice.
    std::vector<SlashNotationChoice> slashNotation;
};

inline bool voicesAreEqual(const std::map<int, VoiceData> &l, const std::map<int, VoiceData> &r)
{
    if (l.size() != r.size())
    {
        return false;
    }
    auto li = l.cbegin();
    auto ri = r.cbegin();
    auto le = l.cend();
    for (; li != le; ++li, ++ri)
    {
        if (li->first != ri->first)
        {
            return false;
        }
        else if (li->second != ri->second)
        {
            return false;
        }
    }
    return true;
}

MXAPI_EQUALS_BEGIN(StaffData)
MXAPI_EQUALS_MEMBER(staffLines)
MXAPI_EQUALS_MEMBER(lineDetails)
MXAPI_EQUALS_MEMBER(staffTunings)
MXAPI_EQUALS_MEMBER(capo)
MXAPI_EQUALS_MEMBER(showFrets)
MXAPI_DOUBLES_EQUALS_MEMBER(staffSize)
MXAPI_DOUBLES_EQUALS_MEMBER(staffScaling)
MXAPI_EQUALS_MEMBER(staffDetailsTickTimePosition)
MXAPI_EQUALS_MEMBER(clefs)
MXAPI_EQUALS_MEMBER(keys)
MXAPI_EQUALS_MEMBER(directions)
MXAPI_EQUALS_MEMBER(measureRepeat)
MXAPI_EQUALS_MEMBER(slashNotation)
if (!(voicesAreEqual(lhs.voices, rhs.voices)))
{
    MX_SHOW_UNEQUAL("StaffData", "voices");
    return false;
}
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(StaffData);
} // namespace api
} // namespace mx
