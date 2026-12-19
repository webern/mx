// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Tests for the storage of elements (mx/core/Pack.h, mx/core/PackStage.h and
// mx/core/PackWrite.h). The element classes here are written by hand, in the way
// that the code generator would write them.
//
// The memory of a block is managed by hand, so many mistakes would not show up
// in what a getter returns. Three things help to find them. The test types count
// their objects and notice when they were moved as bytes. This file replaces
// operator new and delete to count allocations and to make one fail. And `make
// core-unit-sanitize` runs the tests under AddressSanitizer, which finds reads
// and writes outside of a block, and reads of a block that was freed.

#include "mxtest/core/PackTestHelp.h"

#include "cpul/cpulTestHarness.h"

#include "mx/core/Decimal.h"
#include "mx/core/Emitter.h"
#include "mx/core/Lexical.h"
#include "mx/core/OptRef.h"
#include "mx/core/Pack.h"
#include "mx/core/PackStage.h"
#include "mx/core/PackWrite.h"
#include "mx/core/SerializeOptions.h"
#include "mx/core/Xml.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <new>
#include <optional>
#include <random>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

using namespace mx::core;

// --- Counting allocations ---------------------------------------------------

// Returns nullptr when the allocation fails.
void *packTestAllocate(std::size_t size) noexcept
{
    if (gPackTestFailAfter >= 0 && gPackTestFailAfter-- == 0)
    {
        return nullptr;
    }
    void *const memory = std::malloc(size != 0 ? size : 1);
    if (memory != nullptr)
    {
        ++gPackTestLive;
        ++gPackTestMade;
    }
    return memory;
}

void *packTestAllocateOrThrow(std::size_t size)
{
    void *const memory = packTestAllocate(size);
    if (memory == nullptr)
    {
        throw std::bad_alloc{};
    }
    return memory;
}

void packTestFree(void *memory) noexcept
{
    if (memory != nullptr)
    {
        --gPackTestLive;
        std::free(memory);
    }
}

// These replace the standard ones in the whole test program. The forms for types
// with a large alignment are left alone, and the standard library pairs those
// with each other.

void *operator new(std::size_t size)
{
    return packTestAllocateOrThrow(size);
}

void *operator new[](std::size_t size)
{
    return packTestAllocateOrThrow(size);
}

void *operator new(std::size_t size, const std::nothrow_t &) noexcept
{
    return packTestAllocate(size);
}

void *operator new[](std::size_t size, const std::nothrow_t &) noexcept
{
    return packTestAllocate(size);
}

void operator delete(void *memory) noexcept
{
    packTestFree(memory);
}

void operator delete[](void *memory) noexcept
{
    packTestFree(memory);
}

void operator delete(void *memory, std::size_t) noexcept
{
    packTestFree(memory);
}

void operator delete[](void *memory, std::size_t) noexcept
{
    packTestFree(memory);
}

void operator delete(void *memory, const std::nothrow_t &) noexcept
{
    packTestFree(memory);
}

void operator delete[](void *memory, const std::nothrow_t &) noexcept
{
    packTestFree(memory);
}

static_assert(!kPackOps<PackTestCounted>.isRelocatable && !kPackOps<PackTestCounted>.isTrivial);
static_assert(kPackOps<PackTestOwner>.isRelocatable && !kPackOps<PackTestOwner>.isTrivial);
static_assert(kPackOps<double>.isRelocatable && kPackOps<double>.isTrivial);

// --- Element classes --------------------------------------------------------

// A small element. Once it is packed, it is inline unless it has the double or
// the decimal.
extern const PackLayout kPackTestLeafLayout;

class PackTestLeaf : public Packed<kPackTestLeafLayout>
{
  public:
    using Packed::handle;
    using Packed::Packed;

    enum : unsigned
    {
        letterBit = 1,
        numberBit,
        wideBit,
        markBit,
        marginBit
    };

    OptRef<char> letter() const noexcept;
    void setLetter(std::optional<char> value);
    OptRef<std::int32_t> number() const noexcept;
    void setNumber(std::optional<std::int32_t> value);
    OptRef<double> wide() const noexcept;
    void setWide(std::optional<double> value);
    bool mark() const noexcept;
    void setMark(bool value);
    const Decimal &margin() const noexcept;
    void setMargin(Decimal value);
};

constexpr auto kPackTestLeafFields = packFields(
    {packValue<char>(), packValue<std::int32_t>(), packValue<double>(), packFlag(), packRequiredValue<Decimal>()});
constexpr PackLayout kPackTestLeafLayoutValue = packLayout(kPackTestLeafFields);
const PackLayout kPackTestLeafLayout = kPackTestLeafLayoutValue;

OptRef<char> PackTestLeaf::letter() const noexcept
{
    return packOptional<char>(handle(), kPackTestLeafLayoutValue, letterBit);
}

void PackTestLeaf::setLetter(std::optional<char> value)
{
    packSetOptional<char>(handle(), kPackTestLeafLayoutValue, letterBit, std::move(value));
}

OptRef<std::int32_t> PackTestLeaf::number() const noexcept
{
    return packOptional<std::int32_t>(handle(), kPackTestLeafLayoutValue, numberBit);
}

void PackTestLeaf::setNumber(std::optional<std::int32_t> value)
{
    packSetOptional<std::int32_t>(handle(), kPackTestLeafLayoutValue, numberBit, std::move(value));
}

OptRef<double> PackTestLeaf::wide() const noexcept
{
    return packOptional<double>(handle(), kPackTestLeafLayoutValue, wideBit);
}

void PackTestLeaf::setWide(std::optional<double> value)
{
    packSetOptional<double>(handle(), kPackTestLeafLayoutValue, wideBit, std::move(value));
}

bool PackTestLeaf::mark() const noexcept
{
    return packHas(handle(), kPackTestLeafLayoutValue, markBit);
}

void PackTestLeaf::setMark(bool value)
{
    packSetFlag(handle(), kPackTestLeafLayoutValue, markBit, value);
}

const Decimal &PackTestLeaf::margin() const noexcept
{
    return packRequired<Decimal>(handle(), kPackTestLeafLayoutValue, marginBit);
}

void PackTestLeaf::setMargin(Decimal value)
{
    packSetRequired<Decimal>(handle(), kPackTestLeafLayoutValue, marginBit, std::move(value));
}

// An element with a member of every kind, and with two lists.
extern const PackLayout kPackTestElementLayout;

class PackTestElement final : public Packed<kPackTestElementLayout>
{
  public:
    using Packed::handle;
    using Packed::Packed;

    enum : unsigned
    {
        countBit = 1,
        textBit,
        childBit,
        neededBit,
        chordBit,
        ownerBit,
        weightBit,
        kindBit, // Two flags hold a number from 0 to 3.
        kindHighBit,
        marginBit,
        leavesBit,
        textsBit
    };

    const std::int32_t &count() const noexcept;
    void setCount(std::int32_t value);
    OptRef<PackTestCounted> text() const noexcept;
    void setText(std::optional<PackTestCounted> value);
    OptRef<PackTestLeaf> child() const noexcept;
    void setChild(std::optional<PackTestLeaf> value);
    const PackTestLeaf &needed() const noexcept;
    void setNeeded(PackTestLeaf value);
    bool chord() const noexcept;
    void setChord(bool value);
    OptRef<PackTestOwner> owner() const noexcept;
    void setOwner(std::optional<PackTestOwner> value);
    OptRef<std::int16_t> weight() const noexcept;
    void setWeight(std::optional<std::int16_t> value);
    unsigned kind() const noexcept;
    void setKind(unsigned value);
    const Decimal &margin() const noexcept;
    void setMargin(Decimal value);
    std::span<const PackTestLeaf> leaves() const noexcept;
    void addLeaf(PackTestLeaf value);
    void setLeaves(std::vector<PackTestLeaf> values);
    std::span<const PackTestCounted> texts() const noexcept;
    void addText(PackTestCounted value);
    void setTexts(std::vector<PackTestCounted> values);
};

constexpr auto kPackTestElementFields = packFields(
    {packRequiredValue<std::int32_t>(), packValue<PackTestCounted>(), packValue<PackTestLeaf>(),
     packRequiredValue<PackTestLeaf>(), packFlag(), packValue<PackTestOwner>(), packValue<std::int16_t>(), packFlag(),
     packFlag(), packRequiredValue<Decimal>(), packList<PackTestLeaf>(), packList<PackTestCounted>()});
constexpr PackLayout kPackTestElementLayoutValue = packLayout(kPackTestElementFields);
const PackLayout kPackTestElementLayout = kPackTestElementLayoutValue;

const std::int32_t &PackTestElement::count() const noexcept
{
    return packRequired<std::int32_t>(handle(), kPackTestElementLayoutValue, countBit);
}

void PackTestElement::setCount(std::int32_t value)
{
    packSetRequired<std::int32_t>(handle(), kPackTestElementLayoutValue, countBit, std::move(value));
}

OptRef<PackTestCounted> PackTestElement::text() const noexcept
{
    return packOptional<PackTestCounted>(handle(), kPackTestElementLayoutValue, textBit);
}

void PackTestElement::setText(std::optional<PackTestCounted> value)
{
    packSetOptional<PackTestCounted>(handle(), kPackTestElementLayoutValue, textBit, std::move(value));
}

OptRef<PackTestLeaf> PackTestElement::child() const noexcept
{
    return packOptional<PackTestLeaf>(handle(), kPackTestElementLayoutValue, childBit);
}

void PackTestElement::setChild(std::optional<PackTestLeaf> value)
{
    packSetOptional<PackTestLeaf>(handle(), kPackTestElementLayoutValue, childBit, std::move(value));
}

const PackTestLeaf &PackTestElement::needed() const noexcept
{
    return packRequired<PackTestLeaf>(handle(), kPackTestElementLayoutValue, neededBit);
}

void PackTestElement::setNeeded(PackTestLeaf value)
{
    packSetRequired<PackTestLeaf>(handle(), kPackTestElementLayoutValue, neededBit, std::move(value));
}

bool PackTestElement::chord() const noexcept
{
    return packHas(handle(), kPackTestElementLayoutValue, chordBit);
}

void PackTestElement::setChord(bool value)
{
    packSetFlag(handle(), kPackTestElementLayoutValue, chordBit, value);
}

OptRef<PackTestOwner> PackTestElement::owner() const noexcept
{
    return packOptional<PackTestOwner>(handle(), kPackTestElementLayoutValue, ownerBit);
}

void PackTestElement::setOwner(std::optional<PackTestOwner> value)
{
    packSetOptional<PackTestOwner>(handle(), kPackTestElementLayoutValue, ownerBit, std::move(value));
}

OptRef<std::int16_t> PackTestElement::weight() const noexcept
{
    return packOptional<std::int16_t>(handle(), kPackTestElementLayoutValue, weightBit);
}

void PackTestElement::setWeight(std::optional<std::int16_t> value)
{
    packSetOptional<std::int16_t>(handle(), kPackTestElementLayoutValue, weightBit, std::move(value));
}

unsigned PackTestElement::kind() const noexcept
{
    return static_cast<unsigned>((packMask(handle(), kPackTestElementLayoutValue) >> kindBit) & 3u);
}

void PackTestElement::setKind(unsigned value)
{
    packSetFlags(handle(), kPackTestElementLayoutValue, packBit(kindBit) | packBit(kindHighBit),
                 PackMask{value} << kindBit);
}

const Decimal &PackTestElement::margin() const noexcept
{
    return packRequired<Decimal>(handle(), kPackTestElementLayoutValue, marginBit);
}

void PackTestElement::setMargin(Decimal value)
{
    packSetRequired<Decimal>(handle(), kPackTestElementLayoutValue, marginBit, std::move(value));
}

std::span<const PackTestLeaf> PackTestElement::leaves() const noexcept
{
    return packSpan<PackTestLeaf>(handle(), kPackTestElementLayoutValue, leavesBit);
}

void PackTestElement::addLeaf(PackTestLeaf value)
{
    packAdd<PackTestLeaf>(handle(), kPackTestElementLayoutValue, leavesBit, std::move(value));
}

void PackTestElement::setLeaves(std::vector<PackTestLeaf> values)
{
    packSetList<PackTestLeaf>(handle(), kPackTestElementLayoutValue, leavesBit, std::move(values));
}

std::span<const PackTestCounted> PackTestElement::texts() const noexcept
{
    return packSpan<PackTestCounted>(handle(), kPackTestElementLayoutValue, textsBit);
}

void PackTestElement::addText(PackTestCounted value)
{
    packAdd<PackTestCounted>(handle(), kPackTestElementLayoutValue, textsBit, std::move(value));
}

void PackTestElement::setTexts(std::vector<PackTestCounted> values)
{
    packSetList<PackTestCounted>(handle(), kPackTestElementLayoutValue, textsBit, std::move(values));
}

// An element whose members are elements with members of their own, so that there
// are three levels of blocks.
extern const PackLayout kPackTestOuterLayout;

class PackTestOuter final : public Packed<kPackTestOuterLayout>
{
  public:
    using Packed::handle;
    using Packed::Packed;

    enum : unsigned
    {
        innerBit = 1,
        innersBit
    };

    OptRef<PackTestElement> inner() const noexcept
    {
        return packOptional<PackTestElement>(handle(), kPackTestOuterLayout, innerBit);
    }

    void setInner(std::optional<PackTestElement> value)
    {
        packSetOptional<PackTestElement>(handle(), kPackTestOuterLayout, innerBit, std::move(value));
    }

    std::span<const PackTestElement> inners() const noexcept
    {
        return packSpan<PackTestElement>(handle(), kPackTestOuterLayout, innersBit);
    }

    void addInner(PackTestElement value)
    {
        packAdd<PackTestElement>(handle(), kPackTestOuterLayout, innersBit, std::move(value));
    }
};

constexpr auto kPackTestOuterFields = packFields({packValue<PackTestElement>(), packList<PackTestElement>()});
const PackLayout kPackTestOuterLayout = packLayout(kPackTestOuterFields);

// An element that only has a list of bytes.
extern const PackLayout kPackTestBytesLayout;

class PackTestBytes final : public Packed<kPackTestBytesLayout>
{
  public:
    using Packed::handle;
    using Packed::Packed;

    std::span<const std::uint8_t> items() const noexcept;
    void add(std::uint8_t value);
};

constexpr auto kPackTestBytesFields = packFields({packList<std::uint8_t>()});
constexpr PackLayout kPackTestBytesLayoutValue = packLayout(kPackTestBytesFields);
const PackLayout kPackTestBytesLayout = kPackTestBytesLayoutValue;

std::span<const std::uint8_t> PackTestBytes::items() const noexcept
{
    return packSpan<std::uint8_t>(handle(), kPackTestBytesLayoutValue, 1);
}

void PackTestBytes::add(std::uint8_t value)
{
    packAdd<std::uint8_t>(handle(), kPackTestBytesLayoutValue, 1, std::move(value));
}

static_assert(sizeof(PackTestLeaf) == 8 && alignof(PackTestLeaf) == 8);
static_assert(sizeof(PackTestElement) == 8 && alignof(PackTestElement) == 8);
static_assert(std::is_nothrow_move_constructible_v<PackTestElement>);
static_assert(std::is_nothrow_move_assignable_v<PackTestElement>);

// True when the element points to a packed block that is in an arena.
template <typename Element> bool packTestIsInArena(const Element &element, const PackLayout &layout)
{
    return element.handle().isPacked() && (packLoadMask(element.handle().pointer(), layout) & kPackTag) != 0;
}

// True when no member of the element is open. Every member has to be finished.
bool packTestMembersAreFinished(const PackTestElement &element)
{
    bool good = !element.child() || !element.child()->handle().isOpen();
    good = good && !element.needed().handle().isOpen();
    for (const PackTestLeaf &leaf : element.leaves())
    {
        good = good && !leaf.handle().isOpen();
    }
    return good;
}

// A leaf that is still open, as a new element is.
PackTestLeaf packTestLeaf(char letter)
{
    PackTestLeaf leaf;
    leaf.setLetter(letter);
    return leaf;
}

// A leaf that has a block of its own once it is packed.
PackTestLeaf packTestWideLeaf(double wide)
{
    PackTestLeaf leaf;
    leaf.setWide(wide);
    return leaf;
}

// The element, packed into the allocator.
template <typename Element> Element packTestSealed(Element element)
{
    PackParsing::seal(element, nullptr);
    return element;
}

// --- Layouts ----------------------------------------------------------------

constexpr auto kPackTestPlainFields =
    packFields({packValue<std::uint8_t>(), packValue<double>(), packValue<std::uint16_t>(), packFlag(),
                packValue<std::uint32_t>(), packList<std::uint16_t>()});
constexpr PackLayout kPackTestPlainLayout = packLayout(kPackTestPlainFields);

TEST(LayoutOfAClass, Pack)
{
    CHECK(kPackTestPlainLayout.fieldCount == 6);
    CHECK(kPackTestPlainLayout.maskBytes == 1);
    // Bits 1, 2, 3 and 5 are values, 4 is the flag and 6 is the list.
    CHECK(kPackTestPlainLayout.valueBits == 0b0101110);
    CHECK(kPackTestPlainLayout.listBits == 0b1000000);
    CHECK(kPackTestPlainLayout.inlineBits == 0b0111110);
    CHECK(kPackTestPlainLayout.requiredBits == 0);
    // The values that start at a multiple of 1, 2, 4 and 8.
    CHECK(kPackTestPlainLayout.alignBits[0] == 0b0000010);
    CHECK(kPackTestPlainLayout.alignBits[1] == 0b0001000);
    CHECK(kPackTestPlainLayout.alignBits[2] == 0b0100000);
    CHECK(kPackTestPlainLayout.alignBits[3] == 0b0000100);

    // Counted and Owner cannot be in an inline block, and neither can a child
    // element, which may have a pointer.
    constexpr PackMask notInline = packBit(PackTestElement::textBit) | packBit(PackTestElement::childBit) |
                                   packBit(PackTestElement::neededBit) | packBit(PackTestElement::ownerBit);
    CHECK((kPackTestElementLayoutValue.inlineBits & notInline) == 0);
    CHECK(kPackTestElementLayoutValue.maskBytes == 2);
    CHECK(kPackTestElementLayoutValue.requiredBits ==
          (packBit(PackTestElement::countBit) | packBit(PackTestElement::neededBit) |
           packBit(PackTestElement::marginBit)));
}

// In an open block, each value and list has a place of its own, after the header,
// at a multiple of its alignment, and the places do not overlap.
TEST(PlacesInAnOpenBlock, Pack)
{
    for (const PackLayout *layout : {&kPackTestPlainLayout, &kPackTestElementLayoutValue, &kPackTestLeafLayoutValue})
    {
        std::vector<std::pair<std::size_t, std::size_t>> used;
        for (unsigned bit = 1; bit <= layout->fieldCount; ++bit)
        {
            const PackField &field = layout->field(bit);
            if (field.kind == PackKind::flag)
            {
                continue;
            }
            const bool isList = field.kind == PackKind::list;
            const std::size_t size = isList ? sizeof(PackOpenList) : field.size;
            const std::size_t align = isList ? alignof(PackOpenList) : field.align;
            CHECK(field.open >= sizeof(PackOpenHeader));
            CHECK(field.open % align == 0);
            CHECK(field.open + size <= layout->openBytes);
            for (const auto &[start, end] : used)
            {
                CHECK((field.open >= end || field.open + size <= start));
            }
            used.emplace_back(field.open, field.open + size);
        }
        CHECK(layout->openBytes % kPackMaxAlign == 0);
    }
}

// Holds the members of a class that has too many of them to write out.
template <std::size_t Count> struct PackTestFields
{
    PackField all[Count];
};

template <std::size_t Count> consteval PackTestFields<Count> packTestFlags()
{
    PackTestFields<Count> fields{};
    for (PackField &field : fields.all)
    {
        field = packFlag();
    }
    return fields;
}

template <std::size_t Count> inline constexpr PackTestFields<Count> kPackTestFlags = packTestFlags<Count>();

template <std::size_t Count> consteval unsigned packTestMaskBytes()
{
    const auto fields = packFields(kPackTestFlags<Count>.all);
    return packLayout(fields).maskBytes;
}

// A mask has to have room for the members and the tag.
static_assert(packTestMaskBytes<7>() == 1);
static_assert(packTestMaskBytes<8>() == 2);
static_assert(packTestMaskBytes<15>() == 2);
static_assert(packTestMaskBytes<16>() == 4);
static_assert(packTestMaskBytes<31>() == 4);
static_assert(packTestMaskBytes<32>() == 8);
static_assert(packTestMaskBytes<63>() == 8);

// --- Values of odd sizes ----------------------------------------------------

struct PackTestThree
{
    std::uint8_t b[3];

    bool operator==(const PackTestThree &) const noexcept = default;
};

