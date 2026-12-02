// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/api/NameDisplayData.h"

#include <utility>

namespace mx
{
namespace api
{
NameDisplaySegment::NameDisplaySegment() : smufl{}, printData{}, positionData{}, myValue{std::string{}}
{
}

NameDisplaySegment::NameDisplaySegment(std::string text)
    : smufl{}, printData{}, positionData{}, myValue{std::move(text)}
{
}

NameDisplaySegment::NameDisplaySegment(Accidental accidental)
    : smufl{}, printData{}, positionData{}, myValue{accidental}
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
    return std::holds_alternative<Accidental>(myValue);
}

const std::string NameDisplaySegment::text() const
{
    if (const auto *value = std::get_if<std::string>(&myValue))
    {
        return *value;
    }
    return std::string{};
}

Accidental NameDisplaySegment::accidental() const
{
    if (const auto *value = std::get_if<Accidental>(&myValue))
    {
        return *value;
    }
    return Accidental::none;
}

bool NameDisplaySegment::operator==(const NameDisplaySegment &other) const
{
    return myValue == other.myValue && smufl == other.smufl && printData == other.printData &&
           positionData == other.positionData;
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

std::string toPlainText(const std::string &text, const std::vector<NameDisplaySegment> &continuations)
{
    std::string out = text;
    for (const auto &segment : continuations)
    {
        out += segment.isAccidental() ? toPlainText(segment.accidental()) : segment.text();
    }
    return out;
}
} // namespace api
} // namespace mx
