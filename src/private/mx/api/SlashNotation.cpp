// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/api/SlashNotation.h"

#include <utility>

namespace mx
{
namespace api
{

SlashNotationChoice::SlashNotationChoice() : myValue{SlashData{}}
{
}

SlashNotationChoice::SlashNotationChoice(SlashData value) : myValue{std::move(value)}
{
}

SlashNotationChoice::SlashNotationChoice(BeatRepeatData value) : myValue{std::move(value)}
{
}

SlashNotationChoice::Kind SlashNotationChoice::kind() const
{
    return isBeatRepeat() ? Kind::beatRepeat : Kind::slash;
}

bool SlashNotationChoice::isSlash() const
{
    return std::holds_alternative<SlashData>(myValue);
}

bool SlashNotationChoice::isBeatRepeat() const
{
    return std::holds_alternative<BeatRepeatData>(myValue);
}

SlashData SlashNotationChoice::slash() const
{
    if (const auto *value = std::get_if<SlashData>(&myValue))
    {
        return *value;
    }
    return SlashData{};
}

BeatRepeatData SlashNotationChoice::beatRepeat() const
{
    if (const auto *value = std::get_if<BeatRepeatData>(&myValue))
    {
        return *value;
    }
    return BeatRepeatData{};
}

bool SlashNotationChoice::operator==(const SlashNotationChoice &other) const
{
    return tickTimePosition == other.tickTimePosition && stopTickTimePosition == other.stopTickTimePosition &&
           beatDurationName == other.beatDurationName && beatDots == other.beatDots && useDots == other.useDots &&
           exceptVoices == other.exceptVoices && fontData == other.fontData && color == other.color &&
           myValue == other.myValue;
}

} // namespace api
} // namespace mx