struct PackTestSix
{
    std::uint16_t h[3];

    bool operator==(const PackTestSix &) const noexcept = default;
};

struct PackTestTwelve
{
    std::uint32_t w[3];

    bool operator==(const PackTestTwelve &) const noexcept = default;
};

struct PackTestTwentyFour
{
    std::uint64_t q[3];

    bool operator==(const PackTestTwentyFour &) const noexcept = default;
};

static_assert(sizeof(PackTestThree) == 3 && alignof(PackTestThree) == 1);
static_assert(sizeof(PackTestSix) == 6 && alignof(PackTestSix) == 2);
static_assert(sizeof(PackTestTwelve) == 12 && alignof(PackTestTwelve) == 4);
static_assert(sizeof(PackTestTwentyFour) == 24 && alignof(PackTestTwentyFour) == 8);

// An element with values of every alignment, in an order that is not the order of
// their alignments, values that are not trivial and one that may not be moved as
// bytes, and three lists. Its getters and setters are left out: the tests call
// the functions of Pack.h with the bits.
extern const PackLayout kPackTestMixedLayout;

class PackTestMixed final : public Packed<kPackTestMixedLayout>
{
  public:
    using Packed::handle;
    using Packed::Packed;

    enum : unsigned
    {
        twelveBit = 1,
        byteBit,
        countedBit,
        threeBit,
        sixBit,
        flagBit,
        realBit,
        ownerBit,
        halfBit,
        twentyFourBit,
        threesBit,
        countedsBit,
        halvesBit
    };

    static constexpr unsigned lastValueBit = twentyFourBit;
};

constexpr auto kPackTestMixedFields =
    packFields({packValue<PackTestTwelve>(), packValue<std::uint8_t>(), packValue<PackTestCounted>(),
                packValue<PackTestThree>(), packValue<PackTestSix>(), packFlag(), packValue<double>(),
                packValue<PackTestOwner>(), packValue<std::uint16_t>(), packValue<PackTestTwentyFour>(),
                packList<PackTestThree>(), packList<PackTestCounted>(), packList<std::uint16_t>()});
constexpr PackLayout kPackTestMixedLayoutValue = packLayout(kPackTestMixedFields);
const PackLayout kPackTestMixedLayout = kPackTestMixedLayoutValue;

// The places of the members of a packed block, worked out one member at a time,
// as the top of Pack.h describes them. counts[bit] is the length of a list.
struct PackTestPlaces
{
    std::size_t offset[64] = {};
    std::size_t valueEnd = 0;
    std::size_t size = 0;
};

std::size_t packTestRoundUp(std::size_t n, std::size_t step)
{
    while (n % step != 0)
    {
        ++n;
    }
    return n;
}

PackTestPlaces packTestReferencePlaces(const PackLayout &layout, PackMask mask, const std::uint32_t *counts)
{
    PackTestPlaces places;
    std::size_t end = layout.maskBytes;
    for (const std::size_t align : {1u, 2u, 4u, 8u})
    {
        for (unsigned bit = 1; bit <= layout.fieldCount; ++bit)
        {
            const PackField &field = layout.field(bit);
            if (field.kind == PackKind::value && field.align == align && (mask & packBit(bit)) != 0)
            {
                places.offset[bit] = packTestRoundUp(end, align);
                end = places.offset[bit] + field.size;
            }
        }
    }
    places.valueEnd = end;
    for (unsigned bit = 1; bit <= layout.fieldCount; ++bit)
    {
        const PackField &field = layout.field(bit);
        if (field.kind == PackKind::list && (mask & packBit(bit)) != 0)
        {
            const std::size_t header = packTestRoundUp(end, 8);
            places.offset[bit] = header + 8;
            end = header + 8 + std::size_t{counts[bit]} * field.size;
        }
    }
    places.size = end;
    return places;
}

// Every mask of the values and the flag. An absent value has the place where it
// would go.
TEST(PlaceOfAValueForEveryMask, Pack)
{
    constexpr const PackLayout &layout = kPackTestMixedLayoutValue;
    constexpr std::uint32_t noCounts[64] = {};
    bool good = true;
    for (PackMask values = 0; values < (PackMask{1} << PackTestMixed::lastValueBit); ++values)
    {
        const PackMask mask = values << 1;
        for (unsigned bit = 1; bit <= PackTestMixed::lastValueBit; ++bit)
        {
            if (bit == PackTestMixed::flagBit)
            {
                continue;
            }
            const PackTestPlaces places = packTestReferencePlaces(layout, mask | packBit(bit), noCounts);
            good = good && packValueOffset(mask, layout, bit) == places.offset[bit];
        }
        good = good && packValueEnd(mask, layout) == packTestReferencePlaces(layout, mask, noCounts).valueEnd;
    }
    CHECK(good);
}

// --- The states of the handle -----------------------------------------------

TEST(StatesOfTheHandle, Pack)
{
    PackTestLeaf leaf;
    CHECK(leaf.handle().isEmpty());
    CHECK(!leaf.handle().isInline());
    CHECK(!leaf.handle().isOpen());
    CHECK(!leaf.handle().isPacked());
    CHECK(!leaf.handle().hasMemory());
    CHECK(!leaf.letter());
    CHECK(!leaf.mark());

    // A setter opens the element.
    leaf.setNumber(70000);
    leaf.setLetter('a');
    leaf.setMark(true);
    CHECK(leaf.handle().isOpen());
    CHECK(!leaf.handle().isInline());
    CHECK(!leaf.handle().isPacked());
    CHECK(leaf.letter() == 'a');
    CHECK(leaf.number() == 70000);
    CHECK(leaf.mark());

    // The mask, the letter, two unused bytes, and the number: 8 bytes, which fit
    // in the handle.
    PackParsing::seal(leaf, nullptr);
    CHECK(leaf.handle().isInline());
    CHECK(!leaf.handle().isOpen());
    CHECK(!leaf.handle().hasMemory());
    CHECK(leaf.letter() == 'a');
    CHECK(leaf.number() == 70000);
    CHECK(leaf.mark());

    // Removing a member opens it again. Removing the last one leaves it open,
    // and packing it then makes it empty.
    leaf.setLetter(std::nullopt);
    CHECK(leaf.handle().isOpen());
    CHECK(leaf.number() == 70000);
    leaf.setNumber(std::nullopt);
    CHECK(leaf.mark());
    leaf.setMark(false);
    CHECK(leaf.handle().isOpen());
    CHECK(packMask(leaf.handle(), kPackTestLeafLayoutValue) == 0);
    CHECK(leaf == PackTestLeaf{});
    PackParsing::seal(leaf, nullptr);
    CHECK(leaf.handle().isEmpty());
}

TEST(InlineElementsDoNotAllocate, Pack)
{
    PackTestLeaf leaf = packTestLeaf('a');
    leaf.setNumber(5);
    leaf.setMark(true);
    // Packing gives the open block back, and the inline block is in the handle.
    const std::int64_t live = packTestLive();
    CHECK(packTestAllocations([&leaf] { PackParsing::seal(leaf, nullptr); }) == 0);
    CHECK(packTestLive() == live - 1);
    CHECK(leaf.handle().isInline());

    PackTestLeaf copy;
    const std::int64_t allocations = packTestAllocations([&leaf, &copy] {
        copy = PackTestLeaf{kPackPackedCopy, leaf};
        PackTestLeaf moved = std::move(leaf);
        leaf = std::move(moved);
    });
    CHECK(allocations == 0);
    CHECK(copy.handle().isInline());
    CHECK(copy == leaf);
    CHECK(copy.letter() == 'a');
    CHECK(copy.number() == 5);
    CHECK(copy.mark());

    // A setter needs an open block, even when the value would fit inline.
    CHECK(packTestAllocations([&copy] { copy.setLetter('b'); }) == 1);
    CHECK(copy.handle().isOpen());
    CHECK(copy.letter() == 'b');
    CHECK(leaf.letter() == 'a');
}

TEST(FromInlineToAPointerAndBack, Pack)
{
    PackTestLeaf leaf = packTestLeaf('a');
    leaf.setMark(true);
    PackParsing::seal(leaf, nullptr);
    CHECK(leaf.handle().isInline());
    const std::int64_t before = packTestLive();

    leaf.setWide(2.5);
    PackParsing::seal(leaf, nullptr);
    CHECK(leaf.handle().isPacked());
    CHECK(packTestLive() - before == 1);
    CHECK(!packTestIsInArena(leaf, kPackTestLeafLayoutValue));
    CHECK(leaf.letter() == 'a');
    CHECK(leaf.mark());
    CHECK(leaf.wide() == 2.5);

    // Without the double the block fits in the handle again.
    leaf.setWide(std::nullopt);
    CHECK(leaf.handle().isOpen());
    PackParsing::seal(leaf, nullptr);
    CHECK(leaf.handle().isInline());
    CHECK(packTestLive() == before);
    CHECK(leaf.letter() == 'a');
    CHECK(leaf.mark());
}

// A value of one byte that has to be destroyed. It would fit in a handle, but a
// handle is moved as bytes and its members are not destroyed.
struct PackTestSmall
{
    PackTestSmall() noexcept
    {
        ++alive;
    }

    PackTestSmall(const PackTestSmall &other) noexcept : letter{other.letter}
    {
        ++alive;
    }

    PackTestSmall &operator=(const PackTestSmall &) noexcept = default;

    ~PackTestSmall()
    {
        --alive;
    }

    bool operator==(const PackTestSmall &) const noexcept = default;

    char letter = 's';

    inline static std::int64_t alive = 0;
};

constexpr auto kPackTestSmallFields = packFields({packValue<char>(), packValue<PackTestSmall>()});
constexpr PackLayout kPackTestSmallLayoutValue = packLayout(kPackTestSmallFields);
extern const PackLayout kPackTestSmallLayout;
const PackLayout kPackTestSmallLayout = kPackTestSmallLayoutValue;

class PackTestSmallHolder final : public Packed<kPackTestSmallLayout>
{
  public:
    using Packed::handle;
    using Packed::Packed;
};

TEST(ValueThatIsNotTrivialIsNeverInline, Pack)
{
    for (const bool letterFirst : {true, false})
    {
        {
            PackTestSmallHolder element;
            if (letterFirst)
            {
                packSet<char>(element.handle(), kPackTestSmallLayoutValue, 1, 'a');
                PackParsing::seal(element, nullptr);
                CHECK(element.handle().isInline());
            }
            packSet<PackTestSmall>(element.handle(), kPackTestSmallLayoutValue, 2, PackTestSmall{});
            CHECK(element.handle().isOpen());
            PackParsing::seal(element, nullptr);
            CHECK(element.handle().isPacked());
            const PackTestSmallHolder copy{kPackPackedCopy, element};
            CHECK(copy.handle().isPacked());
            CHECK(copy == element);
            CHECK(PackTestSmall::alive == 2);
        }
        CHECK(PackTestSmall::alive == 0);
    }
}

TEST(BlockIsFreedWithItsLastMember, Pack)
{
    PackTestLeaf leaf;
    const std::int64_t before = packTestLive();
    leaf.setWide(2.5);
    leaf.setMark(true);
    PackParsing::seal(leaf, nullptr);
    CHECK(leaf.handle().isPacked());
    leaf.setWide(std::nullopt);
    const bool keptTheFlag = leaf.mark() && leaf.handle().isOpen();
    leaf.setMark(false);
    PackParsing::seal(leaf, nullptr);
    CHECK(keptTheFlag);
    CHECK(leaf.handle().isEmpty());
    CHECK(packTestLive() == before);
}

// A class with 40 flags has a mask of 8 bytes, and an inline block that only has
// the mask.
extern const PackLayout kPackTestFlagsLayout;

class PackTestFlagsOnly final : public Packed<kPackTestFlagsLayout>
{
  public:
    using Packed::handle;
    using Packed::Packed;
};

constexpr auto kPackTestFlagsFields = packFields(kPackTestFlags<40>.all);
const PackLayout kPackTestFlagsLayout = packLayout(kPackTestFlagsFields);

TEST(FlagsFillAnInlineMask, Pack)
{
    CHECK(kPackTestFlagsLayout.maskBytes == 8);
    constexpr PackMask chosen = packBit(1) | packBit(8) | packBit(17) | packBit(33) | packBit(40);
    PackTestFlagsOnly element;
    packSetFlags(element.handle(), kPackTestFlagsLayout, chosen, chosen);
    PackParsing::seal(element, nullptr);
    CHECK(element.handle().isInline());
    CHECK(packMask(element.handle(), kPackTestFlagsLayout) == chosen);
    const PackTestFlagsOnly copy{kPackPackedCopy, element};
    CHECK(copy.handle().isInline());
    CHECK(copy == element);

    packSetFlag(element.handle(), kPackTestFlagsLayout, 40, false);
    CHECK(element != copy);
    CHECK(packMask(element.handle(), kPackTestFlagsLayout) == (chosen & ~packBit(40)));
    packSetFlags(element.handle(), kPackTestFlagsLayout, chosen, 0);
    PackParsing::seal(element, nullptr);
    CHECK(element.handle().isEmpty());
}

// --- An open element --------------------------------------------------------

// A reference to a member of an open element stays valid while other members are
// set, as it would with ordinary data members.
TEST(ReferencesStayValidWhileOtherMembersChange, Pack)
{
    for (const bool withContext : {false, true})
    {
        PackContext context;
        PackTestElement element = withContext ? PackTestElement{context} : PackTestElement{};
        element.setText(PackTestCounted{1});
        element.setWeight(std::int16_t{9});
        element.setChild(packTestWideLeaf(0.5));
        element.addText(PackTestCounted{2});
        element.addText(PackTestCounted{3});

        const PackTestCounted &text = *element.text();
        const OptRef<std::int16_t> weight = element.weight();
        const OptRef<PackTestLeaf> child = element.child();
        const std::span<const PackTestCounted> texts = element.texts();

        element.setCount(4);
        element.setNeeded(packTestLeaf('n'));
        element.setChord(true);
        element.setOwner(PackTestOwner{5});
        element.setKind(3);
        element.setMargin(Decimal{1.5});
        for (int i = 0; i < 100; ++i)
        {
            element.addLeaf(packTestWideLeaf(i));
        }
        element.setLeaves({packTestLeaf('x'), packTestLeaf('y')});
        element.setOwner(std::nullopt);

        CHECK(&text == &*element.text());
        CHECK(text.value() == 1);
        CHECK(&*weight == &*element.weight());
        CHECK(*weight == 9);
        CHECK(&*child == &*element.child());
        CHECK(child->wide() == 0.5);
        CHECK(texts.data() == element.texts().data());
        CHECK(texts[1].value() == 3);
        CHECK(element.leaves()[1].letter() == 'y');
        CHECK(PackTestCounted::misplaced == 0);
    }
}

// The same for values of every alignment and lists of odd sizes.
TEST(ReferencesToValuesOfEveryAlignmentStayValid, Pack)
{
    constexpr const PackLayout &layout = kPackTestMixedLayoutValue;
    PackTestMixed element;
    PackHandle &handle = element.handle();
    packSet<PackTestCounted>(handle, layout, PackTestMixed::countedBit, PackTestCounted{7});
    packSet<PackTestThree>(handle, layout, PackTestMixed::threeBit, PackTestThree{{1, 2, 3}});
    packSet<PackTestTwentyFour>(handle, layout, PackTestMixed::twentyFourBit, PackTestTwentyFour{{4, 5, 6}});
    packAdd<std::uint16_t>(handle, layout, PackTestMixed::halvesBit, std::uint16_t{8});
    const PackTestCounted &counted = *packOptional<PackTestCounted>(handle, layout, PackTestMixed::countedBit);
    const PackTestThree &three = *packOptional<PackTestThree>(handle, layout, PackTestMixed::threeBit);
    const PackTestTwentyFour &twentyFour =
        *packOptional<PackTestTwentyFour>(handle, layout, PackTestMixed::twentyFourBit);
    const std::uint16_t &half = packSpan<std::uint16_t>(handle, layout, PackTestMixed::halvesBit)[0];

    packSet<PackTestTwelve>(handle, layout, PackTestMixed::twelveBit, PackTestTwelve{{9, 9, 9}});
    packSet<std::uint8_t>(handle, layout, PackTestMixed::byteBit, std::uint8_t{1});
    packSet<PackTestSix>(handle, layout, PackTestMixed::sixBit, PackTestSix{{2, 2, 2}});
    packSetFlag(handle, layout, PackTestMixed::flagBit, true);
    packSet<double>(handle, layout, PackTestMixed::realBit, 2.5);
    packSet<PackTestOwner>(handle, layout, PackTestMixed::ownerBit, PackTestOwner{3});
    packSet<std::uint16_t>(handle, layout, PackTestMixed::halfBit, std::uint16_t{4});
    for (std::uint8_t i = 0; i < 50; ++i)
    {
        packAdd<PackTestThree>(handle, layout, PackTestMixed::threesBit, PackTestThree{{i, i, i}});
        packAdd<PackTestCounted>(handle, layout, PackTestMixed::countedsBit, PackTestCounted{i});
    }
    packErase(handle, layout, PackTestMixed::twelveBit);
    packErase(handle, layout, PackTestMixed::threesBit);

    CHECK(&counted == &*packOptional<PackTestCounted>(handle, layout, PackTestMixed::countedBit));
    CHECK(counted.value() == 7);
    CHECK(three == PackTestThree{{1, 2, 3}});
    CHECK(twentyFour == PackTestTwentyFour{{4, 5, 6}});
    CHECK(half == 8);
    CHECK(&half == packSpan<std::uint16_t>(handle, layout, PackTestMixed::halvesBit).data());
    CHECK(PackTestCounted::misplaced == 0);
}

TEST(SettingValuesOfAnOpenElementDoesNotAllocate, Pack)
{
    PackTestElement element;
    element.setText(PackTestCounted{1});
    const std::byte *const block = element.handle().pointer();

    PackTestLeaf needed = packTestSealed(packTestLeaf('a'));
    PackTestCounted text{2};
    const std::int64_t allocations = packTestAllocations([&element, &needed, &text] {
        element.setNeeded(std::move(needed));
        element.setChord(true);
        element.setWeight(std::int16_t{9});
        element.setCount(3);
        element.setText(std::move(text));
        element.setText(std::nullopt);
    });
    CHECK(allocations == 0);
    CHECK(element.handle().pointer() == block);

    // A list has memory of its own, and the block stays where it is.
    element.addLeaf(packTestLeaf('b'));
    element.addLeaf(packTestLeaf('c'));
    CHECK(element.handle().pointer() == block);
    CHECK(element.needed().letter() == 'a');
    CHECK(element.leaves().size() == 2);
    CHECK(element.leaves()[1].letter() == 'c');
}

TEST(ListGrowsInFewSteps, Pack)
{
    PackTestBytes bytes;
    std::int64_t allocations = 0;
    bool good = true;
    for (unsigned i = 0; i < 1000; ++i)
    {
        allocations += packTestAllocations([&bytes, i] { bytes.add(static_cast<std::uint8_t>(i)); });
        good = good && bytes.items().size() == i + 1 && bytes.items().front() == 0 &&
               bytes.items().back() == static_cast<std::uint8_t>(i);
    }
    CHECK(good);
    // The open block, and memory for the items that doubles each time.
    CHECK(allocations <= 10);

    PackParsing::seal(bytes, nullptr);
    CHECK(bytes.handle().isPacked());
    good = bytes.items().size() == 1000;
    for (unsigned i = 0; good && i < 1000; ++i)
    {
        good = bytes.items()[i] == static_cast<std::uint8_t>(i);
    }
    CHECK(good);
    bytes.add(7);
    CHECK(bytes.items().size() == 1001);
    CHECK(bytes.items()[999] == static_cast<std::uint8_t>(999));
    CHECK(bytes.items()[1000] == 7);
}

TEST(ChildIsPackedWhenItGetsAParent, Pack)
{
    PackTestLeaf leaf = packTestLeaf('a');
    CHECK(leaf.handle().isOpen());

    PackTestElement element;
    element.setChild(std::move(leaf));
    CHECK(element.child()->handle().isInline());
    CHECK(element.child()->letter() == 'a');
    element.setNeeded(packTestWideLeaf(1.5));
    CHECK(element.needed().handle().isPacked());
    CHECK(!packTestIsInArena(element.needed(), kPackTestLeafLayoutValue));
    CHECK(element.needed().wide() == 1.5);

    for (const bool add : {true, false})
    {
        PackTestLeaf item = packTestLeaf('b');
        item.setWide(2.5);
        item.setWide(std::nullopt);
        if (add)
        {
            element.addLeaf(std::move(item));
        }
        else
        {
            std::vector<PackTestLeaf> items;
            items.push_back(std::move(item));
            element.setLeaves(std::move(items));
        }
        CHECK(element.leaves().size() == 1);
        CHECK(element.leaves()[0].handle().isInline());
        CHECK(element.leaves()[0].letter() == 'b');
    }
    CHECK(packTestMembersAreFinished(element));
}

