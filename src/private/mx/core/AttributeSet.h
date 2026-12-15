// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

#pragma once

#include "mx/core/AttributeSlots.h"
#include "mx/core/Decimal.h"
#include "mx/core/OptionalRef.h"

#include <cstdint>
#include <memory>
#include <new>
#include <optional>
#include <type_traits>
#include <utility>

namespace mx::core
{

// Most attributes are decimals or types made of one, so it matters that a
// Decimal does not need an allocation of its own. Its size varies with the
// platform; it only has to fit.
static_assert(sizeof(double) == 8);
static_assert(kAttributeInPlace<Decimal>);

/// The pointer in the slot of a value that is kept on the heap.
template <typename T> T *&attributeSlotPointer(AttributeSlot &slot) noexcept
{
    static_assert(!kAttributeInPlace<T>);
    return *std::launder(reinterpret_cast<T **>(slot.bytes));
}

/// The value that a slot holds or points to.
template <typename T> T &attributeSlotValue(AttributeSlot &slot) noexcept
{
    if constexpr (kAttributeInPlace<T>)
    {
        return *std::launder(reinterpret_cast<T *>(slot.bytes));
    }
    else
    {
        return *attributeSlotPointer<T>(slot);
    }
}

template <typename T> const T &attributeSlotValue(const AttributeSlot &slot) noexcept
{
    return attributeSlotValue<T>(const_cast<AttributeSlot &>(slot));
}

/// Implements the four slot operations for an attribute of type T. See
/// AttributeSlotOps.
template <typename T> bool attributeSlotOp(AttributeSlotOp op, AttributeSlot *to, AttributeSlot *from)
{
    switch (op)
    {
    case AttributeSlotOp::copy:
        if constexpr (kAttributeInPlace<T>)
        {
            ::new (static_cast<void *>(to->bytes)) T(attributeSlotValue<T>(std::as_const(*from)));
        }
        else
        {
            ::new (static_cast<void *>(to->bytes)) T *(new T(attributeSlotValue<T>(std::as_const(*from))));
        }
        return true;
    case AttributeSlotOp::move:
        if constexpr (kAttributeInPlace<T>)
        {
            static_assert(std::is_nothrow_move_constructible_v<T>);
            T &source = attributeSlotValue<T>(*from);
            ::new (static_cast<void *>(to->bytes)) T(std::move(source));
            source.~T();
        }
        else
        {
            ::new (static_cast<void *>(to->bytes)) T *(attributeSlotPointer<T>(*from));
        }
        return true;
    case AttributeSlotOp::destroy:
        if constexpr (kAttributeInPlace<T>)
        {
            attributeSlotValue<T>(*to).~T();
        }
        else
        {
            delete attributeSlotPointer<T>(*to);
        }
        return true;
    case AttributeSlotOp::equal:
        return attributeSlotValue<T>(std::as_const(*to)) == attributeSlotValue<T>(std::as_const(*from));
    }
    return true;
}

/// The optional attributes of one element. It uses memory only for those that
/// are present, so an element does not pay for the many attributes the schema
/// allows it.
///
/// Attr is the element class's enumeration of its optional attributes, whose
/// values are the attribute numbers (see AttributeSlots). Ops is the element
/// class's function that calls attributeSlotOp with the type of each one. get
/// and set must be called with the same type that Ops uses for that
/// attribute. The generator writes all of these together.
///
/// It behaves as a value: copies are deep, and == compares the values.
template <typename Attr, auto Ops> class AttributeSet final
{
    static_assert(std::is_same_v<std::underlying_type_t<Attr>, std::uint32_t>);

  public:
    AttributeSet() noexcept = default;

    AttributeSet(const AttributeSet &other)
    {
        m_slots.copyFrom(other.m_slots, Ops);
    }

    AttributeSet(AttributeSet &&other) noexcept
    {
        m_slots.takeFrom(other.m_slots);
    }

    AttributeSet &operator=(const AttributeSet &other)
    {
        if (this != &other)
        {
            AttributeSet copy{other};
            *this = std::move(copy);
        }
        return *this;
    }

    AttributeSet &operator=(AttributeSet &&other) noexcept
    {
        if (this != &other)
        {
            m_slots.clear(Ops);
            m_slots.takeFrom(other.m_slots);
        }
        return *this;
    }

    ~AttributeSet()
    {
        m_slots.clear(Ops);
    }

    /// The view is valid until this set is changed or destroyed.
    template <typename T> OptionalRef<T> get(Attr attr) const noexcept
    {
        const AttributeSlot *const slot = m_slots.find(static_cast<std::uint32_t>(attr));
        return slot ? OptionalRef<T>{&attributeSlotValue<T>(*slot)} : OptionalRef<T>{};
    }

    /// Sets the attribute, or removes it when `value` is empty. If this throws,
    /// the set is as it was before.
    template <typename T> void set(Attr attr, std::optional<T> value)
    {
        static_assert(std::is_nothrow_move_constructible_v<T> && std::is_nothrow_move_assignable_v<T>);
        const std::uint32_t bit = static_cast<std::uint32_t>(attr);
        if (!value)
        {
            m_slots.erase(bit, Ops);
            return;
        }
        // A value that is already there is replaced where it is. The other
        // slots do not move, and nothing is allocated.
        if (AttributeSlot *const present = m_slots.find(bit))
        {
            attributeSlotValue<T>(*present) = std::move(*value);
            return;
        }
        // Anything that can throw happens before the slot is marked as used.
        if constexpr (kAttributeInPlace<T>)
        {
            AttributeSlot *const slot = m_slots.insert(bit, Ops);
            ::new (static_cast<void *>(slot->bytes)) T(std::move(*value));
        }
        else
        {
            std::unique_ptr<T> held = std::make_unique<T>(std::move(*value));
            AttributeSlot *const slot = m_slots.insert(bit, Ops);
            ::new (static_cast<void *>(slot->bytes)) T *(held.release());
        }
    }

    bool operator==(const AttributeSet &other) const noexcept
    {
        return m_slots.equals(other.m_slots, Ops);
    }

  private:
    AttributeSlots m_slots;
};

} // namespace mx::core
