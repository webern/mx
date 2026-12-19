// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/HammerOnPullOffFunctions.h"
#include "mx/core/generated/HammerOnPullOff.h"
#include "mx/core/generated/NumberLevel.h"
#include "mx/core/generated/StartStop.h"
#include "mx/core/generated/Tenths.h"
#include "mx/impl/PositionFunctions.h"
#include "mx/impl/PrintFunctions.h"
#include "mx/impl/SpannerFunctions.h"

namespace mx
{
namespace impl
{
void parseHammerOnPullOff(const core::HammerOnPullOff &inElement, api::HammerOnPullOffType inType,
                          api::NoteAttachmentData &outAttachments)
{
    api::SpannerNumber number;
    if (inElement.number().has_value())
    {
        number = api::SpannerNumber(checkNumber(&inElement));
    }

    if (core::StartStop::start() == inElement.type())
    {
        api::HammerOnPullOffStart start{inType};
        start.number = number;
        start.text = inElement.value();
        start.positionData = getPositionData(inElement);
        start.printData = getPrintData(inElement);
        outAttachments.hammerOnPullOffStarts.emplace_back(std::move(start));
    }
    else
    {
        api::HammerOnPullOffStop stop{inType};
        stop.number = number;
        stop.positionData = getPositionData(inElement);
        outAttachments.hammerOnPullOffStops.emplace_back(std::move(stop));
    }
}

core::HammerOnPullOff writeHammerOnPullOffStart(const api::HammerOnPullOffStart &inStart,
                                                const std::optional<int> &inResolvedNumber)
{
    core::HammerOnPullOff element;
    element.setType(core::StartStop::start());
    if (inResolvedNumber.has_value())
    {
        element.setNumber(core::NumberLevel{*inResolvedNumber});
    }
    setAttributesFromPositionData(inStart.positionData, element);
    setAttributesFromPrintData(inStart.printData, element);
    element.setValue(inStart.text);
    return element;
}

core::HammerOnPullOff writeHammerOnPullOffStop(const api::HammerOnPullOffStop &inStop,
                                               const std::optional<int> &inResolvedNumber)
{
    core::HammerOnPullOff element;
    element.setType(core::StartStop::stop());
    if (inResolvedNumber.has_value())
    {
        element.setNumber(core::NumberLevel{*inResolvedNumber});
    }
    setAttributesFromPositionData(inStop.positionData, element);
    return element;
}
} // namespace impl
} // namespace mx