// --- Packed blocks ----------------------------------------------------------

// The content of a PackTestMixed, in ordinary members.
struct PackTestMixedShadow
{
    std::optional<PackTestTwelve> twelve;
    std::optional<std::uint8_t> byte;
    std::optional<int> counted;
    std::optional<PackTestThree> three;
    std::optional<PackTestSix> six;
    bool flag = false;
    std::optional<double> real;
    std::optional<int> owner;
    std::optional<std::uint16_t> half;
    std::optional<PackTestTwentyFour> twentyFour;
    std::vector<PackTestThree> threes;
    std::vector<int> counteds;
    std::vector<std::uint16_t> halves;
};

// Bit b - 1 of `values` says whether the member with bit b is present. `lists`
// chooses the lengths of the lists.
PackTestMixedShadow packTestMixedShadow(unsigned values, unsigned lists)
{
    const auto has = [values](unsigned bit) { return ((values >> (bit - 1)) & 1u) != 0; };
    const auto n = static_cast<std::uint8_t>(values * 7 + 1);
    PackTestMixedShadow shadow;
    if (has(PackTestMixed::twelveBit))
    {
        shadow.twelve = PackTestTwelve{{n, 70000u + n, 3}};
    }
    if (has(PackTestMixed::byteBit))
    {
        shadow.byte = n;
    }
    if (has(PackTestMixed::countedBit))
    {
        shadow.counted = 1000 + n;
    }
    if (has(PackTestMixed::threeBit))
    {
        shadow.three = PackTestThree{{n, 2, static_cast<std::uint8_t>(n + 1)}};
    }
    if (has(PackTestMixed::sixBit))
    {
        shadow.six = PackTestSix{{n, 600, 7}};
    }
    shadow.flag = has(PackTestMixed::flagBit);
    if (has(PackTestMixed::realBit))
    {
        shadow.real = n + 0.25;
    }
    if (has(PackTestMixed::ownerBit))
    {
        shadow.owner = 2000 + n;
    }
    if (has(PackTestMixed::halfBit))
    {
        shadow.half = static_cast<std::uint16_t>(40000 + n);
    }
    if (has(PackTestMixed::twentyFourBit))
    {
        shadow.twentyFour = PackTestTwentyFour{{n, 1ull << 40, 9}};
    }
    for (unsigned i = 0; i < lists % 3; ++i)
    {
        shadow.threes.push_back(PackTestThree{{static_cast<std::uint8_t>(i), n, 5}});
    }
    for (unsigned i = 0; i < lists / 3 % 3; ++i)
    {
        shadow.counteds.push_back(static_cast<int>(3000 + i));
    }
    for (unsigned i = 0; i < lists / 9 % 3; ++i)
    {
        shadow.halves.push_back(static_cast<std::uint16_t>(i + n));
    }
    return shadow;
}

// Sets the members from the last bit to the first.
void packTestFill(PackTestMixed &element, const PackTestMixedShadow &shadow)
{
    constexpr const PackLayout &layout = kPackTestMixedLayoutValue;
    PackHandle &handle = element.handle();
    for (const std::uint16_t half : shadow.halves)
    {
        packAdd<std::uint16_t>(handle, layout, PackTestMixed::halvesBit, std::uint16_t{half});
    }
    for (const int counted : shadow.counteds)
    {
        packAdd<PackTestCounted>(handle, layout, PackTestMixed::countedsBit, PackTestCounted{counted});
    }
    for (const PackTestThree &three : shadow.threes)
    {
        packAdd<PackTestThree>(handle, layout, PackTestMixed::threesBit, PackTestThree{three});
    }
    if (shadow.twentyFour)
    {
        packSet<PackTestTwentyFour>(handle, layout, PackTestMixed::twentyFourBit,
                                    PackTestTwentyFour{*shadow.twentyFour});
    }
    if (shadow.half)
    {
        packSet<std::uint16_t>(handle, layout, PackTestMixed::halfBit, std::uint16_t{*shadow.half});
    }
    if (shadow.owner)
    {
        packSet<PackTestOwner>(handle, layout, PackTestMixed::ownerBit, PackTestOwner{*shadow.owner});
    }
    if (shadow.real)
    {
        packSet<double>(handle, layout, PackTestMixed::realBit, double{*shadow.real});
    }
    packSetFlag(handle, layout, PackTestMixed::flagBit, shadow.flag);
    if (shadow.six)
    {
        packSet<PackTestSix>(handle, layout, PackTestMixed::sixBit, PackTestSix{*shadow.six});
    }
    if (shadow.three)
    {
        packSet<PackTestThree>(handle, layout, PackTestMixed::threeBit, PackTestThree{*shadow.three});
    }
    if (shadow.counted)
    {
        packSet<PackTestCounted>(handle, layout, PackTestMixed::countedBit, PackTestCounted{*shadow.counted});
    }
    if (shadow.byte)
    {
        packSet<std::uint8_t>(handle, layout, PackTestMixed::byteBit, std::uint8_t{*shadow.byte});
    }
    if (shadow.twelve)
    {
        packSet<PackTestTwelve>(handle, layout, PackTestMixed::twelveBit, PackTestTwelve{*shadow.twelve});
    }
}

bool packTestMatches(const PackTestMixed &element, const PackTestMixedShadow &shadow)
{
    constexpr const PackLayout &layout = kPackTestMixedLayoutValue;
    const PackHandle &handle = element.handle();
    const OptRef<PackTestCounted> counted = packOptional<PackTestCounted>(handle, layout, PackTestMixed::countedBit);
    const OptRef<PackTestOwner> owner = packOptional<PackTestOwner>(handle, layout, PackTestMixed::ownerBit);
    bool good = packOptional<PackTestTwelve>(handle, layout, PackTestMixed::twelveBit) == shadow.twelve &&
                packOptional<std::uint8_t>(handle, layout, PackTestMixed::byteBit) == shadow.byte &&
                counted.has_value() == shadow.counted.has_value() &&
                (!counted || counted->value() == *shadow.counted) &&
                packOptional<PackTestThree>(handle, layout, PackTestMixed::threeBit) == shadow.three &&
                packOptional<PackTestSix>(handle, layout, PackTestMixed::sixBit) == shadow.six &&
                packHas(handle, layout, PackTestMixed::flagBit) == shadow.flag &&
                packOptional<double>(handle, layout, PackTestMixed::realBit) == shadow.real &&
                owner.has_value() == shadow.owner.has_value() && (!owner || owner->value() == *shadow.owner) &&
                packOptional<std::uint16_t>(handle, layout, PackTestMixed::halfBit) == shadow.half &&
                packOptional<PackTestTwentyFour>(handle, layout, PackTestMixed::twentyFourBit) == shadow.twentyFour &&
                std::ranges::equal(packSpan<PackTestThree>(handle, layout, PackTestMixed::threesBit), shadow.threes) &&
                std::ranges::equal(packSpan<std::uint16_t>(handle, layout, PackTestMixed::halvesBit), shadow.halves);
    const std::span<const PackTestCounted> counteds =
        packSpan<PackTestCounted>(handle, layout, PackTestMixed::countedsBit);
    good = good && counteds.size() == shadow.counteds.size();
    for (std::size_t i = 0; good && i < counteds.size(); ++i)
    {
        good = counteds[i].value() == shadow.counteds[i];
    }
    return good;
}

// True when the value `bit` of a packed block is at the place that `places` says.
template <typename T>
bool packTestIsAt(const PackHandle &handle, const PackBlock &block, unsigned bit, const PackTestPlaces &places)
{
    const T *const value = packFind<T>(handle, kPackTestMixedLayoutValue, bit);
    return value == nullptr || reinterpret_cast<const std::byte *>(value) == block.at + places.offset[bit];
}

// True when every member of a packed element is where the top of Pack.h says, and
// the block is inline exactly when it fits in the handle.
bool packTestHasTheDescribedLayout(const PackTestMixed &element)
{
    constexpr const PackLayout &layout = kPackTestMixedLayoutValue;
    const PackHandle &handle = element.handle();
    const PackBlock block = packBlock(handle, layout);
    if (block.isOpen)
    {
        return false;
    }
    if (block.at == nullptr)
    {
        return handle.isEmpty();
    }
    std::uint32_t counts[64] = {};
    for (const unsigned list : {PackTestMixed::threesBit, PackTestMixed::countedsBit, PackTestMixed::halvesBit})
    {
        counts[list] = packItems(handle, layout, list).count;
    }
    const PackTestPlaces places = packTestReferencePlaces(layout, block.mask, counts);
    constexpr PackMask notTrivial = packBit(PackTestMixed::countedBit) | packBit(PackTestMixed::ownerBit) |
                                    packBit(PackTestMixed::threesBit) | packBit(PackTestMixed::countedsBit) |
                                    packBit(PackTestMixed::halvesBit);
    const bool fits = places.size <= kPackHandleBytes && (block.mask & notTrivial) == 0;
    bool good = handle.isInline() == fits && handle.isPacked() == !fits;
    good = good && packTestIsAt<PackTestTwelve>(handle, block, PackTestMixed::twelveBit, places) &&
           packTestIsAt<std::uint8_t>(handle, block, PackTestMixed::byteBit, places) &&
           packTestIsAt<PackTestCounted>(handle, block, PackTestMixed::countedBit, places) &&
           packTestIsAt<PackTestThree>(handle, block, PackTestMixed::threeBit, places) &&
           packTestIsAt<PackTestSix>(handle, block, PackTestMixed::sixBit, places) &&
           packTestIsAt<double>(handle, block, PackTestMixed::realBit, places) &&
           packTestIsAt<PackTestOwner>(handle, block, PackTestMixed::ownerBit, places) &&
           packTestIsAt<std::uint16_t>(handle, block, PackTestMixed::halfBit, places) &&
           packTestIsAt<PackTestTwentyFour>(handle, block, PackTestMixed::twentyFourBit, places);
    for (const unsigned list : {PackTestMixed::threesBit, PackTestMixed::countedsBit, PackTestMixed::halvesBit})
    {
        const PackItems items = packItems(handle, layout, list);
        good = good && (items.count == 0 || items.first == block.at + places.offset[list]);
    }
    return good;
}

// Every combination of the values, with lists of several lengths: open, packed
// into the allocator and into an arena, copied, and opened again.
TEST(EveryCombinationSurvivesPackingAndOpening, Pack)
{
    constexpr const PackLayout &layout = kPackTestMixedLayoutValue;
    std::string failure;
    const std::int64_t alive = PackTestCounted::alive;
    const std::int64_t live = packTestLive();
    {
        PackContext context;
        for (unsigned values = 0; values < (1u << PackTestMixed::lastValueBit) && failure.empty(); ++values)
        {
            const PackTestMixedShadow shadow = packTestMixedShadow(values, values % 27);
            PackTestMixed open;
            packTestFill(open, shadow);
            bool good = packTestMatches(open, shadow) && (open.handle().isOpen() || open.handle().isEmpty());

            PackTestMixed packed = open;
            good = good && packed.handle().isOpen() == open.handle().isOpen();
            PackParsing::seal(packed, nullptr);
            good = good && packTestMatches(packed, shadow) && packTestHasTheDescribedLayout(packed);
            good = good && packed == open && open == packed;

            const PackTestMixed packedCopy{kPackPackedCopy, open};
            good = good && packTestMatches(packedCopy, shadow) && packTestHasTheDescribedLayout(packedCopy);
            good = good && packedCopy == packed;

            PackTestMixed inArena = open;
            PackParsing::seal(inArena, context.arena());
            good = good && packTestMatches(inArena, shadow) && packTestHasTheDescribedLayout(inArena);
            good = good && inArena == packed && open == inArena;
            good = good && (inArena.handle().isPacked() == packTestIsInArena(inArena, layout));

            // The copy of a packed element is open, and does not use the arena.
            const PackTestMixed openCopy = inArena;
            good = good && (openCopy.handle().isOpen() || openCopy.handle().isEmpty());
            good = good && (openCopy.handle().isEmpty() || packArenaOf(openCopy.handle()) == nullptr);
            good = good && packTestMatches(openCopy, shadow) && openCopy == packed;

            // A setter opens the packed element, and the members move to the open
            // block.
            packSetFlag(packed.handle(), layout, PackTestMixed::flagBit, !shadow.flag);
            packSetFlag(packed.handle(), layout, PackTestMixed::flagBit, shadow.flag);
            good = good && packed.handle().isOpen() && packTestMatches(packed, shadow) && packed == open;
            packSetFlag(inArena.handle(), layout, PackTestMixed::flagBit, !shadow.flag);
            good = good && inArena.handle().isOpen() && inArena != open;

            if (!good || PackTestCounted::misplaced != 0)
            {
                failure = "values " + std::to_string(values);
            }
        }
    }
    CHECK(failure == "");
    CHECK(PackTestCounted::alive == alive);
    CHECK(packTestLive() == live);
}

// --- Members ----------------------------------------------------------------

TEST(RequiredMemberWithItsDefaultIsNotStored, Pack)
{
    PackTestElement element;
    CHECK(element.count() == 0);
    CHECK(element.needed() == PackTestLeaf{});
    // Nothing is stored, so the element does not even have to be opened.
    element.setCount(0);
    element.setNeeded(PackTestLeaf{});
    CHECK(element.handle().isEmpty());

    element.setCount(7);
    CHECK(element.count() == 7);
    element.setNeeded(packTestLeaf('a'));
    CHECK(element.needed().letter() == 'a');
    element.setCount(0);
    element.setNeeded(PackTestLeaf{});
    CHECK(element.count() == 0);
    CHECK(packMask(element.handle(), kPackTestElementLayoutValue) == 0);
    CHECK(element == PackTestElement{});

    // A child that is open and has nothing is the default too.
    PackTestLeaf emptied = packTestLeaf('b');
    emptied.setLetter(std::nullopt);
    element.setNeeded(std::move(emptied));
    CHECK(packMask(element.handle(), kPackTestElementLayoutValue) == 0);
}

// A Decimal compares by its number, but it also remembers how it was written, and
// has to be written that way again.
TEST(RequiredDecimalKeepsTheSpellingOfZero, Pack)
{
    for (const std::string_view zero : {"0.00", "-0.00", "-0", "0"})
    {
        PackTestElement element;
        element.setMargin(Decimal::parse(zero));
        CHECK(element.margin().toString() == zero);

        // It is equal to the default, also in a child that has nothing else. The
        // child must not be left out, or the spelling is lost with it.
        PackTestLeaf child;
        child.setMargin(Decimal::parse(zero));
        element.setNeeded(std::move(child));
        CHECK(element.needed().margin().toString() == zero);

        const PackTestElement copy = element;
        CHECK(copy.margin().toString() == zero);
        CHECK(copy.needed().margin().toString() == zero);
        const PackTestElement packed{kPackPackedCopy, element};
        CHECK(packed.margin().toString() == zero);
        CHECK(packed.needed().margin().toString() == zero);
    }
    CHECK(PackTestElement{}.margin().toString() == "0");
}

TEST(AbsentRequiredMemberIsEqualToItsDefault, Pack)
{
    PackTestElement zeros;
    zeros.setMargin(Decimal::parse("0.00"));
    PackTestLeaf child;
    child.setMargin(Decimal::parse("-0.00"));
    zeros.setNeeded(std::move(child));
    const PackMask required = packBit(PackTestElement::marginBit) | packBit(PackTestElement::neededBit);
    CHECK(packMask(zeros.handle(), kPackTestElementLayoutValue) == required);

    // One of the two can be empty, or both can have members that the other one
    // does not have.
    CHECK(zeros == PackTestElement{});
    CHECK(PackTestElement{} == zeros);
    PackTestElement onlyMargin;
    onlyMargin.setMargin(Decimal::parse("0.0"));
    PackTestElement onlyNeeded;
    onlyNeeded.setNeeded(zeros.needed());
    CHECK(onlyMargin == onlyNeeded);
    CHECK(packTestSealed(onlyMargin) == onlyNeeded);
    CHECK(onlyMargin == packTestSealed(onlyNeeded));

    // The members after the one that is absent have other places.
    PackTestElement plain;
    for (PackTestElement *const element : {&zeros, &plain})
    {
        element->setCount(3);
        element->setWeight(std::int16_t{4});
        element->addLeaf(packTestLeaf('a'));
        element->addText(PackTestCounted{5});
    }
    CHECK(zeros == plain);
    CHECK(plain == zeros);
    CHECK(packTestSealed(zeros) == plain);
    CHECK(zeros == packTestSealed(plain));
    plain.setTexts({PackTestCounted{6}});
    CHECK(zeros != plain);
    CHECK(plain != zeros);
    CHECK(packTestSealed(zeros) != packTestSealed(plain));

    // Not the default.
    PackTestElement other;
    other.setMargin(Decimal::parse("0.01"));
    CHECK(other != PackTestElement{});
    CHECK(PackTestElement{} != other);

    // An optional member is different: a zero is not the same as nothing.
    PackTestLeaf zero;
    zero.setNumber(0);
    CHECK(zero != PackTestLeaf{});
    PackTestElement emptyChild;
    emptyChild.setChild(PackTestLeaf{});
    CHECK(emptyChild != PackTestElement{});
}

// A class that adds something to an element. Comparing only the handle would miss
// it.
class PackTestLeafAndMore final : public PackTestLeaf
{
  public:
    bool operator==(const PackTestLeafAndMore &) const = default;

    int more = 0;
};

TEST(WhatCountsAsTheDefault, Pack)
{
    CHECK(packIsDefault(0));
    CHECK(!packIsDefault(1));
    CHECK(packIsDefault(PackTestLeaf{}));
    CHECK(!packIsDefault(packTestSealed(packTestLeaf('a'))));
    // A leaf that has lost its content is empty again once it is packed.
    PackTestLeaf leaf = packTestLeaf('a');
    leaf.setLetter(std::nullopt);
    PackParsing::seal(leaf, nullptr);
    CHECK(packIsDefault(leaf));

    static_assert(kPackBytesShowDefault<PackTestElement>);
    static_assert(!kPackBytesShowDefault<Decimal>);
    static_assert(!kPackBytesShowDefault<double>);
    static_assert(!kPackBytesShowDefault<PackTestLeafAndMore>);
    PackTestLeafAndMore more;
    more.more = 1;
    CHECK(!packIsDefault(more));
}

// An element with a list that has at least one item, in front of another list.
extern const PackLayout kPackTestAtLeastOneLayout;

class PackTestAtLeastOne final : public Packed<kPackTestAtLeastOneLayout>
{
  public:
    using Packed::handle;
    using Packed::Packed;

    std::span<const Decimal> needed() const noexcept;
    void addNeeded(Decimal value);
    void setNeeded(OneOrMore<Decimal> value);
    std::span<const PackTestCounted> texts() const noexcept;
    void addText(PackTestCounted value);
};

constexpr auto kPackTestAtLeastOneFields = packFields({packRequiredList<Decimal>(), packList<PackTestCounted>()});
constexpr PackLayout kPackTestAtLeastOneLayoutValue = packLayout(kPackTestAtLeastOneFields);
const PackLayout kPackTestAtLeastOneLayout = kPackTestAtLeastOneLayoutValue;
static_assert(kPackTestAtLeastOneLayoutValue.requiredBits == packBit(1));

std::span<const Decimal> PackTestAtLeastOne::needed() const noexcept
{
    return packRequiredSpan<Decimal>(handle(), kPackTestAtLeastOneLayoutValue, 1);
}

void PackTestAtLeastOne::addNeeded(Decimal value)
{
    packAdd<Decimal>(handle(), kPackTestAtLeastOneLayoutValue, 1, std::move(value));
}

void PackTestAtLeastOne::setNeeded(OneOrMore<Decimal> value)
{
    packSetRequiredList(handle(), kPackTestAtLeastOneLayoutValue, 1, std::move(value));
}

std::span<const PackTestCounted> PackTestAtLeastOne::texts() const noexcept
{
    return packSpan<PackTestCounted>(handle(), kPackTestAtLeastOneLayoutValue, 2);
}

void PackTestAtLeastOne::addText(PackTestCounted value)
{
    packAdd<PackTestCounted>(handle(), kPackTestAtLeastOneLayoutValue, 2, std::move(value));
}

