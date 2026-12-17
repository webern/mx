// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/core/Decimal.h"

#include "mx/core/Lexical.h"

#include <cfloat>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>

namespace mx::core
{

// The digit form
// --------------
// The digit form is an integer and the count of its digits that come after the
// point. The sign is kept apart from them, so that "-0" is not the same as "0".
// This is how the 64 bits are used, from the lowest one up:
//
//   bit 0        always 1, which tells the digit form from a heap address
//   bit 1        1 when the number is negative
//   bits 2-5     the count of digits after the point, 0 to 8
//   bits 6-63    the digits as an integer, at most 15 of them
//
// For example, "-40.00" is the integer 4000 with a count of 2 and the sign bit.
//
// The number is the integer divided by a power of ten. That gives the same
// double, bit for bit, as reading the text with strtod. A double holds every
// integer of 15 digits without loss, and the powers of ten too, so the division
// is the only step that rounds. IEEE 754 requires it to give the double closest
// to the true result, which is also what strtod gives.

constexpr std::uint64_t kDecimalDigitFormBit = 1;
constexpr std::uint64_t kDecimalNegativeBit = 2;
constexpr int kDecimalPlacesShift = 2;
constexpr std::uint64_t kDecimalPlacesMask = 0xF;
constexpr int kDecimalDigitsShift = 6;

constexpr int kDecimalMaxPlaces = 8;
constexpr int kDecimalMaxDigits = 15;
constexpr double kDecimalPowersOfTen[kDecimalMaxPlaces + 1] = {1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8};

// The division is only right when a double is an IEEE 754 double and is computed
// as one. Some processors, such as the x87 unit of old PCs, compute with more
// digits and round a second time when the result is stored. FLT_EVAL_METHOD is
// the standard's name for what the compiler does. 0, 1 and 16 differ in how they
// treat types smaller than double, and all three compute a double as a double.
static_assert(std::numeric_limits<double>::is_iec559 && std::numeric_limits<double>::digits == 53);
static_assert(FLT_EVAL_METHOD == 0 || FLT_EVAL_METHOD == 1 || FLT_EVAL_METHOD == 16);

std::uint64_t decimalDigitForm(bool negative, int places, std::uint64_t digits) noexcept
{
    return (digits << kDecimalDigitsShift) | (static_cast<std::uint64_t>(places) << kDecimalPlacesShift) |
           (negative ? kDecimalNegativeBit : 0) | kDecimalDigitFormBit;
}

// The digit form of a spelling, or 0 when the digit form cannot hold it (see
// isFormattedSpelling).
std::uint64_t decimalDigitFormOfText(std::string_view text) noexcept
{
    const bool negative = !text.empty() && text.front() == '-';
    if (negative)
    {
        text.remove_prefix(1);
    }
    const std::size_t point = text.find('.');
    const bool hasPoint = point != std::string_view::npos;
    const std::size_t integerDigits = hasPoint ? point : text.size();
    const std::size_t places = hasPoint ? text.size() - point - 1 : 0;
    if (integerDigits == 0 || (integerDigits > 1 && text.front() == '0'))
    {
        return 0;
    }
    if (hasPoint && (places == 0 || places > static_cast<std::size_t>(kDecimalMaxPlaces)))
    {
        return 0;
    }
    std::uint64_t digits = 0;
    int significant = 0;
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        if (i == point)
        {
            continue;
        }
        if (text[i] < '0' || text[i] > '9')
        {
            return 0;
        }
        digits = digits * 10 + static_cast<std::uint64_t>(text[i] - '0');
        // Zeros before the first other digit are not significant.
        if (digits != 0 && ++significant > kDecimalMaxDigits)
        {
            return 0;
        }
    }
    return decimalDigitForm(negative, static_cast<int>(places), digits);
}

// The digit form of a number, or 0 when there is none that gives back the same
// double and is written as formatDouble writes it. formatDouble uses as few
// digits after the point as it can, so this tries the small counts first.
std::uint64_t decimalDigitFormOfDouble(double value) noexcept
{
    // formatDouble writes -0.0 as "0", and the digit form would write "-0".
    if (!std::isfinite(value) || (value == 0.0 && std::signbit(value)))
    {
        return 0;
    }
    const double magnitude = std::fabs(value);
    for (int places = 0; places <= kDecimalMaxPlaces; ++places)
    {
        // The multiplication may round, but only by a small part of 1 when the
        // result has 15 digits, so llround still finds the right integer if
        // there is one. The division then tells if there is.
        const double scaled = magnitude * kDecimalPowersOfTen[places];
        if (scaled >= 1e15)
        {
            return 0;
        }
        const auto digits = static_cast<std::uint64_t>(std::llround(scaled));
        if (static_cast<double>(digits) / kDecimalPowersOfTen[places] == magnitude)
        {
            return decimalDigitForm(value < 0, places, digits);
        }
    }
    return 0;
}

