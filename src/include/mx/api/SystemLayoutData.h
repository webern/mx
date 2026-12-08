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
/// Margins and spacing for staff systems.
class SystemLayoutData
{
  public:
    /// The left and right margins for the system, in tenths.
    std::optional<LeftRight> margins;

    /// Distance from bottom line of one system to top line of next system, in tenths.
    OptionalDouble systemDistance;

    /// Distance from the top margin of the page to the top line of the first staff on the page, in tenths.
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
