// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/BarlineData.h"
#include "mx/api/ColorData.h"
#include "mx/api/FontData.h"
#include "mx/api/ForPartData.h"
#include "mx/api/Id.h"
#include "mx/api/KeyData.h"
#include "mx/api/NameDisplayData.h"
#include "mx/api/PartSymbolData.h"
#include "mx/api/StaffData.h"
#include "mx/api/TimeChoice.h"
#include "mx/api/TransposeData.h"

#include <map>
#include <optional>
#include <string>

namespace mx
{
namespace api
{
// This typedef helps readability in a few places such as the layout map in ScoreData.
using MeasureIndex = int;

class MeasureData
{
  public:
    // this is the notes and other music data
    std::vector<StaffData> staves;

    // The measure's time signature (applies to all staves).
    //
    // Breaking change: this used to be TimeSignatureData but was changed to TimeChoice
    TimeChoice timeSignature;

    // Only use this if you need different time signatures on different staves. Normally empty;
    // keyed by staff index, one entry per staff-scoped <time number="N"> override.
    // Effective-time- signature rule: for a given staff, an entry here whose key matches wins;
    // otherwise fall back to the singular timeSignature above.
    std::map<int, TimeChoice> staffTimeSignatures;

    // an empty measureNumber indicates a normal measure number (i.e. the measure's index + 1). only
    // read or write to this field when handling overridden measure numbers
    //
    // MusicXML Documentation:
    // In partwise files, the number attribute should be the same for measures in different parts
    // that share the same left barline. While the number attribute is often numeric, it does not
    // have to be. Non-numeric values are typically used together with the implicit or
    // non-controlling attributes being set to "yes".For a pickup measure, the number attribute is
    // typically set to "0" and the implicit attribute is typically set to "yes".Further details
    // about measure numbering can be defined using the measure-numbering element.
    std::string number;

    // The measure number as it should appear on the page, when that differs from the 'number'
    // above. 'number' identifies the measure (and aligns it with the same measure in other parts),
    // while this is purely what the engraver prints. Set it when the printed numbering does not
    // follow the identifying numbering -- a second ending that restarts at 8, an editor's numbering
    // like "12a", or a rehearsal-driven relabeling. Leave it absent and the printed number is the
    // 'number' value. An empty string is not written; use implicit = Bool::yes to suppress the
    // number entirely, which is also what makes engravers ignore this field.
    std::optional<std::string> displayedNumber;

    // The measure-numbering-value type describes how measure numbers are displayed on this part:
    // no numbers, numbers every measure, or numbers every system.
    MeasureNumbering measureNumbering;

    // Rare <measure-numbering> attributes, meaningful only when measureNumbering !=
    // unspecified. multipleRestAlways forces the number to show even when a multi-measure rest
    // starts mid-system; multipleRestRange shows the first-last range instead of just the first
    // measure's number.
    Bool measureNumberingMultipleRestAlways;
    Bool measureNumberingMultipleRestRange;

    // The <measure-numbering system="..."> attribute; see SystemRelation.
    SystemRelation measureNumberingSystemRelation;

    // Which staff of the part the measure number is vertically positioned against, zero-based from
    // the top staff. Meaningful only when measureNumbering != unspecified. Absent means the top staff.
    std::optional<int> measureNumberingStaffIndex;

    // The part name, and the abbreviated name, shown at the left of the system from this measure
    // onward, in place of PartData::displayName and PartData::displayAbbreviation. Set them where
    // a player changes instrument, or where the part starts using its abbreviation. The name is
    // shown at the next system that begins at or after this measure.
    std::optional<NameDisplayData> partNameDisplay;
    std::optional<NameDisplayData> partAbbreviationDisplay;

    // a number greater than zero indicates that this measure is the beginning of a mult-measure
    // rest that will last for the indicated number of measures. following measures will be affected
    // by this.
    int multiMeasureRest;

    // When yes, use 1-, 2-, and 4-measure rest symbols instead of a single multimeasure-rest shape.
    // Meaningful only when multiMeasureRest is greater than zero.
    Bool multiMeasureRestUseSymbols;

    // Which staff of the part the multi-measure rest is drawn on, zero-based from the top staff.
    // Meaningful only when multiMeasureRest is greater than zero. Absent means every staff, which
    // is the usual case.
    std::optional<int> multiMeasureRestStaffIndex;

