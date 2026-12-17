// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Pack.h explains how an element is stored, and the rules that these functions
// keep. Read it first.
//
// A block is memory from ::operator new or the 8 bytes of a handle. Nothing here
// knows the types of the members. Trivial values are copied as bytes, and
// everything else goes through the PackOps of the member.

#include "mx/core/Pack.h"

#include "mx/core/PackStage.h"

#include <algorithm>

namespace mx::core
{

// The count of a list is in the first 4 bytes of its header.

static std::uint32_t packLoadCount(const std::byte *header) noexcept
{
    return packLoad<std::uint32_t>(header);
}

static void packStoreCount(std::byte *header, std::uint32_t count) noexcept
{
    packStore<std::uint64_t>(header, count);
}

static void packStoreMask(std::byte *block, const PackLayout &layout, PackMask mask) noexcept
{
    switch (layout.maskBytes)
    {
    case 1:
        packStore(block, static_cast<std::uint8_t>(mask));
        break;
    case 2:
        packStore(block, static_cast<std::uint16_t>(mask));
        break;
    case 4:
        packStore(block, static_cast<std::uint32_t>(mask));
        break;
    default:
        packStore(block, mask);
        break;
    }
}

// --- Going through a block --------------------------------------------------

/// A member that takes up space in a block. A value is treated like a list of one
/// item that does not have a header, so most code does not need to tell them
/// apart.
struct PackMember
{
    unsigned bit;
    const PackField &field;

    /// Where the value or the first item is, counted from the start of the
    /// block.
    std::size_t offset;

    std::uint32_t count;

    bool isList() const noexcept
    {
        return field.kind == PackKind::list;
    }

    /// Where the header of a list is.
    std::size_t header() const noexcept
    {
        return offset - kPackListHeaderBytes;
    }
};

/// Works out the place of each member in `mask` and calls visit(member), in the
/// order in which they are stored. Returns the size of the block, which is where
/// the last member ends.
///
/// The mask does not say how long a list is. countOf(bit, header) returns that,
/// where `header` is the offset of the header of the list.
template <typename CountOf, typename Visit>
static std::size_t packWalk(PackMask mask, const PackLayout &layout, CountOf countOf, Visit visit)
{
    std::size_t end = layout.maskBytes;
    for (PackMask rest = mask & layout.valueBits; rest != 0;)
    {
        const unsigned bit = packTakeLowest(rest);
        const PackField &field = layout.field(bit);
        const std::size_t offset = packRoundUp(end, field.align);
        visit(PackMember{bit, field, offset, 1});
        end = offset + field.size;
    }
    for (PackMask rest = mask & layout.listBits; rest != 0;)
    {
        const unsigned bit = packTakeLowest(rest);
        const PackField &field = layout.field(bit);
        const std::size_t header = packRoundUp(end, kPackListHeaderBytes);
        const std::uint32_t count = countOf(bit, header);
        visit(PackMember{bit, field, header + kPackListHeaderBytes, count});
        end = header + kPackListHeaderBytes + std::size_t{count} * field.size;
    }
    return end;
}

/// Goes through the members that a block has. `mask` is the mask of the block.
template <typename Visit>
static std::size_t packWalkBlock(const std::byte *block, PackMask mask, const PackLayout &layout, Visit visit)
{
    return packWalk(
        mask, layout, [block](unsigned, std::size_t header) { return packLoadCount(block + header); }, visit);
}

/// The places of all the members of one block, for code that needs them in
/// another order than the one they are stored in. Only the entries of members
/// that are present have a meaning.
struct PackPlan
{
    std::size_t offset[64];
    std::uint32_t count[64];
    std::size_t size;

