// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/ColorData.h"
#include "mx/api/FontData.h"
#include "mx/api/PitchData.h"
#include "mx/api/PositionData.h"

#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace mx
{
namespace api
{
// An accidental sign drawn from the music font inside a displayed name, such as the flat in
// "Clarinet in B-flat". MusicXML's <accidental-text> element.
struct AccidentalTextData
{
    // The sign to draw. Accidental::none does not draw a sign, and a segment holding it is not
    // written.
    Accidental accidental = Accidental::none;

    // The SMuFL glyph to draw, such as "accidentalFlatSmall". Use it with Accidental::other for a
    // sign that MusicXML does not name. A glyph name that is not a SMuFL accidental glyph is not
    // written, and writing the score reports an error diagnostic. An empty string is ignored.
    std::optional<std::string> smufl;
};

MXAPI_EQUALS_BEGIN(AccidentalTextData)
MXAPI_EQUALS_MEMBER(accidental)
MXAPI_EQUALS_MEMBER(smufl)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(AccidentalTextData);

// One segment of a displayed name: a span of text, or one accidental sign drawn from the music
// font. Most names are one text segment. "Clarinet in B-flat" is two: the text "Clarinet in B",
// then a flat. Each segment has its own font, color and position.
//
// Defaults to empty text.
class NameDisplaySegment
{
  public:
    enum class Kind
    {
        text,
        accidental
    };

    NameDisplaySegment();
    NameDisplaySegment(std::string text);

    // A null pointer is treated as an empty string.
    NameDisplaySegment(const char *text);
    NameDisplaySegment(AccidentalTextData accidentalText);

    // The same as NameDisplaySegment(AccidentalTextData{accidental}).
    NameDisplaySegment(Accidental accidental);

    Kind kind() const;
    bool isText() const;
    bool isAccidental() const;

    // A copy of the text. Check isText() first; an accidental segment returns an empty string.
    std::string text() const;

    // A copy of the accidental sign. Check isAccidental() first; a text segment returns a
    // default AccidentalTextData, whose sign is Accidental::none.
    AccidentalTextData accidentalText() const;

    // The font, color and position of this segment. A segment does not take on the formatting
    // of the segment before it.
    FontData fontData;
    std::optional<ColorData> color;
    PositionData positionData;

    bool operator==(const NameDisplaySegment &other) const;

  private:
    std::variant<std::string, AccidentalTextData> myValue;
};

MXAPI_NOT_EQUALS_AND_VECTORS(NameDisplaySegment);

// A name as it is drawn at the left of a system: segments of text and accidental signs, drawn
// in order. MusicXML's name-display type, used by the display elements of parts and part groups.
struct NameDisplayData
{
    NameDisplayData() = default;

    // A name that is one segment of unformatted text. A null pointer is treated as an empty
    // string.
    NameDisplayData(std::string text);
    NameDisplayData(const char *text);

    // The segments, in the order they are drawn. The list can be empty, such as for a name that is
    // only hidden.
    std::vector<NameDisplaySegment> segments;

    // Whether the name is drawn. Bool::no hides it, whatever its segments are. Leave it unspecified
    // to draw it.
    Bool printObject = Bool::unspecified;

    // The name as plain text, with each accidental sign spelled with letters and symbols, such
    // as "Clarinet in Bb". See toPlainText(Accidental).
    std::string plainText() const;
};

MXAPI_EQUALS_BEGIN(NameDisplayData)
MXAPI_EQUALS_MEMBER(segments)
MXAPI_EQUALS_MEMBER(printObject)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(NameDisplayData);

// The usual plain-text spelling of an accidental sign in a name, such as "b" for a flat or "#"
// for a sharp. Returns an empty string for a sign that does not have a usual spelling.
std::string toPlainText(Accidental accidental);
} // namespace api
} // namespace mx
