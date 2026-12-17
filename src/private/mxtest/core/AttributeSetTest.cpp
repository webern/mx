// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Tests for the storage of optional attributes, AttributeSet, and for OptRef,
// the view that the getter of any optional member returns.

#include "cpul/cpulTestHarness.h"

#include "mx/core/AttributeSet.h"
#include "mx/core/AttributeSlots.h"
#include "mx/core/BoxedOptional.h"
#include "mx/core/CompactString.h"
#include "mx/core/Decimal.h"
#include "mx/core/OptRef.h"
#include "mx/core/generated/Color.h"
#include "mx/core/generated/FontFamily.h"
#include "mx/core/generated/Opus.h"
#include "mx/core/generated/Tenths.h"
#include "mx/core/generated/Work.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using namespace mx::core;

// Counts the objects alive, so a test can tell that each one is destroyed
// exactly once. It can also be made to throw when it is copied. The string
// makes it unfit for a slot.
struct AttributeSetTestCounted
{
    AttributeSetTestCounted() : AttributeSetTestCounted{std::string{}}
    {
    }

    explicit AttributeSetTestCounted(std::string inText) : text{std::move(inText)}
    {
        ++alive;
    }

    AttributeSetTestCounted(const AttributeSetTestCounted &other) : text{other.text}
    {
        if (copyThrows)
        {
            throw std::runtime_error{"copy"};
        }
        ++alive;
    }

    AttributeSetTestCounted(AttributeSetTestCounted &&other) noexcept : text{std::move(other.text)}
    {
        ++alive;
    }

    AttributeSetTestCounted &operator=(const AttributeSetTestCounted &) = default;
    AttributeSetTestCounted &operator=(AttributeSetTestCounted &&) noexcept = default;

    ~AttributeSetTestCounted()
    {
        --alive;
    }

    bool operator==(const AttributeSetTestCounted &other) const
    {
        return text == other.text;
    }

    std::string text;

    inline static std::int32_t alive = 0;
    inline static bool copyThrows = false;
};

// The last one uses the highest attribute number a set allows.
enum class AttributeSetTestAttr : std::uint32_t
{
    color,
    tenths,
    family,
    decimal,
    text,
    counted = 31
};

bool attributeOpsAttributeSetTest(AttributeSlotOp op, std::uint32_t bit, AttributeSlot *to, AttributeSlot *from)
{
    switch (static_cast<AttributeSetTestAttr>(bit))
    {
    case AttributeSetTestAttr::color:
        return attributeSlotOp<Color>(op, to, from);
    case AttributeSetTestAttr::tenths:
        return attributeSlotOp<Tenths>(op, to, from);
    case AttributeSetTestAttr::family:
        return attributeSlotOp<FontFamily>(op, to, from);
    case AttributeSetTestAttr::decimal:
        return attributeSlotOp<Decimal>(op, to, from);
    case AttributeSetTestAttr::text:
        return attributeSlotOp<CompactString>(op, to, from);
    case AttributeSetTestAttr::counted:
        return attributeSlotOp<AttributeSetTestCounted>(op, to, from);
    }
    return true;
}

using AttributeSetTestSet = AttributeSet<AttributeSetTestAttr, &attributeOpsAttributeSetTest>;

constexpr std::array<AttributeSetTestAttr, 6> kAttributeSetTestAttrs = {
    AttributeSetTestAttr::color,   AttributeSetTestAttr::tenths, AttributeSetTestAttr::family,
    AttributeSetTestAttr::decimal, AttributeSetTestAttr::text,   AttributeSetTestAttr::counted};

static_assert(kAttributeInPlace<Color>);
static_assert(kAttributeInPlace<Tenths>);
static_assert(kAttributeInPlace<FontFamily>);
static_assert(kAttributeInPlace<CompactString>);
static_assert(!kAttributeInPlace<std::string>);
static_assert(!kAttributeInPlace<AttributeSetTestCounted>);