    void add(const PackMember &member) noexcept
    {
        offset[member.bit] = member.offset;
        count[member.bit] = member.count;
    }
};

/// How many bytes of a block its members may use. `raw` is its mask with the tag,
/// and `size` is the number of bytes that they use now.
static std::size_t packRoom(PackMask raw, std::size_t size, const PackLayout &layout) noexcept
{
    return (raw & kPackTag) != 0 ? size : packCapacity(size, layout);
}

static bool packFitsInline(PackMask mask, std::size_t size, const PackLayout &layout) noexcept
{
    return size <= kPackHandleBytes && (mask & ~layout.inlineBits) == 0;
}

static std::byte *packAllocate(std::size_t bytes)
{
    return static_cast<std::byte *>(::operator new(bytes));
}

// --- Items ------------------------------------------------------------------

static void packDestroyItems(std::byte *items, std::uint32_t count, const PackField &field) noexcept
{
    if (field.ops->isTrivial)
    {
        return;
    }
    for (std::uint32_t i = 0; i < count; ++i)
    {
        field.ops->destroy(items + std::size_t{i} * field.size);
    }
}

/// Moves `count` objects from `from` to `to`, where the two ranges may overlap.
/// `up` says that `to` is the higher address. The last object then has to move
/// first, so that none is overwritten before it has moved.
static void packMoveItems(std::byte *to, std::byte *from, std::uint32_t count, const PackField &field, bool up) noexcept
{
    if (to == from)
    {
        return;
    }
    if (field.ops->isRelocatable)
    {
        std::memmove(to, from, std::size_t{count} * field.size);
        return;
    }
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const std::size_t at = std::size_t{up ? count - 1 - i : i} * field.size;
        field.ops->relocate(to + at, from + at);
    }
}

// --- Changing the members ---------------------------------------------------

/// Every change that can move members goes through here. The member `bit` keeps
/// its first `kept` items, its other items are destroyed, and `added` new ones
/// follow. For a value, count it as a list of one item. If no item is left, the
/// member is removed.
///
/// Returns the address for the new items, which the caller has to construct. The
/// mask and the count already include them.
///
/// The first half decides where the members go, and allocates. It can throw, and
/// does not change anything. The second half moves them and cannot throw.
static std::byte *packReshape(PackHandle &handle, const PackLayout &layout, unsigned bit, std::uint32_t kept,
                              std::uint32_t added)
{
    std::byte *const from = handle.block();
    const PackMask oldRaw = from ? packLoadMask(from, layout) : 0;
    const PackMask oldMask = oldRaw & ~kPackTag;
    const std::uint32_t newCount = kept + added;
    const PackMask newMask = newCount != 0 ? oldMask | packBit(bit) : oldMask & ~packBit(bit);

    if (newMask == 0)
    {
        packDestroy(handle, layout);
        return nullptr;
    }

    PackPlan before;
    before.count[bit] = 0;
    before.size = packWalkBlock(from, oldMask, layout, [&before](const PackMember &member) { before.add(member); });
    const std::uint32_t oldCount = before.count[bit];

    PackPlan after;
    after.size = packWalk(
        newMask, layout,
        [&before, bit, newCount](unsigned list, std::size_t) { return list == bit ? newCount : before.count[list]; },
        [&after](const PackMember &member) { after.add(member); });

    // An inline block stays inline while it can, and a heap block stays where it
    // is while it has room. A heap block that has become small enough for the
    // handle is not moved there, because it is probably about to grow again.
    std::byte *to;
    PackMask tag;
    if (!handle.isHeap() && packFitsInline(newMask, after.size, layout))
    {
        to = handle.word();
        tag = kPackTag;
    }
    else if (handle.isHeap() && after.size <= packRoom(oldRaw, before.size, layout))
    {
        to = from;
        tag = oldRaw & kPackTag;
    }
    else
    {
        to = packAllocate(packCapacity(after.size, layout)); // The only line that can throw.
        tag = 0;
    }

    if (oldCount > kept)
    {
        const PackField &field = layout.field(bit);
        packDestroyItems(from + before.offset[bit] + std::size_t{kept} * field.size, oldCount - kept, field);
    }

    // In the same block, the members before `bit` stay where they are. If `bit`
    // gets larger, the ones after it move up, and if it gets smaller, they move
    // down. As with the items of a list, the order has to be from the last to the
    // first to move up, and from the first to the last to move down. In a new
    // block the order does not matter.
    const bool up = newCount >= oldCount;
    PackMask rest = oldMask & (layout.valueBits | layout.listBits);
    if (kept == 0)
    {
        rest &= ~packBit(bit);
    }
    while (rest != 0)
    {
        const unsigned moved = up ? packTakeHighest(rest) : packTakeLowest(rest);
        const std::uint32_t count = moved == bit ? kept : before.count[moved];
        packMoveItems(to + after.offset[moved], from + before.offset[moved], count, layout.field(moved), up);
    }

    // The headers come last, because their new places may have held items that
    // had not moved yet.
    for (PackMask lists = newMask & layout.listBits; lists != 0;)
    {
        const unsigned list = packTakeLowest(lists);
        packStoreCount(to + after.offset[list] - kPackListHeaderBytes, after.count[list]);
    }
    packStoreMask(to, layout, newMask | tag);

    if (to != handle.word() && to != from)
    {
        if (handle.isHeap())
        {
            ::operator delete(from);
        }
        handle.setHeap(to);
    }
    return newCount != 0 ? to + after.offset[bit] + std::size_t{kept} * layout.field(bit).size : nullptr;
}

