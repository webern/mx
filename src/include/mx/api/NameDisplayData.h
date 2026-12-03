// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/PitchData.h"
#include "mx/api/PositionData.h"
#include "mx/api/PrintData.h"

#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace mx
{
namespace api
{
// One more piece of a displayed part name, drawn after the piece before it. Most names are one
// piece of text. A name that prints an accidental sign, such as "Clarinet in Bb", is more than one
// piece: the text "Clarinet in B" and then a flat. A piece is either text or an accidental sign,
// which is drawn in a music font. A name that begins with text keeps that text in its first field
// (PartData::displayName or NameDisplayData::text), and the pieces after it go here.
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
    // Accidental::none. A piece whose sign is Accidental::none does not print a sign and is not
    // written.
    Accidental accidental() const;

    // The SMuFL glyph to draw for an accidental piece, such as "accidentalFlatSmall". Use it with
    // Accidental::other for a sign that MusicXML does not name. The name must be a SMuFL accidental
    // glyph; any other name is not written and the write reports an error diagnostic. Not used for
    // a text piece.
    std::optional<std::string> smufl;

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
    // The displayed name, or its first piece of text when the name has more than one piece; see
    // continuations. printData and positionData format this piece.
    std::string text;
    PrintData printData;
    PositionData positionData;

    // The pieces that follow text, in order, such as the flat of "Clarinet in Bb". Empty for a
    // name that is one piece of text, which is the usual case.
    std::vector<NameDisplaySegment> continuations;
};

// The whole name as plain text, with each accidental sign written as letters and symbols, such
// as "Clarinet in Bb" for the text "Clarinet in B" followed by a flat.
std::string toPlainText(const std::string &text, const std::vector<NameDisplaySegment> &continuations);

// The usual plain-text spelling of an accidental sign in a name, such as "b" for a flat or "#"
// for a sharp. Returns an empty string for a sign that does not have a usual spelling.
std::string toPlainText(Accidental accidental);

MXAPI_EQUALS_BEGIN(NameDisplayData)
MXAPI_EQUALS_MEMBER(text)
MXAPI_EQUALS_MEMBER(printData)
MXAPI_EQUALS_MEMBER(positionData)
MXAPI_EQUALS_MEMBER(continuations)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(NameDisplayData);
} // namespace api
} // namespace mx
