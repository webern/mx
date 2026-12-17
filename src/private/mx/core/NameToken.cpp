// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/core/NameToken.h"

#include <algorithm>
#include <iterator>
#include <string>

namespace mx::core
{

bool nameTokenIsNameChar(char c) noexcept
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.' ||
           c == ':' || c == '_';
}

bool nameTokenIsValid(std::string_view text) noexcept
{
    return !text.empty() && std::all_of(text.begin(), text.end(), nameTokenIsNameChar);
}

// The nearest valid token.
CompactString nameTokenRepaired(std::string_view value)
{
    if (nameTokenIsValid(value))
    {
        return value;
    }
    std::string cleaned;
    std::copy_if(value.begin(), value.end(), std::back_inserter(cleaned), nameTokenIsNameChar);
    if (cleaned.empty())
    {
        cleaned = "X";
    }
    return cleaned;
}

NameToken::NameToken() : m_value{"X"}
{
}

NameToken::NameToken(std::string_view value) : m_value{nameTokenRepaired(value)}
{
}

void NameToken::setValue(std::string_view value)
{
    m_value = nameTokenRepaired(value);
}

bool NameToken::tryParse(std::string_view text, NameToken &out)
{
    if (!nameTokenIsValid(text))
    {
        return false;
    }
    out = NameToken{text};
    return true;
}

NameToken NameToken::parse(std::string_view text)
{
    return NameToken{text};
}

NameToken NameToken::parse(std::string_view text, ValueParseOutcome &outcome)
{
    outcome = nameTokenIsValid(trimWhitespace(text)) ? ValueParseOutcome::valid : ValueParseOutcome::invalid;
    return parse(text);
}

} // namespace mx::core
