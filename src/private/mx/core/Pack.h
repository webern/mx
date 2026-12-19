// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

// Compact storage for an element
// ------------------------------
// MusicXML allows dozens of optional members on some elements, and a real
// element has only a few of them. A C++ class with one data member for each
// would reserve room for all of them. A class that is built on this file stores
// only the members that are present.
//
// The object itself is 8 bytes, called the handle. It is in one of four states:
//
//   empty    All 8 bytes are zero. No member is present.
//   inline   The handle is a packed block. This is for a block that fits in 8
//            bytes and only has values that can be copied as bytes.
//   packed   The handle is a pointer to a packed block.
//   open     The handle is a pointer to an open block.
//
// An element is open while it is being built, and packed when it is finished.
//
// An open element
// ---------------
// An open block has room for every member that the class can have, each at a
// place of its own. A setter puts its value there and nothing else moves. So a
// reference to one member stays valid while the other members are set, as it
// would if the members were ordinary C++ data members. A list has its items in
// memory of its own, which grows as a std::vector does.
//
// An open block is large, but only a few elements are open at a time: when an
// element becomes a member of another one, it is packed first.
//
// A packed element
// ----------------
// A packed block has only the members that are present, and it never changes. It
// is a run of bytes in this order:
//
//   1. The mask. Bit 1 is set when the first member is present, bit 2 for the
//      second one, and so on. Bit 0 does not stand for a member. It is the tag,
//      which is explained below. The mask is 1, 2, 4 or 8 bytes, depending on
//      how many members the class has.
//   2. The values that are present. Those that can start at any address come
//      first, then those that have to start at a multiple of 2, of 4 and of 8.
//      Inside each of these groups they are in the order of their bits.
//   3. The lists that are present, in the order of their bits. A list starts
//      with a header of 8 bytes, which holds the number of items, and the items
//      follow.
//
// For example, take a class with three members: a one-byte enum (bit 1), a
// four-byte number (bit 2), and a list of child elements (bit 3). This is the
// block of an element that has the number 5 and two children:
//
//   bytes    0        1-3       4-7       8-15        16-23     24-31
//            mask     unused    number    header      child 0   child 1
//            1100               5         2 items
//
// The enum is absent, so its only cost is the bit that says so.
//
// The place of a member is not stored. The values before it are known from the
// mask, and their sizes are added up. Because of the order in point 2, the place
// follows from that sum alone. Each class has tables with the sums, so a getter
// looks up one number for each byte of the mask and does not loop over members.
//
// A setter that is called on a packed element opens it first. That moves its
// members, so a reference that was taken before is not valid after it. An
// element that code has just made or copied is not packed: it is open, or it
// is empty until its first setter opens it. What a parser returns is packed,
// and so is an element that was moved out of another one.
//
// A class whose members are kept in another one
// ---------------------------------------------
// Some groups and choices are flattened: [target] flatten-types in
// gen/cpp/config.toml lists them. Inside an element, a flattened class has no
// block and no handle. Its members are kept in the block of the element, among
// the element's own, each with a bit of the element's mask. A flattened choice
// also keeps the number of its alternative there, in a few bits that are flags.
//
// A flattened class still exists as a class of its own, with a layout of its
// own, which holds its members while it is built. Its setter on the element
// moves them into the element's block, and they are not in a class of that type
// any more. A PackPlace says which bit of the element each of them has. This is
// the place of FullNoteGroupChoice in a normal note, where the first two bits
// hold the number of the alternative:
//
//   FullNoteGroupChoice bit    1     2     3       4           5
//                              alternative pitch   unpitched   rest
//   Note bit                   6     7     8       9           10
//
// A getter of the element returns a view, such as FullNoteGroupChoiceView,
// which reads the members through the place. A view points at the handle of the
// element. To change the members, copy them out of the view into the class,
// change the class and set it back on the element. See PackView.
//
// Telling the states apart
// ------------------------
// A pointer and an inline block both start in the first byte of the handle. In an
// inline block the lowest bit of that byte is the tag, and it is always 1. A
// pointer is a multiple of 8, so its three lowest bits are 0, and the handle uses
// the second one to say that the block is open.
//
// A packed block that the handle points to uses the tag for something else. See
// kPackTag.
//
// Where the memory comes from
// ---------------------------
// A document has hundreds of thousands of packed blocks. Asking the allocator
// for each of them takes time, and each one costs a few bytes more than its
// size. A PackContext has an arena: large pieces of memory that the blocks are
// cut from, one after the other. The arena is freed in one go, with the
// document that owns the context.
//
// An element that is constructed with a context puts the blocks of its members
// in that arena. Without a context, they come from the allocator one by one,
// which is always correct and only slower. The comment on PackContext says what
// keeps an arena alive.
//
// Open blocks are needed and given back all the time, so they come from a small
// store of free blocks that each thread keeps.
//
// Who knows what
// --------------
// Pack.cpp moves, copies and destroys members without knowing their types, so it
// is compiled once for all classes. What depends on a type goes through PackOps,
// a few function pointers. The templates at the end of this file connect that to
// the real types, and the getters and setters of an element class call them.
//
// Rules that the functions keep
// -----------------------------
// - A bit of the mask is set when its member exists in the block. A member is
//   never constructed on top of another one, and never destroyed twice.
// - A packed block has at least one member. A list that is present has at
//   least one item, in an open block too: the bit of a list is cleared when its
//   last item goes.
// - Every member of an element is finished: an element that is a member of
//   another one is not open.
// - A function that can throw does so before it changes what the element holds.
//   It may have opened the element. The only exceptions are std::bad_alloc, and
//   whatever the copy constructor of a member throws.
// - A required member that is absent has its default value, in getters and in
//   comparisons. See packSetRequired.
// - Reading does not write, so two threads can read the same element.
// - A reference, OptRef or span that came from an open element is valid until
//   that member is set again, or the element is packed, moved or destroyed. For
//   a list, adding an item also ends it. One that was read through a view is
//   the same: it points into the element's block.
// - A view is valid as long as the element object exists, and it reads what the
//   element has when it is read. A setter does not end it, because it points at
//   the handle and not at the block. A view of an alternative, which asX() of a
//   choice returns, is the exception: it is made for the alternative that the
//   choice has at that time, and it reads the wrong members after a setter
//   changes the alternative.

#pragma once

#include "mx/core/OneOrMore.h"
#include "mx/core/OptRef.h"
#include "mx/core/Relocatable.h"

#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

// A getter is fast only when the compiler works out the places of the members
// from the layout of the class, which it knows while it compiles the getter. That
// needs the small functions below to be part of the getter, and not calls.
#if defined(__GNUC__) || defined(__clang__)
#define MX_PACK_INLINE [[gnu::always_inline]] inline
#elif defined(_MSC_VER)
#define MX_PACK_INLINE __forceinline
#else
#define MX_PACK_INLINE inline
#endif

