// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

// Compact storage for a choice
// ----------------------------
// In some places MusicXML allows one of several things. The music data of a
// measure, for example, is a list in which each item is a note, or a direction,
// or a barline, and so on. A class for such an item is a choice: it holds exactly
// one of its alternatives, and it knows which one.
//
// A choice that is built on this file takes 16 bytes, no matter how large its
// alternatives are. They are an 8-byte slot, then one byte for the index of the
// alternative, and 7 unused bytes.
//
// The slot always contains one C++ object, which is one of these:
//
//   - The alternative itself, if it fits in 8 bytes. Every element that is built
//     on Pack.h does, because only its handle is in the slot.
//   - A PackBox, for an alternative that is larger, such as a date with a year, a
//     month and a day.
//   - A PackListBox or a PackRequiredListBox, for an alternative that is a list.
//
// The boxes are elements with a single member, so they also are a handle of 8
// bytes. Copying and freeing their memory is done by Pack.cpp.
//
// A box that a factory function makes does not use an arena: its block, and the
// blocks of the elements in it, come from the allocator. Only a list box that a
// parser builds is in the arena of the document. A parser makes a PackBox with
// the factory function, so that one uses the allocator too. This costs some time
// when mx::impl writes a choice whose alternative is a list or a large value,
// such as the dynamics or the words of a direction. The alternatives of the music
// data of a measure fit in the slot, so most choices are not boxes.
//
// The type of the object depends on the index. Each class has a table with one
// entry for each alternative, the PackChoiceLayout, and everything that depends on
// a type goes through it. The index is what tells alternatives apart, and not the
// type, because several of them can have the same one: most of the dynamics, such
// as <p/> and <f/>, are elements without any content.

#pragma once

#include "mx/core/OneOrMore.h"
#include "mx/core/Pack.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

namespace mx::core
{

// --- What is in the slot ----------------------------------------------------

/// The size of the slot. A handle fits exactly.
inline constexpr std::size_t kPackSlotBytes = kPackHandleBytes;

/// The bit of the one member that a box has.
inline constexpr unsigned kPackBoxBit = 1;

template <typename T> inline constexpr auto kPackBoxFields = packFields({packRequiredValue<T>()});
template <typename T> inline constexpr PackLayout kPackBoxLayout = packLayout(kPackBoxFields<T>);

/// Holds one T that is too large for the slot. It is stored like a required
/// member, so an empty box has the value T{}.
template <typename T> class PackBox final : public Packed<kPackBoxLayout<T>>
{
  public:
    using Packed<kPackBoxLayout<T>>::Packed;

    PackBox() noexcept = default;

    explicit PackBox(T &&value)
    {
        packSetRequired<T>(this->handle(), kPackBoxLayout<T>, kPackBoxBit, std::move(value));
        this->packSettle(nullptr);
    }

    const T &value() const noexcept MX_LIFETIMEBOUND
    {
        return packRequired<T>(this->handle(), kPackBoxLayout<T>, kPackBoxBit);
    }
};

template <typename T> inline constexpr auto kPackListBoxFields = packFields({packList<T>()});
template <typename T> inline constexpr PackLayout kPackListBoxLayout = packLayout(kPackListBoxFields<T>);

/// Holds a list of T. An empty list does not allocate.
template <typename T> class PackListBox final : public Packed<kPackListBoxLayout<T>>
{
  public:
    using Packed<kPackListBoxLayout<T>>::Packed;

    PackListBox() noexcept = default;

    explicit PackListBox(std::vector<T> &&items)
    {
        packSetList<T>(this->handle(), kPackListBoxLayout<T>, kPackBoxBit, std::move(items));
        this->packSettle(nullptr);
    }

    std::span<const T> items() const noexcept MX_LIFETIMEBOUND
    {
        return packSpan<T>(this->handle(), kPackListBoxLayout<T>, kPackBoxBit);
    }
};

template <typename T> inline constexpr auto kPackRequiredListBoxFields = packFields({packRequiredList<T>()});
template <typename T>
inline constexpr PackLayout kPackRequiredListBoxLayout = packLayout(kPackRequiredListBoxFields<T>);

/// Holds a list that has at least one T. A list that only has the placeholder of a
/// OneOrMore does not allocate.
template <typename T> class PackRequiredListBox final : public Packed<kPackRequiredListBoxLayout<T>>
{
  public:
    using Packed<kPackRequiredListBoxLayout<T>>::Packed;

    PackRequiredListBox() noexcept = default;

    explicit PackRequiredListBox(OneOrMore<T> &&items)
    {
        packSetRequiredList<T>(this->handle(), kPackRequiredListBoxLayout<T>, kPackBoxBit, std::move(items));
        this->packSettle(nullptr);
    }

    std::span<const T> items() const noexcept MX_LIFETIMEBOUND
    {
        return packRequiredSpan<T>(this->handle(), kPackRequiredListBoxLayout<T>, kPackBoxBit);
    }
};

/// True when a T is in the slot itself. The answer for a type can be different on
/// another platform, where the type has another size.
template <typename T> inline constexpr bool kPackFitsSlot = sizeof(T) <= kPackSlotBytes && alignof(T) <= kPackMaxAlign;

/// The type of the object in the slot for an alternative of type T. A
/// std::vector<T> or a OneOrMore<T> stands for an alternative that is a list of T.
template <typename T> struct PackSlotType
{
    using type = std::conditional_t<kPackFitsSlot<T>, T, PackBox<T>>;
};

template <typename T> struct PackSlotType<std::vector<T>>
{
    using type = PackListBox<T>;
};

template <typename T> struct PackSlotType<OneOrMore<T>>
{
    using type = PackRequiredListBox<T>;
};

// --- The layout of a choice class -------------------------------------------

template <typename T> void packOpMakeDefault(void *at)
{
    ::new (at) T{};
}

template <typename T> void packOpMove(void *to, void *from) noexcept
{
    ::new (to) T(std::move(*packObject<T>(from)));
}

/// One alternative of a choice class.
struct PackAlternative
{
    const PackOps *ops;

