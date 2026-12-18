// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Pack.h explains how an element is stored, and the rules that these functions
// keep. Read it first.
//
// Nothing here knows the types of the members. Trivial values are copied as
// bytes, and everything else goes through the PackOps of the member.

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

static std::byte *packAllocate(std::size_t bytes)
{
    return static_cast<std::byte *>(::operator new(bytes));
}

// --- The store of free blocks -----------------------------------------------
//
// Open blocks and the memory of their lists are needed for a short time, over
// and over. Each thread keeps the ones that were given back, sorted by size, and
// hands them out again. The sizes are powers of two, from 32 bytes up. Anything
// larger than the largest goes to the allocator directly.

static constexpr std::size_t kPackPoolSmallest = 32;
static constexpr unsigned kPackPoolSizes = 12;
static constexpr std::size_t kPackPoolLargest = kPackPoolSmallest << (kPackPoolSizes - 1);

// How many bytes of each size a thread keeps for later, at most.
static constexpr std::size_t kPackPoolKeptBytes = std::size_t{64} * 1024;

/// Which size holds `bytes`: the lowest s with 32 * 2^s >= bytes.
static unsigned packPoolSize(std::size_t bytes) noexcept
{
    const std::size_t steps = (std::max(bytes, kPackPoolSmallest) - 1) / kPackPoolSmallest;
    return static_cast<unsigned>(std::bit_width(steps));
}

// The free blocks of a thread. It does not have a constructor or a destructor,
// so it can be used at any time in the life of the thread, also by the destructor
// of another object that lives as long as the thread.
struct PackPool
{
    // A free block has the address of the next one in its first bytes.
    std::byte *free[kPackPoolSizes];
    std::size_t kept[kPackPoolSizes];

    // Set when the thread ends. After that, blocks are not kept.
    bool isOver;
};

static constinit thread_local PackPool tPackPool{};

void packReleaseFreeBlocks() noexcept
{
    PackPool &pool = tPackPool;
    for (unsigned size = 0; size < kPackPoolSizes; ++size)
    {
        while (std::byte *const block = pool.free[size])
        {
            pool.free[size] = packLoad<std::byte *>(block);
            ::operator delete(block);
        }
        pool.kept[size] = 0;
    }
}

// Frees the blocks that a thread has kept, when the thread ends.
struct PackPoolEnd
{
    PackPoolEnd() noexcept = default;
    PackPoolEnd(const PackPoolEnd &) = delete;
    PackPoolEnd &operator=(const PackPoolEnd &) = delete;

    ~PackPoolEnd()
    {
        tPackPool.isOver = true;
        packReleaseFreeBlocks();
    }

    // Makes sure that the object exists in this thread.
    void use() const noexcept
    {
    }
};

/// Memory for at least `bytes` bytes. `room` gets how many there are.
static std::byte *packPoolTake(std::size_t bytes, std::size_t &room)
{
    if (bytes > kPackPoolLargest)
    {
        room = bytes;
        return packAllocate(bytes);
    }
    const unsigned size = packPoolSize(bytes);
    room = kPackPoolSmallest << size;
    PackPool &pool = tPackPool;
    if (std::byte *const block = pool.free[size]; block != nullptr)
    {
        pool.free[size] = packLoad<std::byte *>(block);
        --pool.kept[size];
        return block;
    }
    return packAllocate(room);
}

/// Gives back memory from packPoolTake. `bytes` is what was asked for, or
/// anything between that and the room that was given, as long as it is more than
/// half of the room. That keeps it in the same size.
static void packPoolGive(std::byte *block, std::size_t bytes) noexcept
{
    if (bytes > kPackPoolLargest)
    {
        ::operator delete(block);
        return;
    }
    const unsigned size = packPoolSize(bytes);
    PackPool &pool = tPackPool;
    const bool isFull =
        (pool.kept[size] + 1) * (kPackPoolSmallest << size) > kPackPoolKeptBytes && pool.kept[size] >= 4;
    if (isFull || pool.isOver)
    {
        ::operator delete(block);
        return;
    }
    if (pool.free[size] == nullptr)
    {
        thread_local const PackPoolEnd end;
        end.use();
    }
    packStore(block, pool.free[size]);
    pool.free[size] = block;
    ++pool.kept[size];
}

// --- The arena --------------------------------------------------------------

// The size of the first piece of an arena, and the size that the pieces grow to.
// Each one is twice as large as the one before it, so a small document does not
// hold much more memory than it uses, and a large one asks the allocator only a
// few hundred times.
static constexpr std::size_t kPackArenaFirstBytes = 1024;
static constexpr std::size_t kPackArenaMostBytes = std::size_t{256} * 1024;

