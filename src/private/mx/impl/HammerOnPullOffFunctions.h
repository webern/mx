// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/HammerOnPullOffData.h"
#include "mx/api/NoteAttachmentData.h"

#include <optional>

namespace mx
{
namespace core
{
class HammerOnPullOff;
}

namespace impl
{
// Reads one <hammer-on> or <pull-off> element (a child of a note's <technical>) into whichever
// start/stop vector on outAttachments matches its type attribute. <hammer-on> and <pull-off> share
// one core type, so the caller says which element inElement came from.
void parseHammerOnPullOff(const core::HammerOnPullOff &inElement, api::HammerOnPullOffType inType,
                          api::NoteAttachmentData &outAttachments);

// The number written is the one the SpannerResolver pass resolved for the object.
core::HammerOnPullOff writeHammerOnPullOffStart(const api::HammerOnPullOffStart &inStart,
                                                const std::optional<int> &inResolvedNumber);
core::HammerOnPullOff writeHammerOnPullOffStop(const api::HammerOnPullOffStop &inStop,
                                               const std::optional<int> &inResolvedNumber);
} // namespace impl
} // namespace mx
