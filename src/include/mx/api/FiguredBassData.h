// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/FootnoteData.h"
#include "mx/api/Id.h"
#include "mx/api/LevelData.h"
#include "mx/api/PositionData.h"
#include "mx/api/PrintData.h"

#include <optional>
#include <string>
#include <vector>

namespace mx
{
namespace api
{
// Whether a figure's continuation line begins, carries on through, or ends at this figure.
// unspecified is a bare <extend/>: the line is drawn without saying whether it begins, continues,
// or ends here.
enum class FigureExtendType
{
    unspecified,
    start,
    continue_,
    stop
};

// The continuation line drawn after a figure, showing that the figure still holds over the bass
// notes that follow.
struct FigureExtend
{
    FigureExtendType type;

    FigureExtend() : type{FigureExtendType::unspecified}
    {
    }
};

MXAPI_EQUALS_BEGIN(FigureExtend)
MXAPI_EQUALS_MEMBER(type)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(FigureExtend);

// A single <figure> within a <figured-bass>. Each part is optional; an empty string means the
// corresponding child element (<prefix>, <figure-number>, <suffix>) is absent.
class FigureData
{
  public:
    std::string prefix;
    std::string figureNumber;
    std::string suffix;
    // The figure's continuation line. Absent when the figure does not have one.
    std::optional<FigureExtend> extend;

    // The editorial status of this one figure (see LevelData), for example a figure the editor
    // added, drawn in brackets.
    std::optional<LevelData> level;

    // Editorial commentary about this one figure, printed as a footnote (see FootnoteData).
    std::optional<FootnoteData> footnote;

    FigureData() : prefix{}, figureNumber{}, suffix{}, extend{}, level{}, footnote{}
    {
    }
};

MXAPI_EQUALS_BEGIN(FigureData)
MXAPI_EQUALS_MEMBER(prefix)
MXAPI_EQUALS_MEMBER(figureNumber)
MXAPI_EQUALS_MEMBER(suffix)
MXAPI_EQUALS_MEMBER(extend)
MXAPI_EQUALS_MEMBER(level)
MXAPI_EQUALS_MEMBER(footnote)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(FigureData);

// The MusicXML <figured-bass> element: an ordered list of figures plus optional parentheses and an
// optional duration. Figured bass takes its position from the first regular note that follows it in
// score order, so it does not carry a tick position of its own here; it is attached to the
// DirectionData whose tickTimePosition locates it.
class FiguredBassData
{
  public:
    std::vector<FigureData> figures;
    // parentheses around the whole figured-bass group. unspecified means the attribute is absent
    // (MusicXML treats absent as "no").
    Bool parentheses;
    // How long the figures last, in ticks (the optional <duration>). A value less than 0 means
    // 'unspecified' (no duration child). When the figures change under one long note, give each
    // figured bass a duration that lasts until the next one. MusicXML does not have another way to say
    // when they change, so other programs may put a figured bass in the wrong place without it.
    int durationTimeTicks;

    // The <figured-bass> element's id attribute (see Id.h).
    std::optional<Id> id;

    // Where the whole stack of figures is drawn, in tenths of a staff space. defaultX is measured
    // from the start of the measure, and defaultY from the top line of the staff. placement puts
    // the figures above or below the staff; figured bass is usually drawn below. Set the matching
    // is...Specified flag along with each value. Leave this alone to let the program place the
    // figures.
    PositionData positionData;

    // How the figures look: font, color, and whether they are printed at all. A printObject of `no`
    // hides the figures while keeping them in the music. Leave this alone for the program's usual
    // appearance.
    PrintData printData;

    // The editorial status of the whole figured bass (see LevelData), for example figures the
    // editor supplied where the source does not have any.
    std::optional<LevelData> level;

    // Editorial commentary about the whole figured bass, printed as a footnote (see FootnoteData).
    std::optional<FootnoteData> footnote;

    FiguredBassData()
        : figures{}, parentheses{Bool::unspecified}, durationTimeTicks{VALUE_UNSPECIFIED}, id{}, positionData{},
          printData{}, level{}, footnote{}
    {
    }
};

MXAPI_EQUALS_BEGIN(FiguredBassData)
MXAPI_EQUALS_MEMBER(figures)
MXAPI_EQUALS_MEMBER(parentheses)
MXAPI_EQUALS_MEMBER(durationTimeTicks)
MXAPI_EQUALS_MEMBER(id)
MXAPI_EQUALS_MEMBER(positionData)
MXAPI_EQUALS_MEMBER(printData)
MXAPI_EQUALS_MEMBER(level)
MXAPI_EQUALS_MEMBER(footnote)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(FiguredBassData);

} // namespace api
} // namespace mx