double decimalDigitFormValue(std::uint64_t word) noexcept
{
    const auto digits = static_cast<double>(word >> kDecimalDigitsShift);
    const double magnitude = digits / kDecimalPowersOfTen[(word >> kDecimalPlacesShift) & kDecimalPlacesMask];
    return (word & kDecimalNegativeBit) != 0 ? -magnitude : magnitude;
}

std::string decimalDigitFormText(std::uint64_t word)
{
    const auto places = static_cast<std::size_t>((word >> kDecimalPlacesShift) & kDecimalPlacesMask);
    // An integer of 58 bits has at most 18 digits.
    char buffer[24];
    const auto [end, ec] = std::to_chars(buffer, buffer + sizeof(buffer), word >> kDecimalDigitsShift);
    const std::string_view digits(buffer, static_cast<std::size_t>(end - buffer));
    std::string out;
    // Room for the minus, the point and the zero that may come before it.
    out.reserve(digits.size() + places + 3);
    if ((word & kDecimalNegativeBit) != 0)
    {
        out += '-';
    }
    if (places == 0)
    {
        out += digits;
    }
    else if (digits.size() <= places)
    {
        // The integer does not have the zeros that 0.05 starts with.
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

struct Decimal::Stored
{
    double value;
    // Empty when the number did not come from text. formatDouble writes it then.
    std::string spelling;
};

std::uint64_t Decimal::allocateWord(double value, std::string_view spelling)
{
    static_assert(alignof(Stored) >= 2, "the lowest bit of the address has to be 0");
    // uintptr_t is the integer type with the size of a pointer. It is smaller
    // than the word on a 32-bit platform.
    return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(new Stored{value, std::string{spelling}}));
}

Decimal::Stored *Decimal::stored() const noexcept
{
    return reinterpret_cast<Stored *>(static_cast<std::uintptr_t>(m_word));
}

void Decimal::replaceWord(std::uint64_t word) noexcept
{
    if (isOnHeap())
    {
        delete stored();
    }
    m_word = word;
}

Decimal::Decimal(double value)
{
    setValue(value);
}

Decimal::Decimal(const Decimal &other)
    : m_word{other.isOnHeap() ? allocateWord(other.stored()->value, other.stored()->spelling) : other.m_word}
{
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

Decimal &Decimal::operator=(Decimal &&other) noexcept
{
    if (this != &other)
    {
        replaceWord(other.m_word);
        other.m_word = 0;
    }
    return *this;
}

double Decimal::value() const noexcept
{
    if ((m_word & kDecimalDigitFormBit) != 0)
    {
        return decimalDigitFormValue(m_word);
    }
    return m_word == 0 ? 0.0 : stored()->value;
}

void Decimal::setValue(double value)
{
    // The new block is made before replaceWord frees the old one, so the
    // Decimal does not change if the allocation throws.
    const std::uint64_t word = decimalDigitFormOfDouble(value);
    replaceWord(word != 0 ? word : allocateWord(value, {}));
}

std::string Decimal::toString() const
{
    if (m_word == 0)
    {
        return "0";
    }
    if (!isOnHeap())
    {
        return decimalDigitFormText(m_word);
    }
    return stored()->spelling.empty() ? formatDouble(stored()->value) : stored()->spelling;
}

bool Decimal::isFormattedSpelling(std::string_view text) noexcept
{
    return decimalDigitFormOfText(text) != 0;
}

bool Decimal::tryParse(std::string_view text, Decimal &out)
{
    const std::string_view spelling = trimWhitespace(text);
    std::uint64_t word = decimalDigitFormOfText(spelling);
    if (word == 0)
    {
        double value = 0.0;
        if (!tryParseDouble(spelling, value))
        {
            return false;
        }
        word = allocateWord(value, spelling);
    }
    out.replaceWord(word);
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
