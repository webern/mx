// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/api/NameDisplayData.h"

#include <utility>

namespace mx
{
namespace api
{
NameDisplaySegment::NameDisplaySegment() : printData{}, positionData{}, myValue{std::string{}}
{
}

NameDisplaySegment::NameDisplaySegment(std::string text) : printData{}, positionData{}, myValue{std::move(text)}
{
}

NameDisplaySegment::NameDisplaySegment(Accidental accidental) : printData{}, positionData{}, myValue{accidental}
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
    return myValue == other.myValue && printData == other.printData && positionData == other.positionData;
}
} // namespace api
} // namespace mx
