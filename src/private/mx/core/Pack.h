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
// The object itself is 8 bytes, called the handle. The members are in a block,
// which is a run of bytes in this order:
//
//   1. The mask. Bit 1 is set when the first member is present, bit 2 for the
//      second one, and so on. Bit 0 does not stand for a member. It is the tag,
//      which is explained below. The mask is 1, 2, 4 or 8 bytes, depending on
//      how many members the class has.
//   2. The values that are present, in the order of their bits.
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
// The enum is absent, so its only cost is the bit that says so. The number has
// to start at a multiple of 4, which is why bytes 1 to 3 are unused.
//
// Most small blocks do not need memory of their own. The handle is in one of
// three states:
//
//   empty    All 8 bytes are zero. No member is present.
//   inline   The handle is the block. This is for a block that fits in 8 bytes
//            and only has values that can be copied as bytes.
//   heap     The handle is a pointer to the block.
//
// Both a pointer and an inline block start in the first byte of the handle, and
// the lowest bit of that byte tells them apart. A pointer is even, because
// memory is handed out at multiples of 8 or 16, so its lowest bit is 0. In an
// inline block that bit is the tag, and it is always 1.
//
// A heap block uses the tag for something else. See kPackTag.
//
// The place of a member is not stored either. It is found by going through the
// members that come before it and adding up their sizes. The sizes are in a
// PackLayout, a table that each class has.
//
// Who knows what
// --------------
// Pack.cpp moves, copies and destroys members without knowing their types, so it
// is compiled once for all classes. What depends on a type goes through PackOps,
// a few function pointers. The templates at the end of this file connect that to
// the real types, and the getters and setters of an element class call them.
//
// A parser does not use the setters. It gathers the members of an element and
// builds the block in one step, which PackStage.h explains.
//
// Rules that the functions keep
// -----------------------------
// - A bit of the mask is set when its member exists in the block. A member is
//   never constructed on top of another one, and never destroyed twice.
// - A mask without members does not occur, and neither does a list without
//   items. An element that loses its last member becomes empty.
// - A function that can throw does so before it changes the element. The only
//   exceptions are std::bad_alloc, and whatever the copy constructor of a member
//   throws.
// - A required member that is absent has its default value, in getters and in
//   comparisons. See packSetRequired.
// - Reading does not write, so two threads can read the same element.
// - Any change to an element can move all of its members. A reference, OptRef or
//   span that came from an element is no longer valid after that.

#pragma once

#include "mx/core/OneOrMore.h"
#include "mx/core/OptRef.h"
#include "mx/core/Relocatable.h"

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

