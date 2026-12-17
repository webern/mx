// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/core/Decimal.h"

#include "mx/core/Lexical.h"

#include <charconv>
#include <cmath>
#include <cstddef>

namespace mx::core
{

// The digit count after the point of a plain spelling (see
// isFormattedSpelling), or -1 when `text` is not one.
int decimalPlainFractionDigits(std::string_view text) noexcept
{
    std::size_t i = 0;
    const bool negative = !text.empty() && text[0] == '-';
    if (negative)
    {
        ++i;
    }
    const std::size_t intBegin = i;
    while (i < text.size() && text[i] >= '0' && text[i] <= '9')
    {
        ++i;
    }
    const std::size_t intDigits = i - intBegin;
    if (intDigits == 0 || (intDigits > 1 && text[intBegin] == '0'))
    {
        return -1;
    }
    std::size_t fracDigits = 0;
    if (i < text.size())
    {
        if (text[i] != '.')
        {
            return -1;
        }
        ++i;
        const std::size_t fracBegin = i;
        while (i < text.size() && text[i] >= '0' && text[i] <= '9')
        {
            ++i;
        }
        fracDigits = i - fracBegin;
        if (i != text.size() || fracDigits == 0 || fracDigits > 8)
        {
            return -1;
        }
    }
    // Significant digits are everything after the leading zeros. Zeros at the
    // end count too, because decimalFormatPlain has to hold them in its scaled
    // integer.
    std::size_t significant = 0;
    bool seenNonZero = false;
    for (std::size_t k = intBegin; k < text.size(); ++k)
    {
        const char c = text[k];
        if (c == '.')
        {
            continue;
        }
        seenNonZero = seenNonZero || c != '0';
        if (seenNonZero)
        {
            ++significant;
        }
    }
    if (negative && !seenNonZero)
    {
        return -1;
    }
    return significant <= 15 ? static_cast<int>(fracDigits) : -1;
}

// Writes `value` with exactly `fracDigits` digits after the point.
//
// Only for values parsed from a plain spelling. Such a spelling has at most
// 15 significant digits, which a double holds without loss, so the scaled
// value rounds to exactly the integer those digits spell. This gives the
// input spelling back without the search formatDouble does.
std::string decimalFormatPlain(double value, int fracDigits)
{
    constexpr double powersOfTen[] = {1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8};
    const long long scaled = std::llround(std::fabs(value) * powersOfTen[fracDigits]);
    char buffer[24];
    const auto [end, ec] = std::to_chars(buffer, buffer + sizeof(buffer), scaled);
    const std::string_view digits(buffer, static_cast<std::size_t>(end - buffer));
    const auto places = static_cast<std::size_t>(fracDigits);
    std::string out;
    out.reserve(digits.size() + places + 3);
    if (value < 0)
    {
        out += '-';
    }
    if (places == 0)
    {
        out += digits;
    }
    else if (digits.size() <= places)
    {
        out += "0.";
        out.append(places - digits.size(), '0');
        out += digits;
    }
    else
    {
        out += digits.substr(0, digits.size() - places);
        out += '.';
        out += digits.substr(digits.size() - places);
    }
    return out;
}

Decimal::Decimal(const Decimal &other) : m_value{other.m_value}, m_spelling{other.m_spelling}
{
    if (m_spelling != 0 && (m_spelling & 1) == 0)
    {
        m_spelling =
            reinterpret_cast<std::uintptr_t>(new std::string(*reinterpret_cast<const std::string *>(other.m_spelling)));
    }
}

Decimal &Decimal::operator=(const Decimal &other)
{
    if (this != &other)
    {
        Decimal copy{other};
        *this = std::move(copy);
    }
    return *this;
}

Decimal::Decimal(Decimal &&other) noexcept : m_value{other.m_value}, m_spelling{other.m_spelling}
{
    other.m_spelling = 0;
}

Decimal &Decimal::operator=(Decimal &&other) noexcept
{
    if (this != &other)
    {
        clearSpelling();
        m_value = other.m_value;
        m_spelling = other.m_spelling;
        other.m_spelling = 0;
    }
    return *this;
}

Decimal::~Decimal()
{
    clearSpelling();
}

void Decimal::clearSpelling() noexcept
{
    if (m_spelling != 0 && (m_spelling & 1) == 0)
    {
        delete reinterpret_cast<std::string *>(m_spelling);
    }
    m_spelling = 0;
}

std::string Decimal::toString() const
{
    if (m_spelling == 0)
    {
        return formatDouble(m_value);
    }
    if ((m_spelling & 1) != 0)
    {
        return decimalFormatPlain(m_value, static_cast<int>(m_spelling >> 1));
    }
    return *reinterpret_cast<const std::string *>(m_spelling);
}

bool Decimal::isFormattedSpelling(std::string_view text) noexcept
{
    return decimalPlainFractionDigits(text) >= 0;
}

bool Decimal::tryParse(std::string_view text, Decimal &out)
{
    double value = 0.0;
    if (!tryParseDouble(text, value))
    {
        return false;
    }
    out.clearSpelling();
    out.m_value = value;
    const std::string_view spelling = trimWhitespace(text);
    const int fracDigits = decimalPlainFractionDigits(spelling);
    if (fracDigits >= 0)
    {
        out.m_spelling = (static_cast<std::uintptr_t>(fracDigits) << 1) | 1;
    }
    else
    {
        out.m_spelling = reinterpret_cast<std::uintptr_t>(new std::string(spelling));
    }
    return true;
}

Decimal Decimal::parse(std::string_view text)
{
    Decimal d;
    if (!tryParse(text, d))
    {
        d = Decimal{};
    }
    return d;
}

} // namespace mx::core