// Gives one attribute a value that differs from its type's default.
void attributeSetTestAdd(AttributeSetTestSet &set, AttributeSetTestAttr attr)
{
    switch (attr)
    {
    case AttributeSetTestAttr::color:
        set.set(attr, std::optional<Color>{Color{1, 2, 3}});
        return;
    case AttributeSetTestAttr::tenths:
        set.set(attr, std::optional<Tenths>{Tenths{Decimal{-40.5}}});
        return;
    case AttributeSetTestAttr::family:
        set.set(attr, std::optional<FontFamily>{FontFamily{{"Maestro", "music"}}});
        return;
    case AttributeSetTestAttr::decimal:
        // This spelling is one that a Decimal keeps on the heap.
        set.set(attr, std::optional<Decimal>{Decimal::parse("+1.500")});
        return;
    case AttributeSetTestAttr::text:
        // Short enough to be inside the slot. The font family above is not.
        set.set(attr, std::optional<CompactString>{"left"});
        return;
    case AttributeSetTestAttr::counted:
        set.set(attr, std::optional<AttributeSetTestCounted>{AttributeSetTestCounted{"a value that is not short"}});
        return;
    }
}

void attributeSetTestRemove(AttributeSetTestSet &set, AttributeSetTestAttr attr)
{
    switch (attr)
    {
    case AttributeSetTestAttr::color:
        set.set(attr, std::optional<Color>{});
        return;
    case AttributeSetTestAttr::tenths:
        set.set(attr, std::optional<Tenths>{});
        return;
    case AttributeSetTestAttr::family:
        set.set(attr, std::optional<FontFamily>{});
        return;
    case AttributeSetTestAttr::decimal:
        set.set(attr, std::optional<Decimal>{});
        return;
    case AttributeSetTestAttr::text:
        set.set(attr, std::optional<CompactString>{});
        return;
    case AttributeSetTestAttr::counted:
        set.set(attr, std::optional<AttributeSetTestCounted>{});
        return;
    }
}

// True when the attribute holds what attributeSetTestAdd gave it, or reads as
// an absent one when `present` is false.
bool attributeSetTestReads(const AttributeSetTestSet &set, AttributeSetTestAttr attr, bool present)
{
    switch (attr)
    {
    case AttributeSetTestAttr::color: {
        const auto view = set.get<Color>(attr);
        return view.has_value() == present && view.value() == (present ? Color{1, 2, 3} : Color{});
    }
    case AttributeSetTestAttr::tenths: {
        const auto view = set.get<Tenths>(attr);
        return view.has_value() == present && view.value().toString() == (present ? "-40.5" : "0");
    }
    case AttributeSetTestAttr::family: {
        const auto view = set.get<FontFamily>(attr);
        return view.has_value() == present && view.value().toString() == (present ? "Maestro, music" : "-");
    }
    case AttributeSetTestAttr::decimal: {
        const auto view = set.get<Decimal>(attr);
        return view.has_value() == present && view.value().toString() == (present ? "+1.500" : "0");
    }
    case AttributeSetTestAttr::text: {
        const auto view = set.get<CompactString>(attr);
        return view.has_value() == present && view.value() == (present ? "left" : "");
    }
    case AttributeSetTestAttr::counted: {
        const auto view = set.get<AttributeSetTestCounted>(attr);
        return view.has_value() == present && view.value().text == (present ? "a value that is not short" : "");
    }
    }
    return false;
}

// True when exactly the attributes in [first, last) are present and every
// attribute reads as it should.
template <typename Iterator> bool attributeSetTestHolds(const AttributeSetTestSet &set, Iterator first, Iterator last)
{
    return std::all_of(kAttributeSetTestAttrs.begin(), kAttributeSetTestAttrs.end(), [&](AttributeSetTestAttr attr) {
        return attributeSetTestReads(set, attr, std::find(first, last, attr) != last);
    });
}

AttributeSetTestSet attributeSetTestFull()
{
    AttributeSetTestSet set;
    for (const AttributeSetTestAttr attr : kAttributeSetTestAttrs)
    {
        attributeSetTestAdd(set, attr);
    }
    return set;
}

TEST(AbsentAttributeReadsAsTheDefault, AttributeSet)
{
    const AttributeSetTestSet set;
    CHECK(attributeSetTestHolds(set, kAttributeSetTestAttrs.begin(), kAttributeSetTestAttrs.begin()));
    const OptRef<Tenths> absent = set.get<Tenths>(AttributeSetTestAttr::tenths);
    CHECK(!absent);
    CHECK(!absent.has_value());
    CHECK(*absent == Tenths{});
    CHECK_EQUAL(0.0, absent->value().value());
    CHECK(absent.value() == Tenths{});
}