namespace mx::core
{

// The lowest bit of a pointer is in its first byte only on a little-endian
// processor, which stores the low byte of a number first. The tag depends on it.
static_assert(std::endian::native == std::endian::little);

/// The members of an element that are present. See the top of this file.
using PackMask = std::uint64_t;

/// Bit 0 of a mask. In an inline block it is always set, which tells the block
/// from a pointer. In a heap block it is set when the block is exact: there is
/// no room after the last member that the block may grow into.
inline constexpr PackMask kPackTag = 1;

/// The size of a handle, and so of the largest inline block.
inline constexpr std::size_t kPackHandleBytes = 8;

/// The size of the header of a list. The count takes 4 bytes. With 8, the items
/// start at a multiple of 8, as the header does.
inline constexpr std::size_t kPackListHeaderBytes = 8;

/// The strictest alignment that a member may have. A block starts at a multiple
/// of 8 on every platform, on the heap and in a handle, so a member can be
/// placed at any multiple of 8 but not of more.
inline constexpr std::size_t kPackMaxAlign = 8;
static_assert(kPackMaxAlign <= __STDCPP_DEFAULT_NEW_ALIGNMENT__);

/// Capacities are multiples of this. The common allocators hand out memory in
/// steps of 16 bytes, so a finer step would not save any.
inline constexpr std::size_t kPackCapacityStep = 16;

/// How much memory a finished block has to waste before it is moved to a smaller
/// one. Below this, the move takes more time than the memory is worth.
inline constexpr std::size_t kPackTrimBytes = 48;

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

/// The same for the highest bit that is set.
constexpr unsigned packTakeHighest(PackMask &mask) noexcept
{
    const auto bit = 63u - static_cast<unsigned>(std::countl_zero(mask));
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

template <typename T> T packLoad(const std::byte *from) noexcept
{
    static_assert(std::is_trivially_copyable_v<T>);
    T value;
    std::memcpy(&value, from, sizeof(T));
    return value;
}

template <typename T> void packStore(std::byte *to, T value) noexcept
{
    static_assert(std::is_trivially_copyable_v<T>);
    std::memcpy(to, &value, sizeof(T));
}

// --- The type of a member ---------------------------------------------------

/// What Pack.cpp has to know about the type of a member. Only copy may throw.
struct PackOps
{
    /// Constructs a copy of `from` in the memory at `to`.
    void (*copy)(void *to, const void *from);

    /// Moves `from` to the memory at `to`, and destroys `from`. The two may
    /// overlap.
    void (*relocate)(void *to, void *from) noexcept;

    void (*destroy)(void *at) noexcept;

    bool (*equal)(const void *a, const void *b) noexcept;

    /// The value is nothing but its bytes: copying them copies it, and it does
    /// not have to be destroyed.
    bool isTrivial;

    /// Copying the bytes moves the value, if the original is then forgotten. See
    /// kRelocatable.
    bool isRelocatable;
};

// std::launder returns a pointer to the object that exists at an address now. A
// pointer that comes from an array of bytes refers to a byte, even when a T was
// constructed there, and using it as a T without launder is undefined behavior.

/// The T at an address where a T is known to exist.
template <typename T> T *packObject(void *at) noexcept
{
    return std::launder(static_cast<T *>(at));
}

template <typename T> const T *packObject(const void *at) noexcept
{
    return std::launder(static_cast<const T *>(at));
}

template <typename T> void packOpCopy(void *to, const void *from)
{
    ::new (to) T(*packObject<T>(from));
}

template <typename T> void packOpRelocate(void *to, void *from) noexcept
{
    // A block can move its members by less than their size, so `to` can overlap
    // `from`. The value waits in a local variable while `from` is destroyed.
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

template <typename T>
inline constexpr PackOps kPackOps{
    &packOpCopy<T>, &packOpRelocate<T>, &packOpDestroy<T>, &packOpEqual<T>, std::is_trivially_copyable_v<T>,
    kRelocatable<T>};

// --- The layout of a class --------------------------------------------------

enum class PackKind : std::uint8_t
{
    /// One object.
    value,

    /// A member that is only present or absent, such as <chord/>. It has a bit
    /// and does not take up space in the block.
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
    // Members move when their element changes, and a move that failed halfway
    // could not be undone.
    static_assert(std::is_nothrow_move_constructible_v<T> && std::is_nothrow_move_assignable_v<T> &&
                  std::is_nothrow_destructible_v<T>);
    return PackField{
        &kPackOps<T>, static_cast<std::uint16_t>(sizeof(T)), static_cast<std::uint8_t>(alignof(T)), kind, false,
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
    return PackField{nullptr, 0, 1, PackKind::flag, false, nullptr};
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

/// Everything that Pack.cpp knows about a class.
struct PackLayout
{
    /// The member with bit b is fields[b - 1].
    const PackField *fields;

    /// The number of members. Their bits are 1 to fieldCount.
    std::uint8_t fieldCount;

    /// The size of the mask: 1, 2, 4 or 8.
    std::uint8_t maskBytes;

    /// The capacity of the first heap block of an element that is built with
    /// setters, or 0 to start small. It is always a multiple of
    /// kPackCapacityStep; packCapacity depends on that.
    std::uint16_t hint;

    /// The members of each kind, as masks. A bit that is in neither is a flag.
    PackMask valueBits;
    PackMask listBits;

    /// The values and lists that are required.
    PackMask requiredBits;

    /// The members that can be in an inline block: the flags, and the values
    /// that are trivial.
    PackMask inlineBits;

    constexpr const PackField &field(unsigned bit) const noexcept
    {
        return fields[bit - 1];
    }
};

/// Makes the layout of a class from its members. `fields` must exist as long as
/// the program runs. `hint` is the number of bytes that a typical element of the
/// class needs.
///
/// This runs while compiling, so a `throw` here does not throw. It is a compile
/// error that shows the line.
template <std::size_t N> consteval PackLayout packLayout(const PackField (&fields)[N], std::size_t hint = 0)
{
    // A mask has at most 64 bits, and bit 0 is the tag.
    static_assert(N <= 63);

    PackLayout layout{};
    layout.fields = fields;
    layout.fieldCount = static_cast<std::uint8_t>(N);
    // The bits of the members and the tag.
    layout.maskBytes = N + 1 <= 8 ? 1 : N + 1 <= 16 ? 2 : N + 1 <= 32 ? 4 : 8;

    const std::size_t capacity = packRoundUp(hint, kPackCapacityStep);
    if (capacity > std::numeric_limits<std::uint16_t>::max())
    {
        throw "the hint is too large";
    }
    layout.hint = static_cast<std::uint16_t>(capacity);

    for (unsigned bit = 1; bit <= N; ++bit)
    {
        const PackField &field = fields[bit - 1];
        if (field.isRequired)
        {
            layout.requiredBits |= packBit(bit);
        }
        switch (field.kind)
        {
        case PackKind::value:
            if (layout.listBits != 0)
            {
                // The order in the block is values first and then lists, and the
                // functions rely on it being the order of the bits too.
                throw "a value comes after a list";
            }
            layout.valueBits |= packBit(bit);
            if (field.ops->isTrivial)
            {
                layout.inlineBits |= packBit(bit);
            }
            break;
        case PackKind::flag:
            layout.inlineBits |= packBit(bit);
            break;
        case PackKind::list:
            layout.listBits |= packBit(bit);
            break;
        }
    }
    return layout;
}

// --- Places and capacities --------------------------------------------------

/// Where the last of the values in `mask` ends: the number of bytes that the
/// mask and these values take.
constexpr std::size_t packValueEnd(PackMask mask, const PackLayout &layout) noexcept
{
    std::size_t end = layout.maskBytes;
    for (PackMask rest = mask & layout.valueBits; rest != 0;)
    {
        const PackField &field = layout.field(packTakeLowest(rest));
        end = packRoundUp(end, field.align) + field.size;
    }
    return end;
}

/// The place of the value `bit` in a block with this mask. If the value is
/// absent, this is where it would go.
constexpr std::size_t packValueOffset(PackMask mask, const PackLayout &layout, unsigned bit) noexcept
{
    return packRoundUp(packValueEnd(mask & packBitsBelow(bit), layout), layout.field(bit).align);
}

/// The smallest step that holds `size` bytes. Up to 64 the steps are 16 bytes
/// apart. After that each one is about half as large again as the one before it,
/// so that a block that grows little by little is not moved each time.
constexpr std::size_t packSizeClass(std::size_t size) noexcept
{
    constexpr std::size_t fineSteps = 64;
    if (size <= fineSteps)
    {
        return packRoundUp(size, kPackCapacityStep);
    }
    std::size_t capacity = fineSteps;
    while (capacity < size)
    {
        if (capacity > std::numeric_limits<std::size_t>::max() / 2)
        {
            // The next step may be more than a size_t can hold. This only
            // matters where a size_t has 32 bits.
            return size;
        }
        capacity = packRoundUp(capacity + capacity / 2, kPackCapacityStep);
    }
    return capacity;
}

// A heap block does not store its capacity. The capacity is worked out again
// from the size of what is in the block, each time it is needed. So for a block
// that was allocated with room for packCapacity(a) bytes, and has grown or
// shrunk to b bytes since then, packCapacity(b) must not be more than that. Two
// properties of this function make sure of it:
//
// - A larger size never has a smaller capacity. This covers shrinking.
// - Every capacity is its own capacity: packCapacity(packCapacity(a)) is
//   packCapacity(a). With the first property, this covers growing: b is at most
//   packCapacity(a), so its capacity is too.
//
// The second one would fail for a hint that is not a multiple of 16. With a hint
// of 100, a block of 112 bytes could be filled up to 105 bytes, and packSizeClass
// would then say that it has room for 144.

/// The capacity of a heap block that holds `size` bytes and is not exact.
constexpr std::size_t packCapacity(std::size_t size, const PackLayout &layout) noexcept
{
    return size <= layout.hint ? layout.hint : packSizeClass(size);
}

// --- The handle -------------------------------------------------------------

/// The only data member of an element. The top of this file explains its three
/// states.
///
/// A handle does not know the layout of its element, so it cannot copy or
/// destroy the members. Packed does that.
class PackHandle final
{
  public:
    PackHandle() noexcept
    {
        clear();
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

    bool isEmpty() const noexcept
    {
        return block() == nullptr;
    }

    bool isInline() const noexcept
    {
        return (packLoad<std::uint8_t>(m_word) & kPackTag) != 0;
    }

    bool isHeap() const noexcept
    {
        return !isInline() && !isEmpty();
    }

    /// The block, or nullptr when the element is empty.
    const std::byte *block() const noexcept
    {
        // An empty handle is all zeros, which reads as a null pointer.
        return isInline() ? m_word : packLoad<std::byte *>(m_word);
    }

    std::byte *block() noexcept
    {
        return isInline() ? m_word : packLoad<std::byte *>(m_word);
    }

    /// Where an inline block goes.
    std::byte *word() noexcept
    {
        return m_word;
    }

    /// Makes the handle empty. It does not destroy members or free a block.
    void clear() noexcept
    {
        std::memset(m_word, 0, sizeof(m_word));
    }

    /// Makes the handle refer to a heap block, and forgets what it held.
    void setHeap(std::byte *block) noexcept
    {
        // Where a pointer has 4 bytes, the other 4 stay zero.
        clear();
        packStore(m_word, block);
    }

  private:
    alignas(kPackMaxAlign) std::byte m_word[kPackHandleBytes];
};

static_assert(sizeof(PackHandle) == kPackHandleBytes && alignof(PackHandle) == kPackMaxAlign);
static_assert(sizeof(void *) <= kPackHandleBytes);

// --- Operations that do not know the types ----------------------------------

/// Reads the mask at the start of a block, with the tag.
inline PackMask packLoadMask(const std::byte *block, const PackLayout &layout) noexcept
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

/// The members that are present, without the tag.
inline PackMask packMask(const PackHandle &handle, const PackLayout &layout) noexcept
{
    const std::byte *const block = handle.block();
    return block ? packLoadMask(block, layout) & ~kPackTag : 0;
}

inline bool packHas(const PackHandle &handle, const PackLayout &layout, unsigned bit) noexcept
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

PackItems packItems(const PackHandle &handle, const PackLayout &layout, unsigned bit) noexcept;

// The next three functions add a member and return the address where it belongs.
// The memory there is uninitialized, and the mask and the count already include
// the new objects. The caller has to construct them right away, in a way that
// cannot throw.

/// Makes room for the value `bit`, which must be absent.
[[nodiscard]] void *packInsert(PackHandle &handle, const PackLayout &layout, unsigned bit);

/// Makes room for one more item at the end of the list `bit`.
[[nodiscard]] void *packAppend(PackHandle &handle, const PackLayout &layout, unsigned bit);

/// Replaces the list `bit` with `count` new items. The old items are destroyed
/// once nothing can fail. Returns nullptr if `count` is 0.
[[nodiscard]] void *packReplaceList(PackHandle &handle, const PackLayout &layout, unsigned bit, std::size_t count);

/// Sets the flags that are in both `which` and `on`, and clears the others that
/// are in `which`. Never allocates.
void packSetFlags(PackHandle &handle, const PackLayout &layout, PackMask which, PackMask on) noexcept;

/// Removes a member of any kind, if it is present. A list is removed with all of
/// its items. Never allocates: the block keeps its memory, so an element that
/// has lost much of its content can be larger than it has to be until it is
/// copied.
void packErase(PackHandle &handle, const PackLayout &layout, unsigned bit) noexcept;

/// Removes every member in `bits` that is present.
void packEraseAll(PackHandle &handle, const PackLayout &layout, PackMask bits) noexcept;

/// Destroys all the members, frees the block, and leaves the handle empty.
void packDestroy(PackHandle &handle, const PackLayout &layout) noexcept;

/// Copies the members of `from` into `to`, which must be empty. `to` is still
/// empty if a copy throws. The new block is inline if it can be, and otherwise
/// exact.
void packCopy(PackHandle &to, const PackHandle &from, const PackLayout &layout);

/// True when both have the same members with equal values. A required member that
/// is absent counts as its default value.
bool packEqual(const PackHandle &a, const PackHandle &b, const PackLayout &layout) noexcept;

/// Gives back memory that a finished element does not need. A heap block that
/// can be inline becomes inline. One that wastes kPackTrimBytes or more is
/// replaced with an exact one. A block that is exact already, such as that of a
/// copy, is left as it is, even if it has lost members since then. Throws
/// std::bad_alloc, and then the element has not changed.
void packTrim(PackHandle &handle, const PackLayout &layout);

class PackStage;

/// Moves the members that `stage` has gathered to a new block in `to`, which must be
/// empty. The block is inline if it can be, and otherwise exact. After that the stage
/// is empty and can be used again. Throws std::bad_alloc, and then nothing has
/// changed. `layout` is the one that the stage was made with.
void packBuild(PackHandle &to, const PackLayout &layout, PackStage &stage);

// --- The base of an element class -------------------------------------------

/// Copies, moves, compares and destroys an element. An element class derives
/// from this and adds getters and setters, which call the functions at the end
/// of this file. `Layout` describes the members of the class.
///
/// An element that was moved from is empty and can be used again.
template <const PackLayout &Layout> class Packed
{
  public:
    Packed() noexcept = default;

    Packed(const Packed &other)
    {
        packCopy(m_handle, other.m_handle, Layout);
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
        if (!m_handle.isEmpty())
        {
            packDestroy(m_handle, Layout);
        }
    }

    friend bool operator==(const Packed &a, const Packed &b) noexcept
    {
        return packEqual(a.m_handle, b.m_handle, Layout);
    }

    /// Called when this element is finished and is about to become a member of
    /// another one. See packTrim.
    void packTrimForParent()
    {
        packTrim(m_handle, Layout);
    }

    /// Gives this element, which must be empty, the members that its parser has
    /// gathered.
    void packBuild(PackStage &stage)
    {
        core::packBuild(m_handle, Layout, stage);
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
    PackHandle m_handle;
};

// --- Typed access to the members --------------------------------------------
//
// The getters and setters of an element class call these. T is the type of the
// member, or of one item for a list, and it has to be the type that the layout
// was made with. Debug builds check that.
//
// A setter takes its new value as T &&, which refers to an object whose content
// may be taken. That object must not be a part of the same element, because the
// members can move before the value is read. The setters of element classes take
// their argument by value, so it is always a separate object.
//
// If a setter throws, the element is as it was before the call. The new value is
// lost or not, as with other functions that take a T &&.

/// Makes the views that getters return. OptRef lets only its friends do that.
struct PackAccess
{
    /// `value` is nullptr for an absent member.
    template <typename T> static OptRef<T> optRef(const T *value) noexcept
    {
        return value ? OptRef<T>{value} : OptRef<T>{};
    }
};

/// True when the member `bit` is of this kind and was declared with the type T.
template <typename T> bool packIsMember(const PackLayout &layout, unsigned bit, PackKind kind) noexcept
{
    return bit >= 1 && bit <= layout.fieldCount && layout.field(bit).kind == kind &&
           layout.field(bit).ops == &kPackOps<T>;
}

/// The value `bit`, or nullptr when it is absent.
template <typename T>
const T *packFind(const PackHandle &handle MX_LIFETIMEBOUND, const PackLayout &layout, unsigned bit) noexcept
{
    assert(packIsMember<T>(layout, bit, PackKind::value));
    const std::byte *const block = handle.block();
    if (block == nullptr)
    {
        return nullptr;
    }
    const PackMask mask = packLoadMask(block, layout);
    if ((mask & packBit(bit)) == 0)
    {
        return nullptr;
    }
    return packObject<T>(static_cast<const void *>(block + packValueOffset(mask, layout, bit)));
}

/// Reads an optional value.
template <typename T>
OptRef<T> packOptional(const PackHandle &handle MX_LIFETIMEBOUND, const PackLayout &layout, unsigned bit) noexcept
{
    return PackAccess::optRef(packFind<T>(handle, layout, bit));
}

/// Reads a required value. One that is absent has the default value of its type;
/// see packSetRequired.
template <typename T>
const T &packRequired(const PackHandle &handle MX_LIFETIMEBOUND, const PackLayout &layout, unsigned bit) noexcept
{
    assert((layout.requiredBits & packBit(bit)) != 0);
    return packOptional<T>(handle, layout, bit).value();
}

/// Reads a list.
template <typename T>
std::span<const T> packSpan(const PackHandle &handle MX_LIFETIMEBOUND, const PackLayout &layout, unsigned bit) noexcept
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
std::span<const T> packRequiredSpan(const PackHandle &handle MX_LIFETIMEBOUND, const PackLayout &layout,
                                    unsigned bit) noexcept
{
    assert((layout.requiredBits & packBit(bit)) != 0);
    const std::span<const T> items = packSpan<T>(handle, layout, bit);
    return items.empty() ? std::span<const T>{&OptRef<T>{}.value(), 1} : items;
}

/// Trims a value that is about to become a member, if its type has spare memory
/// to give back. An element class inherits packTrimForParent from Packed. A class
/// that holds elements in another way can define it.
template <typename T> void packTrimMember(T &value)
{
    if constexpr (requires { value.packTrimForParent(); })
    {
        value.packTrimForParent();
    }
}

/// Stores a value, in place of the old one if there is one.
template <typename T>
void packSet(PackHandle &handle, const PackLayout &layout, unsigned bit, std::type_identity_t<T> &&value)
{
    packTrimMember(value);
    if (const T *const held = packFind<T>(handle, layout, bit))
    {
        // packFind returns a pointer to const for the getters. The value itself
        // is not const, and neither is the handle here, so it may be changed.
        *const_cast<T *>(held) = std::move(value);
        return;
    }
    ::new (packInsert(handle, layout, bit)) T(std::move(value));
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

// Only declared, for a `requires` that asks whether a class derives from Packed.
template <const PackLayout &Layout> void packDerivesFromPacked(const Packed<Layout> &);

/// True when the bytes of a T show whether it is the same as T{}.
///
/// That is so for numbers, enums and simple structs of them, if they have only one
/// way to write each value and do not have unused bytes. It is also so for an
/// element, whose bytes are all zero only when it is empty. The size makes sure
/// that the handle is all there is, because a class that derives from an element
/// can add more.
template <typename T>
inline constexpr bool kPackBytesShowDefault =
    std::has_unique_object_representations_v<T> ||
    (sizeof(T) == kPackHandleBytes && requires(const T &value) { packDerivesFromPacked(value); });

/// True when nothing can tell `value` from T{}. Being equal is not enough. A
/// Decimal that was read from "0.00" is equal to Decimal{}, but it remembers how
/// it was written. When the type does not let us find out, the answer is false.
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
    if (packIsDefault(value))
    {
        packErase(handle, layout, bit);
    }
    else
    {
        packSet<T>(handle, layout, bit, std::move(value));
    }
}

/// Adds an item to the end of a list.
template <typename T>
void packAdd(PackHandle &handle, const PackLayout &layout, unsigned bit, std::type_identity_t<T> &&item)
{
    assert(packIsMember<T>(layout, bit, PackKind::list));
    packTrimMember(item);
    ::new (packAppend(handle, layout, bit)) T(std::move(item));
}

/// Replaces all the items of a list.
template <typename T>
void packSetList(PackHandle &handle, const PackLayout &layout, unsigned bit, std::vector<T> &&items)
{
    assert(packIsMember<T>(layout, bit, PackKind::list));
    for (T &item : items)
    {
        packTrimMember(item);
    }
    auto *to = static_cast<std::byte *>(packReplaceList(handle, layout, bit, items.size()));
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
inline void packSetFlag(PackHandle &handle, const PackLayout &layout, unsigned bit, bool on) noexcept
{
    packSetFlags(handle, layout, packBit(bit), on ? packBit(bit) : 0);
}

// A small number, such as which alternative of a choice is active, can be kept
// in the mask. It takes `width` flags, one for each binary digit, and `first` is
// the flag with the lowest digit.

/// Reads a number that is kept in flags.
inline unsigned packKind(const PackHandle &handle, const PackLayout &layout, unsigned first, unsigned width) noexcept
{
    return static_cast<unsigned>((packMask(handle, layout) >> first) & packBitsBelow(width));
}

/// Keeps `kind` in flags. It must have at most `width` binary digits.
inline void packSetKind(PackHandle &handle, const PackLayout &layout, unsigned first, unsigned width,
                        unsigned kind) noexcept
{
    assert(kind <= packBitsBelow(width));
    packSetFlags(handle, layout, packBitsBelow(width) << first, PackMask{kind} << first);
}

} // namespace mx::core
