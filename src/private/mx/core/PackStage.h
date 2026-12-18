// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

// Building an element in one step
// -------------------------------
// Pack.h explains how an element is stored. A setter that adds a member often has
// to allocate a larger block and move the other members there. A parser does not
// have to go through that, because it knows when an element is finished. It puts
// the members aside as it finds them, and when it has them all, it allocates one
// block of exactly the right size and moves them in.
//
// While a member waits, it is in the PackScratch, which is memory that all the
// elements of a document share. Each element that is being parsed has a PackStage,
// which knows which part of the scratch is its own.
//
// Elements are inside each other, and a parser finishes a child before it goes on
// with the parent. So the scratch is a stack. This is what it looks like while the
// parser is in the second note of a measure:
//
//   | measure: number | measure: note 1 | note 2: pitch | note 2: type |  free
//   ^ where the stage of the measure starts             ^ where the latest run is
//                                       ^ where the stage of note 2 starts
//
// When note 2 is finished, its members move to its block, and its part of the
// scratch is free again. Then the note itself, which is only a handle, is added to
// the members of the measure, right after note 1.
//
// The members can come in any order. Each one is stored with its bit, so its place
// in the block is worked out at the end, when all of them are known.

#pragma once

#include "mx/core/Pack.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <new>
#include <type_traits>
#include <utility>

namespace mx::core
{

/// One value, or some items of a list that were added one after the other. In the
/// scratch, the objects follow right after this header. It is 8 bytes, so they
/// start at a multiple of 8, as the header does.
struct PackRun
{
    std::uint32_t count;

    /// The bit of the member, or 0 at the place where the runs of a chunk end and
    /// the next chunk goes on.
    std::uint32_t bit;

    std::byte *items() noexcept
    {
        return reinterpret_cast<std::byte *>(this) + sizeof(PackRun);
    }
};

static_assert(sizeof(PackRun) == kPackMaxAlign);

/// The memory for the members of all elements that are being parsed. It has to
/// exist for longer than every PackStage that uses it.
///
/// It is a list of chunks. When one is full, the next one is used, so the members
/// that are waiting never have to move. A chunk that is not needed any more is kept
/// for later.
class PackScratch final
{
  public:
    /// The blocks that are built from this scratch go into the arena of `context`.
    explicit PackScratch(PackContext &context);
    ~PackScratch();
    PackScratch(const PackScratch &) = delete;
    PackScratch &operator=(const PackScratch &) = delete;

  private:
    friend class PackStage;
    friend void packBuild(PackHandle &to, const PackLayout &layout, PackStage &stage);

    // The header of a chunk. The runs follow after it.
    struct Chunk
    {
        Chunk *next;

        // The runs may use the memory up to here. After that there is room for one
        // more header, the one with bit 0.
        std::byte *end;
    };

    // A place in the scratch. `at` is always a multiple of 8.
    struct Place
    {
        Chunk *chunk;
        std::byte *at;
    };

    static Chunk *makeChunk(std::size_t room);
    static std::byte *start(Chunk *chunk) noexcept;
    static std::size_t roomAt(const Place &place) noexcept;
    void goToNextChunk(std::size_t room);

    // Kept alive as long as the scratch exists.
    PackArena *const m_arena;

    Chunk *const m_first;

    // Where the free memory starts.
    Place m_top;
};

/// Gathers the members of one element, which PackParsing::build then builds in one
/// step. See the top of this file.
///
/// The stages of one scratch have to be used like a stack: a stage that was made
/// later has to be built or destroyed before an earlier one gets another member.
/// That is always so when a parser makes its stage in a local variable and calls
/// the parsers of its children.
///
/// A value that is added has to be finished, as every member is. What a parser
/// returns is.
class PackStage final
{
  public:
    /// For an element with this layout.
    PackStage(PackScratch &scratch, const PackLayout &layout) noexcept
        : m_scratch{scratch}, m_layout{layout}, m_start{scratch.m_top}
    {
    }

    PackStage(const PackStage &) = delete;
    PackStage &operator=(const PackStage &) = delete;

    /// Destroys the members that were gathered and never built, for example
    /// because the document has an error.
    ~PackStage()
    {
        if (m_latest != nullptr)
        {
            discard();
        }
    }

    /// Adds a value. If the stage has it already, the new one replaces it.
    template <typename T> void set(unsigned bit, std::type_identity_t<T> &&value)
    {
        assert(packIsMember<T>(m_layout, bit, PackKind::value));
        ::new (placeForValue(bit)) T(std::move(value));
    }

    /// Adds a required value. As with packSetRequired, it is left out if nothing
    /// can tell it from the default value.
    template <typename T> void setRequired(unsigned bit, std::type_identity_t<T> &&value)
    {
        assert((m_layout.requiredBits & packBit(bit)) != 0);
        if (!packIsDefault(value) || (m_mask & packBit(bit)) != 0)
        {
            set<T>(bit, std::move(value));
        }
    }

    void setFlag(unsigned bit) noexcept
    {
        assert(m_layout.field(bit).kind == PackKind::flag);
        m_mask |= packBit(bit);
    }

    /// Stores a number in `count` flags that are next to each other, `first`
    /// being the lowest. A flattened choice keeps the number of its alternative
    /// so. The flags must not have been set before.
    void setBits(unsigned first, [[maybe_unused]] unsigned count, unsigned value) noexcept
    {
        assert(value <= packBitsBelow(count));
        assert((m_mask & (packBitsBelow(count) << first)) == 0);
        m_mask |= PackMask{value} << first;
    }

    /// Adds an item to the end of a list.
    template <typename T> void add(unsigned bit, std::type_identity_t<T> &&item)
    {
        assert(packIsMember<T>(m_layout, bit, PackKind::list));
        ::new (placeForItem(bit)) T(std::move(item));
    }

    /// Adds an item to the end of a list that may have at most `max` items. Returns
    /// false, and does not add it, if the list is full.
    template <typename T> [[nodiscard]] bool addUpTo(std::size_t max, unsigned bit, std::type_identity_t<T> &&item)
    {
        if (count(bit) >= max)
        {
            return false;
        }
        add<T>(bit, std::move(item));
        return true;
    }

  private:
    friend void packBuild(PackHandle &to, const PackLayout &layout, PackStage &stage);

    // These two return the address where the caller has to construct the new object
    // right away, in a way that cannot throw.
    [[nodiscard]] void *placeForValue(unsigned bit);
    [[nodiscard]] void *placeForItem(unsigned bit);

    template <typename Visit> void forEachRun(Visit visit);
    std::size_t count(unsigned bit) noexcept;
    void discard() noexcept;
    void clear() noexcept;

    PackScratch &m_scratch;
    const PackLayout &m_layout;

    // Where the runs of this stage start.
    const PackScratch::Place m_start;

    // The run that was added last. Null when there is none.
    PackRun *m_latest = nullptr;

    // How many objects the member of the latest run has in all of its runs. A
    // list has more than one run when another member came between its items, or
    // when a chunk was full.
    std::size_t m_latestCount = 0;

    // The members so far, without the tag.
    PackMask m_mask = 0;
};

} // namespace mx::core