struct PackArena
{
    struct Piece
    {
        Piece *next;
    };

    // The PackContext and the open blocks that use this arena. The last one that
    // lets go frees it.
    std::size_t owners = 1;

    Piece *pieces = nullptr;

    // The free part of the newest piece.
    std::byte *at = nullptr;
    std::byte *end = nullptr;

    std::size_t nextBytes = kPackArenaFirstBytes;
    std::size_t bytes = 0;
};

static std::byte *packArenaPiece(PackArena &arena, std::size_t room, bool atFront)
{
    const std::size_t header = packRoundUp(sizeof(PackArena::Piece), kPackMaxAlign);
    std::byte *const memory = packAllocate(header + room);
    arena.bytes += header + room;
    auto *const piece = ::new (static_cast<void *>(memory)) PackArena::Piece{nullptr};
    if (atFront || arena.pieces == nullptr)
    {
        piece->next = arena.pieces;
        arena.pieces = piece;
    }
    else
    {
        piece->next = arena.pieces->next;
        arena.pieces->next = piece;
    }
    return memory + header;
}

/// Memory for a packed block, at a multiple of 8.
static std::byte *packArenaAllocate(PackArena &arena, std::size_t bytes)
{
    bytes = packRoundUp(bytes, kPackMaxAlign);
    if (static_cast<std::size_t>(arena.end - arena.at) >= bytes)
    {
        std::byte *const block = arena.at;
        arena.at += bytes;
        return block;
    }
    if (bytes > kPackArenaMostBytes / 4)
    {
        // A block this large gets a piece of its own, and the newest piece goes
        // on being used for the blocks after it.
        return packArenaPiece(arena, bytes, false);
    }
    while (arena.nextBytes < 4 * bytes)
    {
        arena.nextBytes *= 2;
    }
    std::byte *const block = packArenaPiece(arena, arena.nextBytes, true);
    arena.at = block + bytes;
    arena.end = block + arena.nextBytes;
    arena.nextBytes = std::min(2 * arena.nextBytes, kPackArenaMostBytes);
    return block;
}

static void packArenaRetain(PackArena *arena) noexcept
{
    if (arena != nullptr)
    {
        ++arena->owners;
    }
}

static void packArenaRelease(PackArena *arena) noexcept
{
    if (arena == nullptr || --arena->owners != 0)
    {
        return;
    }
    for (PackArena::Piece *piece = arena->pieces; piece != nullptr;)
    {
        PackArena::Piece *const next = piece->next;
        ::operator delete(piece);
        piece = next;
    }
    delete arena;
}

PackContext::~PackContext()
{
    packArenaRelease(m_arena);
}

PackArena *PackContext::arena()
{
    if (m_arena == nullptr)
    {
        m_arena = new PackArena{};
    }
    return m_arena;
}

std::size_t PackContext::arenaBytes() const noexcept
{
    return m_arena != nullptr ? m_arena->bytes : 0;
}

// --- Going through a block --------------------------------------------------

/// A member that takes up space in a packed block. A value is treated like a list
/// of one item that does not have a header, so most code does not need to tell
/// them apart.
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

