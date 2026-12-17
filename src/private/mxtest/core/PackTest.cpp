// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Tests for the storage of elements (mx/core/Pack.h and mx/core/PackStage.h). The
// element classes here are written by hand, in the way that the code generator
// would write them.
//
// The memory of a block is managed by hand, so many mistakes would not show up
// in what a getter returns. Three things help to find them. The test types count
// their objects and notice when they were moved as bytes. This file replaces
// operator new and delete to count allocations and to make one fail. And `make
// core-unit-sanitize` runs the tests under AddressSanitizer, which finds reads
// and writes outside of a block.

#include "mxtest/core/PackTestHelp.h"

#include "cpul/cpulTestHarness.h"

#include "mx/core/Decimal.h"
#include "mx/core/OptRef.h"
#include "mx/core/Pack.h"
#include "mx/core/PackStage.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <new>
#include <optional>
#include <random>
#include <span>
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

// A small element. It is inline unless it has the double.
extern const PackLayout kPackTestLeafLayout;

class PackTestLeaf : public Packed<kPackTestLeafLayout>
{
  public:
    using Packed::handle;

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

constexpr PackField kPackTestLeafFields[] = {packValue<char>(), packValue<std::int32_t>(), packValue<double>(),
                                             packFlag(), packRequiredValue<Decimal>()};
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
    packSetFlags(handle(), kPackTestLeafLayoutValue, packBit(markBit), value ? packBit(markBit) : 0);
}

const Decimal &PackTestLeaf::margin() const noexcept
{
    return packRequired<Decimal>(handle(), kPackTestLeafLayoutValue, marginBit);
}

void PackTestLeaf::setMargin(Decimal value)
{
    packSetRequired<Decimal>(handle(), kPackTestLeafLayoutValue, marginBit, std::move(value));
}

// An element with a member of every kind, and with two lists, so that one has to
// move when the other changes its length. The hint is not a multiple of 16 on purpose:
// the layout has to round it up, or the capacities would be wrong.
extern const PackLayout kPackTestElementLayout;

class PackTestElement final : public Packed<kPackTestElementLayout>
{
  public:
    using Packed::handle;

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

constexpr PackField kPackTestElementFields[] = {packRequiredValue<std::int32_t>(),
                                                packValue<PackTestCounted>(),
                                                packValue<PackTestLeaf>(),
                                                packRequiredValue<PackTestLeaf>(),
                                                packFlag(),
                                                packValue<PackTestOwner>(),
                                                packValue<std::int16_t>(),
                                                packFlag(),
                                                packFlag(),
                                                packRequiredValue<Decimal>(),
                                                packList<PackTestLeaf>(),
                                                packList<PackTestCounted>()};
constexpr PackLayout kPackTestElementLayoutValue = packLayout(kPackTestElementFields, 100);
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
    packSetFlags(handle(), kPackTestElementLayoutValue, packBit(chordBit), value ? packBit(chordBit) : 0);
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
    return packKind(handle(), kPackTestElementLayoutValue, kindBit, 2);
}