    // The font and color of the multi-measure rest and of the measure count drawn above it.
    // Meaningful only when multiMeasureRest is greater than zero. Leave them at their defaults to
    // let the notation program choose. Only the font family, style, size and weight are used.
    FontData multiMeasureRestFontData;
    std::optional<ColorData> multiMeasureRestColor;

    // The implicit attribute is set to "yes" for measures where the measure number should never
    // appear, such as pickup measures and the last half of mid-measure repeats. The value is "no"
    // if not specified.
    Bool implicit;

    // The non-controlling attribute is intended for use in multimetric music like the Don Giovanni
    // minuet. If set to "yes", the left barline in this measure does not coincide with the left
    // barline of measures in other parts. The value is "no" if not specified.
    Bool nonControlling;

    // a width value less than 0 means 'unspecified'
    double width;
    std::vector<KeyData> keys;
    std::vector<BarlineData> barlines;
    std::optional<PartSymbolData> partSymbol;

    // Transposition changes found in this measure's <attributes> (any tick position). Unlike
    // 'keys', this is not carried forward: it is only populated when this measure actually
    // contains one or more <transpose> elements. The very first transpose at measure 0/tick 0 is
    // additionally (and independently) surfaced via PartData::transposition, unchanged from
    // before this field existed.
    std::vector<TransposeData> transpositions;

    // In a concert score, changes to how a transposed part is made from this one, such as a player
    // switching to an instrument in a different key. Each takes effect at its own tick position
    // and stays in effect until the next. See ForPartData.
    std::vector<ForPartData> forParts;

    // The <measure> element's id attribute (see Id.h).
    std::optional<Id> id;

    MeasureData()
        : staves{}, timeSignature{}, number{}, measureNumbering{MeasureNumbering::unspecified},
          measureNumberingMultipleRestAlways{Bool::unspecified}, measureNumberingMultipleRestRange{Bool::unspecified},
          measureNumberingSystemRelation{SystemRelation::unspecified}, multiMeasureRest{VALUE_UNSPECIFIED},
          multiMeasureRestUseSymbols{Bool::unspecified}, implicit{Bool::unspecified}, nonControlling{Bool::unspecified},
          width{DOUBLE_UNSPECIFIED}
    {
    }
};

MXAPI_EQUALS_BEGIN(MeasureData)
MXAPI_EQUALS_MEMBER(staves)
MXAPI_EQUALS_MEMBER(timeSignature)
MXAPI_EQUALS_MEMBER(staffTimeSignatures)
MXAPI_EQUALS_MEMBER(number)
MXAPI_EQUALS_MEMBER(displayedNumber)
MXAPI_EQUALS_MEMBER(measureNumbering)
MXAPI_EQUALS_MEMBER(measureNumberingMultipleRestAlways)
MXAPI_EQUALS_MEMBER(measureNumberingMultipleRestRange)
MXAPI_EQUALS_MEMBER(measureNumberingSystemRelation)
MXAPI_EQUALS_MEMBER(measureNumberingStaffIndex)
MXAPI_EQUALS_MEMBER(partNameDisplay)
MXAPI_EQUALS_MEMBER(partAbbreviationDisplay)
MXAPI_EQUALS_MEMBER(multiMeasureRest)
MXAPI_EQUALS_MEMBER(multiMeasureRestUseSymbols)
MXAPI_EQUALS_MEMBER(multiMeasureRestStaffIndex)
MXAPI_EQUALS_MEMBER(multiMeasureRestFontData)
MXAPI_EQUALS_MEMBER(multiMeasureRestColor)
MXAPI_EQUALS_MEMBER(implicit)
MXAPI_EQUALS_MEMBER(nonControlling)
MXAPI_EQUALS_MEMBER(width)
MXAPI_EQUALS_MEMBER(keys)
MXAPI_EQUALS_MEMBER(barlines)
MXAPI_EQUALS_MEMBER(partSymbol)
MXAPI_EQUALS_MEMBER(transpositions)
MXAPI_EQUALS_MEMBER(forParts)
MXAPI_EQUALS_MEMBER(id)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(MeasureData);
} // namespace api
} // namespace mx
