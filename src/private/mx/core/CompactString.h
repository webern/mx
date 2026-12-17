// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

#pragma once

#include "mx/core/AttributeSlots.h"
#include "mx/core/OptRef.h" // MX_LIFETIMEBOUND

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace mx::core
{

template <typename T> class CompactStringOr;

/// Text in 8 bytes, for the strings that mx::core stores. A document holds
/// many strings, and most are as short as the "1" in <voice>1</voice>.
///
/// Text of up to 7 bytes is held in place. Longer text is held in a block on
/// the heap. Both are kept in one 64-bit number, m_word, and its lowest byte
/// says which one it is:
///
///   lowest byte   what m_word holds
///   even          a pointer to a block: the length of the text, then the text
///   1 to 15, odd  text in place; the length is the byte divided by 2, and the
///                 text is in the other 7 bytes, unused ones being 0
///   255           not text, but the value of a CompactStringOr (see below)
///
/// This works because the address of a heap block is always even.
///
/// Lifetime: a std::string_view of a CompactString does not own the text. It
/// is valid until the CompactString is changed, moved or destroyed. Moving
/// ends it because short text is inside the object, and the view still points
/// to where the object was. To keep the text longer, copy it into a
/// std::string. The text does not have a '\0' at the end, so do not pass the
/// data() of a view to a function that looks for one.
///
/// It behaves as a value: copies are deep, and a moved-from string is empty.
class CompactString final
{
  public:
    CompactString() noexcept = default;

    // These three are not explicit, so that a setter can be given any common
    // kind of string. One constructor is not enough: C++ does not convert a
    // std::string to a std::string_view and then to a CompactString by itself.

    CompactString(std::string_view text) : m_word{makeWord(text)}
    {
    }

    CompactString(const std::string &text) : CompactString{std::string_view{text}}
    {
    }

    CompactString(const char *text) : CompactString{std::string_view{text}}
    {
    }

    // A word that is not a pointer is a whole value, and copying it is enough.
    // That includes the value of a CompactStringOr, which view() cannot read.
    CompactString(const CompactString &other) : m_word{other.isOnHeap() ? makeWord(other.view()) : other.m_word}
    {
    }

    CompactString(CompactString &&other) noexcept : m_word{other.m_word}
    {
        other.m_word = kEmpty;
    }

    CompactString &operator=(const CompactString &other);

    CompactString &operator=(CompactString &&other) noexcept
    {
        if (this != &other)
        {
            release();
            m_word = other.m_word;
            other.m_word = kEmpty;
        }
        return *this;
    }

    ~CompactString()
    {
        release();
    }

    /// The text. See the note on lifetime above.
    std::string_view view() const noexcept MX_LIFETIMEBOUND
    {
        if (isOnHeap())
        {
            return heapView();
        }
        // The bytes of m_word are read as characters, which C++ allows for any
        // object. Dropping the lowest bit of the lowest byte leaves the length.
        return {reinterpret_cast<const char *>(&m_word) + kTextOffset,
                static_cast<std::size_t>((m_word & kLowestByte) >> 1)};
    }

    /// The same as view().
    operator std::string_view() const noexcept MX_LIFETIMEBOUND
    {
        return view();
    }

    bool operator==(const CompactString &other) const noexcept
    {
        // Text of 7 bytes or less is always in place and its unused bytes are
        // 0, so equal short texts have equal words. Only long texts need to be
        // compared by their characters.
        return m_word == other.m_word || (isOnHeap() && other.isOnHeap() && view() == other.view());
    }

    /// Compares with a std::string, a std::string_view or a string literal
    /// without making a CompactString of it.
    template <typename T>
        requires(!std::is_same_v<T, CompactString> && std::is_convertible_v<const T &, std::string_view>)
    friend bool operator==(const CompactString &a, const T &b) noexcept
    {
        return a.view() == std::string_view{b};
    }

  private:
    template <typename T> friend class CompactStringOr;

    static constexpr std::size_t kMaxInPlace = 7;
    static constexpr std::uint64_t kLowestByte = 0xFF;
    // In place, with a length of 0.
    static constexpr std::uint64_t kEmpty = 1;
    // Odd, so it is not a pointer, and larger than the byte of any text.
    static constexpr std::uint64_t kNotText = 0xFF;

    // Where text in place starts, counted in bytes from the address of m_word.
    // A little-endian processor stores the lowest byte of a number first, so
    // the text comes after it. A big-endian one stores it last.
    static_assert(std::endian::native == std::endian::little || std::endian::native == std::endian::big);
    static constexpr std::size_t kTextOffset = std::endian::native == std::endian::little ? 1 : 0;

    bool isOnHeap() const noexcept
    {
        return (m_word & 1) == 0;
    }

    void release() noexcept
    {
        if (isOnHeap())
        {
            freeBlock();
        }
    }

    /// The word for `text`. Allocates a block when the text is long.
    static std::uint64_t makeWord(std::string_view text);

    std::string_view heapView() const noexcept;
    void freeBlock() noexcept;

    // 64 bits on every platform. A 32-bit pointer uses the lower half.
    std::uint64_t m_word{kEmpty};
};

static_assert(sizeof(CompactString) == 8);

/// Either text or a T, in the 8 bytes of a CompactString. T is a small type,
/// such as a generated enumeration class.
///
/// A T is kept in the bytes that short text would use, and the lowest byte of
/// the word is the one that CompactString sets aside for this.
template <typename T> class CompactStringOr final
{
    // The bytes of a T are copied into the word and compared there. So a T must
    // be a type that can be copied that way, equal values must have equal
    // bytes, and it must fit. At most 7 bytes are free.
    static_assert(std::is_trivially_copyable_v<T> && std::has_unique_object_representations_v<T>);
    static_assert(sizeof(T) <= sizeof(std::uint32_t));

  public:
    explicit CompactStringOr(T value) noexcept
    {
        std::uint32_t bytes = 0;
        std::memcpy(&bytes, &value, sizeof(T));
        // Moves the value up by 8 bits, which leaves the lowest byte free.
        m_text.m_word = (std::uint64_t{bytes} << 8) | CompactString::kNotText;
    }

    explicit CompactStringOr(CompactString text) noexcept : m_text{std::move(text)}
    {
    }

    bool isText() const noexcept
    {
        return (m_text.m_word & CompactString::kLowestByte) != CompactString::kNotText;
    }

    /// The T, or a default one when this holds text.
    T value() const noexcept
    {
        T value{};
        if (!isText())
        {
            const auto bytes = static_cast<std::uint32_t>(m_text.m_word >> 8);
            std::memcpy(&value, &bytes, sizeof(T));
        }
        return value;
    }

    /// The text, or empty when this holds a T. The view is valid until this
    /// object is changed, moved or destroyed.
    std::string_view text() const noexcept MX_LIFETIMEBOUND
    {
        return isText() ? m_text.view() : std::string_view{};
    }

    bool operator==(const CompactStringOr &other) const noexcept = default;

  private:
    CompactString m_text;
};

/// A CompactString holds its text or a pointer to the heap, and no pointer
/// into itself, so its bytes can be moved.
template <> inline constexpr bool kAttributeRelocatable<CompactString> = true;
static_assert(kAttributeInPlace<CompactString>);

} // namespace mx::core