TEST(RequiredListIsNeverEmpty, Pack)
{
    PackTestAtLeastOne element;
    CHECK(element.needed().size() == 1);
    CHECK(element.needed()[0] == Decimal{});
    CHECK(element.handle().isEmpty());

    // The first item that is added takes the place of the default one.
    element.addNeeded(Decimal{5.0});
    CHECK(element.needed().size() == 1);
    CHECK(element.needed()[0] == Decimal{5.0});
    element.addNeeded(Decimal{6.0});
    CHECK(element.needed().size() == 2);

    // A OneOrMore with only its placeholder takes the list back to the start.
    element.setNeeded(OneOrMore<Decimal>{});
    CHECK(element.needed().size() == 1);
    CHECK(element.needed()[0] == Decimal{});
    CHECK(packMask(element.handle(), kPackTestAtLeastOneLayoutValue) == 0);
    PackParsing::seal(element, nullptr);
    CHECK(element.handle().isEmpty());
    element.addNeeded(Decimal{7.0});
    CHECK(element.needed().size() == 1);

    // An item that has the default value is an item like any other.
    element.setNeeded(OneOrMore<Decimal>{Decimal::parse("0.00")});
    CHECK(element.needed()[0].toString() == "0.00");
    element.addNeeded(Decimal{7.0});
    CHECK(element.needed().size() == 2);
    PackParsing::seal(element, nullptr);
    CHECK(element.needed()[0].toString() == "0.00");
    CHECK(element.needed()[1] == Decimal{7.0});
}

TEST(AbsentRequiredListIsEqualToOneDefaultItem, Pack)
{
    const PackTestAtLeastOne absent;
    PackTestAtLeastOne one;
    one.addNeeded(Decimal{});
    CHECK(absent == one);
    CHECK(one == absent);
    CHECK(absent == packTestSealed(one));

    PackTestAtLeastOne two = one;
    two.addNeeded(Decimal{});
    CHECK(absent != two);
    CHECK(two != absent);
    CHECK(one != two);
    CHECK(packTestSealed(one) != packTestSealed(two));

    PackTestAtLeastOne other;
    other.addNeeded(Decimal{5.0});
    CHECK(absent != other);
    CHECK(other != absent);

    // The same with another list in the block.
    PackTestAtLeastOne absentAndText;
    absentAndText.addText(PackTestCounted{1});
    CHECK(absentAndText != one);
    one.addText(PackTestCounted{1});
    CHECK(absentAndText == one);
    CHECK(one == absentAndText);
    CHECK(packTestSealed(absentAndText) == packTestSealed(one));
}

// A OneOrMore shows what the list has to do.
TEST(RandomChangesToARequiredListMatchAOneOrMore, Pack)
{
    std::mt19937 random{7};
    PackTestAtLeastOne elements[2];
    OneOrMore<Decimal> shadows[2];
    for (int step = 0; step < 2000; ++step)
    {
        const std::size_t which = random() % 2;
        PackTestAtLeastOne &element = elements[which];
        OneOrMore<Decimal> &shadow = shadows[which];
        const Decimal value{static_cast<double>(random() % 2)};
        switch (random() % 6)
        {
        case 0:
            element.setNeeded(OneOrMore<Decimal>{});
            shadow = OneOrMore<Decimal>{};
            break;
        case 1:
            element.setNeeded(OneOrMore<Decimal>{value});
            shadow = OneOrMore<Decimal>{value};
            break;
        case 2:
            element = elements[1 - which];
            shadow = shadows[1 - which];
            break;
        case 3:
            PackParsing::seal(element, nullptr);
            break;
        default:
            element.addNeeded(value);
            shadow.add(value);
            break;
        }
        CHECK(std::ranges::equal(element.needed(), shadow.items()));
        CHECK((elements[0] == elements[1]) == (shadows[0] == shadows[1]));
    }
}

// One setter can change several flags, here the two that hold a number.
TEST(SeveralFlagsAtOnce, Pack)
{
    PackTestElement element;
    for (const unsigned kind : {3u, 1u, 2u, 0u})
    {
        element.setKind(kind);
        CHECK(element.kind() == kind);
    }
    CHECK(packMask(element.handle(), kPackTestElementLayoutValue) == 0);

    // The kind does not disturb the flag next to it or the other members.
    element.setText(PackTestCounted{4});
    element.setChord(true);
    const std::byte *const block = element.handle().pointer();
    for (const unsigned kind : {1u, 2u, 3u, 0u})
    {
        element.setKind(kind);
        CHECK(element.kind() == kind);
        CHECK(element.chord());
        CHECK(element.text()->value() == 4);
    }
    CHECK(element.handle().pointer() == block);

    // Setting the flags that a packed element has already does not open it.
    element.setKind(2);
    PackParsing::seal(element, nullptr);
    const std::int64_t allocations = packTestAllocations([&element] {
        element.setKind(2);
        element.setChord(true);
    });
    CHECK(allocations == 0);
    CHECK(element.handle().isPacked());
    element.setKind(1);
    CHECK(element.handle().isOpen());
    CHECK(element.kind() == 1);
    CHECK(element.chord());
}

// The first list changes its length, and the second one has to keep its items.
TEST(ReplaceAListBeforeAnotherList, Pack)
{
    PackTestElement element;
    element.setCount(3);
    element.addText(PackTestCounted{10});
    element.addText(PackTestCounted{11});
    for (const std::size_t count : {1u, 5u, 2u, 2u, 40u, 1u, 0u, 3u})
    {
        element.setLeaves(std::vector<PackTestLeaf>(count, packTestSealed(packTestLeaf('x'))));
        bool good = element.count() == 3 && element.leaves().size() == count;
        for (const PackTestLeaf &leaf : element.leaves())
        {
            good = good && leaf.letter() == 'x';
        }
        good =
            good && element.texts().size() == 2 && element.texts()[0].value() == 10 && element.texts()[1].value() == 11;
        CHECK(good);
        // Every other time, the element is packed in between.
        if (count % 2 == 0)
        {
            PackParsing::seal(element, nullptr);
        }
    }
    element.addLeaf(packTestLeaf('y'));
    CHECK(element.leaves().size() == 4);
    CHECK(element.leaves()[3].letter() == 'y');
    CHECK(element.texts()[1].value() == 11);
    CHECK(PackTestCounted::misplaced == 0);
}

TEST(EraseSeveralMembers, Pack)
{
    const std::int64_t alive = PackTestCounted::alive;
    const std::int64_t live = packTestLive();
    {
        PackTestElement element;
        element.setText(PackTestCounted{1});
        element.setOwner(PackTestOwner{2});
        element.setWeight(std::int16_t{3});
        element.setChord(true);
        element.addLeaf(packTestLeaf('a'));
        element.addText(PackTestCounted{4});
        for (const unsigned bit : {PackTestElement::textBit, PackTestElement::chordBit, PackTestElement::leavesBit,
                                   PackTestElement::childBit})
        {
            packErase(element.handle(), kPackTestElementLayoutValue, bit);
        }
        CHECK(!element.text());
        CHECK(!element.chord());
        CHECK(element.leaves().empty());
        CHECK(element.owner()->value() == 2);
        CHECK(element.weight() == std::int16_t{3});
        CHECK(element.texts().size() == 1);
        CHECK(element.texts()[0].value() == 4);

        // Erasing from a packed element opens it.
        PackParsing::seal(element, nullptr);
        packErase(element.handle(), kPackTestElementLayoutValue, PackTestElement::ownerBit);
        CHECK(element.handle().isOpen());
        CHECK(!element.owner());
        CHECK(element.texts()[0].value() == 4);

        for (unsigned bit = 1; bit <= kPackTestElementLayoutValue.fieldCount; ++bit)
        {
            packErase(element.handle(), kPackTestElementLayoutValue, bit);
        }
        CHECK(packMask(element.handle(), kPackTestElementLayoutValue) == 0);
        PackParsing::seal(element, nullptr);
        CHECK(element.handle().isEmpty());
    }
    CHECK(PackTestCounted::alive == alive);
    CHECK(packTestLive() == live);
}

// The widest class that a mask allows: 62 values and a list. The list has bit 63,
// where a shift that is one too far would be undefined.
consteval PackTestFields<63> packTestWideFields()
{
    PackTestFields<63> fields{};
    for (PackField &field : fields.all)
    {
        field = packRequiredValue<std::uint8_t>();
    }
    fields.all[62] = packList<std::uint8_t>();
    return fields;
}

extern const PackLayout kPackTestWideLayout;

class PackTestWide final : public Packed<kPackTestWideLayout>
{
  public:
    using Packed::handle;
    using Packed::Packed;
};

constexpr PackTestFields<63> kPackTestWideMembers = packTestWideFields();
constexpr auto kPackTestWideFields = packFields(kPackTestWideMembers.all);
constexpr PackLayout kPackTestWideLayoutValue = packLayout(kPackTestWideFields);
const PackLayout kPackTestWideLayout = kPackTestWideLayoutValue;

TEST(ClassWith63Members, Pack)
{
    constexpr const PackLayout &layout = kPackTestWideLayoutValue;
    constexpr unsigned values = 62;
    constexpr unsigned list = 63;

    PackTestWide element;
    packAdd<std::uint8_t>(element.handle(), layout, list, std::uint8_t{200});
    for (unsigned i = 0; i < values; ++i)
    {
        // 7 does not divide 62, so this goes through all the bits, out of order.
        const unsigned bit = 1 + i * 7 % values;
        packSet<std::uint8_t>(element.handle(), layout, bit, static_cast<std::uint8_t>(bit));
    }
    packAdd<std::uint8_t>(element.handle(), layout, list, std::uint8_t{201});

    for (const bool sealed : {false, true})
    {
        if (sealed)
        {
            PackParsing::seal(element, nullptr);
        }
        bool good = true;
        for (unsigned bit = 1; bit <= values; ++bit)
        {
            good = good && packOptional<std::uint8_t>(element.handle(), layout, bit) == static_cast<std::uint8_t>(bit);
        }
        CHECK(good);
    }

    for (unsigned bit = 1; bit <= values; bit += 2)
    {
        packErase(element.handle(), layout, bit);
    }
    for (const bool sealed : {false, true})
    {
        if (sealed)
        {
            PackParsing::seal(element, nullptr);
        }
        bool good = true;
        for (unsigned bit = 1; bit <= values; ++bit)
        {
            const std::uint8_t expected = bit % 2 == 0 ? static_cast<std::uint8_t>(bit) : std::uint8_t{0};
            good = good && packRequired<std::uint8_t>(element.handle(), layout, bit) == expected;
        }
        CHECK(good);
        const std::span<const std::uint8_t> items = packSpan<std::uint8_t>(element.handle(), layout, list);
        CHECK(items.size() == 2);
        CHECK(items[0] == 200);
        CHECK(items[1] == 201);
    }
}

// Values of one byte fill a packed block to its last byte, so a mistake in its
// size by one would read or write past the end.
TEST(ValuesFillABlockToItsLastByte, Pack)
{
    constexpr const PackLayout &layout = kPackTestWideLayoutValue;
    constexpr unsigned values = 62;

    PackTestWide element;
    for (unsigned bit = 1; bit <= values; ++bit)
    {
        packSet<std::uint8_t>(element.handle(), layout, bit, static_cast<std::uint8_t>(bit));
    }
    // The mask takes 8 bytes and the values 62.
    CHECK(packValueEnd(packMask(element.handle(), layout), layout) == 70);
    PackParsing::seal(element, nullptr);
    const PackTestWide copy{kPackPackedCopy, element};

    bool good = true;
    for (unsigned bit = 1; bit <= values; ++bit)
    {
        good = good && packOptional<std::uint8_t>(element.handle(), layout, bit) == static_cast<std::uint8_t>(bit) &&
               packOptional<std::uint8_t>(copy.handle(), layout, bit) == static_cast<std::uint8_t>(bit);
    }
    CHECK(good);
    CHECK(copy == element);
}

// --- Copies, moves and equality ---------------------------------------------

PackTestElement packTestFullElement()
{
    PackTestElement element;
    element.setCount(1);
    element.setText(PackTestCounted{2});
    element.setChild(packTestWideLeaf(0.5));
    element.setNeeded(packTestLeaf('n'));
    element.setChord(true);
    element.setOwner(PackTestOwner{3});
    element.setWeight(std::int16_t{4});
    element.setKind(2);
    element.addLeaf(packTestWideLeaf(0.5));
    element.addLeaf(packTestLeaf('l'));
    element.addText(PackTestCounted{5});
    element.addText(PackTestCounted{6});
    return element;
}

// A copy is open, so that it can be changed, whatever the form of its source.
TEST(CopyIsOpenAndIndependent, Pack)
{
    for (const bool sealed : {false, true})
    {
        PackTestElement original = packTestFullElement();
        if (sealed)
        {
            PackParsing::seal(original, nullptr);
        }
        PackTestElement copy = original;
        CHECK(copy.handle().isOpen());
        CHECK(copy == original);
        CHECK(copy.handle().pointer() != original.handle().pointer());
        CHECK(original.handle().isOpen() == !sealed);
        CHECK(packTestMembersAreFinished(copy));
        // The members are copies too.
        CHECK(&*copy.text() != &*original.text());
        CHECK(copy.child()->handle().pointer() != original.child()->handle().pointer());

        copy.addText(PackTestCounted{7});
        copy.setChild(std::nullopt);
        copy.setCount(9);
        CHECK(copy != original);
        CHECK(original == packTestFullElement());
        CHECK(original.handle().isOpen() == !sealed);

        PackTestElement assigned;
        assigned = original;
        CHECK(assigned.handle().isOpen());
        CHECK(assigned == original);
    }

    // The copy of a packed element in an arena does not use the arena, and its
    // members are made by the allocator, so it does not need the arena.
    std::optional<PackTestElement> copy;
    {
        PackContext context;
        PackTestElement inArena = packTestFullElement();
        PackParsing::seal(inArena, context.arena());
        CHECK(packTestIsInArena(inArena, kPackTestElementLayoutValue));
        copy.emplace(inArena);
        CHECK(copy->handle().isOpen());
        CHECK(packArenaOf(copy->handle()) == nullptr);
        CHECK(!packTestIsInArena(*copy->child(), kPackTestLeafLayoutValue));
    }
    CHECK(*copy == packTestFullElement());

    // The copy of an inline element is open too. There is nothing to copy in an
    // empty element.
    PackTestElement small;
    small.setCount(5);
    PackParsing::seal(small, nullptr);
    CHECK(small.handle().isInline());
    const PackTestElement smallCopy = small;
    CHECK(smallCopy.handle().isOpen());
    CHECK(smallCopy.count() == 5);
    const PackTestElement empty;
    const PackTestElement emptyCopy = empty;
    CHECK(emptyCopy.handle().isEmpty());
}

TEST(PackedCopyIsPacked, Pack)
{
    for (const bool sealed : {false, true})
    {
        PackTestElement original = packTestFullElement();
        if (sealed)
        {
            PackParsing::seal(original, nullptr);
        }
        const PackTestElement copy{kPackPackedCopy, original};
        CHECK(copy.handle().isPacked());
        CHECK(!packTestIsInArena(copy, kPackTestElementLayoutValue));
        CHECK(copy == original);
        CHECK(copy.handle().pointer() != original.handle().pointer());
        CHECK(original.handle().isOpen() == !sealed);
        CHECK(copy.child()->handle().pointer() != original.child()->handle().pointer());
        original.setCount(5);
        CHECK(copy.count() == 1);
    }

    // A copy that fits in the handle is inline.
    PackTestElement small;
    small.setCount(5);
    small.setWeight(std::int16_t{6});
    small.setChord(true);
    const PackTestElement copy{kPackPackedCopy, small};
    CHECK(copy.handle().isInline());
    CHECK(copy == small);
}

TEST(MovedFromElementIsEmpty, Pack)
{
    for (const bool sealed : {false, true})
    {
        PackTestElement source = packTestFullElement();
        PackTestElement target = packTestFullElement();
        if (sealed)
        {
            PackParsing::seal(source, nullptr);
        }
        const std::byte *const block = source.handle().pointer();
        const std::int64_t allocations = packTestAllocations([&source, &target] {
            PackTestElement between = std::move(source);
            target = std::move(between);
        });
        CHECK(allocations == 0);
        CHECK(target.handle().pointer() == block);
        CHECK(target.handle().isOpen() == !sealed);
        CHECK(target == packTestFullElement());
        CHECK(source.handle().isEmpty());

        source.setCount(5);
        CHECK(source.count() == 5);
    }
}

TEST(SelfAssignment, Pack)
{
    for (const bool sealed : {false, true})
    {
        PackTestElement element = packTestFullElement();
        if (sealed)
        {
            PackParsing::seal(element, nullptr);
        }
        // Through a reference, so that compilers do not warn about it.
        PackTestElement &same = element;
        element = same;
        CHECK(element == packTestFullElement());
        element = std::move(same);
        CHECK(element == packTestFullElement());
        // The argument of a setter is a copy, so it can come from the same
        // element.
        element.setNeeded(*element.child());
        CHECK(element.needed().wide() == 0.5);
        element.setText(*element.text());
        CHECK(element.text()->value() == 2);
        element.addText(element.texts()[0]);
        CHECK(element.texts().size() == 3);
        CHECK(element.texts()[2].value() == 5);
    }
}

TEST(EqualityLooksAtEveryMember, Pack)
{
    const PackTestElement element = packTestFullElement();
    std::vector<PackTestElement> others(13, element);
    others[0].setCount(9);
    others[1].setText(PackTestCounted{9});
    others[2].setChild(packTestLeaf('a'));
    others[3].setNeeded(packTestLeaf('a'));
    others[4].setChord(false);
    others[5].setOwner(PackTestOwner{9});
    others[6].setWeight(std::int16_t{9});
    others[7].setKind(1);
    others[8].addLeaf(PackTestLeaf{});
    others[9].setLeaves({packTestLeaf('l'), packTestLeaf('l')});
    others[10].setTexts({PackTestCounted{5}, PackTestCounted{9}});
    others[11].setWeight(std::nullopt);
    others[12].setMargin(Decimal{9.0});
    const PackTestElement packed{kPackPackedCopy, element};
    for (const PackTestElement &other : others)
    {
        const PackTestElement packedOther{kPackPackedCopy, other};
        CHECK(other != element);
        CHECK(element != other);
        CHECK(packedOther != element);
        CHECK(packed != other);
        CHECK(packedOther != packed);
    }
    CHECK(element == element);
    CHECK(packed == element);
    CHECK(element == packed);
    CHECK(PackTestElement{} == PackTestElement{});
    CHECK(PackTestElement{} != element);
    CHECK(PackTestElement{} != packed);
}

// --- Random changes ---------------------------------------------------------

// The same content as an element, in ordinary members.
struct PackTestLeafShadow
{
    std::optional<char> letter;
    std::optional<std::int32_t> number;
    std::optional<double> wide;
    bool mark = false;
    std::string margin = "0";
};

struct PackTestShadow
{
    std::int32_t count = 0;
    std::optional<int> text;
    std::optional<PackTestLeafShadow> child;
    PackTestLeafShadow needed;
    bool chord = false;
    std::optional<int> owner;
    std::optional<std::int16_t> weight;
    unsigned kind = 0;
    std::string margin = "0";
    std::vector<PackTestLeafShadow> leaves;
    std::vector<int> texts;
};

bool packTestMatches(const PackTestLeaf &leaf, const PackTestLeafShadow &shadow)
{
    return leaf.letter() == shadow.letter && leaf.number() == shadow.number && leaf.wide() == shadow.wide &&
           leaf.mark() == shadow.mark && leaf.margin().toString() == shadow.margin;
}

bool packTestMatches(const PackTestElement &element, const PackTestShadow &shadow)
{
    bool good = element.count() == shadow.count && element.chord() == shadow.chord && element.kind() == shadow.kind &&
                element.weight() == shadow.weight && element.margin().toString() == shadow.margin;
    good = good && element.text().has_value() == shadow.text.has_value() &&
           (!shadow.text || element.text()->value() == *shadow.text);
    good = good && element.child().has_value() == shadow.child.has_value() &&
           (!shadow.child || packTestMatches(*element.child(), *shadow.child));
    good = good && packTestMatches(element.needed(), shadow.needed);
    good = good && element.owner().has_value() == shadow.owner.has_value() &&
           (!shadow.owner || element.owner()->value() == *shadow.owner);
    good = good && element.leaves().size() == shadow.leaves.size() && element.texts().size() == shadow.texts.size();
    for (std::size_t i = 0; good && i < shadow.leaves.size(); ++i)
    {
        good = packTestMatches(element.leaves()[i], shadow.leaves[i]);
    }
    for (std::size_t i = 0; good && i < shadow.texts.size(); ++i)
    {
        good = element.texts()[i].value() == shadow.texts[i];
    }
    return good;
}

PackTestLeaf packTestBuild(const PackTestLeafShadow &shadow)
{
    PackTestLeaf leaf;
    leaf.setLetter(shadow.letter);
    leaf.setNumber(shadow.number);
    leaf.setWide(shadow.wide);
    leaf.setMark(shadow.mark);
    leaf.setMargin(Decimal::parse(shadow.margin));
    return leaf;
}