/// The number of items in a list of `count` items that gets `added` more. Throws
/// if that is more than a header can hold, or if the size of the block would not
/// fit in a size_t.
static std::uint32_t packCheckedCount(std::uint32_t count, std::size_t added, const PackField &field)
{
    constexpr std::uint32_t mostItems = std::numeric_limits<std::uint32_t>::max();
    // With this limit a list takes at most a quarter of all addresses. A block
    // is at most half of them, because an allocator does not hand out more, so a
    // block and one more list can be added up without an overflow.
    constexpr std::uint64_t mostBytes = std::numeric_limits<std::size_t>::max() / 4;
    if (added > mostItems - count)
    {
        throw std::bad_alloc{};
    }
    const std::uint32_t total = count + static_cast<std::uint32_t>(added);
    // The size of an item has 16 bits, so this product has at most 48.
    if (std::uint64_t{total} * field.size > mostBytes)
    {
        throw std::bad_alloc{};
    }
    return total;
}

void *packInsert(PackHandle &handle, const PackLayout &layout, unsigned bit)
{
    assert((layout.valueBits & packBit(bit)) != 0 && !packHas(handle, layout, bit));

    // The usual case when an element is built: the new value comes after all the
    // others, and there is room for it. Only the mask changes.
    const PackField &field = layout.field(bit);
    if (std::byte *const block = handle.block(); block != nullptr)
    {
        const PackMask raw = packLoadMask(block, layout);
        const PackMask after = layout.listBits | (layout.valueBits & packBitsAbove(bit));
        if ((raw & after) == 0 && (!handle.isInline() || field.ops->isTrivial))
        {
            const std::size_t end = packValueEnd(raw, layout);
            const std::size_t offset = packRoundUp(end, field.align);
            const std::size_t room = handle.isInline() ? kPackHandleBytes : packRoom(raw, end, layout);
            if (offset + field.size <= room)
            {
                packStoreMask(block, layout, raw | packBit(bit));
                return block + offset;
            }
        }
    }
    return packReshape(handle, layout, bit, 0, 1);
}

void *packAppend(PackHandle &handle, const PackLayout &layout, unsigned bit)
{
    assert((layout.listBits & packBit(bit)) != 0);

    const PackField &field = layout.field(bit);
    const PackItems old = packItems(handle, layout, bit);
    packCheckedCount(old.count, 1, field);

    // The usual case when an element is built: the list is the last member, and
    // there is room for another item. Only the count changes.
    if (old.count != 0)
    {
        std::byte *const block = handle.block();
        const PackMask raw = packLoadMask(block, layout);
        if ((raw & layout.listBits & packBitsAbove(bit)) == 0)
        {
            const auto first = static_cast<std::size_t>(old.first - block);
            const std::size_t end = first + std::size_t{old.count} * field.size;
            if (end + field.size <= packRoom(raw, end, layout))
            {
                packStoreCount(block + first - kPackListHeaderBytes, old.count + 1);
                return block + end;
            }
        }
    }
    return packReshape(handle, layout, bit, old.count, 1);
}

