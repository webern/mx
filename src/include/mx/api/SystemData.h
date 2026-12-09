// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/SystemLayoutData.h"

namespace mx
{
namespace api
{
/// One system's entry in ScoreData::layout: a system break, and changes to the layout of the
/// system that its measure is on. A system is one line of music across the page. The changes
/// apply to that system only, and the next system goes back to DefaultsData::systemLayout. See
/// "How page layout works" in LayoutData.h.
class SystemData
{
  public:
    /// `yes` makes this measure the first measure of a new system. `no` asks the reading program
    /// not to start a new system here. `unspecified` leaves it to the program.
    Bool newSystem;

    /// Changes to the margins and spacing of this one system. Anything left unset comes from
    /// DefaultsData::systemLayout.
    SystemLayoutData layout;

    /// Returns true if any of the members of SystemData have values.
    inline bool isUsed() const
    {
        return newSystem != Bool::unspecified || layout.isUsed();
    }

    /// Explicit constructor.
    inline explicit SystemData(Bool inSystemBreak, SystemLayoutData inLayout = SystemLayoutData{})
        : newSystem{inSystemBreak}, layout{std::move(inLayout)}
    {
    }

    /// Default constructor.
    SystemData() : SystemData{Bool::unspecified}
    {
    }
};

MXAPI_EQUALS_BEGIN(SystemData)
MXAPI_EQUALS_MEMBER(newSystem)
MXAPI_EQUALS_MEMBER(layout)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(SystemData);
} // namespace api
} // namespace mx
