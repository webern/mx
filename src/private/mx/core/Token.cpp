// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/core/Token.h"

#include <string>

namespace mx::core
{

// The ASCII subset of the XML NCName character classes (the schema's
// vocabularies are ASCII; the strict parse is the only consumer, so the
// approximation can only under-accept).
bool tokenIsNameStart(char c) noexcept
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool tokenIsNameChar(char c) noexcept
{
    return tokenIsNameStart(c) || (c >= '0' && c <= '9') || c == '-' || c == '.';
}

// The nearest valid NCName.
CompactString tokenRepaired(std::string_view value)
{
    if (Token::isValid(value))
    {
        return value;
    }
    std::string cleaned;
    cleaned.reserve(value.size());
    for (const char c : value)
    {
        // An NCName cannot begin with a digit, '-', or '.'.
        if (cleaned.empty() ? tokenIsNameStart(c) : tokenIsNameChar(c))
        {
            cleaned.push_back(c);
        }
    }
    if (cleaned.empty())
    {
        cleaned = "X";
    }
    return cleaned;
}

Token::Token() : m_value{"X"}
{
}

Token::Token(std::string_view value) : m_value{tokenRepaired(value)}
{
}

void Token::setValue(std::string_view value)
{
    m_value = tokenRepaired(value);
}

bool Token::isValid(std::string_view text) noexcept
{
    if (text.empty() || !tokenIsNameStart(text.front()))
    {
        return false;
    }
    for (const char c : text)
    {
        if (!tokenIsNameChar(c))
        {
            return false;
        }
    }
    return true;
}

bool Token::tryParse(std::string_view text, Token &out)
{
    if (!isValid(text))
    {
        return false;
    }
    out = Token{text};
    return true;
}

Token Token::parse(std::string_view text)
{
    return Token{text};
}

Token Token::parse(std::string_view text, ValueParseOutcome &outcome)
{
    outcome = isValid(trimWhitespace(text)) ? ValueParseOutcome::valid : ValueParseOutcome::invalid;
    return parse(text);
}

} // namespace mx::core
