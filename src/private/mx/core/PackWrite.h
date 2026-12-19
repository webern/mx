// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

// Writing an element from its block
// ---------------------------------
// The members of a packed block are not in the order that MusicXML wants them
// in. Their places follow from their sizes and from the mask, as Pack.h explains,
// so a getter has to add up the sizes of the members before its own each time it
// is called. A serializer that called the getter of every member would do that
// again and again for one block.
//
// A serializer does it once instead. PackLocated goes through the mask and finds
// every member that is present, with packLocate. Then the serializer goes through
// the members in the order of the schema, and writes each one that is present
// with the functions below. Each of them is told the bit of its member, the name
// that the member has in the XML and the function that writes its type.
//
// An open block has its members at fixed places, and packLocate finds them
// there, so a serializer also writes an element that is still being built.
//
// A flattened class keeps its members in the block of the element that has it
// (see PackPlace in Pack.h). The serializer of the element writes them from the
// same PackLocated, and finds their bits through the PackPlace, as a view does.
//
// The generated serializers spell out the members one after the other, with a
// direct call for each. They do not go through a table at run time. A loop over a
// table sends every member through the same branches and the same indirect call,
// which the processor cannot predict, and it is slower than the getters.

#pragma once

#include "mx/core/Lexical.h"
#include "mx/core/Pack.h"
#include "mx/core/Xml.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace mx::core
{

class Emitter;

/// The members of one block, found once for a serializer. Reading them does not
/// add up any sizes. It only reads: the members are const through it.
class PackLocated
{
  public:
    MX_PACK_INLINE PackLocated(const PackHandle &handle, const PackLayout &layout) noexcept : m_layout{&layout}
    {
        const PackBlock block = packBlock(handle, layout);
        m_mask = block.mask;
        if (block.at != nullptr)
        {
            packLocate(block, layout, m_places);
        }
    }

    /// Finds the members of an element, in the layout of its class.
    template <const PackLayout &Layout>
    MX_PACK_INLINE explicit PackLocated(const Packed<Layout> &element) noexcept : PackLocated{element.m_handle, Layout}
    {
    }

    /// Finds the members of the element that a view reads, in the layout of that
    /// element. The members of the flattened class are among them, at the bits
    /// that the view's place gives.
    MX_PACK_INLINE explicit PackLocated(const PackView &view) noexcept
        : PackLocated{PackFlattening::handle(view), *PackFlattening::place(view).layout}
    {
    }

    PackLocated(const PackLocated &) = delete;
    PackLocated &operator=(const PackLocated &) = delete;

    /// The layout of the block, for the asserts of the writers.
    MX_PACK_INLINE const PackLayout &layout() const noexcept
    {
        return *m_layout;
    }

    /// The members that are present, by the bits of the layout.
    MX_PACK_INLINE PackMask mask() const noexcept
    {
        return m_mask;
    }

    MX_PACK_INLINE bool has(unsigned bit) const noexcept
    {
        return (m_mask & packBit(bit)) != 0;
    }

    /// `count` bits of the mask that are next to each other, as a number, as
    /// packBits reads them.
    MX_PACK_INLINE unsigned bits(unsigned first, unsigned count) const noexcept
    {
        return static_cast<unsigned>((m_mask >> first) & packBitsBelow(count));
    }

    /// The address of the value `bit`, or of the first item of the list `bit`. The
    /// member must be present.
    MX_PACK_INLINE const std::byte *at(unsigned bit) const noexcept
    {
        assert(has(bit));
        return m_places.items[bit];
    }

    /// The number of items of the list `bit`, which must be present. It is never
    /// 0.
    MX_PACK_INLINE std::uint32_t count(unsigned bit) const noexcept
    {
        assert(has(bit));
        return m_places.count[bit];
    }

  private:
    const PackLayout *m_layout;
    PackMask m_mask;

    /// Only the entries of members that are present are set.
    PackPlaces m_places;
};

/// Writes one value, or one item of a list. `name` is the name of the attribute
/// or the tag of the element, and it is null for text and for a group.
using PackWriteItem = void (*)(const void *item, Emitter &out, const char *name);

// --- Writing the members of a block -------------------------------------------
//
// T is the type of the member, or of one item of a list. Write is one of the
// functions further down, and the compiler calls it directly.

/// Writes a value if it is present.
template <typename T, PackWriteItem Write>
MX_PACK_INLINE void packWriteOptional(const PackLocated &located, unsigned bit, Emitter &out, const char *name)
{
    assert(packIsMember<T>(located.layout(), bit, PackKind::value));
    if (located.has(bit))
    {
        Write(located.at(bit), out, name);
    }
}

/// Writes a required value. One that is absent has the default value of its
/// type, as the getter says.
template <typename T, PackWriteItem Write>
MX_PACK_INLINE void packWriteRequired(const PackLocated &located, unsigned bit, Emitter &out, const char *name)
{
    assert(packIsMember<T>(located.layout(), bit, PackKind::value));
    assert((located.layout().requiredBits & packBit(bit)) != 0);
    Write(located.has(bit) ? static_cast<const void *>(located.at(bit)) : packDefaultValue<T>(), out, name);
}

/// Writes every item of a list.
template <typename T, PackWriteItem Write>
MX_PACK_INLINE void packWriteList(const PackLocated &located, unsigned bit, Emitter &out, const char *name)
{
    assert(packIsMember<T>(located.layout(), bit, PackKind::list));
    if (located.has(bit))
    {
        const std::byte *item = located.at(bit);
        for (std::uint32_t left = located.count(bit); left != 0; --left)
        {
            Write(item, out, name);
            item += sizeof(T);
        }
    }
}

/// Writes every item of a list that is never empty. One that is absent has one
/// item, with the default value of its type.
///
/// The getter, packRequiredSpan, gives that item when the list has no items, and
/// this gives it when the bit is not set. The two are the same because the bit of
/// a list is never set while it has no items, in an open block too.
template <typename T, PackWriteItem Write>
MX_PACK_INLINE void packWriteRequiredList(const PackLocated &located, unsigned bit, Emitter &out, const char *name)
{
    assert(packIsMember<T>(located.layout(), bit, PackKind::list));
    assert((located.layout().requiredBits & packBit(bit)) != 0);
    if (located.has(bit))
    {
        packWriteList<T, Write>(located, bit, out, name);
    }
    else
    {
        Write(packDefaultValue<T>(), out, name);
    }
}

/// Writes an element without content, such as <chord/>.
void packWriteEmptyElement(Emitter &out, const char *name);

/// Writes an element without content if its flag is set.
MX_PACK_INLINE void packWriteFlag(const PackLocated &located, unsigned bit, Emitter &out, const char *name)
{
    assert(bit >= 1 && bit <= located.layout().fieldCount && located.layout().field(bit).kind == PackKind::flag);
    if (located.has(bit))
    {
        packWriteEmptyElement(out, name);
    }
}

// --- How a type is written ----------------------------------------------------
//
// The text of a value comes from its toString(), and a number and a string are
// written as they are.

/// Calls use(text) with the text of `value`.
template <typename T, typename Use> void packWireSpell(const T &value, Use use)
{
    if constexpr (requires { value.toString(); })
    {
        use(value.toString());
    }
    else if constexpr (std::is_integral_v<T>)
    {
        use(formatInt(value));
    }
    else
    {
        use(std::string_view{value});
    }
}

template <typename T> void packWriteAttributeOf(const void *item, Emitter &out, const char *name)
{
    packWireSpell(*packObject<T>(item), [&out, name](std::string_view text) { setAttribute(out, name, text); });
}

/// An element that has nothing but text.
template <typename T> void packWriteTextElementOf(const void *item, Emitter &out, const char *name)
{
    packWireSpell(*packObject<T>(item), [&out, name](std::string_view text) { writeTextElement(out, name, text); });
}

/// The text of the element whose block this is.
template <typename T> void packWriteTextOf(const void *item, Emitter &out, const char *)
{
    packWireSpell(*packObject<T>(item), [&out](std::string_view text) { setText(out, text); });
}

/// An element that has a serializer of its own.
template <typename T, void (*Serialize)(const T &, Emitter &, const char *)>
void packWriteElementOf(const void *item, Emitter &out, const char *name)
{
    Serialize(*packObject<T>(item), out, name);
}

/// A group or a choice that has a block or a slot of its own.
template <typename T, void (*Serialize)(const T &, Emitter &)>
void packWriteGroupOf(const void *item, Emitter &out, const char *)
{
    Serialize(*packObject<T>(item), out);
}

} // namespace mx::core