void *packReplaceList(PackHandle &handle, const PackLayout &layout, unsigned bit, std::size_t count)
{
    assert((layout.listBits & packBit(bit)) != 0);
    return packReshape(handle, layout, bit, 0, packCheckedCount(0, count, layout.field(bit)));
}

void packSetFlags(PackHandle &handle, const PackLayout &layout, PackMask which, PackMask on) noexcept
{
    assert((which & (kPackTag | layout.valueBits | layout.listBits | packBitsAbove(layout.fieldCount))) == 0);

    // A flag does not take up space, so the other members stay where they are.
    std::byte *block = handle.block();
    PackMask raw = ((block ? packLoadMask(block, layout) : 0) & ~which) | (on & which);
    if ((raw & ~kPackTag) == 0)
    {
        packDestroy(handle, layout);
        return;
    }
    if (block == nullptr)
    {
        // The first member of an element. A mask always fits in the handle.
        block = handle.word();
        raw |= kPackTag;
    }
    packStoreMask(block, layout, raw);
}

// packReshape does not allocate here. The block does not get larger, so it stays
// where it is.
void packErase(PackHandle &handle, const PackLayout &layout, unsigned bit) noexcept
{
    if (!packHas(handle, layout, bit))
    {
        return;
    }
    if (layout.field(bit).kind == PackKind::flag)
    {
        packSetFlags(handle, layout, packBit(bit), 0);
        return;
    }
    packReshape(handle, layout, bit, 0, 0);
}

void packEraseAll(PackHandle &handle, const PackLayout &layout, PackMask bits) noexcept
{
    // From the last to the first, so that fewer members have to move.
    for (PackMask rest = packMask(handle, layout) & bits; rest != 0;)
    {
        packErase(handle, layout, packTakeHighest(rest));
    }
}

// --- Whole elements ---------------------------------------------------------

PackItems packItems(const PackHandle &handle, const PackLayout &layout, unsigned bit) noexcept
{
    PackItems items{nullptr, 0};
    const PackMask mask = packMask(handle, layout);
    if ((mask & packBit(bit)) != 0)
    {
        // Only the members up to this one matter for its place.
        const std::byte *const block = handle.block();
        packWalkBlock(block, mask & (packBitsBelow(bit) | packBit(bit)), layout,
                      [&items, block](const PackMember &member) { items = {block + member.offset, member.count}; });
    }
    return items;
}

void packDestroy(PackHandle &handle, const PackLayout &layout) noexcept
{
    // The members of an inline block are trivial and do not have to be destroyed.
    if (handle.isHeap())
    {
        std::byte *const block = handle.block();
        packWalkBlock(block, packMask(handle, layout), layout, [block](const PackMember &member) {
            packDestroyItems(block + member.offset, member.count, member.field);
        });
        ::operator delete(block);
    }
    handle.clear();
}

void packCopy(PackHandle &to, const PackHandle &from, const PackLayout &layout)
{
    assert(to.isEmpty());
    if (from.isEmpty())
    {
        return;
    }
    const std::byte *const source = from.block();
    const PackMask mask = packMask(from, layout);
    const std::size_t size = packWalkBlock(source, mask, layout, [](const PackMember &) {});

    if (packFitsInline(mask, size, layout))
    {
        // The source may be a heap block. Its members have the same places.
        std::memcpy(to.word(), source, size);
        packStoreMask(to.word(), layout, mask | kPackTag);
        return;
    }

    // `copied` has the members that exist in the new block. They are copied in
    // order, so the new block with `copied` as its mask is a correct block at any
    // time, and packDestroy can clean it up if a copy throws.
    std::byte *const block = packAllocate(size);
    PackMask copied = mask & ~(layout.valueBits | layout.listBits);
    try
    {
        packWalkBlock(source, mask, layout, [&](const PackMember &member) {
            std::byte *const items = block + member.offset;
            if (member.field.ops->isTrivial)
            {
                std::memcpy(items, source + member.offset, std::size_t{member.count} * member.field.size);
            }
            else
            {
                for (std::uint32_t i = 0; i < member.count; ++i)
                {
                    const std::size_t at = std::size_t{i} * member.field.size;
                    member.field.ops->copy(items + at, source + member.offset + at);
                    if (member.isList())
                    {
                        // If the next item throws, this many have to be destroyed.
                        packStoreCount(block + member.header(), i + 1);
                        copied |= packBit(member.bit);
                    }
                }
            }
            if (member.isList())
            {
                packStoreCount(block + member.header(), member.count);
            }
            copied |= packBit(member.bit);
        });
    }
    catch (...)
    {
        packStoreMask(block, layout, copied);
        PackHandle partial;
        partial.setHeap(block);
        packDestroy(partial, layout);
        throw;
    }
    packStoreMask(block, layout, mask | kPackTag);
    to.setHeap(block);
}