void PackTestElement::setKind(unsigned value)
{
    packSetKind(handle(), kPackTestElementLayoutValue, kindBit, 2, value);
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

// An element that only has a list of bytes, so that a test can give its block any
// size from 17 bytes up: 1 for the mask, 7 unused, 8 for the header, and the
// items.
extern const PackLayout kPackTestBytesLayout;

class PackTestBytes final : public Packed<kPackTestBytesLayout>
{
  public:
    using Packed::handle;

    std::span<const std::uint8_t> items() const noexcept;
    void add(std::uint8_t value);
};

constexpr PackField kPackTestBytesFields[] = {packList<std::uint8_t>()};
constexpr PackLayout kPackTestBytesLayoutValue = packLayout(kPackTestBytesFields, 112);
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

// True when the block has no room that it may grow into.
template <typename Element> bool packTestIsExact(const Element &element, const PackLayout &layout)
{
    return element.handle().isHeap() && (packLoadMask(element.handle().block(), layout) & kPackTag) != 0;
}

PackTestLeaf packTestLeaf(char letter)
{
    PackTestLeaf leaf;
    leaf.setLetter(letter);
    return leaf;
}

// --- Layouts and capacities -------------------------------------------------

constexpr PackField kPackTestPlainFields[] = {packValue<std::uint8_t>(),  packValue<double>(),
                                              packValue<std::uint16_t>(), packFlag(),
                                              packValue<std::uint32_t>(), packList<std::uint16_t>()};
constexpr PackLayout kPackTestPlainLayout = packLayout(kPackTestPlainFields);

TEST(LayoutOfAClass, Pack)
{
    CHECK(kPackTestPlainLayout.fieldCount == 6);
    CHECK(kPackTestPlainLayout.maskBytes == 1);
    CHECK(kPackTestPlainLayout.hint == 0);
    // Bits 1, 2, 3 and 5 are values, 4 is the flag and 6 is the list.
    CHECK(kPackTestPlainLayout.valueBits == 0b0101110);
    CHECK(kPackTestPlainLayout.listBits == 0b1000000);
    CHECK(kPackTestPlainLayout.inlineBits == 0b0111110);

    // Counted and Owner cannot be in an inline block, and neither can a child
    // element, which may have a pointer.
    constexpr PackMask notInline = packBit(PackTestElement::textBit) | packBit(PackTestElement::childBit) |
                                   packBit(PackTestElement::neededBit) | packBit(PackTestElement::ownerBit);
    CHECK((kPackTestElementLayoutValue.inlineBits & notInline) == 0);
    CHECK(kPackTestElementLayoutValue.maskBytes == 2);
    CHECK(kPackTestElementLayoutValue.hint == 112);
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

// A mask has to have room for the members and the tag.
static_assert(packLayout(kPackTestFlags<7>.all).maskBytes == 1);
static_assert(packLayout(kPackTestFlags<8>.all).maskBytes == 2);
static_assert(packLayout(kPackTestFlags<15>.all).maskBytes == 2);
static_assert(packLayout(kPackTestFlags<16>.all).maskBytes == 4);
static_assert(packLayout(kPackTestFlags<31>.all).maskBytes == 4);
static_assert(packLayout(kPackTestFlags<32>.all).maskBytes == 8);
static_assert(packLayout(kPackTestFlags<63>.all).maskBytes == 8);

TEST(PlaceOfAValueForEveryMask, Pack)
{
    constexpr unsigned fieldCount = 5;
    constexpr std::array<std::size_t, fieldCount> sizes = {1, 8, 2, 0, 4};
    bool good = true;
    for (PackMask mask = 0; mask < 64; mask += 2)
    {
        std::size_t end = 1;
        for (unsigned bit = 1; bit <= fieldCount; ++bit)
        {
            const std::size_t size = sizes[bit - 1];
            if (size == 0)
            {
                continue;
            }
            std::size_t place = end;
            while (place % size != 0)
            {
                ++place;
            }
            good = good && packValueOffset(mask, kPackTestPlainLayout, bit) == place;
            if ((mask & packBit(bit)) != 0)
            {
                end = place + size;
            }
        }
        good = good && packValueEnd(mask, kPackTestPlainLayout) == end;
    }
    CHECK(good);
}

TEST(CapacitySteps, Pack)
{
    CHECK(packSizeClass(1) == 16);
    CHECK(packSizeClass(16) == 16);
    CHECK(packSizeClass(17) == 32);
    CHECK(packSizeClass(64) == 64);
    CHECK(packSizeClass(65) == 96);
    CHECK(packSizeClass(97) == 144);
    // Where the next step would not fit in a size_t, the size is its own step.
    constexpr std::size_t huge = std::numeric_limits<std::size_t>::max() - 100;
    CHECK(packSizeClass(huge) == huge);

    // The first block has the capacity of the hint, and larger ones use the
    // steps.
    CHECK(packCapacity(3, kPackTestElementLayoutValue) == 112);
    CHECK(packCapacity(112, kPackTestElementLayoutValue) == 112);
    CHECK(packCapacity(113, kPackTestElementLayoutValue) == 144);
}

// A block does not store its capacity, which is only safe with these two
// properties. Pack.h explains why, at packCapacity.
TEST(CapacityCanBeWorkedOutAgain, Pack)
{
    constexpr std::array<PackLayout, 8> layouts = {
        packLayout(kPackTestPlainFields, 0),   packLayout(kPackTestPlainFields, 1),
        packLayout(kPackTestPlainFields, 40),  packLayout(kPackTestPlainFields, 64),
        packLayout(kPackTestPlainFields, 100), packLayout(kPackTestPlainFields, 105),
        packLayout(kPackTestPlainFields, 200), packLayout(kPackTestPlainFields, 1000)};
    bool good = true;
    for (const PackLayout &layout : layouts)
    {
        std::size_t last = 0;
        for (std::size_t size = 1; size < 3000; ++size)
        {
            const std::size_t capacity = packCapacity(size, layout);
            good = good && capacity >= size && capacity >= last;
            good = good && packCapacity(capacity, layout) == capacity;
            last = capacity;
        }
    }
    CHECK(good);
}

// --- The states of the handle -----------------------------------------------

TEST(StatesOfTheHandle, Pack)
{
    PackTestLeaf leaf;
    CHECK(leaf.handle().isEmpty());
    CHECK(!leaf.handle().isInline());
    CHECK(!leaf.handle().isHeap());
    CHECK(leaf.handle().block() == nullptr);
    CHECK(!leaf.letter());
    CHECK(!leaf.mark());

    // The mask, the letter, two unused bytes, and the number: 8 bytes. The number
    // comes first, so the letter has to go in front of it.
    leaf.setNumber(70000);
    leaf.setLetter('a');
    leaf.setMark(true);
    CHECK(leaf.handle().isInline());
    CHECK(!leaf.handle().isEmpty());
    CHECK(!leaf.handle().isHeap());
    CHECK(leaf.letter() == 'a');
    CHECK(leaf.number() == 70000);
    CHECK(leaf.mark());

    // Removing the last member makes the element empty again.
    leaf.setLetter(std::nullopt);
    CHECK(leaf.number() == 70000);
    leaf.setNumber(std::nullopt);
    CHECK(leaf.mark());
    leaf.setMark(false);
    CHECK(leaf.handle().isEmpty());
    CHECK(leaf == PackTestLeaf{});
}

TEST(InlineElementsDoNotAllocate, Pack)
{
    PackTestLeaf leaf;
    PackTestLeaf copy;
    const std::int64_t allocations = packTestAllocations([&leaf, &copy] {
        leaf.setLetter('a');
        leaf.setNumber(5);
        leaf.setMark(true);
        copy = leaf;
        leaf.setLetter(std::nullopt);
    });
    CHECK(allocations == 0);
    CHECK(copy.letter() == 'a');
    CHECK(copy.number() == 5);
    CHECK(leaf.number() == 5);
}

TEST(FromInlineToTheHeapAndBack, Pack)
{
    PackTestLeaf leaf;
    leaf.setLetter('a');
    leaf.setMark(true);
    const std::int64_t before = gPackTestLive;

    leaf.setWide(2.5);
    const std::int64_t onHeap = gPackTestLive - before;
    CHECK(onHeap == 1);
    CHECK(leaf.handle().isHeap());
    CHECK(leaf.letter() == 'a');
    CHECK(leaf.mark());
    CHECK(leaf.wide() == 2.5);

    // Without the double the block would fit in the handle, but it stays where it
    // is until the element is handed to a parent or copied.
    leaf.setWide(std::nullopt);
    CHECK(leaf.handle().isHeap());
    const PackTestLeaf copy = leaf;
    CHECK(copy.handle().isInline());
    CHECK(copy == leaf);

    leaf.packTrimForParent();
    CHECK(leaf.handle().isInline());
    CHECK(leaf == copy);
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

constexpr PackField kPackTestSmallFields[] = {packValue<char>(), packValue<PackTestSmall>()};
constexpr PackLayout kPackTestSmallLayoutValue = packLayout(kPackTestSmallFields);
extern const PackLayout kPackTestSmallLayout;
const PackLayout kPackTestSmallLayout = kPackTestSmallLayoutValue;

class PackTestSmallHolder final : public Packed<kPackTestSmallLayout>
{
  public:
    using Packed::handle;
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
                CHECK(element.handle().isInline());
            }
            packSet<PackTestSmall>(element.handle(), kPackTestSmallLayoutValue, 2, PackTestSmall{});
            CHECK(element.handle().isHeap());
            element.packTrimForParent();
            CHECK(element.handle().isHeap());
            const PackTestSmallHolder copy = element;
            CHECK(copy.handle().isHeap());
            CHECK(copy == element);
            CHECK(PackTestSmall::alive == 2);
        }
        CHECK(PackTestSmall::alive == 0);
    }
}

