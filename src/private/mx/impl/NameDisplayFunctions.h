// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/NameDisplayData.h"
#include "mx/impl/DiagnosticsContext.h"

#include <optional>

namespace mx
{
namespace core
{
class NameDisplay;
class PackContext;
class PartName;
class GroupName;
} // namespace core
} // namespace mx

namespace mx
{
namespace impl
{
// The display element as a NameDisplayData: one segment per child, in order.
api::NameDisplayData readNameDisplayData(const core::NameDisplay &nameDisplay);

// A name element's deprecated formatting as a NameDisplayData of one text segment, or nullopt
// when the element has none. Works for core::PartName and core::GroupName. MusicXML 2.0 moved
// this formatting to the display elements, so reading it here lets the next write put it there.
// justify is not kept.
template <typename NAME_ELEMENT>
std::optional<api::NameDisplayData> readDeprecatedNameFormatting(const NAME_ELEMENT &nameElement);

// The display element for a NameDisplayData. Reports a diagnostic at location for an invalid
// smufl name.
core::NameDisplay makeNameDisplay(const api::NameDisplayData &nameDisplayData, const DiagnosticsContext &diagnostics,
                                  const api::Location &location, core::PackContext &packContext);
} // namespace impl
} // namespace mx