namespace mx::core
{

// The lowest bit of a pointer is in its first byte only on a little-endian
// processor, which stores the low byte of a number first. The tag depends on it.
static_assert(std::endian::native == std::endian::little);

/// The members of an element that are present. See the top of this file.
using PackMask = std::uint64_t;

/// Bit 0 of a mask. In an inline block it is always set, which tells the block
/// from a pointer. In a packed block that a handle points to, it is set when the
/// block is in an arena, and must not be given back to the allocator.
inline constexpr PackMask kPackTag = 1;

/// The bit of a handle that says that it points to an open block.
inline constexpr std::uint64_t kPackOpenTag = 2;

/// The size of a handle, and so of the largest inline block.
inline constexpr std::size_t kPackHandleBytes = 8;

/// The size of the header of a list. The count takes 4 bytes. With 8, the items
/// start at a multiple of 8, as the header does.
inline constexpr std::size_t kPackListHeaderBytes = 8;

/// The strictest alignment that a member may have. A block starts at a multiple
/// of 8 on every platform, on the heap, in an arena and in a handle, so a member
/// can be placed at any multiple of 8 but not of more.
inline constexpr std::size_t kPackMaxAlign = 8;
static_assert(kPackMaxAlign <= __STDCPP_DEFAULT_NEW_ALIGNMENT__);

// --- Bits and bytes ---------------------------------------------------------

constexpr PackMask packBit(unsigned bit) noexcept
{
    return PackMask{1} << bit;
}

/// All the bits below `bit`. Subtracting 1 from 1000 gives 0111.
constexpr PackMask packBitsBelow(unsigned bit) noexcept
{
    return packBit(bit) - 1;
}

/// All the bits above `bit`.
constexpr PackMask packBitsAbove(unsigned bit) noexcept
{
    return ~(packBitsBelow(bit) | packBit(bit));
}

/// Removes the lowest bit that is set from `mask` and returns its position.
/// `mask` must not be 0.
constexpr unsigned packTakeLowest(PackMask &mask) noexcept
{
    const auto bit = static_cast<unsigned>(std::countr_zero(mask));
    mask &= ~packBit(bit);
    return bit;
}

/// Rounds `n` up to a multiple of `step`, which must be a power of two. Adding
/// step - 1 goes past the next multiple unless n is one already, and the mask
/// then clears the low bits to go back down to it.
constexpr std::size_t packRoundUp(std::size_t n, std::size_t step) noexcept
{
    return (n + step - 1) & ~(step - 1);
}

// A block is plain bytes. The mask, the counts and the pointer are read and
// written with memcpy, which is allowed at any address and for any type that can
// be copied as bytes. Compilers turn it into one instruction.

template <typename T> MX_PACK_INLINE T packLoad(const std::byte *from) noexcept
{
    static_assert(std::is_trivially_copyable_v<T>);
    T value;
    std::memcpy(&value, from, sizeof(T));
    return value;
}

template <typename T> MX_PACK_INLINE void packStore(std::byte *to, T value) noexcept
{
    static_assert(std::is_trivially_copyable_v<T>);
    std::memcpy(to, &value, sizeof(T));
}

// --- The context ------------------------------------------------------------

/// What a PackContext refers to. Only Pack.cpp knows what is in it.
struct PackArena;

/// Gives the elements of one document an arena for their packed blocks. See
/// "Where the memory comes from" at the top of this file.
///
///     PackContext context;
///     Measure measure{context};
///     Note note{context};
///     ...
///     measure.addNote(std::move(note));   // the block of the note is in the arena
///     ...
///     Document document{std::move(root), std::move(context)};
///
/// The blocks in an arena are those of the members of elements that were
/// constructed with its context. So the arena has to exist as long as these
/// elements do, and it does, without any care from the caller: an open element
/// keeps its arena alive, and so does the PackContext. When such an element
/// becomes a member of one that does not use the same arena, its blocks are
/// moved out to the allocator first. The last owner frees the arena.
///
/// The elements of one context have to be built by one thread at a time.
class PackContext final
{
  public:
    /// Does not allocate. The arena is made when the first element needs it.
    PackContext() noexcept = default;

    PackContext(const PackContext &) = delete;
    PackContext &operator=(const PackContext &) = delete;

    PackContext(PackContext &&other) noexcept : m_arena{std::exchange(other.m_arena, nullptr)}
    {
    }

    PackContext &operator=(PackContext &&other) noexcept
    {
        PackContext taken{std::move(other)};
        std::swap(m_arena, taken.m_arena);
        return *this;
    }

    ~PackContext();

    /// The arena, which is made now if there is none yet.
    PackArena *arena();

    /// The arena, or null if none was made yet.
    PackArena *arenaIfAny() const noexcept
    {
        return m_arena;
    }

    /// How many bytes the arena has asked the allocator for.
    std::size_t arenaBytes() const noexcept;

  private:
    PackArena *m_arena = nullptr;
};

// --- The type of a member ---------------------------------------------------

/// What Pack.cpp has to know about the type of a member. Only copy and settle may
/// throw.
struct PackOps
{
    /// Constructs a copy of `from` in the memory at `to`. The copy is finished,
    /// as every member is.
    void (*copy)(void *to, const void *from);

    /// Moves `from` to the memory at `to`, and destroys `from`. The two may
    /// overlap.
    void (*relocate)(void *to, void *from) noexcept;

    void (*destroy)(void *at) noexcept;

    bool (*equal)(const void *a, const void *b) noexcept;

    /// Finishes the value at `at`, which is about to become a member of an
    /// element that uses `arena`, or the allocator if that is null. See
    /// packSettle. Null for a type that does not hold elements.
    void (*settle)(void *at, PackArena *arena);

    /// The value is nothing but its bytes: copying them copies it, and it does
    /// not have to be destroyed.
    bool isTrivial;

    /// Copying the bytes moves the value, if the original is then forgotten. See
    /// kRelocatable.
    bool isRelocatable;

    /// True when `settle` is not null. A layout is made while compiling, and
    /// there it reads this, for the reason that PackField::isRequired gives.
    bool settles;
};

// std::launder returns a pointer to the object that exists at an address now. A
// pointer that comes from an array of bytes refers to a byte, even when a T was
// constructed there, and using it as a T without launder is undefined behavior.

/// The T at an address where a T is known to exist.
template <typename T> MX_PACK_INLINE T *packObject(void *at) noexcept
{
    return std::launder(static_cast<T *>(at));
}

template <typename T> MX_PACK_INLINE const T *packObject(const void *at) noexcept
{
    return std::launder(static_cast<const T *>(at));
}

/// Chooses the constructor of an element that makes a packed copy. The copy
/// constructor makes an open one, which a caller can go on to change. A member is
/// never open, so the copy of a member is made with this.
struct PackPackedCopy
{
};

inline constexpr PackPackedCopy kPackPackedCopy{};

template <typename T> void packOpCopy(void *to, const void *from)
{
    if constexpr (requires(const T &value) { T(kPackPackedCopy, value); })
    {
        ::new (to) T(kPackPackedCopy, *packObject<T>(from));
    }
    else
    {
        ::new (to) T(*packObject<T>(from));
    }
}

template <typename T> void packOpRelocate(void *to, void *from) noexcept
{
    // The two can overlap, so the value waits in a local variable while `from` is
    // destroyed.
    T *const source = packObject<T>(from);
    T value(std::move(*source));
    source->~T();
    ::new (to) T(std::move(value));
}

template <typename T> void packOpDestroy(void *at) noexcept
{
    packObject<T>(at)->~T();
}

template <typename T> bool packOpEqual(const void *a, const void *b) noexcept
{
    return *packObject<T>(a) == *packObject<T>(b);
}

/// True for a type that holds elements, which have to be finished before the
/// value becomes a member. Such a type has the function packSettle.
template <typename T>
concept PackSettles = requires(T &value, PackArena *arena) { value.packSettle(arena); };

template <typename T> void packOpSettle(void *at, PackArena *arena)
{
    packObject<T>(at)->packSettle(arena);
}

template <typename T> consteval PackOps packOpsOf()
{
    PackOps ops{&packOpCopy<T>,    &packOpRelocate<T>,
                &packOpDestroy<T>, &packOpEqual<T>,
                nullptr,           std::is_trivially_copyable_v<T>,
                kRelocatable<T>,   false};
    if constexpr (PackSettles<T>)
    {
        ops.settle = &packOpSettle<T>;
        ops.settles = true;
    }
    return ops;
}

template <typename T> inline constexpr PackOps kPackOps = packOpsOf<T>();

// --- The layout of a class --------------------------------------------------

enum class PackKind : std::uint8_t
{
    /// One object.
    value,

    /// A member that is only present or absent, such as <chord/>. It has a bit
    /// and does not take up space in a block.
    flag,

    /// A repeated member.
    list,
};

/// One member of a class.
struct PackField
{
    /// Null for a flag.
    const PackOps *ops;

