// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <new>
#include <type_traits>

namespace mx::core
{

/// How many attribute values an element holds inside itself before it moves
/// them to the heap. Nearly every element in real files has two optional
/// attributes or fewer.
inline constexpr std::uint32_t kAttributeInlineSlots = 2;

/// Holds the value of one attribute that is present, or a pointer to the
/// value when the value does not belong in a slot (see kAttributeInPlace).
struct AttributeSlot
{
    alignas(8) std::byte bytes[16];
};

static_assert(sizeof(AttributeSlot) == 16 && alignof(AttributeSlot) == 8);
static_assert(sizeof(void *) <= sizeof(AttributeSlot));

/// True when a T can be moved to another address by copying its bytes and
/// forgetting the original. Every trivially copyable type can. Another type
/// says so by specializing this, which is only right when the type holds no
/// pointer into itself. std::string must never be specialized: in libstdc++
/// it points into itself.
///
/// A type that could be relocated but does not say so is kept on the heap,
/// which costs memory and is still correct.
template <typename T> inline constexpr bool kAttributeRelocatable = std::is_trivially_copyable_v<T>;

/// True when a T is stored directly in its slot. Otherwise the slot holds a
/// pointer to a T on the heap.
template <typename T>
inline constexpr bool kAttributeInPlace =
    sizeof(T) <= sizeof(AttributeSlot) && alignof(T) <= alignof(AttributeSlot) && kAttributeRelocatable<T>;

/// The operations that need to know the type of the value in a slot.
enum class AttributeSlotOp : std::uint8_t
{
    copy,
    move,
    destroy,
    equal
};

/// Performs `op` for the attribute numbered `bit`.
///
/// - copy and move construct the value in `to` from `from`. move also
///   destroys `from`.
/// - destroy destroys `to` and ignores `from`.
/// - equal compares the two values and returns the result. The other
///   operations return true.
///
/// Only copy may throw. copy and equal do not change `from`.
using AttributeSlotOps = bool (*)(AttributeSlotOp op, std::uint32_t bit, AttributeSlot *to, AttributeSlot *from);

/// The storage behind AttributeSet. It keeps one slot for each attribute that
/// is present and knows nothing about the types of the values, so all element
/// classes share this code.
///
/// Attributes are numbered from 0 to 31. Bit n of the mask is set when
/// attribute n is present. The slots are in order of attribute number, so the
/// slot of an attribute is found by counting the set bits below its own. The
/// slots are inside the object while there are at most kAttributeInlineSlots
/// of them, and all on the heap when there are more.
///
/// The destructor does not destroy the values, because that takes the
/// operations function. The owner calls clear first.
class AttributeSlots final
{
  public:
    // Not defaulted: the inline slots start uninitialized, and a defaulted
    // constructor would not let a const element be declared without braces.
    AttributeSlots() noexcept
    {
    }

    AttributeSlots(const AttributeSlots &) = delete;
    AttributeSlots &operator=(const AttributeSlots &) = delete;

    bool has(std::uint32_t bit) const noexcept
    {
        return (m_mask & (std::uint32_t{1} << bit)) != 0;
    }

    /// The slot of the attribute, or nullptr when it is absent.
    const AttributeSlot *find(std::uint32_t bit) const noexcept
    {
        return has(bit) ? slots() + indexOf(bit) : nullptr;
    }

    AttributeSlot *find(std::uint32_t bit) noexcept
    {
        return has(bit) ? slots() + indexOf(bit) : nullptr;
    }

    /// Makes room for an attribute that is absent and returns its slot. The
    /// slot is uninitialized: the caller constructs the value in it, and that
    /// must not throw.
    AttributeSlot *insert(std::uint32_t bit, AttributeSlotOps ops);

    /// Removes the attribute. Does nothing when it is absent.
    void erase(std::uint32_t bit, AttributeSlotOps ops) noexcept;

    /// Removes every attribute.
    void clear(AttributeSlotOps ops) noexcept;

    /// Copies the values of `other`. This object must be empty, and is still
    /// empty if a copy throws.
    void copyFrom(const AttributeSlots &other, AttributeSlotOps ops);

    /// Takes the values of `other` and leaves it empty. This object must be
    /// empty.
    void takeFrom(AttributeSlots &other) noexcept;

    /// True when both have the same attributes with equal values.
    bool equals(const AttributeSlots &other, AttributeSlotOps ops) const noexcept;

  private:
    std::uint32_t count() const noexcept
    {
        return static_cast<std::uint32_t>(std::popcount(m_mask));
    }

    std::uint32_t indexOf(std::uint32_t bit) const noexcept
    {
        return static_cast<std::uint32_t>(std::popcount(m_mask & ((std::uint32_t{1} << bit) - std::uint32_t{1})));
    }

    bool onHeap() const noexcept
    {
        return count() > kAttributeInlineSlots;
    }

    const AttributeSlot *slots() const noexcept
    {
        return onHeap() ? m_heap : m_inline;
    }

    AttributeSlot *slots() noexcept
    {
        return onHeap() ? m_heap : m_inline;
    }

    /// Starts the use of the inline slots and returns them. This object must
    /// be empty, or have its slots on the heap.
    AttributeSlot *startInline() noexcept
    {
        return ::new (static_cast<void *>(m_inline)) AttributeSlot[kAttributeInlineSlots];
    }

    std::uint32_t m_mask{0};

    union {
        AttributeSlot m_inline[kAttributeInlineSlots];
        // At least as long as the slot count.
        AttributeSlot *m_heap;
    };
};

static_assert(sizeof(AttributeSlots) == 8 + 16 * kAttributeInlineSlots && alignof(AttributeSlots) == 8);

} // namespace mx::core
