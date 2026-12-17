// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

#pragma once

#include "mx/core/AttributeSlots.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace mx::core
{

/// A lossless decimal: a numeric face for arithmetic and clamping, and a
/// text face for round-trip fidelity. A Decimal parsed from text
/// remembers the exact input spelling and serializes it back verbatim; a
/// Decimal constructed or mutated numerically serializes the shortest
/// fixed-notation string that round-trips the value, capped at 8 fractional
/// digits (issue #248: the cap keeps client arithmetic noise from being
/// amplified to 16-17 significant digits; max introduced error 5e-9, below
/// MX_API_EQUALITY_EPSILON = 1e-8). Comparison is numeric: the text face is
/// presentation, not identity.
///
/// Documents hold many decimals, so a Decimal is kept small. When the input
/// spelling is a plain one ("12.5", "-80", "-40.00"), it remembers only how
/// many digits follow the point and writes the number back with that many.
/// Other spellings, such as "+3" or ".5", are kept as text on the heap.
class Decimal
{
  public:
    Decimal() = default;

    explicit Decimal(double value) : m_value{value}
    {
    }

    Decimal(const Decimal &other);
    Decimal &operator=(const Decimal &other);
    Decimal(Decimal &&other) noexcept;
    Decimal &operator=(Decimal &&other) noexcept;
    ~Decimal();

    double value() const noexcept
    {
        return m_value;
    }

    /// Numeric mutation drops any preserved text face: the value changed,
    /// so the old spelling no longer describes it.
    void setValue(double value)
    {
        m_value = value;
        clearSpelling();
    }

    /// The wire spelling: the preserved text face when one exists, else the
    /// shortest fixed-notation round-trip of the numeric face.
    std::string toString() const;

    /// Strict parse (whole input must be a decimal). Preserves the input
    /// spelling as the text face.
    static bool tryParse(std::string_view text, Decimal &out);

    /// Lenient parse: garbage yields 0 (import leniency).
    static Decimal parse(std::string_view text);

    /// True when `text` is a plain spelling, which the number and the count of
    /// digits after the point are enough to write back: an optional minus, at
    /// least one digit before the point and no leading zeros ("0.5" is plain),
    /// at most 8 digits after the point, at most 15 significant digits, and
    /// not a negative zero. Zeros at the end of the fraction are allowed, and
    /// they count as significant digits. Such a spelling is not stored. It may
    /// say false for some spellings that could be; that only costs memory.
    static bool isFormattedSpelling(std::string_view text) noexcept;

    bool operator==(const Decimal &other) const noexcept
    {
        return m_value == other.m_value;
    }

    bool operator!=(const Decimal &other) const noexcept
    {
        return !(*this == other);
    }

  private:
    void clearSpelling() noexcept;

    double m_value{0.0};
    // What toString needs besides m_value, in one word:
    // - 0: nothing; format the number with formatDouble.
    // - odd: a plain spelling; the digit count after the point is m_spelling >> 1.
    // - other: a pointer to a heap std::string holding the input spelling.
    // A std::string is at least 4-byte aligned, so a pointer is never odd.
    std::uintptr_t m_spelling{0};
};

/// A Decimal holds at most a pointer to a string on the heap, and no pointer
/// into itself, so its bytes can be moved.
template <> inline constexpr bool kAttributeRelocatable<Decimal> = true;

} // namespace mx::core