    /// The size of the value, or of one item of a list. 0 for a flag.
    std::uint16_t size;

    /// The place of the member in an open block, counted from the start of the
    /// block. For a list, this is the place of its PackOpenList. packFields fills
    /// it in.
    std::uint16_t open;

    std::uint8_t align;
    PackKind kind;

    /// A value or a list can be required. This is not worked out from
    /// defaultValue, because GCC with UndefinedBehaviorSanitizer cannot compare a
    /// function pointer with null while compiling.
    bool isRequired;

    /// Returns the value that a required member has when it is absent, or the one
    /// item that a required list has then. Null for every other member.
    const void *(*defaultValue)() noexcept;
};

template <typename T> const void *packDefaultValue() noexcept
{
    return &OptRef<T>{}.value();
}

/// What values and list items have in common. `packValue` and `packList` are the
/// functions to call.
template <typename T> consteval PackField packFieldOf(PackKind kind)
{
    static_assert(alignof(T) <= kPackMaxAlign);
    static_assert(sizeof(T) <= std::numeric_limits<std::uint16_t>::max());
    // Members move when their element is packed, and a move that failed halfway
    // could not be undone.
    static_assert(std::is_nothrow_move_constructible_v<T> && std::is_nothrow_move_assignable_v<T> &&
                  std::is_nothrow_destructible_v<T>);
    return PackField{
        &kPackOps<T>, static_cast<std::uint16_t>(sizeof(T)), 0, static_cast<std::uint8_t>(alignof(T)), kind, false,
        nullptr};
}

/// Describes an optional member that holds one T.
template <typename T> consteval PackField packValue()
{
    return packFieldOf<T>(PackKind::value);
}

/// Describes a required member that holds one T.
template <typename T> consteval PackField packRequiredValue()
{
    PackField field = packFieldOf<T>(PackKind::value);
    field.isRequired = true;
    field.defaultValue = &packDefaultValue<T>;
    return field;
}

/// Describes a member that is only present or absent.
consteval PackField packFlag()
{
    return PackField{nullptr, 0, 0, 1, PackKind::flag, false, nullptr};
}

/// Describes a member that holds any number of T.
template <typename T> consteval PackField packList()
{
    return packFieldOf<T>(PackKind::list);
}

/// Describes a member that holds at least one T. When it is absent, it has one
/// item, which is T{}. See OneOrMore.
template <typename T> consteval PackField packRequiredList()
{
    PackField field = packFieldOf<T>(PackKind::list);
    field.isRequired = true;
    field.defaultValue = &packDefaultValue<T>;
    return field;
}

/// The start of an open block.
struct alignas(kPackMaxAlign) PackOpenHeader
{
    /// The arena for the blocks of the members, which this block keeps alive, or
    /// null for the allocator.
    PackArena *arena;

    /// The members that are present. There is no tag.
    PackMask mask;
};

static_assert(sizeof(PackOpenHeader) == 16);

/// A list in an open block. The items are in memory of their own.
struct alignas(kPackMaxAlign) PackOpenList
{
    /// Null when the list has never had an item.
    std::byte *items;

    std::uint32_t count;

    /// How many items the memory has room for.
    std::uint32_t capacity;
};

static_assert(sizeof(PackOpenList) == 16);

/// The members of a class, in the order of their bits, and what is worked out
/// from them ahead of time. packFields makes it.
template <std::size_t N> struct PackFields
{
    std::array<PackField, N> fields;

    /// For adding up the sizes of the values that a mask has, one byte of the
    /// mask at a time. sums[b][v] is the sum of the sizes of the values whose bits
    /// are set, when v is byte b of the mask. The members have the bits 1 to N,
    /// so the mask has (N + 8) / 8 bytes with bits in them.
    std::uint16_t sums[(N + 8) / 8][256];
};

/// Makes the PackFields of a class. The values have to come before the lists.
///
/// This runs while compiling, so a `throw` here does not throw. It is a compile
/// error that shows the line.
template <std::size_t N> consteval PackFields<N> packFields(const PackField (&members)[N])
{
    PackFields<N> made{};
    std::size_t end = sizeof(PackOpenHeader);
    std::size_t sizes = 0;
    for (std::size_t i = 0; i < N; ++i)
    {
        made.fields[i] = members[i];
        if (members[i].kind == PackKind::flag)
        {
            continue;
        }
        const bool isList = members[i].kind == PackKind::list;
        const std::size_t place = packRoundUp(end, isList ? alignof(PackOpenList) : members[i].align);
        end = place + (isList ? sizeof(PackOpenList) : members[i].size);
        sizes += isList ? 0 : members[i].size;
        if (end > std::numeric_limits<std::uint16_t>::max() || sizes > std::numeric_limits<std::uint16_t>::max())
        {
            throw "the class has too many members";
        }
        made.fields[i].open = static_cast<std::uint16_t>(place);
    }
    for (std::size_t byte = 0; byte < (N + 8) / 8; ++byte)
    {
        for (unsigned v = 0; v < 256; ++v)
        {
            std::size_t sum = 0;
            for (unsigned digit = 0; digit < 8; ++digit)
            {
                const std::size_t bit = byte * 8 + digit;
                if (((v >> digit) & 1u) != 0 && bit >= 1 && bit <= N && members[bit - 1].kind == PackKind::value)
                {
                    sum += members[bit - 1].size;
                }
            }
            made.sums[byte][v] = static_cast<std::uint16_t>(sum);
        }
    }
    return made;
}

/// Everything that Pack.cpp knows about a class.
struct PackLayout
{
    /// The member with bit b is fields[b - 1].
    const PackField *fields;

    /// The number of members. Their bits are 1 to fieldCount.
    std::uint8_t fieldCount;

    /// The size of the mask in a packed block: 1, 2, 4 or 8.
    std::uint8_t maskBytes;

    /// The size of an open block.
    std::uint16_t openBytes;

    /// The members of each kind, as masks. A bit that is in neither is a flag.
    PackMask valueBits;
    PackMask listBits;

    /// The values and lists that are required.
    PackMask requiredBits;

    /// The members that can be in an inline block: the flags, and the values
    /// that are trivial.
    PackMask inlineBits;

    /// The values and lists whose type is not trivial, so they have to be
    /// destroyed. An element that has none of them is destroyed without looking
    /// for its members.
    PackMask destroyBits;

    /// The values and lists whose type holds elements. See PackOps::settle.
    PackMask settleBits;

    /// The values that have to start at a multiple of 1, 2, 4 and 8. A packed
    /// block has them in this order.
    PackMask alignBits[4];

    /// PackFields::sums of the class. See packSizeSum.
    const std::uint16_t (*sums)[256];