TEST(EveryOrderOfInsertAndEraseHoldsTheSameContents, AttributeSet)
{
    // Every order of adding the attributes, then of removing them in the same
    // order, passes through the inline capacity in both directions.
    const AttributeSetTestSet full = attributeSetTestFull();
    auto order = kAttributeSetTestAttrs;
    bool allHeld = true;
    do
    {
        AttributeSetTestSet set;
        for (auto it = order.begin(); it != order.end(); ++it)
        {
            attributeSetTestAdd(set, *it);
            allHeld = allHeld && attributeSetTestHolds(set, order.begin(), it + 1);
        }
        allHeld = allHeld && set == full;
        for (auto it = order.begin(); it != order.end(); ++it)
        {
            attributeSetTestRemove(set, *it);
            allHeld = allHeld && attributeSetTestHolds(set, it + 1, order.end());
        }
        allHeld = allHeld && set == AttributeSetTestSet{};
    } while (std::next_permutation(order.begin(), order.end()));
    CHECK(allHeld);
}

TEST(InsertAfterEraseOnTheHeap, AttributeSet)
{
    AttributeSetTestSet set = attributeSetTestFull();
    attributeSetTestRemove(set, AttributeSetTestAttr::tenths);
    attributeSetTestRemove(set, AttributeSetTestAttr::tenths); // absent already
    CHECK(set != attributeSetTestFull());
    attributeSetTestAdd(set, AttributeSetTestAttr::tenths);
    CHECK(set == attributeSetTestFull());
    CHECK(attributeSetTestHolds(set, kAttributeSetTestAttrs.begin(), kAttributeSetTestAttrs.end()));
}

TEST(SettingAgainReplacesTheValue, AttributeSet)
{
    AttributeSetTestSet set = attributeSetTestFull();
    set.set(AttributeSetTestAttr::tenths, std::optional<Tenths>{Tenths{Decimal{7.0}}});
    set.set(AttributeSetTestAttr::family, std::optional<FontFamily>{FontFamily{{"Opus"}}});
    CHECK_EQUAL(std::string{"7"}, set.get<Tenths>(AttributeSetTestAttr::tenths)->toString());
    CHECK_EQUAL(std::string{"Opus"}, set.get<FontFamily>(AttributeSetTestAttr::family)->toString());
    CHECK(attributeSetTestReads(set, AttributeSetTestAttr::decimal, true));
    CHECK(attributeSetTestReads(set, AttributeSetTestAttr::counted, true));
}

TEST(OverwriteLeavesTheOtherAttributesAlone, AttributeSet)
{
    // With all the attributes the slots are on the heap. With two they are
    // inline.
    for (const bool onHeap : {true, false})
    {
        AttributeSetTestSet set = attributeSetTestFull();
        if (!onHeap)
        {
            attributeSetTestRemove(set, AttributeSetTestAttr::color);
            attributeSetTestRemove(set, AttributeSetTestAttr::tenths);
            attributeSetTestRemove(set, AttributeSetTestAttr::text);
            attributeSetTestRemove(set, AttributeSetTestAttr::counted);
        }
        const AttributeSetTestSet before{set};
        const Decimal *const decimal = &set.get<Decimal>(AttributeSetTestAttr::decimal).value();
        const FontFamily *const family = &set.get<FontFamily>(AttributeSetTestAttr::family).value();

        // The addresses show that the slots were not moved.
        set.set(AttributeSetTestAttr::decimal, std::optional<Decimal>{Decimal::parse("+2.500")});
        CHECK(&set.get<Decimal>(AttributeSetTestAttr::decimal).value() == decimal);
        CHECK_EQUAL(std::string{"+2.500"}, decimal->toString());
        CHECK(&set.get<FontFamily>(AttributeSetTestAttr::family).value() == family);
        CHECK(attributeSetTestReads(set, AttributeSetTestAttr::family, true));
        CHECK(attributeSetTestReads(set, AttributeSetTestAttr::color, onHeap));
        CHECK(attributeSetTestReads(set, AttributeSetTestAttr::tenths, onHeap));
        CHECK(attributeSetTestReads(set, AttributeSetTestAttr::text, onHeap));
        CHECK(attributeSetTestReads(set, AttributeSetTestAttr::counted, onHeap));

        attributeSetTestAdd(set, AttributeSetTestAttr::decimal);
        set.set(AttributeSetTestAttr::family, std::optional<FontFamily>{FontFamily{{"Opus"}}});
        CHECK_EQUAL(std::string{"Opus"}, set.get<FontFamily>(AttributeSetTestAttr::family)->toString());
        CHECK(attributeSetTestReads(set, AttributeSetTestAttr::decimal, true));
        CHECK(&set.get<Decimal>(AttributeSetTestAttr::decimal).value() == decimal);

        attributeSetTestAdd(set, AttributeSetTestAttr::family);
        CHECK(set == before);
    }
}