/// One of the two blocks that packEqual goes through.
struct PackSide
{
    const std::byte *block;
    PackMask mask;

    /// Where the members that were taken so far end.
    std::size_t end;

    /// The items of a member, or none if the block does not have it. The members
    /// have to be taken in the order in which they are stored.
    PackItems take(unsigned bit, const PackField &field) noexcept
    {
        if ((mask & packBit(bit)) == 0)
        {
            return {nullptr, 0};
        }
        std::uint32_t count = 1;
        std::size_t offset = packRoundUp(end, field.align);
        if (field.kind == PackKind::list)
        {
            const std::size_t header = packRoundUp(end, kPackListHeaderBytes);
            count = packLoadCount(block + header);
            offset = header + kPackListHeaderBytes;
        }
        end = offset + std::size_t{count} * field.size;
        return {block + offset, count};
    }
};

static bool packEqualMember(const PackItems &a, const PackItems &b, const PackField &field) noexcept
{
    if (a.count == 0 || b.count == 0)
    {
        // The absent one has its default value. For a list, that is one item.
        const PackItems &present = a.count != 0 ? a : b;
        return present.count == 1 && field.ops->equal(present.first, field.defaultValue());
    }
    if (a.count != b.count)
    {
        return false;
    }
    for (std::uint32_t i = 0; i < a.count; ++i)
    {
        const std::size_t at = std::size_t{i} * field.size;
        if (!field.ops->equal(a.first + at, b.first + at))
        {
            return false;
        }
    }
    return true;
}

// Comparing two elements compares the elements inside them in the same way, so
// this is called again for every level of a document. It goes through both blocks
// at once, because two PackPlans at each level would need a lot of stack.
bool packEqual(const PackHandle &a, const PackHandle &b, const PackLayout &layout) noexcept
{
    PackSide sideA{a.block(), packMask(a, layout), layout.maskBytes};
    PackSide sideB{b.block(), packMask(b, layout), layout.maskBytes};
    // XOR leaves the members that only one of them has.
    if (((sideA.mask ^ sideB.mask) & ~layout.requiredBits) != 0)
    {
        return false;
    }
    const PackMask either = sideA.mask | sideB.mask;
    for (const PackMask stored : {layout.valueBits, layout.listBits})
    {
        for (PackMask rest = either & stored; rest != 0;)
        {
            const unsigned bit = packTakeLowest(rest);
            const PackField &field = layout.field(bit);
            const PackItems inA = sideA.take(bit, field);
            const PackItems inB = sideB.take(bit, field);
            if (!packEqualMember(inA, inB, field))
            {
                return false;
            }
        }
    }
    return true;
}

void packTrim(PackHandle &handle, const PackLayout &layout)
{
    if (!handle.isHeap())
    {
        return;
    }
    std::byte *const from = handle.block();
    const PackMask raw = packLoadMask(from, layout);
    if ((raw & kPackTag) != 0)
    {
        return; // It is already exact.
    }
    const std::size_t size = packWalkBlock(from, raw, layout, [](const PackMember &) {});

    if (packFitsInline(raw, size, layout))
    {
        // All the members are trivial, and they have the same places.
        handle.clear();
        std::memcpy(handle.word(), from, size);
        packStoreMask(handle.word(), layout, raw | kPackTag);
        ::operator delete(from);
        return;
    }
    if (packCapacity(size, layout) - size < kPackTrimBytes)
    {
        // Not worth a move. Calling the block exact saves looking at it again.
        packStoreMask(from, layout, raw | kPackTag);
        return;
    }

    std::byte *const to = packAllocate(size); // The only line that can throw.
    packWalkBlock(from, raw, layout, [from, to](const PackMember &member) {
        if (member.isList())
        {
            packStoreCount(to + member.header(), member.count);
        }
        packMoveItems(to + member.offset, from + member.offset, member.count, member.field, true);
    });
    packStoreMask(to, layout, raw | kPackTag);
    ::operator delete(from);
    handle.setHeap(to);
}