    constexpr const PackField &field(unsigned bit) const noexcept
    {
        return fields[bit - 1];
    }
};

/// Which of PackLayout::alignBits a value with this alignment is in.
constexpr unsigned packAlignClass(std::size_t align) noexcept
{
    return align == 1 ? 0 : align == 2 ? 1 : align == 4 ? 2 : 3;
}

/// Makes the layout of a class from what packFields has made, which must exist
/// as long as the program runs. As in packFields, a `throw` here is a compile
/// error.
template <std::size_t N> consteval PackLayout packLayout(const PackFields<N> &made)
{
    const std::array<PackField, N> &fields = made.fields;

    // A mask has at most 64 bits, and bit 0 is the tag.
    static_assert(N <= 63);

    PackLayout layout{};
    layout.fields = fields.data();
    layout.sums = made.sums;
    layout.fieldCount = static_cast<std::uint8_t>(N);
    // The bits of the members and the tag.
    layout.maskBytes = N + 1 <= 8 ? 1 : N + 1 <= 16 ? 2 : N + 1 <= 32 ? 4 : 8;

    std::size_t openEnd = sizeof(PackOpenHeader);
    for (unsigned bit = 1; bit <= N; ++bit)
    {
        const PackField &field = fields[bit - 1];
        if (field.isRequired)
        {
            layout.requiredBits |= packBit(bit);
        }
        if (field.kind != PackKind::flag)
        {
            layout.destroyBits |= field.ops->isTrivial ? 0 : packBit(bit);
            layout.settleBits |= field.ops->settles ? packBit(bit) : 0;
        }
        switch (field.kind)
        {
        case PackKind::value:
            if (layout.listBits != 0)
            {
                // The order in a packed block is values first and then lists, and
                // the functions rely on the lists having the higher bits.
                throw "a value comes after a list";
            }
            layout.valueBits |= packBit(bit);
            layout.alignBits[packAlignClass(field.align)] |= packBit(bit);
            if (field.ops->isTrivial)
            {
                layout.inlineBits |= packBit(bit);
            }
            openEnd = field.open + std::size_t{field.size};
            break;
        case PackKind::flag:
            layout.inlineBits |= packBit(bit);
            break;
        case PackKind::list:
            layout.listBits |= packBit(bit);
            openEnd = field.open + sizeof(PackOpenList);
            break;
        }
        if (field.kind != PackKind::flag && field.open < sizeof(PackOpenHeader))
        {
            throw "the members did not come from packFields";
        }
    }
    if (packRoundUp(openEnd, kPackMaxAlign) > std::numeric_limits<std::uint16_t>::max())
    {
        throw "the class has too many members";
    }
    layout.openBytes = static_cast<std::uint16_t>(packRoundUp(openEnd, kPackMaxAlign));
    return layout;
}

// --- Places in a packed block -----------------------------------------------

// A getter has to know where its member is, and that depends on which of the
// values before it are present. Their sizes are added up from a table, one byte
// of the mask at a time. When the compiler knows the layout, it knows which bytes
// can have a value in them at all, and looks up only those: one or two for most
// classes.

/// One step of packSizeSum, for byte B of the mask.
template <unsigned B>
MX_PACK_INLINE constexpr std::size_t packSizeSumOfByte(PackMask values, PackMask possible,
                                                       const PackLayout &layout) noexcept
{
    return ((possible >> (8 * B)) & 0xff) != 0 ? std::size_t{layout.sums[B][(values >> (8 * B)) & 0xff]} : 0;
}

template <unsigned... B>
MX_PACK_INLINE constexpr std::size_t packSizeSumOfBytes(PackMask values, PackMask possible, const PackLayout &layout,
                                                        std::integer_sequence<unsigned, B...>) noexcept
{
    return (packSizeSumOfByte<B>(values, possible, layout) + ...);
}

/// The sum of the sizes of the values in `values`. `possible` has every bit
/// that `values` can have: nothing is looked up for a byte in which it has none.
MX_PACK_INLINE constexpr std::size_t packSizeSum(PackMask values, PackMask possible, const PackLayout &layout) noexcept
{
    return packSizeSumOfBytes(values, possible, layout, std::make_integer_sequence<unsigned, 8>{});
}

/// The values that a packed block has before the value `bit`: all those with a
/// smaller alignment, and those with the same alignment and a lower bit.
MX_PACK_INLINE constexpr PackMask packValuesBefore(const PackLayout &layout, unsigned bit) noexcept
{
    const unsigned own = packAlignClass(layout.field(bit).align);
    PackMask before = layout.alignBits[own] & packBitsBelow(bit);
    for (unsigned smaller = 0; smaller < own; ++smaller)
    {
        before |= layout.alignBits[smaller];
    }
    return before;
}

// The values are in the order of their alignment, and the size of a value is a
// multiple of its alignment. So there are unused bytes only where the alignment
// goes up, and rounding up once, at the end, gives the same place as rounding up
// at each of those steps.

/// The place of the value `bit` in a packed block with this mask. If the value is
/// absent, this is where it would go.
MX_PACK_INLINE constexpr std::size_t packValueOffset(PackMask mask, const PackLayout &layout, unsigned bit) noexcept
{
    const PackMask before = packValuesBefore(layout, bit);
    return packRoundUp(layout.maskBytes + packSizeSum(mask & before, before, layout), layout.field(bit).align);
}

/// Where the values of a packed block with this mask end.
MX_PACK_INLINE constexpr std::size_t packValueEnd(PackMask mask, const PackLayout &layout) noexcept
{
    const PackMask values = mask & layout.valueBits;
    std::size_t align = 1;
    for (unsigned c = 0; c < 4; ++c)
    {
        if ((values & layout.alignBits[c]) != 0)
        {
            align = std::size_t{1} << c;
        }
    }
    return packRoundUp(layout.maskBytes + packSizeSum(values, layout.valueBits, layout), align);
}

// --- The handle -------------------------------------------------------------

/// The only data member of an element. The top of this file explains its four
/// states.
///
/// A handle does not know the layout of its element, so it cannot copy or
/// destroy the members. Packed does that.
class PackHandle final
{
  public:
    constexpr PackHandle() noexcept : m_word{}
    {
    }

    PackHandle(const PackHandle &) = delete;
    PackHandle &operator=(const PackHandle &) = delete;

    /// Takes the content of `other` and leaves it empty.
    ///
    /// A handle can be moved by copying its bytes. They are either a pointer, or
    /// a block whose values are all trivial.
    PackHandle(PackHandle &&other) noexcept
    {
        std::memcpy(m_word, other.m_word, sizeof(m_word));
        other.clear();
    }

    void swap(PackHandle &other) noexcept
    {
        PackHandle taken{std::move(other)};
        std::memcpy(other.m_word, m_word, sizeof(m_word));
        std::memcpy(m_word, taken.m_word, sizeof(m_word));
    }

    /// The 8 bytes as a number. Where a pointer has 4 bytes, the other 4 are zero.
    MX_PACK_INLINE std::uint64_t word() const noexcept
    {
        return packLoad<std::uint64_t>(m_word);
    }

    MX_PACK_INLINE bool isEmpty() const noexcept
    {
        return word() == 0;
    }

    MX_PACK_INLINE bool isInline() const noexcept
    {
        return (word() & kPackTag) != 0;
    }

    MX_PACK_INLINE bool isOpen() const noexcept
    {
        return (word() & (kPackTag | kPackOpenTag)) == kPackOpenTag;
    }

    /// True when the handle points to a packed block.
    MX_PACK_INLINE bool isPacked() const noexcept
    {
        return (word() & (kPackTag | kPackOpenTag)) == 0 && word() != 0;
    }

    /// True when there is memory to give back, or a member that may have to be
    /// destroyed. An inline block has neither.
    MX_PACK_INLINE bool hasMemory() const noexcept
    {
        return !isInline() && !isEmpty();
    }

    /// The block that the handle points to, open or packed. Only for a handle
    /// that is not inline.
    MX_PACK_INLINE std::byte *pointer() const noexcept
    {
        return reinterpret_cast<std::byte *>(static_cast<std::uintptr_t>(word() & ~kPackOpenTag));
    }

    /// The bytes of the handle, which are the block when it is inline.
    MX_PACK_INLINE const std::byte *bytes() const noexcept
    {
        return m_word;
    }

    MX_PACK_INLINE std::byte *bytes() noexcept
    {
        return m_word;
    }

    /// Makes the handle empty. It does not destroy members or free a block.
    void clear() noexcept
    {
        std::memset(m_word, 0, sizeof(m_word));
    }

    /// Makes the handle point to a packed block, and forgets what it held.
    void setPacked(std::byte *block) noexcept
    {
        packStore(m_word, std::uint64_t{reinterpret_cast<std::uintptr_t>(block)});
    }

    /// Makes the handle point to an open block, and forgets what it held.
    void setOpen(PackOpenHeader *open) noexcept
    {
        packStore(m_word, std::uint64_t{reinterpret_cast<std::uintptr_t>(open)} | kPackOpenTag);
    }