TEST(CopyAndMoveAreValues, AttributeSet)
{
    // Every combination of the attributes, so that each kind of value is
    // copied and moved both inline and on the heap.
    const std::uint32_t combinations = std::uint32_t{1} << kAttributeSetTestAttrs.size();
    for (std::uint32_t combination = 0; combination < combinations; ++combination)
    {
        std::vector<AttributeSetTestAttr> attrs;
        for (std::uint32_t i = 0; i < kAttributeSetTestAttrs.size(); ++i)
        {
            if ((combination & (std::uint32_t{1} << i)) != 0)
            {
                attrs.push_back(kAttributeSetTestAttrs[i]);
            }
        }
        AttributeSetTestSet original;
        for (const AttributeSetTestAttr attr : attrs)
        {
            attributeSetTestAdd(original, attr);
        }
        const auto holds = [&](const AttributeSetTestSet &set) {
            return attributeSetTestHolds(set, attrs.begin(), attrs.end());
        };

        AttributeSetTestSet copy{original};
        CHECK(holds(copy));
        CHECK(copy == original);

        AttributeSetTestSet assigned = attributeSetTestFull();
        assigned = original;
        CHECK(holds(assigned));

        AttributeSetTestSet moved{std::move(copy)};
        CHECK(holds(moved));
        CHECK(copy == AttributeSetTestSet{});

        AttributeSetTestSet moveAssigned = attributeSetTestFull();
        moveAssigned = std::move(moved);
        CHECK(holds(moveAssigned));
        CHECK(moved == AttributeSetTestSet{});

        AttributeSetTestSet &self = original;
        original = self;
        CHECK(holds(original));
        original = std::move(self);
        CHECK(holds(original));

        // A copy does not share anything with the original.
        AttributeSetTestSet changed{original};
        changed.set(AttributeSetTestAttr::family, std::optional<FontFamily>{FontFamily{{"Opus"}}});
        CHECK(holds(original));
        CHECK(changed != original);
    }
}

TEST(EqualityComparesValues, AttributeSet)
{
    AttributeSetTestSet a;
    AttributeSetTestSet b;
    a.set(AttributeSetTestAttr::decimal, std::optional<Decimal>{Decimal::parse("1.50")});
    CHECK(a != b);
    b.set(AttributeSetTestAttr::decimal, std::optional<Decimal>{Decimal{1.5}});
    CHECK(a == b); // a Decimal compares as a number, whatever its spelling
    b.set(AttributeSetTestAttr::decimal, std::optional<Decimal>{Decimal{2.5}});
    CHECK(a != b);

    // Present with the default value is not the same as absent.
    AttributeSetTestSet zero;
    zero.set(AttributeSetTestAttr::tenths, std::optional<Tenths>{Tenths{}});
    CHECK(zero != AttributeSetTestSet{});

    // The same values under different attributes.
    AttributeSetTestSet withColor;
    attributeSetTestAdd(withColor, AttributeSetTestAttr::color);
    AttributeSetTestSet withTenths;
    attributeSetTestAdd(withTenths, AttributeSetTestAttr::tenths);
    CHECK(withColor != withTenths);
}

TEST(ValuesOnTheHeapAreDestroyedOnce, AttributeSet)
{
    const std::int32_t before = AttributeSetTestCounted::alive;
    {
        AttributeSetTestSet set = attributeSetTestFull();
        CHECK_EQUAL(before + 1, AttributeSetTestCounted::alive);
        AttributeSetTestSet copy{set};
        CHECK_EQUAL(before + 2, AttributeSetTestCounted::alive);
        attributeSetTestAdd(copy, AttributeSetTestAttr::counted);
        CHECK_EQUAL(before + 2, AttributeSetTestCounted::alive);
        attributeSetTestRemove(copy, AttributeSetTestAttr::counted);
        CHECK_EQUAL(before + 1, AttributeSetTestCounted::alive);
        copy = std::move(set);
        CHECK_EQUAL(before + 1, AttributeSetTestCounted::alive);
        copy = AttributeSetTestSet{};
        CHECK_EQUAL(before, AttributeSetTestCounted::alive);
        attributeSetTestAdd(set, AttributeSetTestAttr::counted);
        CHECK_EQUAL(before + 1, AttributeSetTestCounted::alive);
    }
    CHECK_EQUAL(before, AttributeSetTestCounted::alive);
}