std::vector<PackTestLeaf> packTestBuild(const std::vector<PackTestLeafShadow> &shadows)
{
    std::vector<PackTestLeaf> leaves;
    for (const PackTestLeafShadow &shadow : shadows)
    {
        leaves.push_back(packTestBuild(shadow));
    }
    return leaves;
}

std::vector<PackTestCounted> packTestBuild(const std::vector<int> &shadows)
{
    std::vector<PackTestCounted> texts;
    for (const int shadow : shadows)
    {
        texts.emplace_back(shadow);
    }
    return texts;
}

// Sets every member of an element that is still empty, so a test can compare it
// with one that was changed many times.
void packTestBuildInto(PackTestElement &element, const PackTestShadow &shadow)
{
    element.setCount(shadow.count);
    if (shadow.text)
    {
        element.setText(PackTestCounted{*shadow.text});
    }
    if (shadow.child)
    {
        element.setChild(packTestBuild(*shadow.child));
    }
    element.setNeeded(packTestBuild(shadow.needed));
    element.setChord(shadow.chord);
    if (shadow.owner)
    {
        element.setOwner(PackTestOwner{*shadow.owner});
    }
    element.setWeight(shadow.weight);
    element.setKind(shadow.kind);
    element.setMargin(Decimal::parse(shadow.margin));
    element.setLeaves(packTestBuild(shadow.leaves));
    element.setTexts(packTestBuild(shadow.texts));
}

PackTestElement packTestBuild(const PackTestShadow &shadow)
{
    PackTestElement element;
    packTestBuildInto(element, shadow);
    return element;
}

// Writes every zero in the required decimals another way. The element that is
// built from it has to be equal, although it stores other members.
PackTestShadow packTestRespell(PackTestShadow shadow)
{
    const auto respell = [](std::string &margin) {
        if (margin == "0")
        {
            margin = "0.00";
        }
        else if (Decimal::parse(margin).value() == 0.0)
        {
            margin = "0";
        }
    };
    respell(shadow.margin);
    respell(shadow.needed.margin);
    if (shadow.child)
    {
        respell(shadow.child->margin);
    }
    for (PackTestLeafShadow &leaf : shadow.leaves)
    {
        respell(leaf.margin);
    }
    return shadow;
}

// Makes random changes to an element, and the same ones to its shadow.
class PackTestMutator
{
  public:
    explicit PackTestMutator(unsigned seed) : m_random{seed}
    {
    }

    PackTestElement element;
    PackTestShadow shadow;

    void change()
    {
        switch (pick(18))
        {
        case 0:
            shadow.count = pick(3);
            element.setCount(shadow.count);
            break;
        case 1:
            shadow.text = pick(1000);
            element.setText(PackTestCounted{*shadow.text});
            break;
        case 2:
            shadow.text.reset();
            element.setText(std::nullopt);
            break;
        case 3:
            shadow.child = randomLeaf();
            element.setChild(packTestBuild(*shadow.child));
            break;
        case 4:
            shadow.child.reset();
            element.setChild(std::nullopt);
            break;
        case 5:
            shadow.needed = randomLeaf();
            element.setNeeded(packTestBuild(shadow.needed));
            break;
        case 6:
            shadow.chord = !shadow.chord;
            element.setChord(shadow.chord);
            break;
        case 7:
            shadow.owner = pick(1000);
            element.setOwner(PackTestOwner{*shadow.owner});
            break;
        case 8:
            shadow.owner.reset();
            element.setOwner(std::nullopt);
            break;
        case 9:
            shadow.weight = pick(2) == 0 ? std::nullopt : std::optional{static_cast<std::int16_t>(pick(1000))};
            element.setWeight(shadow.weight);
            break;
        case 10:
            shadow.kind = static_cast<unsigned>(pick(4));
            element.setKind(shadow.kind);
            break;
        case 11:
        case 12:
            shadow.leaves.push_back(randomLeaf());
            element.addLeaf(packTestBuild(shadow.leaves.back()));
            break;
        case 13:
        case 14:
            shadow.texts.push_back(pick(1000));
            element.addText(PackTestCounted{shadow.texts.back()});
            break;
        case 15:
            replaceAList();
            break;
        case 16:
            shadow.margin = randomMargin();
            element.setMargin(Decimal::parse(shadow.margin));
            break;
        default:
            copyAndMove();
            break;
        }
    }

  private:
    int pick(int count)
    {
        // The distributions of the standard library give different numbers on
        // different platforms, so this does not use them.
        return static_cast<int>(m_random() % static_cast<unsigned>(count));
    }

    const char *randomMargin()
    {
        constexpr std::array<const char *, 6> margins = {"0", "0.00", "-0.00", "-0", "1.50", "70"};
        return margins[static_cast<std::size_t>(pick(static_cast<int>(margins.size())))];
    }

    PackTestLeafShadow randomLeaf()
    {
        PackTestLeafShadow leaf;
        if (pick(2) == 0)
        {
            leaf.letter = static_cast<char>('a' + pick(26));
        }
        if (pick(2) == 0)
        {
            leaf.number = pick(100000);
        }
        if (pick(4) == 0)
        {
            leaf.wide = pick(100) / 4.0;
        }
        leaf.mark = pick(3) == 0;
        if (pick(3) == 0)
        {
            leaf.margin = randomMargin();
        }
        return leaf;
    }

    void replaceAList()
    {
        if (pick(2) == 0)
        {
            shadow.leaves.resize(static_cast<std::size_t>(pick(6)), randomLeaf());
            element.setLeaves(packTestBuild(shadow.leaves));
        }
        else
        {
            shadow.texts.resize(static_cast<std::size_t>(pick(6)), pick(1000));
            element.setTexts(packTestBuild(shadow.texts));
        }
    }

    void copyAndMove()
    {
        PackTestElement &same = element;
        PackTestElement other;
        switch (pick(9))
        {
        case 0:
            element = same;
            break;
        case 1:
            element = std::move(same);
            break;
        case 2:
            other = element;
            element = std::move(other);
            break;
        case 3: {
            PackTestElement moved{std::move(element)};
            element = moved;
            break;
        }
        case 4:
            // Goes on with a packed element, which the next setter opens.
            element.packSettle(nullptr);
            break;
        case 5:
            element = PackTestElement{kPackPackedCopy, element};
            break;
        case 6: {
            // Goes on with an element whose members are in an arena.
            PackTestElement rebuilt{m_context};
            packTestBuildInto(rebuilt, shadow);
            element = std::move(rebuilt);
            break;
        }
        case 7: {
            // The element is packed as a member of another one, and a copy of the
            // member goes on.
            PackTestOuter outer = pick(2) == 0 ? PackTestOuter{} : PackTestOuter{m_context};
            outer.setInner(std::move(element));
            element = *outer.inner();
            break;
        }
        default:
            element = std::move(other);
            shadow = PackTestShadow{};
            break;
        }
    }

    // The arena of the elements that are rebuilt with a context. It is destroyed
    // before `element`, which is fine: an open element keeps its arena alive, and
    // a packed one does not have blocks in it.
    PackContext m_context;
    std::mt19937 m_random;
};

TEST(RandomChangesMatchOrdinaryMembers, Pack)
{
    constexpr unsigned seeds = 40;
    constexpr int steps = 250;
    // Checked after each step, but reported once, because thousands of CHECKs
    // take longer than the changes.
    std::string failure;
    // Counted after the string exists, because in a debug build of the Microsoft
    // library even an empty string allocates.
    const std::int64_t alive = PackTestCounted::alive;
    const std::int64_t live = packTestLive();
    for (unsigned seed = 0; seed < seeds && failure.empty(); ++seed)
    {
        PackTestMutator mutator{seed};
        for (int step = 0; step < steps && failure.empty(); ++step)
        {
            mutator.change();
            const PackTestElement built = packTestBuild(mutator.shadow);
            if (!packTestMatches(mutator.element, mutator.shadow) || mutator.element != built ||
                !(PackTestElement{mutator.element} == built) ||
                !(PackTestElement{kPackPackedCopy, mutator.element} == built) ||
                mutator.element != packTestBuild(packTestRespell(mutator.shadow)) ||
                !packTestMembersAreFinished(mutator.element) || PackTestCounted::misplaced != 0)
            {
                failure = "seed " + std::to_string(seed) + ", step " + std::to_string(step);
            }
        }
    }
    const std::int64_t leaked = packTestLive() - live;
    CHECK(failure == "");
    CHECK(PackTestCounted::alive == alive);
    CHECK(leaked == 0);
}

// --- The context and its arena ----------------------------------------------

TEST(ContextMakesItsArenaWhenItIsNeeded, Pack)
{
    CHECK(packTestAllocations([] { const PackContext context; }) == 0);
    PackContext context;
    CHECK(context.arenaIfAny() == nullptr);
    CHECK(context.arenaBytes() == 0);
    PackArena *const arena = context.arena();
    CHECK(arena != nullptr);
    CHECK(context.arena() == arena);
    CHECK(context.arenaIfAny() == arena);

    PackContext moved = std::move(context);
    CHECK(context.arenaIfAny() == nullptr);
    CHECK(moved.arenaIfAny() == arena);
    context = std::move(moved);
    CHECK(context.arenaIfAny() == arena);
    CHECK(moved.arenaIfAny() == nullptr);
}

TEST(MembersOfAnElementWithAContextAreInTheArena, Pack)
{
    constexpr int count = 64;
    const auto makeLeaves = [] {
        std::vector<PackTestLeaf> leaves;
        for (int i = 0; i < count; ++i)
        {
            leaves.push_back(packTestWideLeaf(i));
        }
        return leaves;
    };

    PackContext context;
    PackTestElement element{context};
    CHECK(element.handle().isOpen());
    CHECK(packArenaOf(element.handle()) == context.arenaIfAny());
    std::vector<PackTestLeaf> leaves = makeLeaves();
    const std::int64_t withContext = packTestAllocations([&element, &leaves] { element.setLeaves(std::move(leaves)); });

    PackTestElement plain;
    std::vector<PackTestLeaf> plainLeaves = makeLeaves();
    const std::int64_t withoutContext =
        packTestAllocations([&plain, &plainLeaves] { plain.setLeaves(std::move(plainLeaves)); });

    // Without a context, each leaf needs a block from the allocator. With one,
    // there are only the memory of the list and the pieces of the arena.
    CHECK(withoutContext >= count);
    CHECK(withContext <= 3);
    CHECK(context.arenaBytes() >= count * 16);
    bool good = element.leaves().size() == count;
    for (int i = 0; good && i < count; ++i)
    {
        good = packTestIsInArena(element.leaves()[static_cast<std::size_t>(i)], kPackTestLeafLayoutValue) &&
               element.leaves()[static_cast<std::size_t>(i)].wide() == i;
    }
    CHECK(good);
    CHECK(element == plain);

    // Once the arena has room, a member does not need the allocator at all.
    element.setChild(packTestWideLeaf(0.5));
    PackTestLeaf leaf = packTestWideLeaf(1.5);
    PackTestLeaf child = packTestWideLeaf(2.5);
    CHECK(packTestAllocations([&element, &leaf, &child] {
              element.setNeeded(std::move(leaf));
              element.setChild(std::move(child));
          }) == 0);
    CHECK(packTestIsInArena(element.needed(), kPackTestLeafLayoutValue));
    CHECK(element.needed().wide() == 1.5);
    CHECK(element.child()->wide() == 2.5);
}

// The arena lives as long as the context or an open element that uses it, and is
// freed when the last of them is destroyed.
TEST(ArenaOutlivesItsContext, Pack)
{
    const std::int64_t live = packTestLive();
    const std::int64_t alive = PackTestCounted::alive;
    {
        std::optional<PackTestElement> element;
        {
            PackContext context;
            element.emplace(context);
            for (int i = 0; i < 100; ++i)
            {
                element->addLeaf(packTestWideLeaf(i));
            }
            element->setChild(packTestWideLeaf(0.5));
            element->setText(PackTestCounted{3});
        }
        // AddressSanitizer would report these reads if the arena had been freed.
        bool good = element->leaves().size() == 100 && element->child()->wide() == 0.5;
        for (int i = 0; good && i < 100; ++i)
        {
            good = element->leaves()[static_cast<std::size_t>(i)].wide() == i;
        }
        CHECK(good);

        // The copy of an open element is open too. It does not use the arena,
        // so that the copy can go to another thread.
        std::optional<PackTestElement> copy{*element};
        CHECK(copy->handle().isOpen());
        CHECK(packArenaOf(copy->handle()) == nullptr);
        element->addLeaf(packTestWideLeaf(100));
        element.reset();
        copy->addLeaf(packTestWideLeaf(101));
        CHECK(copy->leaves().size() == 101);
        CHECK(copy->leaves()[100].wide() == 101);
        CHECK(!packTestIsInArena(copy->leaves()[100], kPackTestLeafLayoutValue));
        CHECK(copy->leaves()[99].wide() == 99);
        copy.reset();
    }
    CHECK(packTestLive() == live);
    CHECK(PackTestCounted::alive == alive);
}

// The element that a test hands to a parent: built with `context`, with blocks
// of its own on two levels.
PackTestElement packTestElementWith(PackContext &context)
{
    PackTestElement element{context};
    element.setCount(4);
    element.setText(PackTestCounted{5});
    element.setChild(packTestWideLeaf(0.25));
    element.setNeeded(packTestLeaf('n'));
    for (int i = 0; i < 20; ++i)
    {
        element.addLeaf(packTestWideLeaf(i));
    }
    element.addText(PackTestCounted{6});
    return element;
}

// The same content, without a context.
PackTestElement packTestElementWithout()
{
    PackContext context;
    return PackTestElement{kPackPackedCopy, packTestElementWith(context)};
}

// True when no block of the element or of its members is in an arena.
bool packTestIsOutOfTheArena(const PackTestElement &element)
{
    bool good = !packTestIsInArena(element, kPackTestElementLayoutValue) &&
                !packTestIsInArena(*element.child(), kPackTestLeafLayoutValue);
    for (const PackTestLeaf &leaf : element.leaves())
    {
        good = good && !packTestIsInArena(leaf, kPackTestLeafLayoutValue);
    }
    return good;
}

// A parent without a context takes the blocks of the child out of the arena, so
// the context can be destroyed before the parent.
TEST(ParentWithoutAContextTakesBlocksOutOfTheArena, Pack)
{
    const PackTestElement expected = packTestElementWithout();
    const std::int64_t live = packTestLive();
    {
        PackTestOuter outer;
        {
            PackContext context;
            outer.setInner(packTestElementWith(context));
            outer.addInner(packTestElementWith(context));
            std::vector<PackTestElement> items;
            items.push_back(packTestElementWith(context));
            outer.addInner(std::move(items.back()));
            CHECK(context.arenaBytes() > 0);
        }
        CHECK(*outer.inner() == expected);
        CHECK(outer.inners().size() == 2);
        CHECK(outer.inners()[0] == expected);
        CHECK(outer.inners()[1] == expected);
        CHECK(outer.inner()->handle().isPacked());
        CHECK(packTestIsOutOfTheArena(*outer.inner()));
        CHECK(packTestIsOutOfTheArena(outer.inners()[0]));
        CHECK(packTestIsOutOfTheArena(outer.inners()[1]));

        // The same for a parent that is packed itself.
        outer.packSettle(nullptr);
        CHECK(*outer.inner() == expected);
    }
    CHECK(packTestLive() == live);
}

TEST(ParentWithAnotherContextTakesBlocksOutOfTheFirstArena, Pack)
{
    const PackTestElement expected = packTestElementWithout();
    PackContext second;
    PackTestOuter outer{second};
    {
        PackContext first;
        outer.setInner(packTestElementWith(first));
    }
    // The child is in the arena of the parent, and what is below it moved out of
    // the first arena to the allocator.
    CHECK(packTestIsInArena(*outer.inner(), kPackTestElementLayoutValue));
    CHECK(!packTestIsInArena(*outer.inner()->child(), kPackTestLeafLayoutValue));
    CHECK(!packTestIsInArena(outer.inner()->leaves()[3], kPackTestLeafLayoutValue));
    CHECK(*outer.inner() == expected);
}

TEST(ParentWithTheSameContextKeepsTheBlocksInTheArena, Pack)
{
    const PackTestElement expected = packTestElementWithout();
    PackContext context;
    PackTestOuter outer{context};
    outer.setInner(packTestElementWith(context));
    CHECK(packTestIsInArena(*outer.inner(), kPackTestElementLayoutValue));
    CHECK(packTestIsInArena(*outer.inner()->child(), kPackTestLeafLayoutValue));
    CHECK(packTestIsInArena(outer.inner()->leaves()[3], kPackTestLeafLayoutValue));
    CHECK(*outer.inner() == expected);

    // The parent keeps the arena alive while it is open.
    PackContext gone = std::move(context);
    {
        const PackContext destroyed = std::move(gone);
    }
    CHECK(*outer.inner() == expected);

    // A parent without a context, and the arena can go.
    PackTestOuter other;
    other.setInner(*outer.inner());
    outer = PackTestOuter{};
    CHECK(*other.inner() == expected);
    CHECK(packTestIsOutOfTheArena(*other.inner()));
}

// --- Building in one step ----------------------------------------------------
// Puts the members of a leaf in a stage, not in the order of their bits.
PackTestLeaf packTestStage(PackScratch &scratch, const PackTestLeafShadow &shadow)
{
    PackStage stage{scratch, kPackTestLeafLayout};
    stage.setRequired<Decimal>(PackTestLeaf::marginBit, Decimal::parse(shadow.margin));
    if (shadow.wide)
    {
        stage.set<double>(PackTestLeaf::wideBit, double{*shadow.wide});
    }
    if (shadow.mark)
    {
        stage.setFlag(PackTestLeaf::markBit);
    }
    if (shadow.number)
    {
        stage.set<std::int32_t>(PackTestLeaf::numberBit, std::int32_t{*shadow.number});
    }
    if (shadow.letter)
    {
        stage.set<char>(PackTestLeaf::letterBit, char{*shadow.letter});
    }
    PackTestLeaf leaf;
    PackParsing::build(leaf, stage);
    return leaf;
}

// Gathers the members in an order that depends on `seed`. The items of the two lists
// take turns, so that a list is in several parts.
void packTestStage(PackStage &stage, PackScratch &scratch, const PackTestShadow &shadow, unsigned seed)
{
    std::vector<unsigned> order;
    for (unsigned bit = PackTestElement::countBit; bit <= PackTestElement::textsBit; ++bit)
    {
        const std::size_t items = bit == PackTestElement::leavesBit  ? shadow.leaves.size()
                                  : bit == PackTestElement::textsBit ? shadow.texts.size()
                                                                     : 1;
        order.insert(order.end(), items, bit);
    }
    std::mt19937 random{seed};
    for (std::size_t i = order.size(); i > 1; --i)
    {
        std::swap(order[i - 1], order[random() % i]);
    }

    std::size_t leaves = 0;
    std::size_t texts = 0;
    for (const unsigned bit : order)
    {
        switch (bit)
        {
        case PackTestElement::countBit:
            stage.setRequired<std::int32_t>(bit, std::int32_t{shadow.count});
            break;
        case PackTestElement::textBit:
            if (shadow.text)
            {
                stage.set<PackTestCounted>(bit, PackTestCounted{*shadow.text});
            }
            break;
        case PackTestElement::childBit:
            if (shadow.child)
            {
                stage.set<PackTestLeaf>(bit, packTestStage(scratch, *shadow.child));
            }
            break;
        case PackTestElement::neededBit:
            stage.setRequired<PackTestLeaf>(bit, packTestStage(scratch, shadow.needed));
            break;
        case PackTestElement::chordBit:
            if (shadow.chord)
            {
                stage.setFlag(bit);
            }
            break;
        case PackTestElement::ownerBit:
            if (shadow.owner)
            {
                stage.set<PackTestOwner>(bit, PackTestOwner{*shadow.owner});
            }
            break;
        case PackTestElement::weightBit:
            if (shadow.weight)
            {
                stage.set<std::int16_t>(bit, std::int16_t{*shadow.weight});
            }
            break;
        case PackTestElement::kindBit:
        case PackTestElement::kindHighBit:
            if ((shadow.kind >> (bit - PackTestElement::kindBit) & 1) != 0)
            {
                stage.setFlag(bit);
            }
            break;
        case PackTestElement::marginBit:
            stage.setRequired<Decimal>(bit, Decimal::parse(shadow.margin));
            break;
        case PackTestElement::leavesBit:
            stage.add<PackTestLeaf>(bit, packTestStage(scratch, shadow.leaves[leaves++]));
            break;
        default:
            stage.add<PackTestCounted>(bit, PackTestCounted{shadow.texts[texts++]});
            break;
        }
    }
}