// Only the flag is left in the heap block, and then nothing.
TEST(HeapBlockIsFreedWithItsLastMember, Pack)
{
    PackTestLeaf leaf;
    const std::int64_t before = gPackTestLive;
    leaf.setWide(2.5);
    leaf.setMark(true);
    leaf.setWide(std::nullopt);
    const bool keptTheFlag = leaf.mark() && leaf.handle().isHeap();
    leaf.setMark(false);
    const std::int64_t after = gPackTestLive;
    CHECK(keptTheFlag);
    CHECK(leaf.handle().isEmpty());
    CHECK(after == before);
}

// --- Growing and trimming ---------------------------------------------------

TEST(MembersAddedInOrderDoNotMove, Pack)
{
    PackTestElement element;
    element.setText(PackTestCounted{1});
    const std::byte *const block = element.handle().block();

    PackTestLeaf leaf = packTestLeaf('a');
    const std::int64_t allocations = packTestAllocations([&element, &leaf] {
        element.setNeeded(leaf);
        element.setChord(true);
        element.setWeight(std::int16_t{9});
        element.addLeaf(leaf);
        element.addLeaf(leaf);
        element.addLeaf(leaf);
    });
    CHECK(allocations == 0);
    CHECK(element.handle().block() == block);
    CHECK(element.text()->value() == 1);
    CHECK(element.leaves().size() == 3);
    CHECK(element.leaves()[2] == leaf);
}

TEST(BlockGrowsPastTheHint, Pack)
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
    // The capacities are 112, 144, 224, 336, 512, 768 and 1152.
    CHECK(allocations == 7);
}