TEST(CopyThatThrowsLeavesNothingBehind, AttributeSet)
{
    const std::int32_t before = AttributeSetTestCounted::alive;
    {
        const AttributeSetTestSet source = attributeSetTestFull();
        AttributeSetTestSet target;
        attributeSetTestAdd(target, AttributeSetTestAttr::color);
        bool threw = false;
        AttributeSetTestCounted::copyThrows = true;
        try
        {
            target = source;
        }
        catch (const std::runtime_error &)
        {
            threw = true;
        }
        AttributeSetTestCounted::copyThrows = false;
        CHECK(threw);
        // The assignment had no effect.
        CHECK(attributeSetTestHolds(target, kAttributeSetTestAttrs.begin(), kAttributeSetTestAttrs.begin() + 1));
    }
    CHECK_EQUAL(before, AttributeSetTestCounted::alive);
}

// A set with one attribute, to take a view of it.
AttributeSetTestSet attributeSetTestWithTenths(double value)
{
    AttributeSetTestSet set;
    set.set(AttributeSetTestAttr::tenths, std::optional<Tenths>{Tenths{Decimal{value}}});
    return set;
}

// A view cannot be made from any value or pointer.
static_assert(!std::is_constructible_v<OptRef<Tenths>, const Tenths *>);
static_assert(!std::is_constructible_v<OptRef<Tenths>, const Tenths &>);

TEST(ReadsLikeStdOptional, OptRef)
{
    const Tenths five{Decimal{5.0}};
    const AttributeSetTestSet set = attributeSetTestWithTenths(5.0);
    const OptRef<Tenths> present = set.get<Tenths>(AttributeSetTestAttr::tenths);
    const OptRef<Tenths> absent;

    CHECK(present);
    CHECK(present.has_value());
    CHECK(*present == five);
    CHECK(&*present == &present.value());
    CHECK_EQUAL(5.0, present->value().value());
    CHECK(present.value_or(Tenths{}) == five);
    CHECK(absent.value_or(five) == five);

    // A view refers to the value in the set. It is not a copy.
    const OptRef<Tenths> again = set.get<Tenths>(AttributeSetTestAttr::tenths);
    CHECK(&again.value() == &present.value());

    const std::optional<Tenths> copied = present;
    CHECK(copied.has_value());
    CHECK(*copied == five);
    const std::optional<Tenths> copiedAbsent = absent;
    CHECK(!copiedAbsent.has_value());

    static_assert(!std::is_convertible_v<OptRef<Tenths>, bool>);
}

TEST(ComparesLikeStdOptional, OptRef)
{
    const Tenths five{Decimal{5.0}};
    const Tenths six{Decimal{6.0}};
    const AttributeSetTestSet withFive = attributeSetTestWithTenths(5.0);
    const AttributeSetTestSet alsoWithFive = attributeSetTestWithTenths(5.0);
    const AttributeSetTestSet withSix = attributeSetTestWithTenths(6.0);
    const OptRef<Tenths> present = withFive.get<Tenths>(AttributeSetTestAttr::tenths);
    const OptRef<Tenths> absent;

    CHECK(present == alsoWithFive.get<Tenths>(AttributeSetTestAttr::tenths));
    CHECK(present != withSix.get<Tenths>(AttributeSetTestAttr::tenths));
    CHECK(present != absent);
    CHECK(absent == OptRef<Tenths>{});

    CHECK(present == std::optional<Tenths>{five});
    CHECK(std::optional<Tenths>{five} == present);
    CHECK(present != std::optional<Tenths>{six});
    CHECK(present != std::optional<Tenths>{});
    CHECK(absent != std::optional<Tenths>{Tenths{}});
    CHECK(absent == std::optional<Tenths>{});

    CHECK(present == five);
    CHECK(five == present);
    CHECK(present != six);
    CHECK(absent != Tenths{}); // absent is not the same as the default value

    CHECK(present != std::nullopt);
    CHECK(absent == std::nullopt);
    CHECK(std::nullopt == absent);
}

// True when OptRef::of accepts this type. A temporary has to be rejected,
// because the view would outlive it.
template <typename Member>
constexpr bool kOptRefTestAccepts = requires(Member &&member) { OptRef<Tenths>::of(std::forward<Member>(member)); };

