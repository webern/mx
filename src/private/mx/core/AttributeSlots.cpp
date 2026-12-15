// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Reading order
// -------------
//   1. AttributeSlots.h    the storage: what is kept, and where
//   2. AttributeSlots.cpp  adding, removing, copying and moving values
//                          (you are here)
//   3. OptRef.h            the view of a value that a getter returns
//   4. AttributeSet.h      the typed layer that the element classes use
//
// AttributeSlots.h explains the layout and how to read the C++ notes.
//
// The functions here move values between slots without knowing their types.
// Each one visits the slots in order and calls `ops` for the work that depends
// on the type. Two rules keep this correct:
//
// - A slot that counts as used holds exactly one live value. A value is never
//   constructed on top of another one, and never destroyed twice.
// - What can throw is done first, while the object is still unchanged, or is
//   undone in a catch block.

#include "mx/core/AttributeSlots.h"

#include <cstring>

namespace mx::core
{

// C++ note: std::countr_zero counts the zeros at the right end of a number,
// which is the position of its lowest set bit. std::countl_zero counts from
// the left. Rust calls them trailing_zeros and leading_zeros. For 0 they give
// 32, which is not a bit position, so these two functions need a mask with at
// least one bit set.
//
// The loops below go through the attributes that are present by taking the
// lowest bit of a copy of the mask, and then clearing that bit with ^=. An
// exclusive or with a bit that is set turns it off.

std::uint32_t attributeSlotsLowestBit(std::uint32_t mask) noexcept
{
    return static_cast<std::uint32_t>(std::countr_zero(mask));
}

std::uint32_t attributeSlotsHighestBit(std::uint32_t mask) noexcept
{
    return std::uint32_t{31} - static_cast<std::uint32_t>(std::countl_zero(mask));
}

// C++ note: new[] and delete[]. `new AttributeSlot[n]` allocates an array on
// the heap and gives a pointer to its first element. The pointer does not know
// the length, and does not free the array when it goes away. The code must
// call `delete[]` exactly once. Plain `delete` is for a single object, and
// mixing the two is UB.
//
// Most C++ code lets a std::vector or a std::unique_ptr do this. Here the
// pointer shares its memory with the inline slots, and the mask already gives
// the length, so a plain pointer keeps the object small. AttributeSlots and
// AttributeSet are the only classes that have to be careful with it.
//
// C++ note: `AttributeSlot *const from` is a pointer that cannot be made to
// point somewhere else. The slots it points to can still be changed. With
// `const AttributeSlot *from` it would be the other way around.

AttributeSlot *AttributeSlots::insert(std::uint32_t bit, AttributeSlotOps ops)
{
    const std::uint32_t bitMask = std::uint32_t{1} << bit;
    const std::uint32_t oldCount = count();
    const std::uint32_t newCount = oldCount + std::uint32_t{1};
    const std::uint32_t index = indexOf(bit);
    AttributeSlot *const from = slots();
    AttributeSlot *to = from;
    if (newCount > kAttributeInlineSlots)
    {
        // This is the only line that can throw. Nothing has changed yet, so
        // the object is still good if it does.
        to = new AttributeSlot[newCount];
    }
    else if (oldCount == 0)
    {
        to = startInline();
    }

    // The slots after the new one move up by one. Going from the last down
    // means a slot is always empty before another moves into it.
    std::uint32_t above = m_mask & ~(bitMask - std::uint32_t{1});
    for (std::uint32_t i = oldCount; i > index; --i)
    {
        const std::uint32_t moved = attributeSlotsHighestBit(above);
        ops(AttributeSlotOp::move, moved, to + i, from + (i - std::uint32_t{1}));
        above ^= std::uint32_t{1} << moved;
    }
    if (newCount > kAttributeInlineSlots)
    {
        // The slots are in a new array, so those before the new one move too.
        std::uint32_t below = m_mask & (bitMask - std::uint32_t{1});
        for (std::uint32_t i = 0; i < index; ++i)
        {
            const std::uint32_t moved = attributeSlotsLowestBit(below);
            ops(AttributeSlotOp::move, moved, to + i, from + i);
            below ^= std::uint32_t{1} << moved;
        }
        if (oldCount > kAttributeInlineSlots)
        {
            // The values have moved out. This frees only the memory.
            delete[] from;
        }
        m_heap = to;
    }
    m_mask |= bitMask;
    return to + index;
}

// Removing a value cannot fail, so erase is noexcept and never allocates.
void AttributeSlots::erase(std::uint32_t bit, AttributeSlotOps ops) noexcept
{
    if (!has(bit))
    {
        return;
    }
    const std::uint32_t index = indexOf(bit);
    const bool wasOnHeap = onHeap();
    AttributeSlot *const from = slots();
    ops(AttributeSlotOp::destroy, bit, from + index, nullptr);
    m_mask ^= std::uint32_t{1} << bit;

    // A heap array that is still needed is kept as it is. A smaller one would
    // take an allocation.
    //
    // startInline ends the use of m_heap, because both are in the same union.
    // `from` still has the address of the heap array.
    const bool returnsInline = wasOnHeap && !onHeap();
    AttributeSlot *const to = returnsInline ? startInline() : from;
    std::uint32_t remaining = m_mask;
    for (std::uint32_t i = 0; remaining != 0; ++i)
    {
        const std::uint32_t moved = attributeSlotsLowestBit(remaining);
        AttributeSlot *const source = i < index ? from + i : from + (i + std::uint32_t{1});
        if (to + i != source)
        {
            ops(AttributeSlotOp::move, moved, to + i, source);
        }
        remaining ^= std::uint32_t{1} << moved;
    }
    if (returnsInline)
    {
        delete[] from;
    }
}

// A slot is only bytes, so C++ does not know that there is a value in it, and
// does not destroy that value when the slot goes away. Forgetting to call this
// would leak the memory that the values own.
void AttributeSlots::clear(AttributeSlotOps ops) noexcept
{
    if (m_mask == 0)
    {
        return;
    }
    const bool wasOnHeap = onHeap();
    AttributeSlot *const values = slots();
    std::uint32_t remaining = m_mask;
    for (std::uint32_t i = 0; remaining != 0; ++i)
    {
        const std::uint32_t destroyed = attributeSlotsLowestBit(remaining);
        ops(AttributeSlotOp::destroy, destroyed, values + i, nullptr);
        remaining ^= std::uint32_t{1} << destroyed;
    }
    if (wasOnHeap)
    {
        delete[] values;
    }
    m_mask = 0;
}

// C++ note: try, catch and cleaning up. If a copy throws halfway, the values
// copied so far have to be destroyed and the new array freed. C++ does that by
// itself only for local variables and finished members, and the slots are
// neither. `catch (...)` takes an exception of any type. `throw;` sends the
// same exception on to the caller after the cleaning up.
//
// The object is changed only after the last copy has worked. Until then
// m_mask is 0, so the object counts as empty.
void AttributeSlots::copyFrom(const AttributeSlots &other, AttributeSlotOps ops)
{
    const bool needsHeap = other.onHeap();
    AttributeSlot *const to = needsHeap ? new AttributeSlot[other.count()] : startInline();

    // C++ note: const_cast removes the const from a pointer. That is allowed.
    // Changing an object that was declared const would be UB, so the code that
    // gets this pointer must only read from it.
    //
    // The operations function takes one signature for every operation, so its
    // parameters are not const. copy does not change the source.
    AttributeSlot *const from = const_cast<AttributeSlot *>(other.slots());
    std::uint32_t remaining = other.m_mask;
    std::uint32_t copied = 0;
    try
    {
        for (std::uint32_t i = 0; remaining != 0; ++i)
        {
            const std::uint32_t bit = attributeSlotsLowestBit(remaining);
            ops(AttributeSlotOp::copy, bit, to + i, from + i);
            remaining ^= std::uint32_t{1} << bit;
            copied ^= std::uint32_t{1} << bit;
        }
    }
    catch (...)
    {
        for (std::uint32_t i = 0; copied != 0; ++i)
        {
            const std::uint32_t bit = attributeSlotsLowestBit(copied);
            ops(AttributeSlotOp::destroy, bit, to + i, nullptr);
            copied ^= std::uint32_t{1} << bit;
        }
        if (needsHeap)
        {
            delete[] to;
        }
        throw;
    }
    if (needsHeap)
    {
        m_heap = to;
    }
    m_mask = other.m_mask;
}

// C++ note: std::memcpy copies bytes and does not look at what they mean. The
// source and the destination must not overlap, and here they belong to two
// different objects.
//
// For a trivially copyable value, such as the pointer in a slot, the standard
// promises that the value then exists at the new address. For a Decimal it
// does not. AttributeSlots.h explains why that works anyway, at
// kAttributeRelocatable.
//
// This function could have called `ops` with move for each value, which the
// standard covers fully. It copies bytes because elements are moved very
// often, for example each time a std::vector of them grows. Copying two slots
// takes a few instructions and does not need a call for each value.
//
// The values now belong to this object. Setting the other mask to 0 makes the
// other object empty, so it will not destroy them. That replaces what the
// compiler does in Rust, where a value cannot be used after a move.
void AttributeSlots::takeFrom(AttributeSlots &other) noexcept
{
    if (other.onHeap())
    {
        m_heap = other.m_heap;
    }
    else
    {
        // Every value in a slot can be moved by copying its bytes. The slot
        // rule, kAttributeInPlace, makes sure of it.
        std::memcpy(startInline(), other.m_inline, other.count() * sizeof(AttributeSlot));
    }
    m_mask = other.m_mask;
    other.m_mask = 0;
}

// The bytes of two slots cannot be compared directly. Two equal Decimals can
// have different bytes, the text of a Decimal may be on the heap, and the part
// of a slot that a small value does not fill holds leftover bytes.
bool AttributeSlots::equals(const AttributeSlots &other, AttributeSlotOps ops) const noexcept
{
    if (m_mask != other.m_mask)
    {
        return false;
    }
    // equal does not change either value; see copyFrom.
    AttributeSlot *const a = const_cast<AttributeSlot *>(slots());
    AttributeSlot *const b = const_cast<AttributeSlot *>(other.slots());
    std::uint32_t remaining = m_mask;
    for (std::uint32_t i = 0; remaining != 0; ++i)
    {
        const std::uint32_t bit = attributeSlotsLowestBit(remaining);
        if (!ops(AttributeSlotOp::equal, bit, a + i, b + i))
        {
            return false;
        }
        remaining ^= std::uint32_t{1} << bit;
    }
    return true;
}

} // namespace mx::core