// A block is replaced with an exact one when that saves 48 bytes. The capacity is
// 112 here, so that is at a size of 64, which is 48 items.
TEST(TrimSavesAtLeast48Bytes, Pack)
{
    for (const bool worthIt : {true, false})
    {
        const std::size_t count = worthIt ? 48 : 49;
        PackTestBytes bytes;
        for (std::size_t i = 0; i < count; ++i)
        {
            bytes.add(static_cast<std::uint8_t>(i));
        }
        CHECK(!packTestIsExact(bytes, kPackTestBytesLayoutValue));
        const PackTestBytes copy = bytes;
        const std::byte *const block = bytes.handle().block();

        const std::int64_t allocations = packTestAllocations([&bytes] { bytes.packTrimForParent(); });
        CHECK(allocations == (worthIt ? 1 : 0));
        CHECK((bytes.handle().block() != block) == worthIt);
        CHECK(packTestIsExact(bytes, kPackTestBytesLayoutValue));
        CHECK(bytes == copy);

        // The block counts as full now, and a second trim does not do anything.
        CHECK(packTestAllocations([&bytes] { bytes.packTrimForParent(); }) == 0);
        bytes.add(1);
        CHECK(!packTestIsExact(bytes, kPackTestBytesLayoutValue));
        CHECK(bytes.items().size() == count + 1);
    }
}

TEST(ChildIsTrimmedWhenItGetsAParent, Pack)
{
    PackTestLeaf leaf;
    leaf.setWide(2.5);
    leaf.setLetter('a');
    leaf.setWide(std::nullopt);
    CHECK(leaf.handle().isHeap());

    PackTestElement element;
    element.setChild(std::move(leaf));
    CHECK(element.child()->handle().isInline());
    CHECK(element.child()->letter() == 'a');

    for (const bool add : {true, false})
    {
        PackTestLeaf item;
        item.setWide(2.5);
        item.setLetter('b');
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
}

// --- Members ----------------------------------------------------------------

TEST(RequiredMemberWithItsDefaultIsNotStored, Pack)
{
    PackTestElement element;
    CHECK(element.count() == 0);
    CHECK(element.needed() == PackTestLeaf{});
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
    CHECK(element == PackTestElement{});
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
    plain.setTexts({PackTestCounted{6}});
    CHECK(zeros != plain);
    CHECK(plain != zeros);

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
    CHECK(!packIsDefault(packTestLeaf('a')));
    // A leaf that has lost its content is empty again.
    PackTestLeaf leaf = packTestLeaf('a');
    leaf.setLetter(std::nullopt);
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

    std::span<const Decimal> needed() const noexcept;
    void addNeeded(Decimal value);
    void setNeeded(OneOrMore<Decimal> value);
    std::span<const PackTestCounted> texts() const noexcept;
    void addText(PackTestCounted value);
};

constexpr PackField kPackTestAtLeastOneFields[] = {packRequiredList<Decimal>(), packList<PackTestCounted>()};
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
    CHECK(element.handle().isEmpty());
    element.addNeeded(Decimal{7.0});
    CHECK(element.needed().size() == 1);

    // An item that has the default value is an item like any other.
    element.setNeeded(OneOrMore<Decimal>{Decimal::parse("0.00")});
    CHECK(element.needed()[0].toString() == "0.00");
    element.addNeeded(Decimal{7.0});
    CHECK(element.needed().size() == 2);
}