PackTestElement packTestStage(PackScratch &scratch, const PackTestShadow &shadow, unsigned seed)
{
    PackStage stage{scratch, kPackTestElementLayout};
    packTestStage(stage, scratch, shadow, seed);
    PackTestElement element;
    PackParsing::build(element, stage);
    return element;
}

// Two lists that need several chunks of the scratch.
PackTestShadow packTestLongShadow()
{
    PackTestShadow shadow;
    shadow.count = 3;
    shadow.text = 4;
    for (int i = 0; i < 1500; ++i)
    {
        shadow.leaves.push_back({'x', i, std::nullopt, false, "0"});
        shadow.texts.push_back(i);
    }
    shadow.leaves[700].wide = 0.5;
    return shadow;
}

TEST(StagedElementIsBuiltOnceInTheArena, Pack)
{
    PackContext context;
    PackScratch scratch{context};
    PackStage stage{scratch, kPackTestElementLayout};
    stage.add<PackTestLeaf>(PackTestElement::leavesBit, packTestSealed(packTestLeaf('a')));
    stage.set<PackTestOwner>(PackTestElement::ownerBit, PackTestOwner{3});
    stage.add<PackTestLeaf>(PackTestElement::leavesBit, packTestSealed(packTestLeaf('b')));
    stage.add<PackTestLeaf>(PackTestElement::leavesBit, packTestSealed(packTestLeaf('c')));
    stage.setRequired<std::int32_t>(PackTestElement::countBit, 2);

    // The first block in the arena needs a piece of it.
    PackTestElement element;
    const std::int64_t allocations = packTestAllocations([&] { PackParsing::build(element, stage); });
    CHECK(allocations == 1);
    CHECK(packTestIsInArena(element, kPackTestElementLayoutValue));

    PackTestElement expected;
    expected.setCount(2);
    expected.setOwner(PackTestOwner{3});
    expected.setLeaves({packTestLeaf('a'), packTestLeaf('b'), packTestLeaf('c')});
    CHECK(element == expected);

    // The build empties the stage, so it can be used for another element. That one fits
    // in the piece that is there.
    PackTestElement empty;
    PackParsing::build(empty, stage);
    CHECK(empty.handle().isEmpty());
    stage.set<PackTestOwner>(PackTestElement::ownerBit, PackTestOwner{4});
    PackTestElement second;
    CHECK(packTestAllocations([&] { PackParsing::build(second, stage); }) == 0);
    CHECK(packTestIsInArena(second, kPackTestElementLayoutValue));
    CHECK(second.owner()->value() == 4);
    stage.setFlag(PackTestElement::chordBit);
    PackParsing::build(empty, stage);
    CHECK(empty.chord());
    CHECK(empty.handle().isInline());
}

TEST(SmallStagedElementDoesNotAllocate, Pack)
{
    PackContext context;
    PackScratch scratch{context};
    const std::int64_t allocations = packTestAllocations([&scratch] {
        PackStage stage{scratch, kPackTestLeafLayout};
        stage.set<std::int32_t>(PackTestLeaf::numberBit, 7);
        stage.setFlag(PackTestLeaf::markBit);
        stage.set<char>(PackTestLeaf::letterBit, 'a');
        PackTestLeaf leaf;
        PackParsing::build(leaf, stage);
        CHECK(leaf.handle().isInline());
        CHECK(leaf.letter() == 'a');
        CHECK(leaf.number() == 7);
        CHECK(leaf.mark());
        CHECK(leaf.margin() == Decimal{});
    });
    CHECK(allocations == 0);
    // A Decimal remembers how it was written, so a stage keeps one that was set,
    // even when it is zero.
    CHECK(packTestStage(scratch, {std::nullopt, std::nullopt, std::nullopt, false, "0.00"}).margin().toString() ==
          "0.00");
}

// The parsers do this when a document has the same attribute twice.
TEST(LastOfTwoStagedValuesCounts, Pack)
{
    const std::int64_t alive = PackTestCounted::alive;
    PackContext context;
    PackScratch scratch{context};
    {
        PackStage stage{scratch, kPackTestElementLayout};
        stage.setRequired<std::int32_t>(PackTestElement::countBit, 5);
        stage.set<PackTestCounted>(PackTestElement::textBit, PackTestCounted{1});
        stage.add<PackTestCounted>(PackTestElement::textsBit, PackTestCounted{8});
        stage.set<PackTestCounted>(PackTestElement::textBit, PackTestCounted{2});
        // This is the default value, which is usually left out.
        stage.setRequired<std::int32_t>(PackTestElement::countBit, 0);
        PackTestElement element;
        PackParsing::build(element, stage);
        CHECK(element.count() == 0);
        CHECK(element.text()->value() == 2);
        CHECK(element.texts().size() == 1);
    }
    CHECK(PackTestCounted::alive == alive);
}

TEST(StagedListWithALimit, Pack)
{
    PackContext context;
    PackScratch scratch{context};
    PackStage stage{scratch, kPackTestElementLayout};
    CHECK(stage.addUpTo<PackTestLeaf>(2, PackTestElement::leavesBit, packTestSealed(packTestLeaf('a'))));
    stage.add<PackTestCounted>(PackTestElement::textsBit, PackTestCounted{1});
    CHECK(stage.addUpTo<PackTestLeaf>(2, PackTestElement::leavesBit, packTestSealed(packTestLeaf('b'))));
    CHECK(!stage.addUpTo<PackTestLeaf>(2, PackTestElement::leavesBit, packTestSealed(packTestLeaf('c'))));
    PackTestElement element;
    PackParsing::build(element, stage);
    CHECK(element.leaves().size() == 2);
    CHECK(element.leaves()[1].letter() == 'b');
}

// The stage counts the items of a list without going through its runs when the
// list got the latest item, also when another member came between its items.
TEST(StagedListWithALimitInTwoRuns, Pack)
{
    PackContext context;
    PackScratch scratch{context};
    PackStage stage{scratch, kPackTestElementLayout};
    CHECK(stage.addUpTo<PackTestLeaf>(3, PackTestElement::leavesBit, packTestSealed(packTestLeaf('a'))));
    stage.add<PackTestCounted>(PackTestElement::textsBit, PackTestCounted{1});
    CHECK(stage.addUpTo<PackTestLeaf>(3, PackTestElement::leavesBit, packTestSealed(packTestLeaf('b'))));
    CHECK(stage.addUpTo<PackTestLeaf>(3, PackTestElement::leavesBit, packTestSealed(packTestLeaf('c'))));
    CHECK(!stage.addUpTo<PackTestLeaf>(3, PackTestElement::leavesBit, packTestSealed(packTestLeaf('d'))));
    stage.add<PackTestCounted>(PackTestElement::textsBit, PackTestCounted{2});
    CHECK(!stage.addUpTo<PackTestLeaf>(3, PackTestElement::leavesBit, packTestSealed(packTestLeaf('e'))));
    PackTestElement element;
    PackParsing::build(element, stage);
    CHECK(element.leaves().size() == 3);
    CHECK(element.leaves()[2].letter() == 'c');
    CHECK(element.texts().size() == 2);
}

// A build replaces the members that the element had, and destroys them.
TEST(BuildReplacesTheMembers, Pack)
{
    const std::int64_t alive = PackTestCounted::alive;
    const std::int64_t live = packTestLive();
    {
        PackContext context;
        PackScratch scratch{context};
        PackTestElement element;
        element.setText(PackTestCounted{1});
        element.addText(PackTestCounted{2});
        PackStage stage{scratch, kPackTestElementLayout};
        stage.setRequired<std::int32_t>(PackTestElement::countBit, 7);
        PackParsing::build(element, stage);
        CHECK(element.count() == 7);
        CHECK(!element.text().has_value());
        CHECK(element.texts().empty());
    }
    CHECK(packTestLive() == live);
    CHECK(PackTestCounted::alive == alive);
}

// An element is only its handle, so a list of them is moved by copying bytes.
static_assert(kRelocatable<PackTestLeaf>);
static_assert(kRelocatable<PackTestElement>);
static_assert(kPackOps<PackTestElement>.isRelocatable);

// The members that have to be destroyed, and those that hold elements.
static_assert((kPackTestElementLayoutValue.destroyBits & packBit(PackTestElement::countBit)) == 0);
static_assert((kPackTestElementLayoutValue.destroyBits & packBit(PackTestElement::chordBit)) == 0);
static_assert((kPackTestElementLayoutValue.destroyBits & packBit(PackTestElement::textsBit)) != 0);
static_assert((kPackTestElementLayoutValue.settleBits & packBit(PackTestElement::textBit)) == 0);
static_assert((kPackTestElementLayoutValue.settleBits & packBit(PackTestElement::childBit)) != 0);
static_assert((kPackTestElementLayoutValue.settleBits & packBit(PackTestElement::leavesBit)) != 0);

TEST(StagedListsThatNeedSeveralChunks, Pack)
{
    const std::int64_t alive = PackTestCounted::alive;
    const std::int64_t live = packTestLive();
    bool good = true;
    {
        const PackTestShadow shadow = packTestLongShadow();
        const PackTestElement expected = packTestBuild(shadow);
        PackContext context;
        PackScratch scratch{context};
        good = packTestStage(scratch, shadow, 1) == expected;
        // The chunks are used again. This time there is another element in front, so
        // the members are at other places.
        PackStage outer{scratch, kPackTestElementLayout};
        outer.set<PackTestCounted>(PackTestElement::textBit, PackTestCounted{1});
        good = good && packTestStage(scratch, shadow, 2) == expected;
        outer.add<PackTestCounted>(PackTestElement::textsBit, PackTestCounted{2});
        PackTestElement element;
        PackParsing::build(element, outer);
        good = good && element.text()->value() == 1 && element.texts()[0].value() == 2;
    }
    CHECK(good);
    CHECK(packTestLive() == live);
    CHECK(PackTestCounted::alive == alive);
    CHECK(PackTestCounted::misplaced == 0);
}

// This is what happens when a document has an error in the middle.
TEST(StageThatIsNotBuiltDestroysItsMembers, Pack)
{
    const std::int64_t alive = PackTestCounted::alive;
    PackContext context;
    PackScratch scratch{context};
    const std::int64_t live = packTestLive();
    {
        PackStage outer{scratch, kPackTestElementLayout};
        outer.set<PackTestCounted>(PackTestElement::textBit, PackTestCounted{1});
        outer.set<PackTestLeaf>(PackTestElement::childBit,
                                packTestStage(scratch, {std::nullopt, std::nullopt, 0.5, false, "0"}));
        PackStage inner{scratch, kPackTestElementLayout};
        inner.add<PackTestCounted>(PackTestElement::textsBit, PackTestCounted{2});
        inner.set<PackTestOwner>(PackTestElement::ownerBit, PackTestOwner{3});
        inner.add<PackTestCounted>(PackTestElement::textsBit, PackTestCounted{4});
    }
    // The block of the child stays in the arena until the arena goes. The piece of
    // the arena that it is in is the only memory that is left.
    CHECK(packTestLive() - live == 1);
    CHECK(PackTestCounted::alive == alive);
    // The scratch is as good as new.
    CHECK(packTestStage(scratch, {'a', 1, 0.5, true, "2"}) ==
          packTestBuild(PackTestLeafShadow{'a', 1, 0.5, true, "2"}));
}

TEST(RandomStagesMatchOrdinaryMembers, Pack)
{
    constexpr unsigned seeds = 400;
    std::string failure;
    const std::int64_t alive = PackTestCounted::alive;
    const std::int64_t live = packTestLive();
    {
        PackContext context;
        PackScratch scratch{context};
        for (unsigned seed = 0; seed < seeds && failure.empty(); ++seed)
        {
            PackTestMutator mutator{seed};
            for (unsigned step = 0; step < seed % 60; ++step)
            {
                mutator.change();
            }
            const PackTestElement staged = packTestStage(scratch, mutator.shadow, seed);
            if (!packTestMatches(staged, mutator.shadow) || staged != packTestBuild(mutator.shadow) ||
                PackTestCounted::misplaced != 0)
            {
                failure = "seed " + std::to_string(seed);
            }
        }
    }
    CHECK(failure == "");
    CHECK(PackTestCounted::alive == alive);
    CHECK(packTestLive() == live);
}

// A packed block does not say which arena it is in, so a parent always takes it
// out, even one that uses the same arena.
TEST(StagedElementIsTakenOutOfTheArena, Pack)
{
    PackTestShadow shadow;
    shadow.child = PackTestLeafShadow{'c', std::nullopt, 0.5, false, "0"};
    shadow.leaves.push_back({'x', 1, 1.5, false, "0"});
    shadow.texts.push_back(4);
    const PackTestElement expected = packTestBuild(shadow);

    PackTestOuter outer;
    std::optional<PackTestOuter> sameArena;
    {
        PackContext context;
        PackScratch scratch{context};
        PackTestElement staged = packTestStage(scratch, shadow, 3);
        CHECK(packTestIsInArena(staged, kPackTestElementLayoutValue));
        CHECK(packTestIsInArena(*staged.child(), kPackTestLeafLayoutValue));
        CHECK(packTestIsInArena(staged.leaves()[0], kPackTestLeafLayoutValue));
        outer.setInner(staged);
        outer.addInner(std::move(staged));

        sameArena.emplace(context);
        sameArena->setInner(packTestStage(scratch, shadow, 4));
    }
    CHECK(packTestIsOutOfTheArena(*outer.inner()));
    CHECK(packTestIsOutOfTheArena(outer.inners()[0]));
    CHECK(packTestIsOutOfTheArena(*sameArena->inner()));
    CHECK(*outer.inner() == expected);
    CHECK(outer.inners()[0] == expected);
    CHECK(*sameArena->inner() == expected);
}

// An element that a parser built is in the arena, and so are its members. A setter
// opens it, and the open block does not know that arena. A parent without a
// context still has to take the members out of the arena, or they are lost with
// it.
//
// Until it is settled, such an open element does not keep the arena alive, so
// its context has to live until then. This test does not go there.
TEST(ChangedStagedElementLeavesNoBlockInTheArena, Pack)
{
    PackTestShadow shadow;
    shadow.child = PackTestLeafShadow{'c', std::nullopt, 0.5, false, "0"};
    shadow.leaves.push_back({'x', 1, 1.5, false, "0"});
    shadow.leaves.push_back({'y', 2, 2.5, true, "0"});
    shadow.texts = {4, 5};
    shadow.count = 9;
    const PackTestElement expected = packTestBuild(shadow);

    PackTestOuter outer;
    {
        PackContext context;
        PackScratch scratch{context};
        PackTestShadow staged = shadow;
        staged.count = 0;
        PackTestElement element = packTestStage(scratch, staged, 5);
        CHECK(packTestIsInArena(element, kPackTestElementLayoutValue));
        CHECK(packTestIsInArena(*element.child(), kPackTestLeafLayoutValue));
        element.setCount(9);
        CHECK(element.handle().isOpen());
        outer.setInner(std::move(element));
        outer.addInner(*outer.inner());
    }
    // The arena is gone. AddressSanitizer reports these reads if a block was
    // left in it.
    CHECK(packTestIsOutOfTheArena(*outer.inner()));
    CHECK(*outer.inner() == expected);
    CHECK(outer.inners()[0] == expected);
    CHECK(packTestMatches(*outer.inner(), shadow));
}

// --- Failing allocations ----------------------------------------------------

TEST(FailedCopyLeavesNothingBehind, Pack)
{
    // What an open copy of the full element allocates: the open block, the memory
    // of its two lists, three objects of Counted, one Owner, and the blocks of the
    // two leaves with a double.
    constexpr int ofAnOpenCopy = 9;
    const PackTestElement full = packTestFullElement();

    const int assigned = packTestFailEach(
        PackTestElement{}, full, [] { return packTestFullElement(); },
        [](PackTestElement &element, const PackTestElement &argument) { element = argument; });
    CHECK(assigned == ofAnOpenCopy);

    const int constructed = packTestFailEach(
        full, full, [] { return packTestFullElement(); },
        [](PackTestElement &, const PackTestElement &argument) { const PackTestElement copy{argument}; });
    CHECK(constructed == ofAnOpenCopy);

    // Assigning over an element that has members already.
    PackTestElement other;
    other.setText(PackTestCounted{1});
    const int replaced = packTestFailEach(
        other, full, [] { return packTestFullElement(); },
        [](PackTestElement &element, const PackTestElement &argument) { element = argument; });
    CHECK(replaced == ofAnOpenCopy);

    // A packed copy has one block instead of the open block and the lists.
    const int packed = packTestFailEach(
        full, full, [] { return packTestFullElement(); },
        [](PackTestElement &, const PackTestElement &argument) {
            const PackTestElement copy{kPackPackedCopy, argument};
        });
    CHECK(packed == ofAnOpenCopy - 2);

    // From a packed element, which is read in another way.
    const int fromPacked = packTestFailEach(
        full, full, [] { return packTestSealed(packTestFullElement()); },
        [](PackTestElement &, const PackTestElement &argument) {
            const PackTestElement open{argument};
            const PackTestElement packed{kPackPackedCopy, argument};
        });
    CHECK(fromPacked == 2 * ofAnOpenCopy - 2);
}

TEST(FailedSetterDoesNotChangeTheElement, Pack)
{
    PackTestElement withoutText = packTestFullElement();
    withoutText.setText(std::nullopt);
    const auto setText = [](PackTestElement &element, std::optional<PackTestCounted> &argument) {
        packSetOptional<PackTestCounted>(element.handle(), kPackTestElementLayoutValue, PackTestElement::textBit,
                                         std::move(argument));
    };
    const auto makeText = [] { return std::optional{PackTestCounted{2}}; };

    // An open element has a place for the value already.
    CHECK(packTestFailEach(withoutText, packTestFullElement(), makeText, setText) == 0);
    CHECK(packTestFailEach(packTestFullElement(), packTestFullElement(), makeText, setText) == 0);

    // A packed element has to be opened: the open block and the memory of its
    // two lists.
    const PackTestElement packed = packTestSealed(withoutText);
    CHECK(packTestFailEach(packed, packTestFullElement(), makeText, setText) == 3);

    // An empty element needs an open block.
    PackTestElement onlyText;
    onlyText.setText(PackTestCounted{2});
    CHECK(packTestFailEach(PackTestElement{}, onlyText, makeText, setText) == 1);
}

// A failure to open a packed element leaves it as it was, packed.
TEST(FailedOpeningKeepsThePackedBlock, Pack)
{
    for (int works = 0; works < 3; ++works)
    {
        PackTestElement element = packTestSealed(packTestFullElement());
        const std::byte *const block = element.handle().pointer();
        packReleaseFreeBlocks();
        bool failed = false;
        gPackTestFailAfter = works;
        try
        {
            element.setWeight(std::int16_t{8});
        }
        catch (const std::bad_alloc &)
        {
            failed = true;
        }
        gPackTestFailAfter = -1;
        CHECK(failed);
        CHECK(element.handle().pointer() == block);
        CHECK(element == packTestFullElement());
    }
}

TEST(FailedAppendDoesNotChangeTheElement, Pack)
{
    const PackTestElement start = packTestFullElement();

    // The leaf only has a letter, so it is packed into its handle, and the list
    // has room for it.
    PackTestElement expected = start;
    expected.addLeaf(packTestLeaf('z'));
    const auto addLeaf = [](PackTestElement &element, PackTestLeaf &argument) {
        packAdd<PackTestLeaf>(element.handle(), kPackTestElementLayoutValue, PackTestElement::leavesBit,
                              std::move(argument));
    };
    CHECK(packTestFailEach(start, expected, [] { return packTestLeaf('z'); }, addLeaf) == 0);
    // This one needs a block of its own.
    expected = start;
    expected.addLeaf(packTestWideLeaf(9.5));
    CHECK(packTestFailEach(start, expected, [] { return packTestWideLeaf(9.5); }, addLeaf) == 1);

    // The texts of the copy fill their memory, so the list has to grow. A text
    // is smaller with 4-byte pointers, and then there is room for one more.
    expected = start;
    expected.addText(PackTestCounted{8});
    const auto addText = [](PackTestElement &element, PackTestCounted &argument) {
        packAdd<PackTestCounted>(element.handle(), kPackTestElementLayoutValue, PackTestElement::textsBit,
                                 std::move(argument));
    };
    CHECK(
        packTestFailEach(start, expected, [] { return PackTestCounted{8}; }, addText) == (sizeof(void *) == 8 ? 1 : 0));

    // A packed element is opened first, which takes the open block and the
    // memory of the two lists.
    PackTestElement probe{kPackPackedCopy, start};
    PackTestCounted text{8};
    const std::int64_t ofAPackedStart = packTestAllocations([&probe, &text] { probe.addText(std::move(text)); });
    CHECK(ofAPackedStart >= 3);
    CHECK(packTestFailEach(
              packTestSealed(packTestFullElement()), expected, [] { return PackTestCounted{8}; }, addText) ==
          ofAPackedStart);
}

