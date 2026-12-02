// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/PitchData.h"
#include "mx/api/PositionData.h"
#include "mx/api/PrintData.h"

#include <string>
#include <variant>
#include <vector>

namespace mx
{
namespace api
{
// One more piece of a displayed part name, drawn after the piece before it. Most names are one
// piece of text. A name that prints an accidental sign, such as "Clarinet in B♭", is more than one
// piece: the text "Clarinet in B" and then a flat. A piece is either text or an accidental sign,
// which is drawn in a music font.
//
// Defaults to text, empty.
class NameDisplaySegment
{
  public:
    enum class Kind
    {
        text,
        accidental
    };

    NameDisplaySegment();

    explicit NameDisplaySegment(std::string text);

    explicit NameDisplaySegment(Accidental accidental);

    Kind kind() const;
    bool isText() const;
    bool isAccidental() const;

    // Returns a copy of the text. Check isText() first; an accidental piece returns an empty string.
    const std::string text() const;

    // Returns the accidental sign. Check isAccidental() first; a text piece returns
    // Accidental::none.
    Accidental accidental() const;

    // The font, color and position of this piece. A piece does not take on the formatting of the
    // piece before it. printData.printObject is not used.
    PrintData printData;
    PositionData positionData;

    bool operator==(const NameDisplaySegment &other) const;

  private:
    std::variant<std::string, Accidental> myValue;
};

MXAPI_NOT_EQUALS_AND_VECTORS(NameDisplaySegment);

// A part name as it is shown at the left of a system, with its formatting. printData.printObject
// set to no hides the name.
struct NameDisplayData
{
    std::string text;
    PrintData printData;
    PositionData positionData;

    // The pieces that follow text, in order, such as the flat of "Clarinet in B♭". Empty for a
    // name that is one piece of text, which is the usual case.
    std::vector<NameDisplaySegment> continuations;
};

MXAPI_EQUALS_BEGIN(NameDisplayData)
MXAPI_EQUALS_MEMBER(text)
MXAPI_EQUALS_MEMBER(printData)
MXAPI_EQUALS_MEMBER(positionData)
MXAPI_EQUALS_MEMBER(continuations)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(NameDisplayData);
} // namespace api
} // namespace mx