TEST(AbsentRequiredListIsEqualToOneDefaultItem, Pack)
{
    const PackTestAtLeastOne absent;
    PackTestAtLeastOne one;
    one.addNeeded(Decimal{});
    CHECK(absent == one);
    CHECK(one == absent);

    PackTestAtLeastOne two = one;
    two.addNeeded(Decimal{});
    CHECK(absent != two);
    CHECK(two != absent);
    CHECK(one != two);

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
            element.packTrimForParent();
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

TEST(KindInFlags, Pack)
{
    PackTestElement element;
    for (const unsigned kind : {3u, 1u, 2u, 0u})
    {
        element.setKind(kind);
        CHECK(element.kind() == kind);
    }
    CHECK(element.handle().isEmpty());

    // The kind does not disturb the flag next to it or the other members.
    element.setText(PackTestCounted{4});
    element.setChord(true);
    const std::byte *const block = element.handle().block();
    for (const unsigned kind : {1u, 2u, 3u, 0u})
    {
        element.setKind(kind);
        CHECK(element.kind() == kind);
        CHECK(element.chord());
        CHECK(element.text()->value() == 4);
    }
    CHECK(element.handle().block() == block);
}

// The first list changes its length, so the second one has to move both ways.
TEST(ReplaceAListBeforeAnotherList, Pack)
{
    PackTestElement element;
    element.setCount(3);
    element.addText(PackTestCounted{10});
    element.addText(PackTestCounted{11});
    for (const std::size_t count : {1u, 5u, 2u, 2u, 40u, 1u, 0u, 3u})
    {
        element.setLeaves(std::vector<PackTestLeaf>(count, packTestLeaf('x')));
        CHECK(element.count() == 3);
        CHECK(element.leaves().size() == count);
        for (const PackTestLeaf &leaf : element.leaves())
        {
            CHECK(leaf.letter() == 'x');
        }
        CHECK(element.texts().size() == 2);
        CHECK(element.texts()[0].value() == 10);
        CHECK(element.texts()[1].value() == 11);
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
    {
        PackTestElement element;
        element.setText(PackTestCounted{1});
        element.setOwner(PackTestOwner{2});
        element.setWeight(std::int16_t{3});
        element.setChord(true);
        element.addLeaf(packTestLeaf('a'));
        element.addText(PackTestCounted{4});
        packEraseAll(element.handle(), kPackTestElementLayoutValue,
                     packBit(PackTestElement::textBit) | packBit(PackTestElement::chordBit) |
                         packBit(PackTestElement::leavesBit) | packBit(PackTestElement::childBit));
        CHECK(!element.text());
        CHECK(!element.chord());
        CHECK(element.leaves().empty());
        CHECK(element.owner()->value() == 2);
        CHECK(element.weight() == std::int16_t{3});
        CHECK(element.texts().size() == 1);
        CHECK(element.texts()[0].value() == 4);

        packEraseAll(element.handle(), kPackTestElementLayoutValue, ~kPackTag);
        CHECK(element.handle().isEmpty());
    }
    CHECK(PackTestCounted::alive == alive);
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
};

constexpr PackTestFields<63> kPackTestWideFields = packTestWideFields();
constexpr PackLayout kPackTestWideLayoutValue = packLayout(kPackTestWideFields.all);
const PackLayout kPackTestWideLayout = kPackTestWideLayoutValue;

TEST(ClassWith63Members, Pack)
{
    constexpr const PackLayout &layout = kPackTestWideLayout;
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

    bool good = true;
    for (unsigned bit = 1; bit <= values; ++bit)
    {
        good = good && packOptional<std::uint8_t>(element.handle(), layout, bit) == static_cast<std::uint8_t>(bit);
    }
    CHECK(good);

    for (unsigned bit = 1; bit <= values; bit += 2)
    {
        packErase(element.handle(), layout, bit);
    }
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

// Values of one byte fill each block to its last byte, so a check for room that is
// off by one would write past the end.
TEST(ValuesFillABlockToItsLastByte, Pack)
{
    constexpr const PackLayout &layout = kPackTestWideLayout;
    constexpr unsigned values = 62;

    PackTestWide element;
    const std::int64_t allocations = packTestAllocations([&element] {
        for (unsigned bit = 1; bit <= values; ++bit)
        {
            packSet<std::uint8_t>(element.handle(), layout, bit, static_cast<std::uint8_t>(bit));
        }
    });
    // The mask takes 8 bytes and the values 62. The capacities are 16, 32, 48, 64
    // and 96.
    CHECK(allocations == 5);

    bool good = true;
    for (unsigned bit = 1; bit <= values; ++bit)
    {
        good = good && packOptional<std::uint8_t>(element.handle(), layout, bit) == static_cast<std::uint8_t>(bit);
    }
    CHECK(good);
}

// --- Copies, moves and equality ---------------------------------------------

PackTestElement packTestFullElement()
{
    PackTestLeaf wideLeaf;
    wideLeaf.setWide(0.5);

    PackTestElement element;
    element.setCount(1);
    element.setText(PackTestCounted{2});
    element.setChild(wideLeaf);
    element.setNeeded(packTestLeaf('n'));
    element.setChord(true);
    element.setOwner(PackTestOwner{3});
    element.setWeight(std::int16_t{4});
    element.setKind(2);
    element.addLeaf(wideLeaf);
    element.addLeaf(packTestLeaf('l'));
    element.addText(PackTestCounted{5});
    element.addText(PackTestCounted{6});
    return element;
}

TEST(CopyIsDeepAndExact, Pack)
{
    const PackTestElement original = packTestFullElement();
    PackTestElement copy = original;
    CHECK(copy == original);
    CHECK(packTestIsExact(copy, kPackTestElementLayoutValue));
    CHECK(copy.handle().block() != original.handle().block());

    copy.addText(PackTestCounted{7});
    copy.setChild(std::nullopt);
    CHECK(copy != original);
    CHECK(original == packTestFullElement());
}

TEST(MovedFromElementIsEmpty, Pack)
{
    PackTestElement source = packTestFullElement();
    PackTestElement target = packTestFullElement();
    const std::byte *const block = source.handle().block();
    const std::int64_t allocations = packTestAllocations([&source, &target] {
        PackTestElement between = std::move(source);
        target = std::move(between);
    });
    CHECK(allocations == 0);
    CHECK(target.handle().block() == block);
    CHECK(target == packTestFullElement());
    CHECK(source.handle().isEmpty());

    source.setCount(5);
    CHECK(source.count() == 5);
}

TEST(SelfAssignment, Pack)
{
    PackTestElement element = packTestFullElement();
    // Through a reference, so that compilers do not warn about it.
    PackTestElement &same = element;
    element = same;
    CHECK(element == packTestFullElement());
    element = std::move(same);
    CHECK(element == packTestFullElement());
    // The argument of a setter is a copy, so it can come from the same element.
    element.setNeeded(*element.child());
    CHECK(element.needed().wide() == 0.5);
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
    for (const PackTestElement &other : others)
    {
        CHECK(other != element);
        CHECK(element != other);
    }
    CHECK(element == element);
    CHECK(PackTestElement{} == PackTestElement{});
    CHECK(PackTestElement{} != element);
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

// Builds the element in one go, so a test can compare it with one that was changed
// many times.
PackTestElement packTestBuild(const PackTestShadow &shadow)
{
    PackTestElement element;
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
        switch (pick(6))
        {
        case 0:
            element = same;
            break;
        case 1:
            element = std::move(same);
            break;
        case 2:
            // Goes on with a copy, whose block is exact.
            other = element;
            element = std::move(other);
            break;
        case 3: {
            PackTestElement moved{std::move(element)};
            element = moved;
            break;
        }
        case 4:
            element.packTrimForParent();
            break;
        default:
            element = std::move(other);
            shadow = PackTestShadow{};
            break;
        }
    }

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
    const std::int64_t live = gPackTestLive;
    for (unsigned seed = 0; seed < seeds && failure.empty(); ++seed)
    {
        PackTestMutator mutator{seed};
        for (int step = 0; step < steps && failure.empty(); ++step)
        {
            mutator.change();
            const PackTestElement built = packTestBuild(mutator.shadow);
            if (!packTestMatches(mutator.element, mutator.shadow) || mutator.element != built ||
                !(PackTestElement{mutator.element} == built) ||
                mutator.element != packTestBuild(packTestRespell(mutator.shadow)) || PackTestCounted::misplaced != 0)
            {
                failure = "seed " + std::to_string(seed) + ", step " + std::to_string(step);
            }
        }
    }
    const std::int64_t leaked = gPackTestLive - live;
    CHECK(failure == "");
    CHECK(PackTestCounted::alive == alive);
    CHECK(leaked == 0);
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
    leaf.packBuild(stage);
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
    element.packBuild(stage);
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

TEST(StagedElementIsBuiltOnceAndExact, Pack)
{
    PackScratch scratch;
    PackStage stage{scratch, kPackTestElementLayout};
    stage.add<PackTestLeaf>(PackTestElement::leavesBit, packTestLeaf('a'));
    stage.set<PackTestOwner>(PackTestElement::ownerBit, PackTestOwner{3});
    stage.add<PackTestLeaf>(PackTestElement::leavesBit, packTestLeaf('b'));
    stage.add<PackTestLeaf>(PackTestElement::leavesBit, packTestLeaf('c'));
    stage.setRequired<std::int32_t>(PackTestElement::countBit, 2);

    PackTestElement element;
    const std::int64_t allocations = packTestAllocations([&] { element.packBuild(stage); });
    CHECK(allocations == 1);
    CHECK(packTestIsExact(element, kPackTestElementLayoutValue));

    PackTestElement expected;
    expected.setCount(2);
    expected.setOwner(PackTestOwner{3});
    expected.setLeaves({packTestLeaf('a'), packTestLeaf('b'), packTestLeaf('c')});
    CHECK(element == expected);

    // The stage is empty now, and can be used for another element.
    PackTestElement empty;
    empty.packBuild(stage);
    CHECK(empty.handle().isEmpty());
    stage.setFlag(PackTestElement::chordBit);
    empty.packBuild(stage);
    CHECK(empty.chord());
    CHECK(empty.handle().isInline());
}

TEST(SmallStagedElementDoesNotAllocate, Pack)
{
    PackScratch scratch;
    const std::int64_t allocations = packTestAllocations([&scratch] {
        const PackTestLeaf leaf = packTestStage(scratch, {'a', 7, std::nullopt, true, "0"});
        CHECK(leaf.handle().isInline());
        CHECK(leaf.letter() == 'a');
        CHECK(leaf.number() == 7);
        CHECK(leaf.mark());
        // The required decimal has its default value, so it is not stored.
        CHECK(!packHas(leaf.handle(), kPackTestLeafLayoutValue, PackTestLeaf::marginBit));
    });
    CHECK(allocations == 0);
    CHECK(packTestStage(scratch, {std::nullopt, std::nullopt, std::nullopt, false, "0.00"}).margin().toString() ==
          "0.00");
}

// The parsers do this when a document has the same attribute twice.
TEST(LastOfTwoStagedValuesCounts, Pack)
{
    const std::int64_t alive = PackTestCounted::alive;
    PackScratch scratch;
    {
        PackStage stage{scratch, kPackTestElementLayout};
        stage.setRequired<std::int32_t>(PackTestElement::countBit, 5);
        stage.set<PackTestCounted>(PackTestElement::textBit, PackTestCounted{1});
        stage.add<PackTestCounted>(PackTestElement::textsBit, PackTestCounted{8});
        stage.set<PackTestCounted>(PackTestElement::textBit, PackTestCounted{2});
        // This is the default value, which is usually left out.
        stage.setRequired<std::int32_t>(PackTestElement::countBit, 0);
        PackTestElement element;
        element.packBuild(stage);
        CHECK(element.count() == 0);
        CHECK(element.text()->value() == 2);
        CHECK(element.texts().size() == 1);
    }
    CHECK(PackTestCounted::alive == alive);
}

TEST(StagedListWithALimit, Pack)
{
    PackScratch scratch;
    PackStage stage{scratch, kPackTestElementLayout};
    CHECK(stage.addUpTo<PackTestLeaf>(2, PackTestElement::leavesBit, packTestLeaf('a')));
    stage.add<PackTestCounted>(PackTestElement::textsBit, PackTestCounted{1});
    CHECK(stage.addUpTo<PackTestLeaf>(2, PackTestElement::leavesBit, packTestLeaf('b')));
    CHECK(!stage.addUpTo<PackTestLeaf>(2, PackTestElement::leavesBit, packTestLeaf('c')));
    PackTestElement element;
    element.packBuild(stage);
    CHECK(element.leaves().size() == 2);
    CHECK(element.leaves()[1].letter() == 'b');
}

TEST(StagedListsThatNeedSeveralChunks, Pack)
{
    const std::int64_t alive = PackTestCounted::alive;
    const std::int64_t live = gPackTestLive;
    bool good = true;
    {
        const PackTestShadow shadow = packTestLongShadow();
        const PackTestElement expected = packTestBuild(shadow);
        PackScratch scratch;
        good = packTestStage(scratch, shadow, 1) == expected;
        // The chunks are used again. Now there is another element in front, so
        // the members are at other places.
        PackStage outer{scratch, kPackTestElementLayout};
        outer.set<PackTestCounted>(PackTestElement::textBit, PackTestCounted{1});
        good = good && packTestStage(scratch, shadow, 2) == expected;
        outer.add<PackTestCounted>(PackTestElement::textsBit, PackTestCounted{2});
        PackTestElement element;
        element.packBuild(outer);
        good = good && element.text()->value() == 1 && element.texts()[0].value() == 2;
    }
    CHECK(good);
    const std::int64_t leaked = gPackTestLive - live;
    CHECK(leaked == 0);
    CHECK(PackTestCounted::alive == alive);
    CHECK(PackTestCounted::misplaced == 0);
}

// This is what happens when a document has an error in the middle.
TEST(StageThatIsNotBuiltDestroysItsMembers, Pack)
{
    const std::int64_t alive = PackTestCounted::alive;
    PackScratch scratch;
    const std::int64_t live = gPackTestLive;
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
    const std::int64_t leaked = gPackTestLive - live;
    CHECK(leaked == 0);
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
    const std::int64_t live = gPackTestLive;
    {
        PackScratch scratch;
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
    const std::int64_t leaked = gPackTestLive - live;
    CHECK(failure == "");
    CHECK(PackTestCounted::alive == alive);
    CHECK(leaked == 0);
}

// --- Failing allocations ----------------------------------------------------

TEST(FailedCopyLeavesNothingBehind, Pack)
{
    // What a copy of the full element allocates: its block, three objects of
    // Counted, one Owner, and the blocks of two leaves with a double.
    constexpr int allocationsOfACopy = 7;
    const PackTestElement full = packTestFullElement();

    const int assigned = packTestFailEach(
        PackTestElement{}, full, [] { return packTestFullElement(); },
        [](PackTestElement &element, const PackTestElement &argument) { element = argument; });
    CHECK(assigned == allocationsOfACopy);

    const int constructed = packTestFailEach(
        full, full, [] { return packTestFullElement(); },
        [](PackTestElement &, const PackTestElement &argument) { PackTestElement copy{argument}; });
    CHECK(constructed == allocationsOfACopy);

    // Assigning over an element that has members already.
    PackTestElement other;
    other.setText(PackTestCounted{1});
    const int replaced = packTestFailEach(
        other, full, [] { return packTestFullElement(); },
        [](PackTestElement &element, const PackTestElement &argument) { element = argument; });
    CHECK(replaced == allocationsOfACopy);
}

TEST(FailedSetterDoesNotChangeTheElement, Pack)
{
    PackTestElement start = packTestFullElement();
    start.setText(std::nullopt);

    // `start` is copied before each run, and the block of a copy is exact, so
    // adding a member needs a new block.
    const int added = packTestFailEach(
        start, packTestFullElement(), [] { return std::optional{PackTestCounted{2}}; },
        [](PackTestElement &element, std::optional<PackTestCounted> &argument) {
            packSetOptional<PackTestCounted>(element.handle(), kPackTestElementLayoutValue, PackTestElement::textBit,
                                             std::move(argument));
        });
    CHECK(added == 1);

    // Replacing a value does not allocate.
    const int replaced = packTestFailEach(
        packTestFullElement(), packTestFullElement(), [] { return std::optional{PackTestCounted{2}}; },
        [](PackTestElement &element, std::optional<PackTestCounted> &argument) {
            packSetOptional<PackTestCounted>(element.handle(), kPackTestElementLayoutValue, PackTestElement::textBit,
                                             std::move(argument));
        });
    CHECK(replaced == 0);

    // From an empty element.
    PackTestElement onlyText;
    onlyText.setText(PackTestCounted{2});
    const int first = packTestFailEach(
        PackTestElement{}, onlyText, [] { return std::optional{PackTestCounted{2}}; },
        [](PackTestElement &element, std::optional<PackTestCounted> &argument) {
            packSetOptional<PackTestCounted>(element.handle(), kPackTestElementLayoutValue, PackTestElement::textBit,
                                             std::move(argument));
        });
    CHECK(first == 1);
}

TEST(FailedAppendDoesNotChangeTheElement, Pack)
{
    const PackTestElement start = packTestFullElement();

    // The first list, so the second one has to move.
    PackTestElement expected = start;
    expected.addLeaf(packTestLeaf('z'));
    const int leaf = packTestFailEach(
        start, expected, [] { return packTestLeaf('z'); },
        [](PackTestElement &element, PackTestLeaf &argument) {
            packAdd<PackTestLeaf>(element.handle(), kPackTestElementLayoutValue, PackTestElement::leavesBit,
                                  std::move(argument));
        });
    CHECK(leaf == 1);

    expected = start;
    expected.addText(PackTestCounted{8});
    const int text = packTestFailEach(
        start, expected, [] { return PackTestCounted{8}; },
        [](PackTestElement &element, PackTestCounted &argument) {
            packAdd<PackTestCounted>(element.handle(), kPackTestElementLayoutValue, PackTestElement::textsBit,
                                     std::move(argument));
        });
    CHECK(text == 1);
}

// The old items have to survive until the new block is there.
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

TEST(FailedTrimDoesNotChangeTheElement, Pack)
{
    PackTestElement element;
    element.setText(PackTestCounted{1});
    const PackTestElement copy = element;
    const std::byte *const block = element.handle().block();
    bool failed = false;
    gPackTestFailAfter = 0;
    try
    {
        element.packTrimForParent();
    }
    catch (const std::bad_alloc &)
    {
        failed = true;
    }
    gPackTestFailAfter = -1;
    CHECK(failed);
    CHECK(element.handle().block() == block);
    CHECK(element == copy);

    element.packTrimForParent();
    CHECK(element.handle().block() != block);
    CHECK(element == copy);
}

// The first chunk of the scratch, the second one, and the block.
TEST(FailedStageLeavesNothingBehind, Pack)
{
    const std::vector<int> texts(600, 9);
    PackTestElement expected;
    expected.setText(PackTestCounted{1});
    expected.setTexts(packTestBuild(texts));
    const int allocations = packTestFailEach(
        PackTestElement{}, expected,
        [&texts] {
            std::vector<PackTestCounted> items = packTestBuild(texts);
            items.emplace_back(1);
            return items;
        },
        [](PackTestElement &element, std::vector<PackTestCounted> &argument) {
            PackScratch scratch;
            PackStage stage{scratch, kPackTestElementLayout};
            for (std::size_t i = 0; i + 1 < argument.size(); ++i)
            {
                stage.add<PackTestCounted>(PackTestElement::textsBit, std::move(argument[i]));
            }
            stage.set<PackTestCounted>(PackTestElement::textBit, std::move(argument.back()));
            element.packBuild(stage);
        });
    CHECK(allocations == 3);
}

TEST(FailedBuildKeepsTheStage, Pack)
{
    PackScratch scratch;
    PackStage stage{scratch, kPackTestElementLayout};
    stage.set<PackTestCounted>(PackTestElement::textBit, PackTestCounted{1});
    PackTestElement element;
    bool failed = false;
    gPackTestFailAfter = 0;
    try
    {
        element.packBuild(stage);
    }
    catch (const std::bad_alloc &)
    {
        failed = true;
    }
    gPackTestFailAfter = -1;
    CHECK(failed);
    CHECK(element.handle().isEmpty());
    element.packBuild(stage);
    CHECK(element.text()->value() == 1);
}

// A list that cannot exist is refused before anything is allocated or changed.
TEST(ListThatIsTooLong, Pack)
{
    PackTestElement element = packTestFullElement();
    CHECK_THROWS_AS((void)packReplaceList(element.handle(), kPackTestElementLayoutValue, PackTestElement::textsBit,
                                          std::numeric_limits<std::size_t>::max()),
                    std::bad_alloc);
    CHECK(element == packTestFullElement());
}