// The old items have to survive until the new memory is there.
TEST(FailedReplacementOfAListKeepsTheOldItems, Pack)
{
    const PackTestElement start = packTestFullElement();
    const std::vector<int> texts(30, 9);
    PackTestElement expected = start;
    expected.setTexts(packTestBuild(texts));
    const int allocations = packTestFailEach(
        start, expected, [&texts] { return packTestBuild(texts); },
        [](PackTestElement &element, std::vector<PackTestCounted> &argument) {
            packSetList<PackTestCounted>(element.handle(), kPackTestElementLayoutValue, PackTestElement::textsBit,
                                         std::move(argument));
        });
    CHECK(allocations == 1);
}

TEST(FailedSealLeavesTheElementOpen, Pack)
{
    const PackTestElement start = packTestFullElement();
    const int toTheAllocator = packTestFailEach(
        start, start, [] { return 0; }, [](PackTestElement &element, int) { PackParsing::seal(element, nullptr); });
    CHECK(toTheAllocator == 1);

    // The arena itself, and its first piece.
    const int toAnArena = packTestFailEach(
        start, start, [] { return PackContext{}; },
        [](PackTestElement &element, PackContext &context) { PackParsing::seal(element, context.arena()); });
    CHECK(toAnArena == 2);
}

// The element that the parent gets is open and has blocks in an arena, which have
// to be moved to the allocator.
struct PackTestWithContext
{
    PackContext context;
    PackTestElement element;
};

TEST(FailedSettleOutOfAnArena, Pack)
{
    PackTestOuter expected;
    expected.setInner(packTestElementWithout());
    const auto makeArgument = [] {
        PackTestWithContext argument;
        argument.element = packTestElementWith(argument.context);
        return argument;
    };
    // The open block of the parent, the blocks of 21 leaves with a double, and the
    // block of the child.
    const int intoAnEmptyParent = packTestFailEach(
        PackTestOuter{}, expected, makeArgument,
        [](PackTestOuter &outer, PackTestWithContext &argument) { outer.setInner(std::move(argument.element)); });
    CHECK(intoAnEmptyParent == 23);

    PackTestOuter open;
    open.setInner(PackTestElement{});
    const int intoAnOpenParent =
        packTestFailEach(open, expected, makeArgument, [](PackTestOuter &outer, PackTestWithContext &argument) {
            outer.setInner(std::move(argument.element));
        });
    CHECK(intoAnOpenParent == 22);
}

// What a staged build needs: a context, and the members.
struct PackTestStageArgument
{
    PackContext context;
    std::vector<PackTestCounted> texts;
};

// The arena, the first chunk of the scratch, the second one, and a piece of the
// arena for the block.
TEST(FailedStageLeavesNothingBehind, Pack)
{
    const std::vector<int> texts(600, 9);
    PackTestElement expected;
    expected.setText(PackTestCounted{1});
    expected.setTexts(packTestBuild(texts));
    const int allocations = packTestFailEach(
        PackTestElement{}, expected,
        [&texts] {
            PackTestStageArgument argument;
            argument.texts = packTestBuild(texts);
            argument.texts.emplace_back(1);
            return argument;
        },
        [](PackTestElement &element, PackTestStageArgument &argument) {
            PackScratch scratch{argument.context};
            PackStage stage{scratch, kPackTestElementLayout};
            for (std::size_t i = 0; i + 1 < argument.texts.size(); ++i)
            {
                stage.add<PackTestCounted>(PackTestElement::textsBit, std::move(argument.texts[i]));
            }
            stage.set<PackTestCounted>(PackTestElement::textBit, std::move(argument.texts.back()));
            PackParsing::build(element, stage);
        });
    CHECK(allocations == 4);
}

TEST(FailedBuildKeepsTheStage, Pack)
{
    PackContext context;
    PackScratch scratch{context};
    PackStage stage{scratch, kPackTestElementLayout};
    stage.set<PackTestCounted>(PackTestElement::textBit, PackTestCounted{1});
    PackTestElement element;
    bool failed = false;
    gPackTestFailAfter = 0;
    try
    {
        PackParsing::build(element, stage);
    }
    catch (const std::bad_alloc &)
    {
        failed = true;
    }
    gPackTestFailAfter = -1;
    CHECK(failed);
    CHECK(element.handle().isEmpty());
    PackParsing::build(element, stage);
    CHECK(element.text()->value() == 1);
}

// A list that cannot exist is refused before anything is allocated or changed.
TEST(ListThatIsTooLong, Pack)
{
    PackTestElement element = packTestFullElement();
    PackOpenHeader *const open = packOpened(element.handle(), kPackTestElementLayoutValue);
    CHECK_THROWS_AS((void)packReplaceList(open, kPackTestElementLayoutValue, PackTestElement::textsBit,
                                          std::numeric_limits<std::size_t>::max()),
                    std::bad_alloc);
    CHECK(element == packTestFullElement());
}

// --- Members that are kept in the block of another class ----------------------

// A class whose members can be kept in the block of a host. On its own it is an
// element like any other.
extern const PackLayout kPackTestPartLayout;

class PackTestPart final : public Packed<kPackTestPartLayout>
{
  public:
    using Packed::handle;
    using Packed::Packed;

    enum : unsigned
    {
        numberBit = 1,
        textBit,
        leafBit,
        markBit,
        kindBit, // Two flags hold a number from 0 to 3.
        kindHighBit,
        textsBit,
        leavesBit
    };

    void setNumber(std::int32_t value)
    {
        packSetRequired<std::int32_t>(handle(), kPackTestPartLayout, numberBit, std::move(value));
    }

    void setText(std::optional<PackTestCounted> value)
    {
        packSetOptional<PackTestCounted>(handle(), kPackTestPartLayout, textBit, std::move(value));
    }

    void setLeaf(std::optional<PackTestLeaf> value)
    {
        packSetOptional<PackTestLeaf>(handle(), kPackTestPartLayout, leafBit, std::move(value));
    }

    void setMark(bool value)
    {
        packSetFlag(handle(), kPackTestPartLayout, markBit, value);
    }

    void setKind(unsigned value)
    {
        packSetBits(handle(), kPackTestPartLayout, kindBit, 2, value);
    }

    void addText(PackTestCounted value)
    {
        packAdd<PackTestCounted>(handle(), kPackTestPartLayout, textsBit, std::move(value));
    }

    void addLeaf(PackTestLeaf value)
    {
        packAdd<PackTestLeaf>(handle(), kPackTestPartLayout, leavesBit, std::move(value));
    }
};

constexpr auto kPackTestPartFields =
    packFields({packRequiredValue<std::int32_t>(), packValue<PackTestCounted>(), packValue<PackTestLeaf>(), packFlag(),
                packFlag(), packFlag(), packList<PackTestCounted>(), packList<PackTestLeaf>()});
const PackLayout kPackTestPartLayout = packLayout(kPackTestPartFields);

// What reads a part: the part itself, or a host that has its members.
class PackTestPartView final : public PackView
{
  public:
    // The generated views keep this constructor private. The tests make views
    // with places that the elements here have.
    PackTestPartView(const PackHandle &handle MX_LIFETIMEBOUND, const PackPlace &place) noexcept
        : PackView{handle, place}
    {
    }

    const std::int32_t &number() const noexcept
    {
        return viewRequired<std::int32_t>(PackTestPart::numberBit);
    }

    OptRef<PackTestCounted> text() const noexcept
    {
        return viewOptional<PackTestCounted>(PackTestPart::textBit);
    }

    OptRef<PackTestLeaf> leaf() const noexcept
    {
        return viewOptional<PackTestLeaf>(PackTestPart::leafBit);
    }

    bool mark() const noexcept
    {
        return viewHas(PackTestPart::markBit);
    }

    unsigned kind() const noexcept
    {
        return viewBits(PackTestPart::kindBit, 2);
    }

    std::span<const PackTestCounted> texts() const noexcept
    {
        return viewSpan<PackTestCounted>(PackTestPart::textsBit);
    }

    std::span<const PackTestLeaf> leaves() const noexcept
    {
        return viewSpan<PackTestLeaf>(PackTestPart::leavesBit);
    }
};

// An element that keeps the members of a part between its own, in another order
// than the part has them.
extern const PackLayout kPackTestHostLayout;

class PackTestHost final : public Packed<kPackTestHostLayout>
{
  public:
    using Packed::handle;
    using Packed::Packed;

    enum : unsigned
    {
        partKindBit = 1,
        partKindHighBit,
        letterBit,
        partNumberBit,
        partTextBit,
        flagBit,
        partMarkBit,
        partLeafBit,
        ownTextBit,
        ownTextsBit,
        partLeavesBit,
        partTextsBit
    };

    PackTestPartView part() const noexcept;
    void setPart(PackTestPart value);

    OptRef<char> letter() const noexcept
    {
        return packOptional<char>(handle(), kPackTestHostLayout, letterBit);
    }

    OptRef<PackTestCounted> ownText() const noexcept
    {
        return packOptional<PackTestCounted>(handle(), kPackTestHostLayout, ownTextBit);
    }

    std::span<const PackTestCounted> ownTexts() const noexcept
    {
        return packSpan<PackTestCounted>(handle(), kPackTestHostLayout, ownTextsBit);
    }

    // Gives the host members of its own, around those of the part.
    void setOwn()
    {
        packSetOptional<char>(handle(), kPackTestHostLayout, letterBit, 'h');
        packSetFlag(handle(), kPackTestHostLayout, flagBit, true);
        packSetOptional<PackTestCounted>(handle(), kPackTestHostLayout, ownTextBit, PackTestCounted{70});
        packAdd<PackTestCounted>(handle(), kPackTestHostLayout, ownTextsBit, PackTestCounted{71});
    }

    bool hasOwn() const noexcept
    {
        return letter() == 'h' && packHas(handle(), kPackTestHostLayout, flagBit) && ownText() &&
               ownText()->value() == 70 && ownTexts().size() == 1 && ownTexts()[0].value() == 71;
    }
};

constexpr auto kPackTestHostFields = packFields(
    {packFlag(), packFlag(), packValue<char>(), packRequiredValue<std::int32_t>(), packValue<PackTestCounted>(),
     packFlag(), packFlag(), packValue<PackTestLeaf>(), packValue<PackTestCounted>(), packList<PackTestCounted>(),
     packList<PackTestLeaf>(), packList<PackTestCounted>()});
const PackLayout kPackTestHostLayout = packLayout(kPackTestHostFields);

// In the order of the bits of the part.
constexpr std::uint8_t kPackTestHostPartBits[] = {0,
                                                  PackTestHost::partNumberBit,
                                                  PackTestHost::partTextBit,
                                                  PackTestHost::partLeafBit,
                                                  PackTestHost::partMarkBit,
                                                  PackTestHost::partKindBit,
                                                  PackTestHost::partKindHighBit,
                                                  PackTestHost::partTextsBit,
                                                  PackTestHost::partLeavesBit};
const PackPlace kPackTestHostPartPlace =
    packPlace<kPackTestHostFields, kPackTestHostPartBits>(kPackTestHostLayout, nullptr);

// The place of a part in itself.
constexpr std::uint8_t kPackTestPartOwnBits[] = {0, 1, 2, 3, 4, 5, 6, 7, 8};
const PackPlace kPackTestPartOwnPlace =
    packPlace<kPackTestPartFields, kPackTestPartOwnBits>(kPackTestPartLayout, nullptr);

PackTestPartView PackTestHost::part() const noexcept
{
    return PackTestPartView{handle(), kPackTestHostPartPlace};
}

void PackTestHost::setPart(PackTestPart value)
{
    packMoveInto(handle(), kPackTestHostPartPlace, value.handle(), kPackTestPartLayout);
}

PackTestPart packTestPartOf(const PackTestHost &host)
{
    PackTestPart part;
    packCopyOut(part.handle(), kPackTestPartLayout, host.handle(), kPackTestHostPartPlace);
    return part;
}

// A part with every member. The leaves with a double need blocks of their own.
PackTestPart packTestFullPart(PackTestPart part = {})
{
    part.setNumber(7);
    part.setText(PackTestCounted{8});
    part.setLeaf(packTestWideLeaf(0.5));
    part.setMark(true);
    part.setKind(2);
    part.addText(PackTestCounted{9});
    part.addText(PackTestCounted{10});
    part.addLeaf(packTestWideLeaf(1.5));
    part.addLeaf(packTestLeaf('p'));
    return part;
}

// A part with other members than the full one, and without some.
PackTestPart packTestSmallPart()
{
    PackTestPart part;
    part.setText(PackTestCounted{20});
    part.setKind(1);
    part.addLeaf(packTestLeaf('s'));
    return part;
}

bool packTestIsFullPart(PackTestPartView part)
{
    return part.number() == 7 && part.text() && part.text()->value() == 8 && part.leaf() &&
           part.leaf()->wide() == 0.5 && part.mark() && part.kind() == 2 && part.texts().size() == 2 &&
           part.texts()[0].value() == 9 && part.texts()[1].value() == 10 && part.leaves().size() == 2 &&
           part.leaves()[0].wide() == 1.5 && part.leaves()[1].letter() == 'p';
}

bool packTestIsSmallPart(PackTestPartView part)
{
    return part.number() == 0 && part.text() && part.text()->value() == 20 && !part.leaf() && !part.mark() &&
           part.kind() == 1 && part.texts().empty() && part.leaves().size() == 1 && part.leaves()[0].letter() == 's';
}

bool packTestIsEmptyPart(PackTestPartView part)
{
    return part.number() == 0 && !part.text() && !part.leaf() && !part.mark() && part.kind() == 0 &&
           part.texts().empty() && part.leaves().empty();
}

TEST(ViewReadsAPartWhereverItsMembersAre, Pack)
{
    const PackTestPart part = packTestFullPart();
    CHECK(packTestIsFullPart(PackTestPartView{part.handle(), kPackTestPartOwnPlace}));
    const PackTestPart packed = packTestSealed(packTestFullPart());
    CHECK(packed.handle().isPacked());
    CHECK(packTestIsFullPart(PackTestPartView{packed.handle(), kPackTestPartOwnPlace}));
    CHECK(packTestIsEmptyPart(PackTestPartView{kPackEmptyHandle, kPackTestPartOwnPlace}));
    CHECK(packTestIsEmptyPart(PackTestPartView{kPackEmptyHandle, kPackTestHostPartPlace}));
    static_assert(sizeof(PackTestPartView) == 2 * sizeof(void *));
}

TEST(MovedPartIsReadThroughTheHost, Pack)
{
    const std::int64_t alive = PackTestCounted::alive;
    const std::int64_t live = packTestLive();
    for (const bool sealed : {false, true})
    {
        PackTestHost host;
        host.setOwn();
        if (sealed)
        {
            PackParsing::seal(host, nullptr);
        }
        host.setPart(sealed ? packTestSealed(packTestFullPart()) : packTestFullPart());
        CHECK(host.handle().isOpen());
        CHECK(packTestIsFullPart(host.part()));
        CHECK(host.hasOwn());

        // The view reads a packed host too, and a copy of the host.
        const PackTestHost copy{host};
        PackParsing::seal(host, nullptr);
        CHECK(host.handle().isPacked());
        CHECK(packTestIsFullPart(host.part()));
        CHECK(host.hasOwn());
        CHECK(packTestIsFullPart(copy.part()));
        CHECK(copy == host);

        // Another part takes the place, and nothing of the first one is left.
        host.setPart(packTestSmallPart());
        CHECK(packTestIsSmallPart(host.part()));
        CHECK(host.hasOwn());
        CHECK(!(copy == host));

        // A part without members clears the place.
        host.setPart(PackTestPart{});
        CHECK(packTestIsEmptyPart(host.part()));
        CHECK(host.hasOwn());
    }
    CHECK(PackTestCounted::alive == alive);
    CHECK(PackTestCounted::misplaced == 0);
    CHECK(packTestLive() == live);
}

// The functions of a place find each member where the layout of the host says it
// is, in every state that a host can be in.
bool packTestPlaceAgrees(const PackHandle &handle, const PackPlace &place, const PackLayout &own)
{
    const PackLayout &layout = *place.layout;
    bool agrees = true;
    for (unsigned bit = 1; bit <= own.fieldCount; ++bit)
    {
        const unsigned at = place.bits[bit];
        switch (layout.field(at).kind)
        {
        case PackKind::flag:
            agrees = agrees && place.finders[bit] == nullptr;
            break;
        case PackKind::value: {
            const PackItems found = place.finders[bit](handle);
            const std::byte *const expected = packFindBytes(handle, layout, at);
            agrees = agrees && found.first == expected && found.count == (expected != nullptr ? 1u : 0u);
            break;
        }
        case PackKind::list: {
            const PackItems found = place.finders[bit](handle);
            const PackItems expected = packItems(handle, layout, at);
            agrees = agrees && found.first == expected.first && found.count == expected.count;
            break;
        }
        }
    }
    return agrees;
}

TEST(PlaceFindsWhatTheLayoutSays, Pack)
{
    CHECK(kPackTestHostPartPlace.finders[0] == nullptr);
    CHECK(kPackTestPartOwnPlace.finders[0] == nullptr);

    // Empty, inline, open and packed hosts, with and without a part.
    PackTestHost empty;
    CHECK(packTestPlaceAgrees(empty.handle(), kPackTestHostPartPlace, kPackTestPartLayout));
    PackTestHost small;
    packSetOptional<char>(small.handle(), kPackTestHostLayout, PackTestHost::letterBit, 'x');
    PackParsing::seal(small, nullptr);
    CHECK(small.handle().isInline());
    CHECK(packTestPlaceAgrees(small.handle(), kPackTestHostPartPlace, kPackTestPartLayout));
    for (const bool full : {false, true})
    {
        PackTestHost host;
        host.setOwn();
        host.setPart(full ? packTestFullPart() : packTestSmallPart());
        CHECK(host.handle().isOpen());
        CHECK(packTestPlaceAgrees(host.handle(), kPackTestHostPartPlace, kPackTestPartLayout));
        PackParsing::seal(host, nullptr);
        CHECK(host.handle().isPacked());
        CHECK(packTestPlaceAgrees(host.handle(), kPackTestHostPartPlace, kPackTestPartLayout));
    }

    // The place of a part in itself.
    const PackTestPart open = packTestFullPart();
    CHECK(packTestPlaceAgrees(open.handle(), kPackTestPartOwnPlace, kPackTestPartLayout));
    const PackTestPart packed = packTestSealed(packTestFullPart());
    CHECK(packTestPlaceAgrees(packed.handle(), kPackTestPartOwnPlace, kPackTestPartLayout));
    CHECK(packTestPlaceAgrees(kPackEmptyHandle, kPackTestPartOwnPlace, kPackTestPartLayout));
}

TEST(MovingAPartLeavesItEmpty, Pack)
{
    PackTestPart part = packTestFullPart();
    PackTestHost host;
    packMoveInto(host.handle(), kPackTestHostPartPlace, part.handle(), kPackTestPartLayout);
    CHECK(packTestIsFullPart(host.part()));
    CHECK(packMask(part.handle(), kPackTestPartLayout) == 0);
    CHECK(part == PackTestPart{});

    // An empty part and an empty host: nothing happens, and nothing is allocated.
    PackTestHost empty;
    PackTestPart nothing;
    CHECK(packTestAllocations([&empty, &nothing] {
              packMoveInto(empty.handle(), kPackTestHostPartPlace, nothing.handle(), kPackTestPartLayout);
          }) == 0);
    CHECK(empty.handle().isEmpty());
}

TEST(CopiedOutPartIsEqualToTheOneThatWentIn, Pack)
{
    const std::int64_t alive = PackTestCounted::alive;
    {
        for (const bool sealed : {false, true})
        {
            PackTestHost host;
            host.setOwn();
            host.setPart(packTestFullPart());
            if (sealed)
            {
                PackParsing::seal(host, nullptr);
            }
            PackTestPart part = packTestPartOf(host);
            CHECK(part.handle().isOpen());
            CHECK(part == packTestFullPart());

            // The copy is independent of the host, and it can go back in.
            part.setText(PackTestCounted{30});
            CHECK(host.part().text()->value() == 8);
            host.setPart(std::move(part));
            CHECK(host.part().text()->value() == 30);
            CHECK(host.part().texts().size() == 2);
            CHECK(host.hasOwn());
        }
        PackTestHost without;
        without.setOwn();
        CHECK(packTestPartOf(without).handle().isEmpty());
    }
    CHECK(PackTestCounted::alive == alive);
}

