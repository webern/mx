// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

// Reading order
// -------------
//   1. AttributeSlots.h    the storage: what is kept, and where
//   2. AttributeSlots.cpp  adding, removing, copying and moving values
//   3. OptRef.h            the view of a value that a getter returns
//   4. AttributeSet.h      the typed layer that the element classes use
//                          (you are here)
//
// AttributeSlots.h explains the layout and how to read the C++ notes.
//
// This file connects the storage, which sees only bytes, to the types of the
// values. The small functions at the top read and write one value in a slot.
// The class at the bottom is what an element has as a member. The rest of the
// library never sees a slot.

#pragma once

#include "mx/core/AttributeSlots.h"
#include "mx/core/Decimal.h"
#include "mx/core/OptRef.h"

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
// platform; it only has to fit. kAttributeInPlace is in AttributeSlots.h.
static_assert(sizeof(double) == 8);
static_assert(kAttributeInPlace<Decimal>);

// C++ note: reinterpret_cast. slot.bytes is an array of std::byte, and the
// code needs a T. `reinterpret_cast<T *>` gives a pointer of another type with
// the same address. It does not check or change anything in memory. Using the
// result is UB unless an object of type T is alive at that address. The
// compiler relies on this rule, called strict aliasing: it assumes that
// pointers to unrelated types do not refer to the same memory, and may reorder
// reads and writes because of it. Here the rule is kept, because `set` and
// attributeSlotOp construct a T in the slot first, and the mask says which
// slots have one.
//
// C++ note: std::launder. The address is right after the cast, but there is
// one more rule. To the compiler a pointer is more than an address: it also
// stands for a certain object. This one still stands for the first byte of the
// array, and not for the T that was constructed on top of it. std::launder
// returns a pointer to the object that is alive at the address now. Without
// it, the compiler could assume that the T is not reached through this
// pointer, and use an old value. Most compilers would do the right thing
// anyway, but the standard does not promise it. std::launder does not generate
// any instructions by itself.
//
// Placement new returns a pointer that does not need this, but a slot is read
// long after that pointer is gone.
//
// C++ note: `T *&` is a reference to a pointer. A slot for a large value holds
// a T *, so bytes is cast to a pointer to that, which is T **. The * in front
// then gives the pointer that is stored in the slot.

/// The pointer in the slot of a value that is kept on the heap.
template <typename T> T *&attributeSlotPointer(AttributeSlot &slot) noexcept
{
    static_assert(!kAttributeInPlace<T>);
    return *std::launder(reinterpret_cast<T **>(slot.bytes));
}

// C++ note: if constexpr. The compiler picks the branch while it compiles and
// drops the other one for this T. An ordinary `if` would have to compile both
// branches. That would fail here: attributeSlotPointer does not compile for a
// T that is stored in place.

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

// This version is for reading. It removes the const to reuse the function
// above, and its result is const again, so a caller cannot change the value.
template <typename T> const T &attributeSlotValue(const AttributeSlot &slot) noexcept
{
    return attributeSlotValue<T>(const_cast<AttributeSlot &>(slot));
}

// This function is where the bytes get their type back. The compiler makes a
// version of it for each T. The generated function of an element class, such as
// attributeOpsStem, has a switch from the attribute number to the right
// version, and AttributeSlots calls that.
//
// C++ note: constructing and destroying by hand. Normally C++ does both for a
// variable. A slot is only bytes, so here the code does it:
//
// - ::new (to->bytes) T(...) constructs a T in the slot. See the note on
//   placement new in AttributeSlots.h.
// - value.~T() calls the destructor. That frees what the value owns, such as
//   the text of a Decimal, and ends its lifetime. The slot itself stays and
//   can be used again.
// - new T(...) and delete do the same and also allocate and free the memory.
//
// Assigning to an empty slot with = would be wrong: an assignment replaces a
// value that is already there, and would treat the leftover bytes as one.
//
// C++ note: a moved-from object still exists. Moving out of `source` leaves a
// valid T without its old contents. Its destructor still has to be called. In
// Rust the compiler would skip it.
//
// When the slot holds a pointer, only the pointer is moved, and the value
// stays where it is on the heap. This is why nothing is destroyed in that
// case: the same value now belongs to another slot.
//
// C++ note: std::as_const gives a const reference to the same object. That
// selects the const version of attributeSlotValue, so that T's constructor is
// given a const T and copies it. std::move selects the move constructor.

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
            // The inner `new T` allocates a copy of the value. The outer one
            // constructs the pointer to it in the slot.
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

