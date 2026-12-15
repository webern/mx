// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/core/AttributeSlots.h"

#include <cstring>

namespace mx::core
{

std::uint32_t attributeSlotsLowestBit(std::uint32_t mask) noexcept
{
    return static_cast<std::uint32_t>(std::countr_zero(mask));
}

std::uint32_t attributeSlotsHighestBit(std::uint32_t mask) noexcept
{
    return std::uint32_t{31} - static_cast<std::uint32_t>(std::countl_zero(mask));
}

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
        std::uint32_t below = m_mask & (bitMask - std::uint32_t{1});
        for (std::uint32_t i = 0; i < index; ++i)
        {
            const std::uint32_t moved = attributeSlotsLowestBit(below);
            ops(AttributeSlotOp::move, moved, to + i, from + i);
            below ^= std::uint32_t{1} << moved;
        }
        if (oldCount > kAttributeInlineSlots)
        {
            delete[] from;
        }
        m_heap = to;
    }
    m_mask |= bitMask;
    return to + index;
}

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
    // take an allocation, and erase must not throw.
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

void AttributeSlots::copyFrom(const AttributeSlots &other, AttributeSlotOps ops)
{
    const bool needsHeap = other.onHeap();
    AttributeSlot *const to = needsHeap ? new AttributeSlot[other.count()] : startInline();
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
