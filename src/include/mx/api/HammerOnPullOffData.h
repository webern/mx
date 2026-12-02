// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/PositionData.h"
#include "mx/api/PrintData.h"
#include "mx/api/SpannerNumber.h"

#include <string>

namespace mx
{
namespace api
{
// Hammer-ons and pull-offs are fretted-instrument techniques that connect two notes, usually drawn
// as a small slur with an "H" or a "P" over it. A hammer-on sounds the second note by bringing a
// finger down onto the string; a pull-off sounds it by pulling a finger off the string. Both are
// notated the same way, so they share one start/stop shape and this type tells them apart.
//
// A hammer-on or pull-off is a pair: a start on the first note and a stop on the second. When one
// note both ends a hammer-on and begins the next one, put a stop and a start on that note.
enum class HammerOnPullOffType
{
    unspecified,
    hammerOn,
    pullOff
};

struct HammerOnPullOffStart
{
    HammerOnPullOffType hammerOnPullOffType;
    SpannerNumber number;

    // The label printed with the slur, usually "H" or "P". Leave it empty to let the program
    // that draws the score decide how to label it.
    std::string text;

    PositionData positionData; // includes whether it is drawn above or below the staff
    PrintData printData;       // the label's font and color

    HammerOnPullOffStart(HammerOnPullOffType inHammerOnPullOffType)
        : hammerOnPullOffType{inHammerOnPullOffType}, number{}, text{}, positionData{}, printData{}
    {
    }
};

// The label, font and color belong to the start.
struct HammerOnPullOffStop
{
    HammerOnPullOffType hammerOnPullOffType;
    SpannerNumber number;
    PositionData positionData;

    HammerOnPullOffStop(HammerOnPullOffType inHammerOnPullOffType)
        : hammerOnPullOffType{inHammerOnPullOffType}, number{}, positionData{}
    {
    }
};

MXAPI_EQUALS_BEGIN(HammerOnPullOffStart)
MXAPI_EQUALS_MEMBER(hammerOnPullOffType)
MXAPI_EQUALS_MEMBER(number)
MXAPI_EQUALS_MEMBER(text)
MXAPI_EQUALS_MEMBER(positionData)
MXAPI_EQUALS_MEMBER(printData)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(HammerOnPullOffStart);

MXAPI_EQUALS_BEGIN(HammerOnPullOffStop)
MXAPI_EQUALS_MEMBER(hammerOnPullOffType)
MXAPI_EQUALS_MEMBER(number)
MXAPI_EQUALS_MEMBER(positionData)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(HammerOnPullOffStop);
} // namespace api
} // namespace mx
