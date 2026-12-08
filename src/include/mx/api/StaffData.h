// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/ClefData.h"
#include "mx/api/DirectionData.h"
#include "mx/api/KeyData.h"
#include "mx/api/MeasureRepeatData.h"
#include "mx/api/SlashNotation.h"
#include "mx/api/StaffDetailsData.h"
#include "mx/api/VoiceData.h"

#include <optional>
#include <vector>

namespace mx
{
namespace api
{
class StaffData
{
  public:
    // The changes to how this staff is drawn, in tick order with at most one entry for each tick.
    // Like a clef, an entry goes in the measure where the change happens and is not repeated in
    // the measures after it. See StaffDetailsData.
    std::vector<StaffDetailsData> staffDetails;

    // The space above this staff on the system that starts at this measure, in tenths: from the
    // bottom line of the staff above to the top line of this one. For the top staff of a part, the
    // staff above is the bottom staff of the part above it. It applies to that one system and is
    // ignored for the top staff of a system. A value holds for the rest of its system, so absent
    // means the value set in an earlier measure of the same system is still in effect. If no
    // measure of the system sets one, the score's defaults apply (DefaultsData::staffDistance and
    // DefaultsData::staffDistances).
    std::optional<double> staffDistance;

    // The clef changes of this staff in this measure, in tick order.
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
MXAPI_EQUALS_MEMBER(staffDetails)
MXAPI_EQUALS_MEMBER(staffDistance)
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