    /// Constructs the default value in the slot at `at`.
    void (*makeDefault)(void *at);

    /// Constructs the value of `from` in the slot at `to`. `from` still contains
    /// an object after that, but an unspecified value, as after any C++ move.
    void (*move)(void *to, void *from) noexcept;
};

/// Describes an alternative. T is its type, or std::vector<T> for a list of T, or
/// OneOrMore<T> for a list that has at least one T.
template <typename T> consteval PackAlternative packAlternative()
{
    using Held = typename PackSlotType<T>::type;
    static_assert(kPackFitsSlot<Held>);
    // A choice is a member of elements, so moving it must not throw. See
    // packFieldOf.
    static_assert(std::is_nothrow_move_constructible_v<Held> && std::is_nothrow_destructible_v<Held>);
    return PackAlternative{&kPackOps<Held>, &packOpMakeDefault<Held>, &packOpMove<Held>};
}

/// Everything that PackedChoice knows about a class.
struct PackChoiceLayout
{
    /// The alternative with index i is alternatives[i].
    const PackAlternative *alternatives;

    std::uint16_t count;

    /// The index of the alternative that a new choice has.
    std::uint8_t defaultIndex;
};

/// Makes the layout of a choice class. `alternatives` must exist as long as the
/// program runs. As in packLayout, a `throw` here is a compile error.
template <std::size_t N>
consteval PackChoiceLayout packChoiceLayout(const PackAlternative (&alternatives)[N], std::size_t defaultIndex)
{
    // The index is stored in one byte.
    static_assert(N <= std::size_t{std::numeric_limits<std::uint8_t>::max()} + 1);
    if (defaultIndex >= N)
    {
        throw "the default alternative does not exist";
    }
    return PackChoiceLayout{alternatives, static_cast<std::uint16_t>(N), static_cast<std::uint8_t>(defaultIndex)};
}

// --- The base of a choice class ---------------------------------------------

/// Holds one alternative, and copies, moves, compares and destroys it. A choice
/// class derives from this and adds its factory functions and getters. `Layout`
/// describes the alternatives of the class.
///
/// A choice that was moved from still has the same alternative, with an
/// unspecified value. It can be assigned to and destroyed.
///
/// The alternative can only be replaced as a whole. An element that is still
/// open stays open in the slot, and is packed when the choice becomes a member.
/// See packSettle.
template <const PackChoiceLayout &Layout> class PackedChoice
{
  public:
    /// Has the default alternative of the class, with its default value.
    PackedChoice() : m_index{Layout.defaultIndex}
    {
        alternative().makeDefault(m_slot);
    }

    PackedChoice(const PackedChoice &other) : m_index{other.m_index}
    {
        alternative().ops->copy(m_slot, other.m_slot);
    }

    PackedChoice(PackedChoice &&other) noexcept : m_index{other.m_index}
    {
        alternative().move(m_slot, other.m_slot);
    }

    PackedChoice &operator=(const PackedChoice &other)
    {
        // If the copy throws, this choice has not changed.
        return *this = PackedChoice{other};
    }

    PackedChoice &operator=(PackedChoice &&other) noexcept
    {
        // `other` can be this same choice, or a part of the value that is
        // destroyed here. So its value is taken out first.
        PackedChoice taken{std::move(other)};
        destroy();
        m_index = taken.m_index;
        alternative().move(m_slot, taken.m_slot);
        return *this;
    }

    ~PackedChoice()
    {
        destroy();
    }

    friend bool operator==(const PackedChoice &a, const PackedChoice &b) noexcept
    {
        return a.m_index == b.m_index && a.alternative().ops->equal(a.m_slot, b.m_slot);
    }

    /// Called when this choice is about to become a member of an element. See
    /// packSettle in Pack.h.
    void packSettle(PackArena *arena)
    {
        if (alternative().ops->settle != nullptr)
        {
            alternative().ops->settle(m_slot, arena);
        }
    }

  protected:
    /// Makes a choice with the alternative `index`. T is the type that this
    /// alternative was declared with in the layout. Debug builds check that, here
    /// and in the getters.
    template <typename T>
        requires(!std::is_reference_v<T>)
    PackedChoice(unsigned index, T &&value) : m_index{static_cast<std::uint8_t>(index)}
    {
        assert(isAlternative<T>(index));
        ::new (static_cast<void *>(m_slot)) typename PackSlotType<T>::type(std::move(value));
    }

    unsigned packIndex() const noexcept
    {
        return m_index;
    }

    /// The value of the alternative `index`. If this choice has another one, this
    /// returns T{}, as an OptRef does for an absent value.
    template <typename T> const T &packGet(unsigned index) const noexcept MX_LIFETIMEBOUND
    {
        if constexpr (kPackFitsSlot<T>)
        {
            return held<T>(index);
        }
        else
        {
            return held<T>(index).value();
        }
    }

    /// The items of the alternative `index`, which is a list of T. If this choice
    /// has another one, the list is empty.
    template <typename T> std::span<const T> packGetList(unsigned index) const noexcept MX_LIFETIMEBOUND
    {
        return held<std::vector<T>>(index).items();
    }

    /// The same for an alternative that is a OneOrMore<T>. The list is never
    /// empty. If this choice has another alternative, it has the one item T{}.
    template <typename T> std::span<const T> packGetRequiredList(unsigned index) const noexcept MX_LIFETIMEBOUND
    {
        return held<OneOrMore<T>>(index).items();
    }

  private:
    const PackAlternative &alternative() const noexcept
    {
        return Layout.alternatives[m_index];
    }

    /// True when the class has an alternative `index` that was declared with the
    /// type T.
    template <typename T> static bool isAlternative(unsigned index) noexcept
    {
        return index < Layout.count && Layout.alternatives[index].ops == &kPackOps<typename PackSlotType<T>::type>;
    }

    /// The object in the slot, or a default one if the choice does not have the
    /// alternative `index`.
    template <typename T> const typename PackSlotType<T>::type &held(unsigned index) const noexcept
    {
        using Held = typename PackSlotType<T>::type;
        assert(isAlternative<T>(index));
        return index == m_index ? *packObject<Held>(static_cast<const void *>(m_slot)) : OptRef<Held>{}.value();
    }

    /// Destroys the object in the slot. The caller has to construct a new one,
    /// unless the choice is being destroyed.
    void destroy() noexcept
    {
        if (!alternative().ops->isTrivial)
        {
            alternative().ops->destroy(m_slot);
        }
    }

    alignas(kPackMaxAlign) std::byte m_slot[kPackSlotBytes];
    std::uint8_t m_index;
};

} // namespace mx::core