// C++ note: template parameters that are values. `auto Ops` takes a value
// instead of a type, like a const generic in Rust. Here the value is the
// element class's operations function. It is part of the type of the set, so a
// set does not have to store a pointer to it, and the compiler knows which
// function it is.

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
    // std::underlying_type_t is the integer type that stores an enumeration.
    static_assert(std::is_same_v<std::underlying_type_t<Attr>, std::uint32_t>);

  public:
    // C++ note: the rule of five. A class that owns something, such as memory,
    // needs a destructor to release it. The copies that the compiler would
    // write by itself are then usually wrong. So such a class defines all
    // five: copy constructor, move constructor, copy assignment, move
    // assignment and destructor. They follow below. A constructor makes a new
    // object. An assignment replaces the value of one that already has one,
    // and has to release that first.
    //
    // The element classes do not need to write any of this. The versions that
    // the compiler writes for them use the ones here.

    AttributeSet() noexcept = default;

    AttributeSet(const AttributeSet &other)
    {
        m_slots.copyFrom(other.m_slots, Ops);
    }

    // C++ note: `AttributeSet &&` is a reference to an object whose contents
    // may be taken. std::move gives one, and so does an object without a name,
    // such as the result of a function. The compiler picks this constructor
    // for those, and the one above for all others.
    AttributeSet(AttributeSet &&other) noexcept
    {
        m_slots.takeFrom(other.m_slots);
    }

    // Copying can throw, and the old value should survive that. So the copy is
    // made first, as a separate object, and then moved in, which cannot throw.
    // This is often called the strong exception guarantee.
    //
    // `this` is a pointer to the object that the function was called on. The
    // test skips the work for `a = a`.
    AttributeSet &operator=(const AttributeSet &other)
    {
        if (this != &other)
        {
            AttributeSet copy{other};
            *this = std::move(copy);
        }
        return *this;
    }

    // Here the test is needed for a correct result. Without it, `a =
    // std::move(a)` would destroy the values and then take them from itself.
    AttributeSet &operator=(AttributeSet &&other) noexcept
    {
        if (this != &other)
        {
            m_slots.clear(Ops);
            m_slots.takeFrom(other.m_slots);
        }
        return *this;
    }

    // C++ note: destructors. The compiler calls this when the object goes
    // away, like Drop in Rust. It also runs for a set that was moved from. That
    // set is empty by then, and clear returns at once.
    ~AttributeSet()
    {
        m_slots.clear(Ops);
    }

    /// The view is valid until this set is changed or destroyed.
    template <typename T> OptRef<T> get(Attr attr) const noexcept MX_LIFETIMEBOUND
    {
        const AttributeSlot *const slot = m_slots.find(static_cast<std::uint32_t>(attr));
        return slot ? OptRef<T>{&attributeSlotValue<T>(*slot)} : OptRef<T>{};
    }

    // `value` is a parameter by value, so this function has an object of its
    // own and can move the contents out. If making that copy throws, it
    // happens in the caller, before this function starts.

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
        // insert marks it and returns, so from then on the slot must get its
        // value without fail. Otherwise the destructor would later destroy a
        // value that does not exist.
        if constexpr (kAttributeInPlace<T>)
        {
            AttributeSlot *const slot = m_slots.insert(bit, Ops);
            ::new (static_cast<void *>(slot->bytes)) T(std::move(*value));
        }
        else
        {
            // C++ note: std::unique_ptr owns one object on the heap and
            // deletes it in its destructor, like Box in Rust. There are two
            // allocations here, and the second one is in insert. If that one
            // throws, unique_ptr frees the first. A plain pointer would leak
            // it. release() gives up the ownership and returns the plain
            // pointer, like Box::into_raw. After that the slot owns the value.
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

// In a generated header such as generated/Stem.h, the line
//
//   enum class StemAttr : std::uint32_t;
//
// declares the enumeration without its names, which are in Stem.cpp. C++
// allows this when the size is given. So code that includes the header does
// not see the attribute numbers and uses the getters and setters instead.

} // namespace mx::core