  private:
    alignas(kPackMaxAlign) std::byte m_word[kPackHandleBytes];
};

static_assert(sizeof(PackHandle) == kPackHandleBytes && alignof(PackHandle) == kPackMaxAlign);
static_assert(sizeof(void *) <= kPackHandleBytes);

// --- Operations that do not know the types ----------------------------------

/// Reads the mask at the start of a packed block, with the tag.
MX_PACK_INLINE PackMask packLoadMask(const std::byte *block, const PackLayout &layout) noexcept
{
    switch (layout.maskBytes)
    {
    case 1:
        return packLoad<std::uint8_t>(block);
    case 2:
        return packLoad<std::uint16_t>(block);
    case 4:
        return packLoad<std::uint32_t>(block);
    default:
        return packLoad<std::uint64_t>(block);
    }
}

/// The block of an element, for reading.
struct PackBlock
{
    /// Null when the element is empty.
    const std::byte *at;

    /// The members that are present, without the tag.
    PackMask mask;

    bool isOpen;
};

MX_PACK_INLINE PackBlock packBlock(const PackHandle &handle, const PackLayout &layout) noexcept
{
    const std::uint64_t word = handle.word();
    if ((word & kPackTag) != 0)
    {
        return {handle.bytes(), packLoadMask(handle.bytes(), layout) & ~kPackTag, false};
    }
    const std::byte *const at = handle.pointer();
    if (at == nullptr)
    {
        return {nullptr, 0, false};
    }
    if ((word & kPackOpenTag) != 0) [[unlikely]]
    {
        return {at, packLoad<PackMask>(at + offsetof(PackOpenHeader, mask)), true};
    }
    return {at, packLoadMask(at, layout) & ~kPackTag, false};
}

/// The members that are present, without the tag.
MX_PACK_INLINE PackMask packMask(const PackHandle &handle, const PackLayout &layout) noexcept
{
    return packBlock(handle, layout).mask;
}

MX_PACK_INLINE bool packHas(const PackHandle &handle, const PackLayout &layout, unsigned bit) noexcept
{
    return (packMask(handle, layout) & packBit(bit)) != 0;
}

/// The items of a list: the address of the first one, and how many there are. An
/// absent list has 0 items and a null address.
struct PackItems
{
    const std::byte *first;
    std::uint32_t count;
};

MX_PACK_INLINE PackItems packItems(const PackHandle &handle, const PackLayout &layout, unsigned bit) noexcept
{
    const PackBlock block = packBlock(handle, layout);
    if ((block.mask & packBit(bit)) == 0)
    {
        return {nullptr, 0};
    }
    if (block.isOpen) [[unlikely]]
    {
        const auto list = packLoad<PackOpenList>(block.at + layout.field(bit).open);
        return {list.items, list.count};
    }
    // The lists follow the values, and each one has to be stepped over to find
    // the next. A class rarely has more than a few that are present.
    std::size_t header = packRoundUp(packValueEnd(block.mask, layout), kPackListHeaderBytes);
    for (PackMask rest = block.mask & layout.listBits & packBitsBelow(bit); rest != 0;)
    {
        const PackField &field = layout.field(packTakeLowest(rest));
        const auto count = packLoad<std::uint32_t>(block.at + header);
        header = packRoundUp(header + kPackListHeaderBytes + std::size_t{count} * field.size, kPackListHeaderBytes);
    }
    return {block.at + header + kPackListHeaderBytes, packLoad<std::uint32_t>(block.at + header)};
}

/// The address of the value `bit`, or nullptr when it is absent.
MX_PACK_INLINE const std::byte *packFindBytes(const PackHandle &handle, const PackLayout &layout, unsigned bit) noexcept
{
    const PackBlock block = packBlock(handle, layout);
    if ((block.mask & packBit(bit)) == 0)
    {
        return nullptr;
    }
    const std::size_t offset =
        block.isOpen ? std::size_t{layout.field(bit).open} : packValueOffset(block.mask, layout, bit);
    return block.at + offset;
}

/// Where the members of one element are, open or packed. The entry of a bit only
/// has a meaning when its member is present. For a value, `count` is 1.
struct PackPlaces
{
    std::byte *items[64];
    std::uint32_t count[64];
};

/// Finds every member of an element in one pass over its mask. This is cheaper
/// than a getter for each member, which adds up the sizes before its own each
/// time. `block` is what packBlock returned for the element, and it must not be
/// empty.
void packLocate(const PackBlock &block, const PackLayout &layout, PackPlaces &places) noexcept;

/// Opens an element that is not open, so that its members can be set. A packed
/// block is given back, and the members move to the open one. The new open block
/// does not use an arena. Throws std::bad_alloc, and then nothing has changed.
PackOpenHeader *packOpen(PackHandle &handle, const PackLayout &layout);

/// Gives an empty element an open block that uses the arena of `context`.
void packOpenWith(PackHandle &handle, const PackLayout &layout, PackContext &context);

/// The open block of an element, which is opened if it is not open yet.
MX_PACK_INLINE PackOpenHeader *packOpened(PackHandle &handle, const PackLayout &layout)
{
    if (handle.isOpen()) [[likely]]
    {
        return reinterpret_cast<PackOpenHeader *>(handle.pointer());
    }
    return packOpen(handle, layout);
}

/// The arena that the members of this element go to: the one of its open block,
/// or null.
MX_PACK_INLINE PackArena *packArenaOf(const PackHandle &handle) noexcept
{
    return handle.isOpen() ? reinterpret_cast<const PackOpenHeader *>(handle.pointer())->arena : nullptr;
}

/// Makes room for one more item at the end of the list `bit` of an open block,
/// and returns its address. The memory there is uninitialized, and the mask and
/// the count already include the new item. The caller has to construct it right
/// away, in a way that cannot throw.
[[nodiscard]] void *packAppend(PackOpenHeader *open, const PackLayout &layout, unsigned bit);

/// Replaces the list `bit` of an open block with `count` new items, which the
/// caller has to construct as for packAppend. The old items are destroyed once
/// nothing can fail. Returns nullptr if `count` is 0.
[[nodiscard]] void *packReplaceList(PackOpenHeader *open, const PackLayout &layout, unsigned bit, std::size_t count);

/// Sets the flags that are in both `which` and `on`, and clears the others that
/// are in `which`. Throws std::bad_alloc if the element has to be opened.
void packSetFlags(PackHandle &handle, const PackLayout &layout, PackMask which, PackMask on);

/// Removes a member of any kind, if it is present. A list is removed with all of
/// its items. Throws std::bad_alloc if the element has to be opened.
void packErase(PackHandle &handle, const PackLayout &layout, unsigned bit);

/// Destroys all the members, gives back the memory, and leaves the handle empty.
void packDestroy(PackHandle &handle, const PackLayout &layout) noexcept;

/// Copies the members of `from` into `to`, which must be empty, and leaves `to`
/// open. The copy does not use the arena of `from`, so that it can go to another
/// thread. `to` is still empty if a copy throws.
void packCopyOpen(PackHandle &to, const PackHandle &from, const PackLayout &layout);

/// The same, but `to` is packed afterwards, in memory from the allocator.
void packCopyPacked(PackHandle &to, const PackHandle &from, const PackLayout &layout);

/// True when both have the same members with equal values. A required member that
/// is absent counts as its default value.
bool packEqual(const PackHandle &a, const PackHandle &b, const PackLayout &layout) noexcept;

/// Finishes an element that is about to become a member of one that uses `arena`,
/// or the allocator if that is null.
///
/// An open element is packed. Its block goes into `arena`.
///
/// Blocks that may be in another arena are moved to the allocator, with all the
/// blocks below them, because nothing would keep that arena alive for them. These
/// are the blocks of an open element that uses another arena, and a packed block
/// that is in any arena: the block does not say which one it is in.
///
/// Throws std::bad_alloc. The element is then still correct, and some of its
/// blocks may have moved.
void packSettle(PackHandle &handle, const PackLayout &layout, PackArena *arena);

/// Packs an element if it is open, into `arena`, and does nothing else. This is
/// for a parser, whose elements are all in the arena of its document. It does
/// not look at the members, so it is only correct when their blocks are in
/// `arena` already, or come from the allocator.
void packSeal(PackHandle &handle, const PackLayout &layout, PackArena *arena);

/// Gives the free blocks that this thread keeps for open elements back to the
/// allocator. The library does not need to call this. Tests call it before they
/// count allocations, so that the counts do not depend on what was freed before.
void packReleaseFreeBlocks() noexcept;

// --- Members that are kept in the block of another class ----------------------

/// Finds one member of a flattened class in the block of the element that has
/// it. For a value, `first` is its address and `count` is 1, or they are null
/// and 0 when it is absent. For a list they are its items.
using PackFinder = PackItems (*)(const PackHandle &handle) noexcept;

/// Says where the members of a flattened class are. A flattened class does not
/// get a block of its own inside the element that has it. Its members are kept in
/// the block of that element, between the element's own.
///
/// The flattened class also exists as a class of its own, with a layout of its
/// own, and `bits` is indexed by the bits of that layout. packPlace makes one.
struct PackPlace
{
    /// The layout of the class whose block has the members.
    const PackLayout *layout;