// --- Building in one step ---------------------------------------------------

/// Makes one block for members that are somewhere else, and moves them into it.
/// `to` must be empty. `mask` has the members, without the tag.
///
/// forEach(visit) has to call visit(bit, items, count) for every value and every
/// part of a list. They can come in any order, but the parts of one list have to
/// come in theirs. It is called twice, first to count and then to move. The caller
/// must not destroy the objects after that, because moving does it.
///
/// Only the allocation can throw, and it comes before anything is changed.
template <typename ForEach>
static void packBuildBlock(PackHandle &to, const PackLayout &layout, PackMask mask, ForEach forEach)
{
    assert(to.isEmpty());
    if (mask == 0)
    {
        return;
    }

    PackPlan plan;
    const PackMask lists = mask & layout.listBits;
    if (lists != 0)
    {
        for (PackMask rest = lists; rest != 0;)
        {
            plan.count[packTakeLowest(rest)] = 0;
        }
        forEach([&plan, &layout, lists](unsigned bit, std::byte *, std::uint32_t count) {
            if ((lists & packBit(bit)) != 0)
            {
                plan.count[bit] = packCheckedCount(plan.count[bit], count, layout.field(bit));
            }
        });
    }
    plan.size = packWalk(
        mask, layout, [&plan](unsigned list, std::size_t) { return plan.count[list]; },
        [&plan](const PackMember &member) { plan.add(member); });

    const bool isInline = packFitsInline(mask, plan.size, layout);
    std::byte *const block = isInline ? to.word() : packAllocate(plan.size); // The only line that can throw.

    for (PackMask rest = lists; rest != 0;)
    {
        const unsigned list = packTakeLowest(rest);
        packStoreCount(block + plan.offset[list] - kPackListHeaderBytes, plan.count[list]);
    }
    forEach([&plan, &layout, block](unsigned bit, std::byte *items, std::uint32_t count) {
        const PackField &field = layout.field(bit);
        packMoveItems(block + plan.offset[bit], items, count, field, true);
        // The next part of the same list goes after this one.
        plan.offset[bit] += std::size_t{count} * field.size;
    });

    packStoreMask(block, layout, mask | kPackTag);
    if (!isInline)
    {
        to.setHeap(block);
    }
}

// The size of the first chunk. The members that wait at the same time are those of
// the open elements, and in most documents they fit in this.
static constexpr std::size_t kPackFirstChunkBytes = 4096;

/// How many bytes the objects of a run take, with the unused bytes after them.
static std::size_t packRunBytes(std::size_t count, const PackField &field) noexcept
{
    return packRoundUp(count * field.size, kPackMaxAlign);
}

PackScratch::PackScratch() : m_first{makeChunk(kPackFirstChunkBytes)}, m_top{m_first, start(m_first)}
{
}

PackScratch::~PackScratch()
{
    for (Chunk *chunk = m_first; chunk != nullptr;)
    {
        Chunk *const next = chunk->next;
        ::operator delete(chunk);
        chunk = next;
    }
}

/// Makes a chunk with `room` bytes for runs. `room` must be a multiple of 8.
PackScratch::Chunk *PackScratch::makeChunk(std::size_t room)
{
    const std::size_t header = packRoundUp(sizeof(Chunk), kPackMaxAlign);
    std::byte *const memory = packAllocate(header + room + sizeof(PackRun));
    return ::new (static_cast<void *>(memory)) Chunk{nullptr, memory + header + room};
}

/// Where the runs of a chunk start.
std::byte *PackScratch::start(Chunk *chunk) noexcept
{
    return reinterpret_cast<std::byte *>(chunk) + packRoundUp(sizeof(Chunk), kPackMaxAlign);
}

