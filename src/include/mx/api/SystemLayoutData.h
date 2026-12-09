// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/AppearanceData.h"
#include "mx/api/LeftRight.h"
#include "mx/api/PageLayoutData.h"

#include <string>
#include <vector>

namespace mx
{
namespace api
{
/// The margins of a system and the space above it, in tenths. A system is one line of music across
/// the page, with all of its staves. In DefaultsData::systemLayout these set the values for every
/// system. In SystemData they change them for one system; anything left unset there comes from the
/// defaults. See "How page layout works" in LayoutData.h.
///
/// Each member is optional. Absent means it is not given here.
class SystemLayoutData
{
  public:
    /// The left and right margins of the system, in tenths. They are measured in from the page
    /// margins, so 0 means the system lines up with the page margin. A positive value indents the
    /// system, which is common for the first system of a score, and a negative value moves it out
    /// past the page margin.
    std::optional<LeftRight> margins;

    /// The space above the system, in tenths, from the bottom line of the system above to the top
    /// line of this one. The first system on a page does not have a system above it, so it uses
    /// topSystemDistance instead.
    OptionalDouble systemDistance;

    /// The space above the first system on a page, in tenths, from the page's top margin to the top
    /// line of the system. Only the first system on a page uses it.
    OptionalDouble topSystemDistance;

    /// Returns true if any of the members have values.
    inline bool isUsed() const
    {
        return margins || systemDistance || topSystemDistance;
    }

    explicit inline SystemLayoutData(std::optional<LeftRight> inMargins = std::nullopt,
                                     OptionalDouble inSystemDistance = std::nullopt,
                                     OptionalDouble inTopSystemDistance = std::nullopt)
        : margins(inMargins), systemDistance(inSystemDistance), topSystemDistance{inTopSystemDistance}
    {
    }
};

MXAPI_EQUALS_BEGIN(SystemLayoutData)
MXAPI_EQUALS_MEMBER(margins)
MXAPI_EQUALS_MEMBER(systemDistance)
MXAPI_EQUALS_MEMBER(topSystemDistance)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(SystemLayoutData);
} // namespace api
} // namespace mx
