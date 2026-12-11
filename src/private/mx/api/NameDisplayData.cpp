// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/api/NameDisplayData.h"

#include <utility>

namespace mx
{
namespace api
{
NameDisplaySegment::NameDisplaySegment() : fontData{}, color{}, positionData{}, myValue{std::string{}}
{
}

NameDisplaySegment::NameDisplaySegment(std::string text) : fontData{}, color{}, positionData{}, myValue{std::move(text)}
{
}

NameDisplaySegment::NameDisplaySegment(const char *text)
    : fontData{}, color{}, positionData{}, myValue{text != nullptr ? std::string{text} : std::string{}}
{
}

NameDisplaySegment::NameDisplaySegment(AccidentalTextData accidentalText)
    : fontData{}, color{}, positionData{}, myValue{std::move(accidentalText)}
{
}

NameDisplaySegment::NameDisplaySegment(Accidental accidental)
    : NameDisplaySegment{AccidentalTextData{accidental, std::nullopt}}
{
}

NameDisplaySegment::Kind NameDisplaySegment::kind() const
{
    return isAccidental() ? Kind::accidental : Kind::text;
}

bool NameDisplaySegment::isText() const
{
    return std::holds_alternative<std::string>(myValue);
}

bool NameDisplaySegment::isAccidental() const
{
    return std::holds_alternative<AccidentalTextData>(myValue);
}

std::string NameDisplaySegment::text() const
{
    if (const auto *value = std::get_if<std::string>(&myValue))
    {
        return *value;
    }
    return std::string{};
}

AccidentalTextData NameDisplaySegment::accidentalText() const
{
    if (const auto *value = std::get_if<AccidentalTextData>(&myValue))
    {
        return *value;
    }
    return AccidentalTextData{};
}

bool NameDisplaySegment::operator==(const NameDisplaySegment &other) const
{
    return myValue == other.myValue && fontData == other.fontData && color == other.color &&
           positionData == other.positionData;
}

NameDisplayData::NameDisplayData(std::string text) : segments{NameDisplaySegment{std::move(text)}}
{
}

NameDisplayData::NameDisplayData(const char *text) : segments{NameDisplaySegment{text}}
{
}

std::string NameDisplayData::plainText() const
{
    std::string out;
    for (const auto &segment : segments)
    {
        out += segment.isAccidental() ? toPlainText(segment.accidentalText().accidental) : segment.text();
    }
    return out;
}

std::string toPlainText(Accidental accidental)
{
    switch (accidental)
    {
    case Accidental::sharp:
        return "#";
    case Accidental::natural:
        return "n";
    case Accidental::flat:
        return "b";
    case Accidental::doubleSharp:
        return "x";
    case Accidental::sharpSharp:
        return "##";
    case Accidental::flatFlat:
        return "bb";
    case Accidental::naturalSharp:
        return "n#";
    case Accidental::naturalFlat:
        return "nb";
    case Accidental::tripleSharp:
        return "#x";
    case Accidental::tripleFlat:
        return "bbb";
    default:
        return std::string{};
    }
}
} // namespace api
} // namespace mx