/// Works out the place of each member in `mask` in a packed block and calls
/// visit(member), in the order in which they are stored. Returns the size of the
/// block, which is where the last member ends.
///
/// The mask does not say how long a list is. countOf(bit, header) returns that,
/// where `header` is the offset of the header of the list.
template <typename CountOf, typename Visit>
static std::size_t packWalk(PackMask mask, const PackLayout &layout, CountOf countOf, Visit visit)
{
    std::size_t end = layout.maskBytes;
    for (const PackMask sameAlign : layout.alignBits)
    {
        for (PackMask rest = mask & sameAlign; rest != 0;)
        {
            const unsigned bit = packTakeLowest(rest);
            const PackField &field = layout.field(bit);
            const std::size_t offset = packRoundUp(end, field.align);
            visit(PackMember{bit, field, offset, 1});
            end = offset + field.size;
        }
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

/// Goes through the members that a packed block has. `mask` is the mask of the
/// block.
template <typename Visit>
static std::size_t packWalkBlock(const std::byte *block, PackMask mask, const PackLayout &layout, Visit visit)
{
    return packWalk(
        mask, layout, [block](unsigned, std::size_t header) { return packLoadCount(block + header); }, visit);
}

/// The places of all the members of one packed block, for code that needs them
/// in another order than the one they are stored in. Only the entries of members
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

static bool packFitsInline(PackMask mask, std::size_t size, const PackLayout &layout) noexcept
{
    return size <= kPackHandleBytes && (mask & ~layout.inlineBits) == 0;
}

static PackOpenHeader *packOpenOf(const PackHandle &handle) noexcept
{
    return reinterpret_cast<PackOpenHeader *>(handle.pointer());
}

static PackOpenList *packOpenList(PackOpenHeader *open, const PackField &field) noexcept
{
    return packObject<PackOpenList>(static_cast<void *>(reinterpret_cast<std::byte *>(open) + field.open));
}

static std::byte *packOpenValue(PackOpenHeader *open, const PackField &field) noexcept
{
    return reinterpret_cast<std::byte *>(open) + field.open;
}

/// Where the members of one element are, open or packed. Only the entries of
/// members that are present have a meaning.
struct PackPlaces
{
    std::byte *items[64];
    std::uint32_t count[64];
};

/// Finds the members of an element. `block` is what packBlock returned for it,
/// and it must not be empty.
static void packLocate(const PackBlock &block, const PackLayout &layout, PackPlaces &places) noexcept
{
    // The element that the block belongs to is not const where the members are
    // changed through this, and they are not const themselves.
    auto *const at = const_cast<std::byte *>(block.at);
    if (!block.isOpen)
    {
        packWalkBlock(at, block.mask, layout, [&places, at](const PackMember &member) {
            places.items[member.bit] = at + member.offset;
            places.count[member.bit] = member.count;
        });
        return;
    }
    auto *const open = reinterpret_cast<PackOpenHeader *>(at);
    for (PackMask rest = block.mask & layout.valueBits; rest != 0;)
    {
        const unsigned bit = packTakeLowest(rest);
        places.items[bit] = packOpenValue(open, layout.field(bit));
        places.count[bit] = 1;
    }
    for (PackMask rest = block.mask & layout.listBits; rest != 0;)
    {
        const unsigned bit = packTakeLowest(rest);
        const PackOpenList *const list = packOpenList(open, layout.field(bit));
        places.items[bit] = list->items;
        places.count[bit] = list->count;
    }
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

/// Moves `count` objects from `from` to `to`. The two ranges must not overlap.
static void packMoveItems(std::byte *to, std::byte *from, std::uint32_t count, const PackField &field) noexcept
{
    if (field.ops->isRelocatable)
    {
        std::memcpy(to, from, std::size_t{count} * field.size);
        return;
    }
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const std::size_t at = std::size_t{i} * field.size;
        field.ops->relocate(to + at, from + at);
    }
}

/// Constructs copies of `count` objects. If one of them throws, the copies that
/// were made are destroyed again.
static void packCopyItems(std::byte *to, const std::byte *from, std::uint32_t count, const PackField &field)
{
    if (field.ops->isTrivial)
    {
        std::memcpy(to, from, std::size_t{count} * field.size);
        return;
    }
    std::uint32_t made = 0;
    try
    {
        for (; made < count; ++made)
        {
            const std::size_t at = std::size_t{made} * field.size;
            field.ops->copy(to + at, from + at);
        }
    }
    catch (...)
    {
        packDestroyItems(to, made, field);
        throw;
    }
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

// --- Open blocks ------------------------------------------------------------

/// Makes an open block without members, which uses `arena`.
static PackOpenHeader *packNewOpen(const PackLayout &layout, PackArena *arena)
{
    std::size_t room;
    std::byte *const memory = packPoolTake(layout.openBytes, room);
    auto *const open = ::new (static_cast<void *>(memory)) PackOpenHeader{arena, 0};
    for (PackMask rest = layout.listBits; rest != 0;)
    {
        ::new (static_cast<void *>(memory + layout.field(packTakeLowest(rest)).open)) PackOpenList{nullptr, 0, 0};
    }
    packArenaRetain(arena);
    return open;
}

/// Memory for `count` items of a list of an open block, or more.
static std::byte *packTakeItems(std::size_t count, const PackField &field, std::uint32_t &capacity)
{
    std::size_t room;
    std::byte *const items = packPoolTake(count * field.size, room);
    capacity = static_cast<std::uint32_t>(std::min<std::size_t>(room / field.size, 0xffffffffu));
    return items;
}

static void packGiveItems(PackOpenList *list, const PackField &field) noexcept
{
    if (list->items != nullptr)
    {
        packPoolGive(list->items, std::size_t{list->capacity} * field.size);
    }
    *list = PackOpenList{nullptr, 0, 0};
}

/// Gives back an open block whose members do not exist any more, and the memory
/// of its lists.
static void packFreeOpen(PackOpenHeader *open, const PackLayout &layout) noexcept
{
    for (PackMask rest = layout.listBits; rest != 0;)
    {
        const PackField &field = layout.field(packTakeLowest(rest));
        packGiveItems(packOpenList(open, field), field);
    }
    packArenaRelease(open->arena);
    packPoolGive(reinterpret_cast<std::byte *>(open), layout.openBytes);
}

PackOpenHeader *packOpen(PackHandle &handle, const PackLayout &layout)
{
    assert(!handle.isOpen());
    PackOpenHeader *const open = packNewOpen(layout, nullptr);
    if (!handle.isEmpty())
    {
        std::byte *const block = handle.isInline() ? handle.bytes() : handle.pointer();
        const PackMask raw = packLoadMask(block, layout);
        const PackMask mask = raw & ~kPackTag;

        // What can throw comes first: the memory of the lists.
        try
        {
            packWalkBlock(block, mask, layout, [open](const PackMember &member) {
                if (member.isList())
                {
                    PackOpenList *const list = packOpenList(open, member.field);
                    list->items = packTakeItems(member.count, member.field, list->capacity);
                }
            });
        }
        catch (...)
        {
            packFreeOpen(open, layout);
            throw;
        }

        packWalkBlock(block, mask, layout, [open, block](const PackMember &member) {
            if (member.isList())
            {
                PackOpenList *const list = packOpenList(open, member.field);
                packMoveItems(list->items, block + member.offset, member.count, member.field);
                list->count = member.count;
            }
            else
            {
                packMoveItems(packOpenValue(open, member.field), block + member.offset, 1, member.field);
            }
        });
        open->mask = mask;
        if (!handle.isInline() && (raw & kPackTag) == 0)
        {
            ::operator delete(block);
        }
    }
    handle.setOpen(open);
    return open;
}

void packOpenWith(PackHandle &handle, const PackLayout &layout, PackContext &context)
{
    assert(handle.isEmpty());
    handle.setOpen(packNewOpen(layout, context.arena()));
}

/// Makes room for `count` items in a list of an open block, which has fewer. The
/// items that it has stay.
static void packGrowList(PackOpenList *list, const PackField &field, std::size_t count)
{
    std::uint32_t capacity;
    std::byte *const items =
        packTakeItems(std::max<std::size_t>(count, 2 * std::size_t{list->capacity}), field, capacity);
    if (list->items != nullptr)
    {
        packMoveItems(items, list->items, list->count, field);
        packPoolGive(list->items, std::size_t{list->capacity} * field.size);
    }
    list->items = items;
    list->capacity = capacity;
}

void *packAppend(PackOpenHeader *open, const PackLayout &layout, unsigned bit)
{
    assert((layout.listBits & packBit(bit)) != 0);
    const PackField &field = layout.field(bit);
    PackOpenList *const list = packOpenList(open, field);
    const std::uint32_t count = packCheckedCount(list->count, 1, field);
    if (count > list->capacity)
    {
        packGrowList(list, field, count);
    }
    std::byte *const place = list->items + std::size_t{list->count} * field.size;
    list->count = count;
    open->mask |= packBit(bit);
    return place;
}

void *packReplaceList(PackOpenHeader *open, const PackLayout &layout, unsigned bit, std::size_t count)
{
    assert((layout.listBits & packBit(bit)) != 0);
    const PackField &field = layout.field(bit);
    PackOpenList *const list = packOpenList(open, field);
    const std::uint32_t checked = packCheckedCount(0, count, field);

    // The memory comes first, because asking for it can throw.
    std::byte *items = list->items;
    std::uint32_t capacity = list->capacity;
    if (checked > capacity)
    {
        items = packTakeItems(checked, field, capacity);
    }
    packDestroyItems(list->items, list->count, field);
    if (items != list->items)
    {
        packGiveItems(list, field);
    }
    *list = PackOpenList{items, checked, capacity};
    open->mask = checked != 0 ? open->mask | packBit(bit) : open->mask & ~packBit(bit);
    return checked != 0 ? items : nullptr;
}

void packSetFlags(PackHandle &handle, const PackLayout &layout, PackMask which, PackMask on)
{
    assert((which & (kPackTag | layout.valueBits | layout.listBits | packBitsAbove(layout.fieldCount))) == 0);
    const PackMask before = packMask(handle, layout);
    const PackMask after = (before & ~which) | (on & which);
    if (after != before)
    {
        packOpened(handle, layout)->mask = after;
    }
}

void packErase(PackHandle &handle, const PackLayout &layout, unsigned bit)
{
    if (!packHas(handle, layout, bit))
    {
        return;
    }
    PackOpenHeader *const open = packOpened(handle, layout);
    const PackField &field = layout.field(bit);
    if (field.kind == PackKind::value)
    {
        packDestroyItems(packOpenValue(open, field), 1, field);
    }
    else if (field.kind == PackKind::list)
    {
        // The memory stays, for the items that may come next.
        PackOpenList *const list = packOpenList(open, field);
        packDestroyItems(list->items, list->count, field);
        list->count = 0;
    }
    open->mask &= ~packBit(bit);
}

// --- Members that are kept in the block of another class ----------------------

void packSetBits(PackHandle &handle, const PackLayout &layout, unsigned first, unsigned count, unsigned value)
{
    assert(value <= packBitsBelow(count));
    packSetFlags(handle, layout, packBitsBelow(count) << first, PackMask{value} << first);
}

void packOpenLike(PackHandle &to, const PackLayout &layout, const PackHandle &from)
{
    if (to.isEmpty() && from.isOpen() && packOpenOf(from)->arena != nullptr)
    {
        to.setOpen(packNewOpen(layout, packOpenOf(from)->arena));
    }
}

/// True if the member of a flattened class and the member at its place are
/// stored the same way.
[[maybe_unused]] static bool packIsSameMember(const PackField &a, const PackField &b) noexcept
{
    return a.kind == b.kind && a.ops == b.ops;
}

void packMoveInto(PackHandle &to, const PackPlace &place, PackHandle &from, const PackLayout &own)
{
    const PackLayout &layout = *place.layout;
    const PackMask moved = packMask(from, own);

    // The members that `to` has at the place, as bits of `own`.
    const PackMask before = packMask(to, layout);
    PackMask held = 0;
    for (unsigned bit = 1; bit <= own.fieldCount; ++bit)
    {
        if ((before & packBit(place.bits[bit])) != 0)
        {
            held |= packBit(bit);
        }
    }
    if ((moved | held) == 0)
    {
        // An empty element stays empty.
        return;
    }

    // What can throw comes first: opening the two, and taking the members that
    // are elements out of an arena that `to` does not use.
    const bool wasOpen = from.isOpen();
    PackOpenHeader *const source = moved != 0 ? packOpened(from, own) : nullptr;
    if (source != nullptr)
    {
        packOpenLike(to, layout, from);
    }
    PackOpenHeader *const open = packOpened(to, layout);

    // An element that was open with the arena of `to` has its members in that
    // arena or in blocks of the allocator, and they can stay where they are.
    // Other members may be in an arena that `to` does not keep alive.
    const bool isSettled = source != nullptr && wasOpen && source->arena != nullptr && source->arena == open->arena;
    if (source != nullptr && !isSettled)
    {
        for (PackMask rest = moved & (own.valueBits | own.listBits); rest != 0;)
        {
            const PackField &field = own.field(packTakeLowest(rest));
            if (field.ops->settle == nullptr)
            {
                continue;
            }
            if (field.kind == PackKind::value)
            {
                field.ops->settle(packOpenValue(source, field), open->arena);
                continue;
            }
            const PackOpenList *const list = packOpenList(source, field);
            for (std::uint32_t i = 0; i < list->count; ++i)
            {
                field.ops->settle(list->items + std::size_t{i} * field.size, open->arena);
            }
        }
    }

    // Nothing throws from here on. A member that neither has is left alone: its
    // bit is clear, and a list without the bit has no items.
    for (PackMask rest = moved | held; rest != 0;)
    {
        const unsigned bit = packTakeLowest(rest);
        const unsigned at = place.bits[bit];
        const PackField &field = layout.field(at);
        assert(packIsSameMember(field, own.field(bit)));
        const bool isMoved = (moved & packBit(bit)) != 0;
        if (field.kind == PackKind::value)
        {
            if ((open->mask & packBit(at)) != 0)
            {
                packDestroyItems(packOpenValue(open, field), 1, field);
            }
            if (isMoved)
            {
                packMoveItems(packOpenValue(open, field), packOpenValue(source, own.field(bit)), 1, field);
            }
        }
        else if (field.kind == PackKind::list)
        {
            PackOpenList *const list = packOpenList(open, field);
            packDestroyItems(list->items, list->count, field);
            list->count = 0;
            if (isMoved)
            {
                // The list changes hands with its memory.
                PackOpenList *const taken = packOpenList(source, own.field(bit));
                packGiveItems(list, field);
                *list = *taken;
                *taken = PackOpenList{nullptr, 0, 0};
            }
        }
        open->mask = isMoved ? open->mask | packBit(at) : open->mask & ~packBit(at);
    }
    if (source != nullptr)
    {
        source->mask = 0;
    }
}

void packCopyOut(PackHandle &to, const PackLayout &own, const PackHandle &from, const PackPlace &place)
{
    assert(to.isEmpty());
    const PackMask mask = packMask(from, *place.layout);
    PackMask copied = 0;
    for (unsigned bit = 1; bit <= own.fieldCount; ++bit)
    {
        if ((mask & packBit(place.bits[bit])) != 0)
        {
            copied |= packBit(bit);
        }
    }
    if (copied == 0)
    {
        return;
    }

    PackOpenHeader *const open = packNewOpen(own, nullptr);
    try
    {
        for (PackMask rest = copied; rest != 0;)
        {
            const unsigned bit = packTakeLowest(rest);
            const PackField &field = own.field(bit);
            assert(packIsSameMember(field, place.layout->field(place.bits[bit])));
            if (field.kind == PackKind::list)
            {
                const PackItems items = place.finders[bit](from);
                PackOpenList *const list = packOpenList(open, field);
                list->items = packTakeItems(items.count, field, list->capacity);
                packCopyItems(list->items, items.first, items.count, field);
                list->count = items.count;
            }
            else if (field.kind == PackKind::value)
            {
                packCopyItems(packOpenValue(open, field), place.finders[bit](from).first, 1, field);
            }
            // With its bit set, the member is destroyed with the block if a later
            // one throws.
            open->mask |= packBit(bit);
        }
    }
    catch (...)
    {
        to.setOpen(open);
        packDestroy(to, own);
        throw;
    }
    to.setOpen(open);
}

// --- Building a packed block ------------------------------------------------

/// Makes one packed block for members that are somewhere else, and moves them
/// into it. `to` must be empty. `mask` has the members, without the tag. The
/// block is in `arena`, or comes from the allocator if that is null.
///
/// forEach(visit) has to call visit(bit, items, count) for every value and every
/// part of a list. They can come in any order, but the parts of one list have to
/// come in theirs. It is called twice, first to count and then to move. The caller
/// must not destroy the objects after that, because moving does it.
///
/// Only the allocation can throw, and it comes before anything is changed.
template <typename ForEach>
static void packBuildBlock(PackHandle &to, const PackLayout &layout, PackMask mask, PackArena *arena, ForEach forEach)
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
    // The only line that can throw.
    std::byte *const block = isInline           ? to.bytes()
                             : arena != nullptr ? packArenaAllocate(*arena, plan.size)
                                                : packAllocate(plan.size);

    for (PackMask rest = lists; rest != 0;)
    {
        const unsigned list = packTakeLowest(rest);
        packStoreCount(block + plan.offset[list] - kPackListHeaderBytes, plan.count[list]);
    }
    forEach([&plan, &layout, block](unsigned bit, std::byte *items, std::uint32_t count) {
        const PackField &field = layout.field(bit);
        packMoveItems(block + plan.offset[bit], items, count, field);
        // The next part of the same list goes after this one.
        plan.offset[bit] += std::size_t{count} * field.size;
    });

    packStoreMask(block, layout, isInline || arena != nullptr ? mask | kPackTag : mask);
    if (!isInline)
    {
        to.setPacked(block);
    }
}

void packSeal(PackHandle &handle, const PackLayout &layout, PackArena *arena)
{
    assert(handle.isOpen());
    PackOpenHeader *const open = packOpenOf(handle);
    PackHandle packed;
    packBuildBlock(packed, layout, open->mask, arena, [open, &layout](auto visit) {
        for (PackMask rest = open->mask & layout.valueBits; rest != 0;)
        {
            const unsigned bit = packTakeLowest(rest);
            visit(bit, packOpenValue(open, layout.field(bit)), 1);
        }
        for (PackMask rest = open->mask & layout.listBits; rest != 0;)
        {
            const unsigned bit = packTakeLowest(rest);
            const PackOpenList *const list = packOpenList(open, layout.field(bit));
            visit(bit, list->items, list->count);
        }
    });
    packFreeOpen(open, layout);
    handle.clear();
    handle.swap(packed);
}

/// Finishes the members of a block that hold elements, for an element that uses
/// the allocator.
static void packSettleMembers(const PackBlock &block, const PackLayout &layout)
{
    // Most elements only have members that do not hold elements, and then there
    // is nothing to look for.
    const PackMask settling = block.mask & layout.settleBits;
    if (settling == 0)
    {
        return;
    }
    PackPlaces places;
    packLocate(block, layout, places);
    for (PackMask rest = settling; rest != 0;)
    {
        const unsigned bit = packTakeLowest(rest);
        const PackField &field = layout.field(bit);
        for (std::uint32_t i = 0; i < places.count[bit]; ++i)
        {
            field.ops->settle(places.items[bit] + std::size_t{i} * field.size, nullptr);
        }
    }
}

void packSettle(PackHandle &handle, const PackLayout &layout, PackArena *arena)
{
    if (handle.isOpen())
    {
        const PackOpenHeader *const open = packOpenOf(handle);
        // An element that was packed and then opened does not know the arena
        // that the blocks of its members may be in. So its members are looked
        // at too, which costs little when their blocks are from the allocator.
        if (open->arena == nullptr || open->arena != arena)
        {
            packSettleMembers(packBlock(handle, layout), layout);
        }
        packSeal(handle, layout, arena);
        return;
    }
    if (!handle.isPacked())
    {
        return;
    }
    std::byte *const from = handle.pointer();
    const PackMask raw = packLoadMask(from, layout);
    if ((raw & kPackTag) == 0)
    {
        // A block from the allocator does not have blocks of an arena below it.
        return;
    }
    const PackMask mask = raw & ~kPackTag;

    // The members first: if one of them cannot be moved, this block is still
    // marked as one of an arena, and it is looked at again the next time.
    packSettleMembers(PackBlock{from, mask, false}, layout);

    const std::size_t size = packWalkBlock(from, mask, layout, [](const PackMember &) {});
    std::byte *const to = packAllocate(size);
    packWalkBlock(from, mask, layout, [from, to](const PackMember &member) {
        if (member.isList())
        {
            packStoreCount(to + member.header(), member.count);
        }
        packMoveItems(to + member.offset, from + member.offset, member.count, member.field);
    });
    packStoreMask(to, layout, mask);
    handle.setPacked(to);
}

// --- Whole elements ---------------------------------------------------------

void packDestroy(PackHandle &handle, const PackLayout &layout) noexcept
{
    // The members of an inline block are trivial and do not have to be destroyed.
    if (handle.hasMemory())
    {
        const PackBlock block = packBlock(handle, layout);
        // Finding the members means going through the block. That is left out
        // when all of them are trivial, as in most of the blocks of a document.
        const PackMask destroyed = block.mask & layout.destroyBits;
        if (destroyed != 0)
        {
            PackPlaces places;
            packLocate(block, layout, places);
            for (PackMask rest = destroyed; rest != 0;)
            {
                const unsigned bit = packTakeLowest(rest);
                packDestroyItems(places.items[bit], places.count[bit], layout.field(bit));
            }
        }
        if (block.isOpen)
        {
            packFreeOpen(packOpenOf(handle), layout);
        }
        else if ((packLoadMask(block.at, layout) & kPackTag) == 0)
        {
            ::operator delete(handle.pointer());
        }
    }
    handle.clear();
}

void packCopyPacked(PackHandle &to, const PackHandle &from, const PackLayout &layout)
{
    assert(to.isEmpty());
    const PackBlock source = packBlock(from, layout);
    if (source.mask == 0)
    {
        return;
    }
    PackPlaces places;
    packLocate(source, layout, places);

    PackPlan plan;
    plan.size = packWalk(
        source.mask, layout, [&places](unsigned list, std::size_t) { return places.count[list]; },
        [&plan](const PackMember &member) { plan.add(member); });

    const bool isInline = packFitsInline(source.mask, plan.size, layout);
    std::byte *const block = isInline ? to.bytes() : packAllocate(plan.size);

    // `copied` has the members that exist in the new block, which have to be
    // destroyed if a later one throws.
    PackMask copied = 0;
    try
    {
        for (PackMask rest = source.mask & (layout.valueBits | layout.listBits); rest != 0;)
        {
            const unsigned bit = packTakeLowest(rest);
            packCopyItems(block + plan.offset[bit], places.items[bit], plan.count[bit], layout.field(bit));
            copied |= packBit(bit);
        }
    }
    catch (...)
    {
        while (copied != 0)
        {
            const unsigned bit = packTakeLowest(copied);
            packDestroyItems(block + plan.offset[bit], plan.count[bit], layout.field(bit));
        }
        if (!isInline)
        {
            ::operator delete(block);
        }
        to.clear();
        throw;
    }
    for (PackMask rest = source.mask & layout.listBits; rest != 0;)
    {
        const unsigned list = packTakeLowest(rest);
        packStoreCount(block + plan.offset[list] - kPackListHeaderBytes, plan.count[list]);
    }
    packStoreMask(block, layout, isInline ? source.mask | kPackTag : source.mask);
    if (!isInline)
    {
        to.setPacked(block);
    }
}

void packCopyOpen(PackHandle &to, const PackHandle &from, const PackLayout &layout)
{
    assert(to.isEmpty());
    const PackBlock source = packBlock(from, layout);
    if (source.mask == 0)
    {
        return;
    }
    PackPlaces places;
    packLocate(source, layout, places);

    PackOpenHeader *const open = packNewOpen(layout, nullptr);
    try
    {
        for (PackMask rest = source.mask & (layout.valueBits | layout.listBits); rest != 0;)
        {
            const unsigned bit = packTakeLowest(rest);
            const PackField &field = layout.field(bit);
            if (field.kind == PackKind::list)
            {
                PackOpenList *const list = packOpenList(open, field);
                list->items = packTakeItems(places.count[bit], field, list->capacity);
                packCopyItems(list->items, places.items[bit], places.count[bit], field);
                list->count = places.count[bit];
            }
            else
            {
                packCopyItems(packOpenValue(open, field), places.items[bit], 1, field);
            }
            // With its bit set, the member is destroyed with the block if a later
            // one throws.
            open->mask |= packBit(bit);
        }
    }
    catch (...)
    {
        to.setOpen(open);
        packDestroy(to, layout);
        throw;
    }
    open->mask = source.mask;
    to.setOpen(open);
}

/// One of the two elements that packEqual goes through.
struct PackSide
{
    PackBlock block;

    /// In a packed block, where the members that were taken so far end.
    std::size_t end;

    /// The items of a member, or none if the element does not have it. The
    /// members have to be taken in the order in which a packed block stores them.
    PackItems take(unsigned bit, const PackField &field) noexcept
    {
        if ((block.mask & packBit(bit)) == 0)
        {
            return {nullptr, 0};
        }
        if (block.isOpen)
        {
            if (field.kind == PackKind::list)
            {
                const auto list = packLoad<PackOpenList>(block.at + field.open);
                return {list.items, list.count};
            }
            return {block.at + field.open, 1};
        }
        std::uint32_t count = 1;
        std::size_t offset = packRoundUp(end, field.align);
        if (field.kind == PackKind::list)
        {
            const std::size_t header = packRoundUp(end, kPackListHeaderBytes);
            count = packLoadCount(block.at + header);
            offset = header + kPackListHeaderBytes;
        }
        end = offset + std::size_t{count} * field.size;
        return {block.at + offset, count};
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
// at once, because working out all the places first would need a lot of stack at
// each level.
bool packEqual(const PackHandle &a, const PackHandle &b, const PackLayout &layout) noexcept
{
    PackSide sideA{packBlock(a, layout), layout.maskBytes};
    PackSide sideB{packBlock(b, layout), layout.maskBytes};
    // XOR leaves the members that only one of them has.
    if (((sideA.block.mask ^ sideB.block.mask) & ~layout.requiredBits) != 0)
    {
        return false;
    }
    const PackMask either = sideA.block.mask | sideB.block.mask;
    for (const PackMask stored :
         {layout.alignBits[0], layout.alignBits[1], layout.alignBits[2], layout.alignBits[3], layout.listBits})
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

// --- Building in one step ---------------------------------------------------

// The size of the first chunk. The members that wait at the same time are those of
// the open elements, and in most documents they fit in this.
static constexpr std::size_t kPackFirstChunkBytes = 4096;

/// How many bytes the objects of a run take, with the unused bytes after them.
static std::size_t packRunBytes(std::size_t count, const PackField &field) noexcept
{
    return packRoundUp(count * field.size, kPackMaxAlign);
}

PackScratch::PackScratch(PackContext &context)
    : m_arena{context.arena()}, m_first{makeChunk(kPackFirstChunkBytes)}, m_top{m_first, start(m_first)}
{
    packArenaRetain(m_arena);
}

PackScratch::~PackScratch()
{
    packArenaRelease(m_arena);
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
            ++m_latestCount;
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
    // A member that the stage does not have yet has nothing to count. Counted
    // before the new run exists, which would be counted too.
    m_latestCount = (m_mask & packBit(bit)) == 0 ? 1 : count(bit) + 1;
    m_latest = ::new (static_cast<void *>(top.at)) PackRun{1, bit};
    top.at += bytes;
    m_mask |= packBit(bit);
    return m_latest->items();
}

std::size_t PackStage::count(unsigned bit) noexcept
{
    if ((m_mask & packBit(bit)) == 0)
    {
        return 0;
    }
    // The items of a list nearly always follow each other, so the list that is
    // asked about is the one that got the latest item.
    if (m_latest->bit == bit)
    {
        return m_latestCount;
    }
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
    packBuildBlock(to, layout, stage.m_mask, stage.m_scratch.m_arena, [&stage](auto visit) {
        stage.forEachRun([&visit](PackRun &run) { visit(run.bit, run.items(), run.count); });
    });
    stage.clear();
}

} // namespace mx::core