    /// For each bit of the flattened class's own layout, the bit of the same
    /// member in `layout`. bits[0] is not used.
    const std::uint8_t *bits;

    /// The places of the members of the flattened class that are flattened
    /// classes themselves, in an order that the generated code knows. Null when
    /// there are none.
    const PackPlace *const *inner;

    /// The functions that find the members, indexed as `bits` is. Null for a
    /// flag and for entry 0.
    ///
    /// A view does not know `layout` while it is compiled, and a getter that
    /// worked from it would have to work out the place of its member from the
    /// layout's tables each time. These functions are compiled with the layout
    /// known, so they are as quick as the getters of the element itself.
    const PackFinder *finders;
};

/// The layout that is made from these fields, as a constant.
template <const auto &Fields> inline constexpr PackLayout kPackLayoutOf = packLayout(Fields);

/// The PackFinder of the member `Bit` of a layout that is a constant.
template <const PackLayout &Layout, unsigned Bit> PackItems packFindIn(const PackHandle &handle) noexcept
{
    if constexpr (Layout.field(Bit).kind == PackKind::list)
    {
        return packItems(handle, Layout, Bit);
    }
    else
    {
        const std::byte *const at = packFindBytes(handle, Layout, Bit);
        return {at, at != nullptr ? 1u : 0u};
    }
}

/// The entry of PackPlace::finders for the member `Bit` of the layout.
template <const PackLayout &Layout, unsigned Bit> consteval PackFinder packFinderFor()
{
    if constexpr (Bit == 0)
    {
        return nullptr;
    }
    else if constexpr (Layout.field(Bit).kind == PackKind::flag)
    {
        return nullptr;
    }
    else
    {
        return &packFindIn<Layout, Bit>;
    }
}

template <const auto &Fields, const auto &Bits, std::size_t... I>
consteval std::array<PackFinder, sizeof...(I)> packFindersOf(std::index_sequence<I...>)
{
    return {packFinderFor<kPackLayoutOf<Fields>, Bits[I]>()...};
}

/// PackPlace::finders for the place whose bits are `Bits` in the class with the
/// fields `Fields`.
template <const auto &Fields, const auto &Bits>
inline constexpr std::array<PackFinder, std::size(Bits)> kPackFinders =
    packFindersOf<Fields, Bits>(std::make_index_sequence<std::size(Bits)>{});

/// Makes the place of a flattened class in the class that has the fields
/// `Fields` and the layout `layout`, which is made from them. `Bits` is as
/// PackPlace::bits, and `inner` as PackPlace::inner.
template <const auto &Fields, const auto &Bits>
consteval PackPlace packPlace(const PackLayout &layout, const PackPlace *const *inner)
{
    return PackPlace{&layout, Bits, inner, kPackFinders<Fields, Bits>.data()};
}

/// A handle without members that is never destroyed. A view of it reads the
/// default of every member.
inline constinit const PackHandle kPackEmptyHandle{};

/// `count` bits of the mask that are next to each other, as a number. `first` is
/// the lowest of them. A flattened choice keeps the number of its alternative so.
MX_PACK_INLINE unsigned packBits(const PackHandle &handle, const PackLayout &layout, unsigned first,
                                 unsigned count) noexcept
{
    return static_cast<unsigned>((packMask(handle, layout) >> first) & packBitsBelow(count));
}

/// Sets the bits that packBits reads. They have to be flags.
void packSetBits(PackHandle &handle, const PackLayout &layout, unsigned first, unsigned count, unsigned value);

/// Opens `to`, which is laid out by `layout`, with the arena of `from`. It does
/// nothing unless `to` is empty and `from` is open and has an arena. An object
/// that is made to hold `from` and nothing else uses this, so that `from` does
/// not have to leave its arena.
void packOpenLike(PackHandle &to, const PackLayout &layout, const PackHandle &from);

/// Moves the members of `from`, which is laid out by `own`, to the place in `to`.
/// What `to` had at the place before is destroyed, and `from` is left without
/// members. `to` is opened if it is not open. If it is empty it is opened with
/// the arena of `from`, when `from` has one.
///
/// If this throws, both objects are still valid and `to` has what it had.
void packMoveInto(PackHandle &to, const PackPlace &place, PackHandle &from, const PackLayout &own);

/// Copies the members that `from` has at the place into `to`, which has to be
/// empty and is laid out by `own`. `to` is open afterwards and does not use an
/// arena, or it is still empty when there was nothing to copy.
void packCopyOut(PackHandle &to, const PackLayout &own, const PackHandle &from, const PackPlace &place);

/// Makes the views that getters return. OptRef lets only its friends do that.
struct PackAccess
{
    /// `value` is nullptr for an absent member.
    template <typename T> MX_PACK_INLINE static OptRef<T> optRef(const T *value) noexcept
    {
        return value ? OptRef<T>{value} : OptRef<T>{};
    }
};

template <typename T> bool packIsMember(const PackLayout &layout, unsigned bit, PackKind kind) noexcept;

/// What a generated view class derives from. A view reads the members of a
/// flattened class where they are, in the block of the element that has them. It
/// points at the handle of that element, so it reads an open element and a packed
/// one alike, and it must not outlive the element. It is two pointers and is
/// passed by value.
///
/// The functions that read a member take its bit in the flattened class's own
/// layout.
///
/// Only the generated code makes a view, through PackFlattening, because a view
/// with a place that does not belong to the element reads the wrong bytes. A
/// generated view class declares its constructor private and makes
/// PackFlattening a friend.
class PackView
{
  protected:
    MX_PACK_INLINE PackView(const PackHandle &handle MX_LIFETIMEBOUND, const PackPlace &place) noexcept
        : m_handle{&handle}, m_place{&place}
    {
    }

    MX_PACK_INLINE const PackHandle &packHandle() const noexcept
    {
        return *m_handle;
    }

    MX_PACK_INLINE const PackPlace &inner(unsigned index) const noexcept
    {
        return *m_place->inner[index];
    }

    /// Reads an optional value.
    template <typename T> MX_PACK_INLINE OptRef<T> viewOptional(unsigned own) const noexcept
    {
        assert(packIsMember<T>(*m_place->layout, m_place->bits[own], PackKind::value));
        const std::byte *const at = m_place->finders[own](*m_handle).first;
        return PackAccess::optRef(at != nullptr ? packObject<T>(static_cast<const void *>(at)) : nullptr);
    }

    /// Reads a required value. One that is absent has the default value of its
    /// type.
    template <typename T> MX_PACK_INLINE const T &viewRequired(unsigned own) const noexcept
    {
        return viewOptional<T>(own).value();
    }

    /// Reads a flag.
    MX_PACK_INLINE bool viewHas(unsigned own) const noexcept
    {
        return (packMask(*m_handle, *m_place->layout) & packBit(m_place->bits[own])) != 0;
    }