static_assert(kOptRefTestAccepts<const std::optional<Tenths> &>);
static_assert(kOptRefTestAccepts<const BoxedOptional<Tenths> &>);
static_assert(!kOptRefTestAccepts<std::optional<Tenths>>);
static_assert(!kOptRefTestAccepts<const std::optional<Tenths>>);
static_assert(!kOptRefTestAccepts<BoxedOptional<Tenths>>);
static_assert(!kOptRefTestAccepts<const BoxedOptional<Tenths>>);
static_assert(!kOptRefTestAccepts<const Tenths &>);

// Checks a view of a member of type Member, which is one of the two types that
// an element uses for an optional member outside an AttributeSet.
template <typename Member> void optRefTestViewOfMember()
{
    const Tenths five{Decimal{5.0}};
    const Tenths six{Decimal{6.0}};
    const Member presentMember{five};
    const Member absentMember;
    const OptRef<Tenths> present = OptRef<Tenths>::of(presentMember);
    const OptRef<Tenths> absent = OptRef<Tenths>::of(absentMember);

    // The view refers to the value in the member. It is not a copy.
    CHECK(present);
    CHECK(present.has_value());
    CHECK(&*present == &*presentMember);
    CHECK(&present.value() == &*presentMember);
    CHECK_EQUAL(5.0, present->value().value());

    // An absent value reads as the default and does not throw.
    CHECK(!absent);
    CHECK(!absent.has_value());
    CHECK(*absent == Tenths{});
    CHECK(absent.value() == Tenths{});
    CHECK_EQUAL(0.0, absent->value().value());
    CHECK(absent.value_or(six) == six);

    // A std::optional made from a view is a copy, so a later change of the
    // member does not reach it.
    Member changing{five};
    const std::optional<Tenths> copied = OptRef<Tenths>::of(changing);
    changing = six;
    CHECK(OptRef<Tenths>::of(changing) == six);
    CHECK(copied == five);
    const std::optional<Tenths> copiedAbsent = absent;
    CHECK(!copiedAbsent.has_value());

    const Member otherFive{five};
    const Member otherSix{six};
    CHECK(present == OptRef<Tenths>::of(otherFive));
    CHECK(present != OptRef<Tenths>::of(otherSix));
    CHECK(present != absent);
    CHECK(present == five);
    CHECK(present == std::optional<Tenths>{five});
    CHECK(absent == std::optional<Tenths>{});
    CHECK(absent == std::nullopt);
    CHECK(absent != Tenths{}); // absent is not the same as the default value
}

TEST(ViewOfAStdOptionalMember, OptRef)
{
    optRefTestViewOfMember<std::optional<Tenths>>();
}

TEST(ViewOfABoxedOptionalMember, OptRef)
{
    optRefTestViewOfMember<BoxedOptional<Tenths>>();
}

TEST(ViewsOfDifferentStorageCompareByValue, OptRef)
{
    const Tenths five{Decimal{5.0}};
    const AttributeSetTestSet set = attributeSetTestWithTenths(5.0);
    const std::optional<Tenths> inPlace{five};
    const BoxedOptional<Tenths> boxed{five};
    CHECK(set.get<Tenths>(AttributeSetTestAttr::tenths) == OptRef<Tenths>::of(inPlace));
    CHECK(OptRef<Tenths>::of(inPlace) == OptRef<Tenths>::of(boxed));
}

TEST(ElementGettersReturnViews, OptRef)
{
    // Work keeps its title in a std::optional and its opus in a BoxedOptional.
    static_assert(std::is_same_v<decltype(std::declval<const Work &>().workTitle()), OptRef<CompactString>>);
    static_assert(std::is_same_v<decltype(std::declval<const Work &>().opus()), OptRef<Opus>>);

    Work work;
    CHECK(!work.workTitle());
    CHECK(work.workTitle()->view().empty());
    CHECK(!work.opus());
    CHECK(*work.opus() == Opus{});

    Opus opus;
    opus.setXlinkHref("opus.xml");
    work.setWorkTitle("Sonata");
    work.setOpus(opus);
    CHECK(work.workTitle()->view() == "Sonata");
    CHECK(work.opus() == opus);

    // The getter of one element can feed the setter of another. The copy is
    // deep, so the two do not share the child.
    Work copy;
    copy.setWorkTitle(work.workTitle());
    copy.setOpus(work.opus());
    CHECK(copy == work);
    CHECK(&*copy.opus() != &*work.opus());

    // An element can also be given its own child.
    work.setOpus(work.opus());
    CHECK(copy == work);

    work.setOpus(std::nullopt);
    CHECK(work.opus() == std::nullopt);
    CHECK(copy.opus() == opus);
}