/// How many bytes there are from `place` to the end of its chunk.
std::size_t PackScratch::roomAt(const Place &place) noexcept
{
    return static_cast<std::size_t>(place.chunk->end - place.at);
}

/// Goes on in another chunk, which has at least `room` bytes.
void PackScratch::goToNextChunk(std::size_t room)
{
    Chunk *next = m_top.chunk->next;
    if (next == nullptr || roomAt({next, start(next)}) < room)
    {
        // Each chunk is twice as large as the one before it, so there are only a
        // few, even for an element with a very long list.
        const std::size_t last = roomAt({m_top.chunk, start(m_top.chunk)});
        Chunk *const made = makeChunk(std::max(2 * last, room));
        made->next = next;
        next = made;
        m_top.chunk->next = next;
    }
    ::new (static_cast<void *>(m_top.at)) PackRun{0, 0};
    m_top = {next, start(next)};
}

/// Calls visit(run) for the runs of this stage, from the first to the last.
template <typename Visit> void PackStage::forEachRun(Visit visit)
{
    if (m_latest == nullptr)
    {
        return;
    }
    PackScratch::Place place = m_start;
    while (true)
    {
        PackRun *const run = packObject<PackRun>(place.at);
        if (run->bit == 0)
        {
            place = {place.chunk->next, PackScratch::start(place.chunk->next)};
            continue;
        }
        // Visiting a run can move its objects away, but it does not change the
        // header.
        visit(*run);
        if (run == m_latest)
        {
            return;
        }
        place.at = run->items() + packRunBytes(run->count, m_layout.field(run->bit));
    }
}

void *PackStage::placeForValue(unsigned bit)
{
    if ((m_mask & packBit(bit)) == 0)
    {
        return placeForItem(bit);
    }
    // A document that gives an element the same attribute twice is wrong, but the
    // readers let it through. The last one counts.
    void *place = nullptr;
    forEachRun([&place, bit](PackRun &run) {
        if (run.bit == bit)
        {
            place = run.items();
        }
    });
    m_layout.field(bit).ops->destroy(place);
    return place;
}

void *PackStage::placeForItem(unsigned bit)
{
    const PackField &field = m_layout.field(bit);
    PackScratch::Place &top = m_scratch.m_top;

    // The items of a list usually come one after the other, and then they share a
    // run.
    if (m_latest != nullptr && m_latest->bit == bit)
    {
        std::byte *const end = m_latest->items() + std::size_t{m_latest->count} * field.size;
        if (static_cast<std::size_t>(top.chunk->end - end) >= field.size)
        {
            ++m_latest->count;
            top.at = m_latest->items() + packRunBytes(m_latest->count, field);
            return end;
        }
    }

    const std::size_t bytes = sizeof(PackRun) + packRunBytes(1, field);
    if (PackScratch::roomAt(top) < bytes)
    {
        m_scratch.goToNextChunk(bytes);
    }
    m_latest = ::new (static_cast<void *>(top.at)) PackRun{1, bit};
    top.at += bytes;
    m_mask |= packBit(bit);
    return m_latest->items();
}

std::size_t PackStage::count(unsigned bit) noexcept
{
    std::size_t count = 0;
    forEachRun([&count, bit](const PackRun &run) { count += run.bit == bit ? run.count : 0; });
    return count;
}

void PackStage::discard() noexcept
{
    forEachRun([this](PackRun &run) { packDestroyItems(run.items(), run.count, m_layout.field(run.bit)); });
    clear();
}

/// Forgets the members, which must not exist any more, and gives back the memory.
void PackStage::clear() noexcept
{
    m_mask = 0;
    if (m_latest != nullptr)
    {
        m_latest = nullptr;
        m_scratch.m_top = m_start;
    }
}

void packBuild(PackHandle &to, const PackLayout &layout, PackStage &stage)
{
    assert(&layout == &stage.m_layout);
    packBuildBlock(to, layout, stage.m_mask, [&stage](auto visit) {
        stage.forEachRun([&visit](PackRun &run) { visit(run.bit, run.items(), run.count); });
    });
    stage.clear();
}

} // namespace mx::core