    /// `count` flags whose bits are next to each other, as a number, as packBits
    /// reads them. `own` is the lowest of them.
    MX_PACK_INLINE unsigned viewBits(unsigned own, unsigned count) const noexcept
    {
        return packBits(*m_handle, *m_place->layout, m_place->bits[own], count);
    }

    /// Reads a list.
    template <typename T> MX_PACK_INLINE std::span<const T> viewSpan(unsigned own) const noexcept
    {
        assert(packIsMember<T>(*m_place->layout, m_place->bits[own], PackKind::list));
        const PackItems items = m_place->finders[own](*m_handle);
        if (items.count == 0)
        {
            return {};
        }
        return {packObject<T>(static_cast<const void *>(items.first)), items.count};
    }

    /// Reads a required list, which is never empty.
    template <typename T> MX_PACK_INLINE std::span<const T> viewRequiredSpan(unsigned own) const noexcept
    {
        const std::span<const T> items = viewSpan<T>(own);
        return items.empty() ? std::span<const T>{&OptRef<T>{}.value(), 1} : items;
    }

  private:
    friend struct PackFlattening;

    const PackHandle *m_handle;
    const PackPlace *m_place;
};

class PackStage;

/// Moves the members that `stage` has gathered into one block, which is in the
/// arena of the stage. `to` must be empty, which only a debug build checks. The stage is empty afterwards and can
/// be used again. Throws std::bad_alloc, and then nothing has changed. `layout`
/// is the one that the stage was made with.
void packBuild(PackHandle &to, const PackLayout &layout, PackStage &stage);

// --- The base of an element class -------------------------------------------

struct PackParsing;

/// Copies, moves, compares and destroys an element. An element class derives
/// from this and adds getters and setters, which call the functions at the end
/// of this file. `Layout` describes the members of the class.
///
/// An element that was moved from is empty and can be used again.
template <const PackLayout &Layout> class Packed
{
  public:
    Packed() noexcept = default;

    /// An element whose members put their blocks in the arena of `context`. See
    /// PackContext.
    explicit Packed(PackContext &context)
    {
        packOpenWith(m_handle, Layout, context);
    }

    /// The copy is open, so that it can be changed. See the top of this file.
    Packed(const Packed &other)
    {
        packCopyOpen(m_handle, other.m_handle, Layout);
    }

    /// The copy is packed. This is for a copy that becomes a member.
    Packed(PackPackedCopy, const Packed &other)
    {
        packCopyPacked(m_handle, other.m_handle, Layout);
    }

    Packed(Packed &&other) noexcept = default;

    // Both assignments put the new content in a local object first, and swap it
    // with the old content, which is then destroyed with the local object. That
    // is correct when an element is assigned to itself, and the element does not
    // change if the copy throws.

    Packed &operator=(const Packed &other)
    {
        Packed copy{other};
        m_handle.swap(copy.m_handle);
        return *this;
    }

    Packed &operator=(Packed &&other) noexcept
    {
        Packed taken{std::move(other)};
        m_handle.swap(taken.m_handle);
        return *this;
    }

    ~Packed()
    {
        if (m_handle.hasMemory())
        {
            packDestroy(m_handle, Layout);
        }
    }

    friend bool operator==(const Packed &a, const Packed &b) noexcept
    {
        return packEqual(a.m_handle, b.m_handle, Layout);
    }

    /// Called when this element is about to become a member of another one. See
    /// the function of the same name above. It is correct for an element in any
    /// state, and with any arena.
    void packSettle(PackArena *arena)
    {
        if (m_handle.hasMemory())
        {
            core::packSettle(m_handle, Layout, arena);
        }
    }

  protected:
    const PackHandle &handle() const noexcept MX_LIFETIMEBOUND
    {
        return m_handle;
    }

    PackHandle &handle() noexcept MX_LIFETIMEBOUND
    {
        return m_handle;
    }

  private:
    // The two functions below are for a parser, which calls them through
    // PackParsing. They are not for the code that uses an element.
    friend struct PackParsing;
    friend struct PackFlattening;

    // A serializer reads the members through PackLocated (PackWrite.h).
    friend class PackLocated;

    /// See the function of the same name above.
    void packSeal(PackArena *arena)
    {
        if (m_handle.isOpen())
        {
            core::packSeal(m_handle, Layout, arena);
        }
    }

    /// Replaces the members of this element with those that its parser has
    /// gathered. If it throws, the element has not changed.
    void packBuild(PackStage &stage)
    {
        Packed built;
        core::packBuild(built.m_handle, Layout, stage);
        m_handle.swap(built.m_handle);
    }

    PackHandle m_handle;
};

/// What a parser does to an element and other code must not do. A class with
/// more than one handle has functions of its own for these, which are private,
/// and it makes this struct a friend.
struct PackParsing
{
    /// Gives `element` the members that `stage` has gathered, in place of the
    /// ones that it has. See packBuild.
    template <const PackLayout &Layout> static void build(Packed<Layout> &element, PackStage &stage)
    {
        element.packBuild(stage);
    }

    /// Packs `value` into `arena` if it is an element that is still open. The
    /// blocks of its members have to be in `arena` already, or come from the
    /// allocator, and nothing checks that. See packSeal.
    template <typename T> static void seal(T &value, PackArena *arena)
    {
        if constexpr (requires { value.packSeal(arena); })
        {
            value.packSeal(arena);
        }
        else
        {
            // Only a class without data, such as Empty, has nothing to pack.
            static_assert(std::is_empty_v<T>);
        }
    }
};

/// What the generated code of a flattened class, and of the elements that keep
/// its members, does with the handle of another element, and other code must
/// not do. Code that holds an element and its handle could clear or replace the
/// block, and code that makes a view could give it a place of another layout.
/// See PackView.
struct PackFlattening
{
    /// The handle of an element, to move its members into another block.
    template <const PackLayout &Layout>
    MX_PACK_INLINE static PackHandle &handle(Packed<Layout> &element MX_LIFETIMEBOUND) noexcept
    {
        return element.m_handle;
    }

    /// The handle that a view reads, to copy the members out of it.
    MX_PACK_INLINE static const PackHandle &handle(const PackView &view) noexcept
    {
        return *view.m_handle;
    }

    MX_PACK_INLINE static const PackPlace &place(const PackView &view) noexcept
    {
        return *view.m_place;
    }

