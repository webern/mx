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
/// Documents hold many decimals, so a Decimal is one 64-bit word. Most numbers
/// fit in the word as digits: 12.50 is the integer 1250 with two digits after
/// the point. This is called the digit form, and it is enough to give back
/// both the number and its spelling. Anything else goes in a block on the
/// heap: a spelling such as "+3" or "1e2", or a number that was computed and
/// has no short spelling, such as one third.
class Decimal
{
  public:
    Decimal() = default;

    /// Allocates when the value does not fit the digit form, as setValue does.
    explicit Decimal(double value);

    Decimal(const Decimal &other);
    Decimal &operator=(const Decimal &other);

    /// Moving leaves `other` as the number 0.
    Decimal(Decimal &&other) noexcept : m_word{other.m_word}
    {
        other.m_word = 0;
    }

    Decimal &operator=(Decimal &&other) noexcept;

    ~Decimal()
    {
        replaceWord(0);
    }

    /// The number, with every bit as it was set, or as strtod reads the text
    /// that was parsed.
    double value() const noexcept;

    /// Numeric mutation drops any preserved text face: the value changed,
    /// so the old spelling no longer describes it.
    void setValue(double value);

    /// The wire spelling: the preserved text face when one exists, else the
    /// shortest fixed-notation round-trip of the numeric face.
    std::string toString() const;

    /// Strict parse (whole input must be a decimal). Preserves the input
    /// spelling as the text face.
    static bool tryParse(std::string_view text, Decimal &out);

    /// Lenient parse: garbage yields 0 (import leniency).
    static Decimal parse(std::string_view text);

    /// True when the digit form can hold `text`, so that parsing it does not
    /// allocate: an optional minus, at least one digit before the point and no
    /// leading zeros ("0.5" is fine), at most 8 digits after the point, and at
    /// most 15 significant digits. Zeros at the end of the fraction count as
    /// significant digits.
    static bool isFormattedSpelling(std::string_view text) noexcept;

    bool operator==(const Decimal &other) const noexcept
    {
        return value() == other.value();
    }

    bool operator!=(const Decimal &other) const noexcept
    {
        return !(*this == other);
    }

  private:
    // What the heap block holds. Decimal.cpp defines it.
    struct Stored;

    // Makes a heap block and returns its address as a word.
    static std::uint64_t allocateWord(double value, std::string_view spelling);

    // Frees the heap block, if there is one, and takes `word` instead.
    void replaceWord(std::uint64_t word) noexcept;

    bool isOnHeap() const noexcept
    {
        return m_word != 0 && (m_word & 1) == 0;
    }

    // Only when isOnHeap.
    Stored *stored() const noexcept;

    // One of three things:
    // - 0: the number 0, which is written "0".
    // - odd: the digit form. Decimal.cpp explains its bits.
    // - any other: the address of a Stored. Its alignment makes the address an
    //   even number, which is how it is told apart from the digit form.
    std::uint64_t m_word{0};
};

static_assert(sizeof(Decimal) == 8);

/// A Decimal holds digits or a pointer to the heap, and no pointer into
/// itself, so its bytes can be moved.
template <> inline constexpr bool kAttributeRelocatable<Decimal> = true;

} // namespace mx::core