TEST(PartWithTheContextOfItsHostStaysInTheArena, Pack)
{
    PackContext context;
    PackTestHost host{context};
    PackTestPart part = packTestFullPart(PackTestPart{context});
    CHECK(packTestAllocations([&host, &part] { host.setPart(std::move(part)); }) == 0);
    CHECK(packTestIsFullPart(host.part()));
    CHECK(packTestIsInArena(*host.part().leaf(), kPackTestLeafLayoutValue));
    CHECK(packTestIsInArena(host.part().leaves()[0], kPackTestLeafLayoutValue));

    // An empty host takes the arena of the part.
    PackTestHost late;
    late.setPart(packTestFullPart(PackTestPart{context}));
    CHECK(packArenaOf(late.handle()) == context.arenaIfAny());
    CHECK(packTestIsInArena(*late.part().leaf(), kPackTestLeafLayoutValue));
    CHECK(packTestIsFullPart(late.part()));
}

TEST(PartWithAnotherContextLeavesItsArena, Pack)
{
    const std::int64_t live = packTestLive();
    {
        // A host that has members already and does not have a context.
        PackTestHost host;
        host.setOwn();
        PackContext second;
        PackTestHost other{second};
        {
            PackContext first;
            host.setPart(packTestFullPart(PackTestPart{first}));
            other.setPart(packTestFullPart(PackTestPart{first}));

            // A part that was packed in the arena and opened again.
            PackTestPart packed = packTestFullPart(PackTestPart{first});
            PackParsing::seal(packed, first.arena());
            PackTestHost third;
            third.setOwn();
            third.setPart(std::move(packed));
            CHECK(!packTestIsInArena(*third.part().leaf(), kPackTestLeafLayoutValue));
            CHECK(packTestIsFullPart(third.part()));
        }
        CHECK(packArenaOf(host.handle()) == nullptr);
        CHECK(!packTestIsInArena(*host.part().leaf(), kPackTestLeafLayoutValue));
        CHECK(!packTestIsInArena(host.part().leaves()[0], kPackTestLeafLayoutValue));
        CHECK(packTestIsFullPart(host.part()));
        CHECK(host.hasOwn());

        // The members are in the arena of the new host, where they fit in.
        CHECK(packArenaOf(other.handle()) == second.arenaIfAny());
        CHECK(packTestIsFullPart(other.part()));
    }
    CHECK(packTestLive() == live);
}

TEST(NumberInSeveralFlags, Pack)
{
    PackTestHost host;
    for (unsigned kind = 0; kind < 4; ++kind)
    {
        packSetBits(host.handle(), kPackTestHostLayout, PackTestHost::partKindBit, 2, kind);
        CHECK(packBits(host.handle(), kPackTestHostLayout, PackTestHost::partKindBit, 2) == kind);
        CHECK(host.part().kind() == kind);
    }

    PackContext context;
    PackScratch scratch{context};
    PackStage stage{scratch, kPackTestHostLayout};
    stage.setBits(PackTestHost::partKindBit, 2, 3);
    stage.set<PackTestCounted>(PackTestHost::partTextBit, PackTestCounted{1});
    PackTestHost staged;
    PackParsing::build(staged, stage);
    CHECK(staged.part().kind() == 3);
    CHECK(staged.part().text()->value() == 1);
}

TEST(FailedMoveOfAPartChangesNothing, Pack)
{
    PackTestHost start;
    start.setOwn();
    start.setPart(packTestSmallPart());
    PackTestHost expected;
    expected.setOwn();
    expected.setPart(packTestFullPart());
    const auto setPart = [](PackTestHost &host, PackTestPart &part) {
        packMoveInto(host.handle(), kPackTestHostPartPlace, part.handle(), kPackTestPartLayout);
    };

    // Two open elements without a context: the members change hands.
    CHECK(packTestFailEach(start, expected, [] { return packTestFullPart(); }, setPart) == 0);

    // A packed part is opened first: its open block and its two lists.
    CHECK(packTestFailEach(start, expected, [] { return packTestSealed(packTestFullPart()); }, setPart) == 3);

    // A packed host is opened too: its open block and one list.
    CHECK(packTestFailEach(packTestSealed(start), expected, [] { return packTestFullPart(); }, setPart) >= 2);

    // A part with a context that the host does not have: the two leaves with a
    // double leave the arena.
    struct WithContext
    {
        PackContext context;
        PackTestPart part;
    };

    const auto makeWith = [] {
        WithContext made;
        made.part = packTestFullPart(PackTestPart{made.context});
        return made;
    };
    const auto setFrom = [](PackTestHost &host, WithContext &argument) {
        packMoveInto(host.handle(), kPackTestHostPartPlace, argument.part.handle(), kPackTestPartLayout);
    };
    CHECK(packTestFailEach(start, expected, makeWith, setFrom) == 2);
}

TEST(FailedCopyOfAPartLeavesNothingBehind, Pack)
{
    PackTestHost host;
    host.setOwn();
    host.setPart(packTestFullPart());
    // The open block, two lists, three objects of Counted and two leaves with a
    // double.
    const int made = packTestFailEach(
        PackTestPart{}, packTestFullPart(), [&host] { return PackTestHost{kPackPackedCopy, host}; },
        [](PackTestPart &part, const PackTestHost &from) {
            packCopyOut(part.handle(), kPackTestPartLayout, from.handle(), kPackTestHostPartPlace);
        });
    CHECK(made == 8);
}

// --- Writing a block from the members that were found once -----------------

// The functions that write the members of the test classes. A Counted is written
// as an element with its number, and a letter as an attribute of one character.

void packTestWriteCounted(const void *item, Emitter &out, const char *name)
{
    writeTextElement(out, name, formatInt(packObject<PackTestCounted>(item)->value()));
}

void packTestWriteLetter(const void *item, Emitter &out, const char *name)
{
    setAttribute(out, name, std::string_view{packObject<char>(item), 1});
}

std::string packTestWideText(double wide)
{
    std::ostringstream text;
    text << wide;
    return text.str();
}

void packTestWriteWide(const void *item, Emitter &out, const char *name)
{
    setAttribute(out, name, packTestWideText(*packObject<double>(item)));
}

// The serializers, as the generator writes them.

void packTestWriteLeaf(const PackTestLeaf &leaf, Emitter &out, const char *tag)
{
    out.start(tag);
    const PackLocated located{leaf.handle(), kPackTestLeafLayout};
    packWriteOptional<char, &packTestWriteLetter>(located, PackTestLeaf::letterBit, out, "letter");
    packWriteOptional<std::int32_t, &packWriteAttributeOf<std::int32_t>>(located, PackTestLeaf::numberBit, out,
                                                                         "number");
    packWriteOptional<double, &packTestWriteWide>(located, PackTestLeaf::wideBit, out, "wide");
    packWriteFlag(located, PackTestLeaf::markBit, out, "mark");
    packWriteRequired<Decimal, &packWriteTextElementOf<Decimal>>(located, PackTestLeaf::marginBit, out, "margin");
    out.end();
}

// A part, which `place` says where to find, in the order number, text, leaf,
// mark, texts, leaves.
void packTestWritePartAt(const PackLocated &located, const PackPlace &place, Emitter &out)
{
    assert(place.layout == &located.layout());
    packWriteRequired<std::int32_t, &packWriteTextElementOf<std::int32_t>>(located, place.bits[PackTestPart::numberBit],
                                                                           out, "number");
    packWriteOptional<PackTestCounted, &packTestWriteCounted>(located, place.bits[PackTestPart::textBit], out, "text");
    packWriteOptional<PackTestLeaf, &packWriteElementOf<PackTestLeaf, &packTestWriteLeaf>>(
        located, place.bits[PackTestPart::leafBit], out, "leaf");
    packWriteFlag(located, place.bits[PackTestPart::markBit], out, "mark");
    packWriteList<PackTestCounted, &packTestWriteCounted>(located, place.bits[PackTestPart::textsBit], out, "texts");
    packWriteList<PackTestLeaf, &packWriteElementOf<PackTestLeaf, &packTestWriteLeaf>>(
        located, place.bits[PackTestPart::leavesBit], out, "leaves");
}

// A part read as a choice: its kind says which one of text, leaf and texts is
// written, and a kind of 3 writes nothing.
void packTestWritePartChoiceAt(const PackLocated &located, const PackPlace &place, Emitter &out)
{
    assert(place.layout == &located.layout());
    switch (located.bits(place.bits[PackTestPart::kindBit], 2))
    {
    case 0:
        packWriteOptional<PackTestCounted, &packTestWriteCounted>(located, place.bits[PackTestPart::textBit], out,
                                                                  "text");
        break;
    case 1:
        packWriteOptional<PackTestLeaf, &packWriteElementOf<PackTestLeaf, &packTestWriteLeaf>>(
            located, place.bits[PackTestPart::leafBit], out, "leaf");
        break;
    case 2:
        packWriteList<PackTestCounted, &packTestWriteCounted>(located, place.bits[PackTestPart::textsBit], out,
                                                              "texts");
        break;
    default:
        break;
    }
}

// A host writes its part twice, once whole and once as a choice, between its own
// members. Its required list of Counted is written from a list box.
void packTestWriteHost(const PackTestHost &host, Emitter &out, const char *tag)
{
    out.start(tag);
    const PackLocated located{host.handle(), kPackTestHostLayout};
    packWriteOptional<char, &packTestWriteLetter>(located, PackTestHost::letterBit, out, "letter");
    packWriteOptional<PackTestCounted, &packTestWriteCounted>(located, PackTestHost::ownTextBit, out, "own");
    packTestWritePartAt(located, kPackTestHostPartPlace, out);
    packWriteFlag(located, PackTestHost::flagBit, out, "flag");
    packTestWritePartChoiceAt(located, kPackTestHostPartPlace, out);
    packWriteList<PackTestCounted, &packTestWriteCounted>(located, PackTestHost::ownTextsBit, out, "owns");
    out.end();
}

// The same, through the getters and the views, as the serializers were written
// before.

void packTestLeafByGetters(const PackTestLeaf &leaf, Emitter &out, const char *tag)
{
    out.start(tag);
    if (const auto letter = leaf.letter())
    {
        setAttribute(out, "letter", std::string_view{&*letter, 1});
    }
    if (const auto number = leaf.number())
    {
        setAttribute(out, "number", formatInt(*number));
    }
    if (const auto wide = leaf.wide())
    {
        setAttribute(out, "wide", packTestWideText(*wide));
    }
    if (leaf.mark())
    {
        out.start("mark");
        out.end();
    }
    writeTextElement(out, "margin", leaf.margin().toString());
    out.end();
}

void packTestPartByGetters(PackTestPartView part, Emitter &out)
{
    writeTextElement(out, "number", formatInt(part.number()));
    if (const auto text = part.text())
    {
        writeTextElement(out, "text", formatInt(text->value()));
    }
    if (const auto leaf = part.leaf())
    {
        packTestLeafByGetters(*leaf, out, "leaf");
    }
    if (part.mark())
    {
        out.start("mark");
        out.end();
    }
    for (const PackTestCounted &text : part.texts())
    {
        writeTextElement(out, "texts", formatInt(text.value()));
    }
    for (const PackTestLeaf &leaf : part.leaves())
    {
        packTestLeafByGetters(leaf, out, "leaves");
    }
}

void packTestPartChoiceByGetters(PackTestPartView part, Emitter &out)
{
    switch (part.kind())
    {
    case 0:
        if (const auto text = part.text())
        {
            writeTextElement(out, "text", formatInt(text->value()));
        }
        break;
    case 1:
        if (const auto leaf = part.leaf())
        {
            packTestLeafByGetters(*leaf, out, "leaf");
        }
        break;
    case 2:
        for (const PackTestCounted &text : part.texts())
        {
            writeTextElement(out, "texts", formatInt(text.value()));
        }
        break;
    default:
        break;
    }
}

void packTestHostByGetters(const PackTestHost &host, Emitter &out, const char *tag)
{
    out.start(tag);
    if (const auto letter = host.letter())
    {
        setAttribute(out, "letter", std::string_view{&*letter, 1});
    }
    if (const auto text = host.ownText())
    {
        writeTextElement(out, "own", formatInt(text->value()));
    }
    packTestPartByGetters(host.part(), out);
    if (packHas(host.handle(), kPackTestHostLayout, PackTestHost::flagBit))
    {
        out.start("flag");
        out.end();
    }
    packTestPartChoiceByGetters(host.part(), out);
    for (const PackTestCounted &text : host.ownTexts())
    {
        writeTextElement(out, "owns", formatInt(text.value()));
    }
    out.end();
}

// The text that `events` write, from the start of the first element.
std::string packTestWritten(const std::function<void(Emitter &)> &events)
{
    std::ostringstream stream;
    SerializeOptions options;
    options.write.flags = mx::xml::SaveFlags::raw;
    Emitter out{stream, options, DiagnosticHandler{}};
    events(out);
    CHECK(out.finish());
    return stream.str();
}

bool packTestLeafWritesAsByGetters(const PackTestLeaf &leaf)
{
    return packTestWritten([&leaf](Emitter &out) { packTestWriteLeaf(leaf, out, "leaf"); }) ==
           packTestWritten([&leaf](Emitter &out) { packTestLeafByGetters(leaf, out, "leaf"); });
}

bool packTestHostWritesAsByGetters(const PackTestHost &host)
{
    return packTestWritten([&host](Emitter &out) { packTestWriteHost(host, out, "host"); }) ==
           packTestWritten([&host](Emitter &out) { packTestHostByGetters(host, out, "host"); });
}

TEST(LocatedFindsWhatTheGettersFind, Pack)
{
    for (const bool sealed : {false, true})
    {
        PackTestHost host;
        host.setOwn();
        host.setPart(packTestFullPart());
        if (sealed)
        {
            PackParsing::seal(host, nullptr);
        }
        const PackLocated located{host.handle(), kPackTestHostLayout};
        CHECK(located.mask() == packMask(host.handle(), kPackTestHostLayout));
        for (unsigned bit = 1; bit <= kPackTestHostLayout.fieldCount; ++bit)
        {
            switch (kPackTestHostLayout.field(bit).kind)
            {
            case PackKind::flag:
                break;
            case PackKind::value:
                CHECK(located.has(bit));
                CHECK(located.at(bit) == packFindBytes(host.handle(), kPackTestHostLayout, bit));
                CHECK(located.count(bit) == 1);
                break;
            case PackKind::list: {
                const PackItems items = packItems(host.handle(), kPackTestHostLayout, bit);
                CHECK(located.has(bit));
                CHECK(located.at(bit) == items.first);
                CHECK(located.count(bit) == items.count);
                break;
            }
            }
        }
        CHECK(located.bits(PackTestHost::partKindBit, 2) == 2);
    }

    // Nothing is found in an empty element, and nothing is read from it.
    const PackLocated empty{kPackEmptyHandle, kPackTestHostLayout};
    CHECK(empty.mask() == 0);
}

TEST(WriterFindsTheMembersOfEveryKindOfBlock, Pack)
{
    // Empty: the required margin has its default.
    const PackTestLeaf empty;
    CHECK(empty.handle().isEmpty());
    CHECK(packTestWritten([&empty](Emitter &out) { packTestWriteLeaf(empty, out, "leaf"); }) ==
          "<leaf><margin>0</margin></leaf>");

    // Inline, packed and open, with members of each alignment.
    const PackTestLeaf small = packTestSealed(packTestLeaf('a'));
    CHECK(small.handle().isInline());
    CHECK(packTestWritten([&small](Emitter &out) { packTestWriteLeaf(small, out, "leaf"); }) ==
          "<leaf letter=\"a\"><margin>0</margin></leaf>");
    PackTestLeaf full;
    full.setLetter('b');
    full.setNumber(-3);
    full.setWide(2.5);
    full.setMark(true);
    full.setMargin(Decimal{1.25});
    CHECK(full.handle().isOpen());
    CHECK(packTestLeafWritesAsByGetters(full));
    CHECK(packTestWritten([&full](Emitter &out) { packTestWriteLeaf(full, out, "leaf"); }) ==
          "<leaf letter=\"b\" number=\"-3\" wide=\"2.5\"><mark/><margin>1.25</margin></leaf>");
    const PackTestLeaf packed = packTestSealed(PackTestLeaf{full});
    CHECK(packed.handle().isPacked());
    CHECK(packTestLeafWritesAsByGetters(packed));
    CHECK(packTestLeafWritesAsByGetters(packTestSealed(packTestWideLeaf(0.5))));
}

TEST(WriterWritesAFlattenedPartWhereverItsMembersAre, Pack)
{
    const PackTestHost empty;
    CHECK(packTestHostWritesAsByGetters(empty));
    CHECK(packTestWritten([&empty](Emitter &out) { packTestWriteHost(empty, out, "host"); }) ==
          "<host><number>0</number></host>");

    PackTestHost small;
    packSetOptional<char>(small.handle(), kPackTestHostLayout, PackTestHost::letterBit, 'x');
    PackParsing::seal(small, nullptr);
    CHECK(small.handle().isInline());
    CHECK(packTestHostWritesAsByGetters(small));

    for (const bool own : {false, true})
    {
        for (const bool full : {false, true})
        {
            PackTestHost host;
            if (own)
            {
                host.setOwn();
            }
            host.setPart(full ? packTestFullPart() : packTestSmallPart());
            CHECK(host.handle().isOpen());
            CHECK(packTestHostWritesAsByGetters(host));
            PackParsing::seal(host, nullptr);
            CHECK(host.handle().isPacked());
            CHECK(packTestHostWritesAsByGetters(host));
        }
    }

    // The full part, written whole and then as a choice of kind 2.
    PackTestHost host;
    host.setPart(packTestFullPart());
    CHECK(packTestWritten([&host](Emitter &out) { packTestWriteHost(host, out, "host"); }) ==
          "<host><number>7</number><text>8</text><leaf wide=\"0.5\"><margin>0</margin></leaf><mark/>"
          "<texts>9</texts><texts>10</texts><leaves wide=\"1.5\"><margin>0</margin></leaves>"
          "<leaves letter=\"p\"><margin>0</margin></leaves><texts>9</texts><texts>10</texts></host>");
}

TEST(WriterWritesOnlyTheAlternativeOfAChoice, Pack)
{
    for (unsigned kind = 0; kind < 4; ++kind)
    {
        PackTestPart part = packTestFullPart();
        part.setKind(kind);
        for (const bool sealed : {false, true})
        {
            if (sealed)
            {
                PackParsing::seal(part, nullptr);
            }
            const PackTestPartView view{part.handle(), kPackTestPartOwnPlace};
            const std::string written = packTestWritten([&part](Emitter &out) {
                out.start("part");
                const PackLocated located{part.handle(), kPackTestPartLayout};
                packTestWritePartChoiceAt(located, kPackTestPartOwnPlace, out);
                out.end();
            });
            CHECK(written == packTestWritten([view](Emitter &out) {
                      out.start("part");
                      packTestPartChoiceByGetters(view, out);
                      out.end();
                  }));
            CHECK((written == "<part/>") == (kind == 3));
        }
    }
}

TEST(WriterReadsAPartOnItsOwn, Pack)
{
    for (const bool sealed : {false, true})
    {
        const PackTestPart part = sealed ? packTestSealed(packTestFullPart()) : packTestFullPart();
        CHECK(packTestWritten([&part](Emitter &out) {
                  out.start("part");
                  const PackLocated located{part.handle(), kPackTestPartLayout};
                  packTestWritePartAt(located, kPackTestPartOwnPlace, out);
                  out.end();
              }) == packTestWritten([&part](Emitter &out) {
                  out.start("part");
                  packTestPartByGetters(PackTestPartView{part.handle(), kPackTestPartOwnPlace}, out);
                  out.end();
              }));
    }
}

TEST(WriterGivesARequiredListThatIsAbsentOneItem, Pack)
{
    // Absent; open with two items; packed with two items; and open again after
    // its items were taken away, which clears its bit.
    for (int state = 0; state < 4; ++state)
    {
        PackTestAtLeastOne element;
        if (state != 0)
        {
            element.addNeeded(Decimal{5.0});
            element.addNeeded(Decimal{6.0});
        }
        if (state == 2)
        {
            PackParsing::seal(element, nullptr);
        }
        if (state == 3)
        {
            element.setNeeded(OneOrMore<Decimal>{});
        }
        const std::string written = packTestWritten([&element](Emitter &out) {
            out.start("e");
            const PackLocated located{element.handle(), kPackTestAtLeastOneLayout};
            packWriteRequiredList<Decimal, &packWriteTextElementOf<Decimal>>(located, 1, out, "n");
            out.end();
        });
        const std::string byGetter = packTestWritten([&element](Emitter &out) {
            out.start("e");
            for (const Decimal &item : element.needed())
            {
                writeTextElement(out, "n", item.toString());
            }
            out.end();
        });
        CHECK(written == byGetter);
        const bool hasItems = state == 1 || state == 2;
        CHECK(written == (hasItems ? "<e><n>5</n><n>6</n></e>" : "<e><n>0</n></e>"));
    }
}