    /// A view of the members that `place` says where to find in `handle`.
    template <typename View>
    MX_PACK_INLINE static View view(const PackHandle &handle MX_LIFETIMEBOUND, const PackPlace &place) noexcept
    {
        return View{handle, place};
    }
};

// Only declared, for a `requires` that asks whether a class derives from Packed.
template <const PackLayout &Layout> void packDerivesFromPacked(const Packed<Layout> &);

/// An element is only its handle, which can be moved by copying its bytes. See
/// PackHandle. A class that adds data members to an element is larger than a
/// handle, and has to say for itself that it is relocatable.
template <typename T>
    requires(sizeof(T) == kPackHandleBytes && requires(const T &value) { packDerivesFromPacked(value); })
inline constexpr bool kRelocatable<T> = true;

// --- Typed access to the members --------------------------------------------
//
// The getters and setters of an element class call these. T is the type of the
// member, or of one item for a list, and it has to be the type that the layout
// was made with. Debug builds check that.
//
// A setter takes its new value as T &&, which refers to an object whose content
// may be taken. The setters of element classes take their argument by value, so
// it is always an object of its own.
//
// If a setter throws, the element has the members that it had before the call.
// The new value is lost or not, as with other functions that take a T &&.

/// True when the member `bit` is of this kind and was declared with the type T.
template <typename T> bool packIsMember(const PackLayout &layout, unsigned bit, PackKind kind) noexcept
{
    return bit >= 1 && bit <= layout.fieldCount && layout.field(bit).kind == kind &&
           layout.field(bit).ops == &kPackOps<T>;
}

/// The value `bit`, or nullptr when it is absent.
template <typename T>
MX_PACK_INLINE const T *packFind(const PackHandle &handle MX_LIFETIMEBOUND, const PackLayout &layout,
                                 unsigned bit) noexcept
{
    assert(packIsMember<T>(layout, bit, PackKind::value));
    const std::byte *const at = packFindBytes(handle, layout, bit);
    return at != nullptr ? packObject<T>(static_cast<const void *>(at)) : nullptr;
}

/// Reads an optional value.
template <typename T>
MX_PACK_INLINE OptRef<T> packOptional(const PackHandle &handle MX_LIFETIMEBOUND, const PackLayout &layout,
                                      unsigned bit) noexcept
{
    return PackAccess::optRef(packFind<T>(handle, layout, bit));
}

/// Reads a required value. One that is absent has the default value of its type;
/// see packSetRequired.
template <typename T>
MX_PACK_INLINE const T &packRequired(const PackHandle &handle MX_LIFETIMEBOUND, const PackLayout &layout,
                                     unsigned bit) noexcept
{
    assert((layout.requiredBits & packBit(bit)) != 0);
    return packOptional<T>(handle, layout, bit).value();
}

/// Reads a list.
template <typename T>
MX_PACK_INLINE std::span<const T> packSpan(const PackHandle &handle MX_LIFETIMEBOUND, const PackLayout &layout,
                                           unsigned bit) noexcept
{
    assert(packIsMember<T>(layout, bit, PackKind::list));
    const PackItems items = packItems(handle, layout, bit);
    if (items.count == 0)
    {
        return {};
    }
    return {packObject<T>(static_cast<const void *>(items.first)), items.count};
}

/// Reads a required list, which is never empty.
template <typename T>
MX_PACK_INLINE std::span<const T> packRequiredSpan(const PackHandle &handle MX_LIFETIMEBOUND, const PackLayout &layout,
                                                   unsigned bit) noexcept
{
    assert((layout.requiredBits & packBit(bit)) != 0);
    const std::span<const T> items = packSpan<T>(handle, layout, bit);
    return items.empty() ? std::span<const T>{&OptRef<T>{}.value(), 1} : items;
}

/// Finishes a value that is about to become a member, if its type holds elements.
/// See packSettle.
template <typename T> MX_PACK_INLINE void packSettleMember(T &value, PackArena *arena)
{
    if constexpr (PackSettles<T>)
    {
        value.packSettle(arena);
    }
}

/// A T that was constructed with `context`, if the type can be.
template <typename T> T packMakeWith(PackContext &context)
{
    if constexpr (std::is_constructible_v<T, PackContext &>)
    {
        return T{context};
    }
    else
    {
        return T{};
    }
}

/// A copy of `value` that is finished. See PackPackedCopy.
template <typename T> T packPackedCopyOf(const T &value)
{
    if constexpr (requires { T(kPackPackedCopy, value); })
    {
        return T(kPackPackedCopy, value);
    }
    else
    {
        return T(value);
    }
}

/// Stores a value in an open block, in place of the old one if there is one. The
/// value must be finished.
template <typename T>
MX_PACK_INLINE void packPut(PackOpenHeader *open, const PackLayout &layout, unsigned bit, T &&value) noexcept
{
    void *const place = reinterpret_cast<std::byte *>(open) + layout.field(bit).open;
    if ((open->mask & packBit(bit)) != 0)
    {
        *packObject<T>(place) = std::move(value);
    }
    else
    {
        ::new (place) T(std::move(value));
        open->mask |= packBit(bit);
    }
}

/// Stores a value, in place of the old one if there is one.
template <typename T>
void packSet(PackHandle &handle, const PackLayout &layout, unsigned bit, std::type_identity_t<T> &&value)
{
    assert(packIsMember<T>(layout, bit, PackKind::value));
    PackOpenHeader *const open = packOpened(handle, layout);
    packSettleMember(value, open->arena);
    packPut<T>(open, layout, bit, std::move(value));
}

/// Stores or removes an optional value.
template <typename T>
void packSetOptional(PackHandle &handle, const PackLayout &layout, unsigned bit, std::optional<T> &&value)
{
    assert((layout.requiredBits & packBit(bit)) == 0);
    if (value)
    {
        packSet<T>(handle, layout, bit, std::move(*value));
    }
    else
    {
        packErase(handle, layout, bit);
    }
}

/// True when the bytes of a finished T show whether it is the same as T{}.
///
/// That is so for numbers, enums and simple structs of them, if they have only one
/// way to write each value and do not have unused bytes. It is also so for an
/// element that is not open, whose bytes are all zero only when it is empty. The
/// size makes sure that the handle is all there is, because a class that derives
/// from an element can add more.
template <typename T>
inline constexpr bool kPackBytesShowDefault =
    std::has_unique_object_representations_v<T> ||
    (sizeof(T) == kPackHandleBytes && requires(const T &value) { packDerivesFromPacked(value); });

/// True when nothing can tell `value` from T{}. Being equal is not enough. A
/// Decimal that was read from "0.00" is equal to Decimal{}, but it remembers how
/// it was written. When the type does not let us find out, the answer is false.
/// `value` must be finished.
template <typename T> bool packIsDefault(const T &value) noexcept
{
    if constexpr (kPackBytesShowDefault<T>)
    {
        return std::memcmp(&value, packDefaultValue<T>(), sizeof(T)) == 0;
    }
    else
    {
        return false;
    }
}

/// Stores a required value. To save memory, it is left out if nothing can tell it
/// from the default value, which is what the getter returns for an absent member.
template <typename T>
void packSetRequired(PackHandle &handle, const PackLayout &layout, unsigned bit, std::type_identity_t<T> &&value)
{
    assert((layout.requiredBits & packBit(bit)) != 0);
    // An element that is open and has no members is the default value too, and
    // only shows it once it is packed.
    packSettleMember(value, packArenaOf(handle));
    if (packIsDefault(value))
    {
        packErase(handle, layout, bit);
    }
    else
    {
        packPut<T>(packOpened(handle, layout), layout, bit, std::move(value));
    }
}

/// Adds an item to the end of a list.
template <typename T>
void packAdd(PackHandle &handle, const PackLayout &layout, unsigned bit, std::type_identity_t<T> &&item)
{
    assert(packIsMember<T>(layout, bit, PackKind::list));
    PackOpenHeader *const open = packOpened(handle, layout);
    packSettleMember(item, open->arena);
    ::new (packAppend(open, layout, bit)) T(std::move(item));
}

/// Replaces all the items of a list.
template <typename T>
void packSetList(PackHandle &handle, const PackLayout &layout, unsigned bit, std::vector<T> &&items)
{
    assert(packIsMember<T>(layout, bit, PackKind::list));
    PackOpenHeader *const open = packOpened(handle, layout);
    for (T &item : items)
    {
        packSettleMember(item, open->arena);
    }
    auto *to = static_cast<std::byte *>(packReplaceList(open, layout, bit, items.size()));
    for (T &item : items)
    {
        ::new (static_cast<void *>(to)) T(std::move(item));
        to += sizeof(T);
    }
}

/// Replaces all the items of a required list. The placeholder of a OneOrMore is
/// not stored, so packAdd then adds the first item, as OneOrMore::add does.
template <typename T>
void packSetRequiredList(PackHandle &handle, const PackLayout &layout, unsigned bit, OneOrMore<T> &&items)
{
    assert((layout.requiredBits & packBit(bit)) != 0);
    if (items.isPlaceholder())
    {
        packErase(handle, layout, bit);
    }
    else
    {
        packSetList(handle, layout, bit, std::move(items).intoItems());
    }
}

/// Sets or clears one flag.
inline void packSetFlag(PackHandle &handle, const PackLayout &layout, unsigned bit, bool on)
{
    packSetFlags(handle, layout, packBit(bit), on ? packBit(bit) : 0);
}

} // namespace mx::core
