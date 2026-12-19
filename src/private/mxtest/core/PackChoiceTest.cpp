// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Tests for the storage of choices (mx/core/PackChoice.h). As in PackTest.cpp, the
// classes are written by hand in the way that the code generator would write them.
// The comment at the top of that file says how mistakes with memory are found.

#include "mxtest/core/PackTestHelp.h"

#include "cpul/cpulTestHarness.h"

#include "mx/core/Decimal.h"
#include "mx/core/OptRef.h"
#include "mx/core/Pack.h"
#include "mx/core/PackChoice.h"

#include <array>
#include <cstdint>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using namespace mx::core;

// --- Types of alternatives --------------------------------------------------

// An element without any content, such as <p/> in the dynamics.
struct PackTestNothing
{
    bool operator==(const PackTestNothing &) const noexcept = default;
};

// Too large for the slot, and its default value is not zero.
struct PackTestDate
{
    std::int32_t year = 1900;
    std::int32_t month = 1;
    std::int32_t day = 1;

    bool operator==(const PackTestDate &) const noexcept = default;
};

// Fits in the slot, but has a pointer to itself. It notices when it is moved by
// copying its bytes.
class PackTestSelf
{
  public:
    PackTestSelf() noexcept : m_self{this}
    {
    }

    PackTestSelf(const PackTestSelf &other) noexcept : m_self{this}
    {
        other.checkPlace();
    }

    PackTestSelf &operator=(const PackTestSelf &other) noexcept
    {
        checkPlace();
        other.checkPlace();
        return *this;
    }

    ~PackTestSelf()
    {
        checkPlace();
    }

    bool operator==(const PackTestSelf &other) const noexcept
    {
        checkPlace();
        other.checkPlace();
        return true;
    }

    inline static std::int64_t misplaced = 0;

  private:
    void checkPlace() const noexcept
    {
        misplaced += m_self == this ? 0 : 1;
    }

    const PackTestSelf *m_self;
};

// A small element, with a value that has to be destroyed.
extern const PackLayout kPackTestNoteLayout;

class PackTestNote final : public Packed<kPackTestNoteLayout>
{
  public:
    using Packed::handle;
    using Packed::Packed;

    enum : unsigned
    {
        textBit = 1,
        marginBit
    };

    OptRef<PackTestCounted> text() const noexcept;
    void setText(std::optional<PackTestCounted> value);
    const Decimal &margin() const noexcept;
    void setMargin(Decimal value);
};

constexpr auto kPackTestNoteFields = packFields({packValue<PackTestCounted>(), packRequiredValue<Decimal>()});
constexpr PackLayout kPackTestNoteLayoutValue = packLayout(kPackTestNoteFields);
const PackLayout kPackTestNoteLayout = kPackTestNoteLayoutValue;

OptRef<PackTestCounted> PackTestNote::text() const noexcept
{
    return packOptional<PackTestCounted>(handle(), kPackTestNoteLayoutValue, textBit);
}

void PackTestNote::setText(std::optional<PackTestCounted> value)
{
    packSetOptional<PackTestCounted>(handle(), kPackTestNoteLayoutValue, textBit, std::move(value));
}

const Decimal &PackTestNote::margin() const noexcept
{
    return packRequired<Decimal>(handle(), kPackTestNoteLayoutValue, marginBit);
}

void PackTestNote::setMargin(Decimal value)
{
    packSetRequired<Decimal>(handle(), kPackTestNoteLayoutValue, marginBit, std::move(value));
}

// --- A choice and an element that holds choices -----------------------------

extern const PackLayout kPackTestHolderLayout;
extern const PackChoiceLayout kPackTestChoiceLayout;

class PackTestChoice;

// An element with a choice in every kind of place.
class PackTestHolder final : public Packed<kPackTestHolderLayout>
{
  public:
    using Packed::handle;
    using Packed::Packed;

    enum : unsigned
    {
        maybeBit = 1,
        neededBit,
        itemsBit,
        textsBit
    };

    OptRef<PackTestChoice> maybe() const noexcept;
    void setMaybe(std::optional<PackTestChoice> value);
    const PackTestChoice &needed() const noexcept;
    void setNeeded(PackTestChoice value);
    std::span<const PackTestChoice> items() const noexcept;
    void addItem(PackTestChoice value);
    void setItems(std::vector<PackTestChoice> values);
    std::span<const PackTestCounted> texts() const noexcept;
    void addText(PackTestCounted value);
};

// Has an alternative of every sort: two with the same type, small ones, large
// ones and lists. One of them is the element that holds choices, so a choice can
// be a part of another one. The second alternative is the default.
class PackTestChoice final : public PackedChoice<kPackTestChoiceLayout>
{
  public:
    enum class Kind
    {
        soft,
        loud,
        note,
        number,
        owner,
        self,
        date,
        counted,
        notes,
        texts,
        holder,
    };

    static constexpr int kindCount = 11;

    PackTestChoice() = default;

    // The generated factories take their argument by value. These do not, because
    // some of the tests make allocations fail, and in a debug build of the
    // Microsoft library, moving a std::vector allocates.
    template <typename T> static PackTestChoice make(Kind kind, T &&value)
    {
        return PackTestChoice{kind, std::move(value)};
    }

    Kind kind() const noexcept
    {
        return static_cast<Kind>(packIndex());
    }

    template <typename T> const T &as(Kind kind) const noexcept
    {
        return packGet<T>(static_cast<unsigned>(kind));
    }

    template <typename T> std::span<const T> listAs(Kind kind) const noexcept
    {
        return packGetList<T>(static_cast<unsigned>(kind));
    }

  private:
    template <typename T>
    PackTestChoice(Kind kind, T &&value) : PackedChoice{static_cast<unsigned>(kind), std::move(value)}
    {
    }
};

using PackTestKind = PackTestChoice::Kind;

constexpr auto kPackTestHolderFields = packFields({packValue<PackTestChoice>(), packRequiredValue<PackTestChoice>(),
                                                   packList<PackTestChoice>(), packList<PackTestCounted>()});
constexpr PackLayout kPackTestHolderLayoutValue = packLayout(kPackTestHolderFields);
const PackLayout kPackTestHolderLayout = kPackTestHolderLayoutValue;

constexpr PackAlternative kPackTestChoiceAlternatives[] = {packAlternative<PackTestNothing>(),
                                                           packAlternative<PackTestNothing>(),
                                                           packAlternative<PackTestNote>(),
                                                           packAlternative<double>(),
                                                           packAlternative<PackTestOwner>(),
                                                           packAlternative<PackTestSelf>(),
                                                           packAlternative<PackTestDate>(),
                                                           packAlternative<PackTestCounted>(),
                                                           packAlternative<std::vector<PackTestNote>>(),
                                                           packAlternative<std::vector<PackTestCounted>>(),
                                                           packAlternative<PackTestHolder>()};
constexpr PackChoiceLayout kPackTestChoiceLayoutValue = packChoiceLayout(kPackTestChoiceAlternatives, 1);
const PackChoiceLayout kPackTestChoiceLayout = kPackTestChoiceLayoutValue;

OptRef<PackTestChoice> PackTestHolder::maybe() const noexcept
{
    return packOptional<PackTestChoice>(handle(), kPackTestHolderLayoutValue, maybeBit);
}

void PackTestHolder::setMaybe(std::optional<PackTestChoice> value)
{
    packSetOptional<PackTestChoice>(handle(), kPackTestHolderLayoutValue, maybeBit, std::move(value));
}

const PackTestChoice &PackTestHolder::needed() const noexcept
{
    return packRequired<PackTestChoice>(handle(), kPackTestHolderLayoutValue, neededBit);
}

void PackTestHolder::setNeeded(PackTestChoice value)
{
    packSetRequired<PackTestChoice>(handle(), kPackTestHolderLayoutValue, neededBit, std::move(value));
}

std::span<const PackTestChoice> PackTestHolder::items() const noexcept
{
    return packSpan<PackTestChoice>(handle(), kPackTestHolderLayoutValue, itemsBit);
}

void PackTestHolder::addItem(PackTestChoice value)
{
    packAdd<PackTestChoice>(handle(), kPackTestHolderLayoutValue, itemsBit, std::move(value));
}

void PackTestHolder::setItems(std::vector<PackTestChoice> values)
{
    packSetList<PackTestChoice>(handle(), kPackTestHolderLayoutValue, itemsBit, std::move(values));
}

std::span<const PackTestCounted> PackTestHolder::texts() const noexcept
{
    return packSpan<PackTestCounted>(handle(), kPackTestHolderLayoutValue, textsBit);
}

void PackTestHolder::addText(PackTestCounted value)
{
    packAdd<PackTestCounted>(handle(), kPackTestHolderLayoutValue, textsBit, std::move(value));
}

// The size is the same on every platform.
static_assert(sizeof(PackTestChoice) == 16 && alignof(PackTestChoice) == 8);
static_assert(std::is_nothrow_move_constructible_v<PackTestChoice>);
static_assert(std::is_nothrow_move_assignable_v<PackTestChoice>);

static_assert(std::is_same_v<PackSlotType<PackTestNote>::type, PackTestNote>);
static_assert(std::is_same_v<PackSlotType<PackTestOwner>::type, PackTestOwner>);
static_assert(std::is_same_v<PackSlotType<PackTestSelf>::type, PackTestSelf>);
static_assert(std::is_same_v<PackSlotType<PackTestDate>::type, PackBox<PackTestDate>>);
static_assert(std::is_same_v<PackSlotType<std::vector<PackTestNote>>::type, PackListBox<PackTestNote>>);

// --- The same content in ordinary members -----------------------------------

// `number` is the value of an alternative that is not a list. For a note it also
// decides how the margin is written. An alternative without a value has 0.
struct PackTestHolderShadow;

struct PackTestChoiceShadow
{
    PackTestKind kind = PackTestKind::loud;
    int number = 0;
    std::vector<int> numbers;

    // At most one, which is the content of a holder. A vector can have an item
    // type that is declared further down.
    std::vector<PackTestHolderShadow> holder;

    bool operator==(const PackTestChoiceShadow &) const;
};

struct PackTestHolderShadow
{
    std::optional<PackTestChoiceShadow> maybe;
    PackTestChoiceShadow needed;
    std::vector<PackTestChoiceShadow> items;
    std::vector<int> texts;

    bool operator==(const PackTestHolderShadow &) const = default;
};

bool PackTestChoiceShadow::operator==(const PackTestChoiceShadow &) const = default;

const char *packTestMargin(int number)
{
    constexpr std::array<const char *, 3> margins = {"0", "0.00", "2.50"};
    return margins[static_cast<std::size_t>(number % 3)];
}

PackTestNote packTestNote(int number)
{
    PackTestNote note;
    note.setText(PackTestCounted{number});
    note.setMargin(Decimal::parse(packTestMargin(number)));
    return note;
}

bool packTestMatches(const PackTestNote &note, int number)
{
    return note.text().has_value() && note.text()->value() == number &&
           note.margin().toString() == packTestMargin(number);
}

PackTestHolder packTestBuild(const PackTestHolderShadow &shadow);
bool packTestMatches(const PackTestHolder &holder, const PackTestHolderShadow &shadow);

PackTestChoice packTestBuild(const PackTestChoiceShadow &shadow)
{
    const PackTestKind kind = shadow.kind;
    switch (kind)
    {
    case PackTestKind::soft:
    case PackTestKind::loud:
        return PackTestChoice::make(kind, PackTestNothing{});
    case PackTestKind::note:
        return PackTestChoice::make(kind, packTestNote(shadow.number));
    case PackTestKind::number:
        return PackTestChoice::make(kind, double{shadow.number / 4.0});
    case PackTestKind::owner:
        return PackTestChoice::make(kind, PackTestOwner{shadow.number});
    case PackTestKind::self:
        return PackTestChoice::make(kind, PackTestSelf{});
    case PackTestKind::date:
        return PackTestChoice::make(kind, PackTestDate{shadow.number, 2, 3});
    case PackTestKind::counted:
        return PackTestChoice::make(kind, PackTestCounted{shadow.number});
    case PackTestKind::notes: {
        std::vector<PackTestNote> notes;
        for (const int number : shadow.numbers)
        {
            notes.push_back(packTestNote(number));
        }
        return PackTestChoice::make(kind, std::move(notes));
    }
    case PackTestKind::texts: {
        std::vector<PackTestCounted> texts;
        for (const int number : shadow.numbers)
        {
            texts.emplace_back(number);
        }
        return PackTestChoice::make(kind, std::move(texts));
    }
    case PackTestKind::holder:
        break;
    }
    return PackTestChoice::make(kind, shadow.holder.empty() ? PackTestHolder{} : packTestBuild(shadow.holder.front()));
}

bool packTestMatches(const PackTestChoice &choice, const PackTestChoiceShadow &shadow)
{
    const PackTestKind kind = shadow.kind;
    if (choice.kind() != kind)
    {
        return false;
    }
    switch (kind)
    {
    case PackTestKind::soft:
    case PackTestKind::loud:
        return choice.as<PackTestNothing>(kind) == PackTestNothing{};
    case PackTestKind::note:
        return packTestMatches(choice.as<PackTestNote>(kind), shadow.number);
    case PackTestKind::number:
        return choice.as<double>(kind) == shadow.number / 4.0;
    case PackTestKind::owner:
        return choice.as<PackTestOwner>(kind).value() == shadow.number;
    case PackTestKind::self:
        return choice.as<PackTestSelf>(kind) == PackTestSelf{};
    case PackTestKind::date:
        return choice.as<PackTestDate>(kind) == PackTestDate{shadow.number, 2, 3};
    case PackTestKind::counted:
        return choice.as<PackTestCounted>(kind).value() == shadow.number;
    case PackTestKind::notes: {
        const std::span<const PackTestNote> notes = choice.listAs<PackTestNote>(kind);
        bool good = notes.size() == shadow.numbers.size();
        for (std::size_t i = 0; good && i < notes.size(); ++i)
        {
            good = packTestMatches(notes[i], shadow.numbers[i]);
        }
        return good;
    }
    case PackTestKind::texts: {
        const std::span<const PackTestCounted> texts = choice.listAs<PackTestCounted>(kind);
        bool good = texts.size() == shadow.numbers.size();
        for (std::size_t i = 0; good && i < texts.size(); ++i)
        {
            good = texts[i].value() == shadow.numbers[i];
        }
        return good;
    }
    case PackTestKind::holder:
        break;
    }
    const PackTestHolder &holder = choice.as<PackTestHolder>(kind);
    return shadow.holder.empty() ? holder == PackTestHolder{} : packTestMatches(holder, shadow.holder.front());
}

std::vector<PackTestChoice> packTestBuild(const std::vector<PackTestChoiceShadow> &shadows)
{
    std::vector<PackTestChoice> choices;
    for (const PackTestChoiceShadow &shadow : shadows)
    {
        choices.push_back(packTestBuild(shadow));
    }
    return choices;
}

PackTestHolder packTestBuild(const PackTestHolderShadow &shadow)
{
    PackTestHolder holder;
    if (shadow.maybe)
    {
        holder.setMaybe(packTestBuild(*shadow.maybe));
    }
    holder.setNeeded(packTestBuild(shadow.needed));
    holder.setItems(packTestBuild(shadow.items));
    for (const int text : shadow.texts)
    {
        holder.addText(PackTestCounted{text});
    }
    return holder;
}

bool packTestMatches(const PackTestHolder &holder, const PackTestHolderShadow &shadow)
{
    bool good = holder.maybe().has_value() == shadow.maybe.has_value() &&
                (!shadow.maybe || packTestMatches(*holder.maybe(), *shadow.maybe)) &&
                packTestMatches(holder.needed(), shadow.needed) && holder.items().size() == shadow.items.size() &&
                holder.texts().size() == shadow.texts.size();
    for (std::size_t i = 0; good && i < shadow.items.size(); ++i)
    {
        good = packTestMatches(holder.items()[i], shadow.items[i]);
    }
    for (std::size_t i = 0; good && i < shadow.texts.size(); ++i)
    {
        good = holder.texts()[i].value() == shadow.texts[i];
    }
    return good;
}

// One choice of every kind. They are all different from each other.
std::vector<PackTestChoiceShadow> packTestEveryKind()
{
    PackTestHolderShadow holder;
    holder.maybe = PackTestChoiceShadow{PackTestKind::counted, 8, {}, {}};
    holder.items = {PackTestChoiceShadow{PackTestKind::note, 1, {}, {}},
                    PackTestChoiceShadow{PackTestKind::texts, 0, {5, 6}, {}}};
    holder.texts = {7};
    return {{PackTestKind::soft, 0, {}, {}},        {PackTestKind::loud, 0, {}, {}},
            {PackTestKind::note, 1, {}, {}},        {PackTestKind::number, 2, {}, {}},
            {PackTestKind::owner, 3, {}, {}},       {PackTestKind::self, 0, {}, {}},
            {PackTestKind::date, 4, {}, {}},        {PackTestKind::counted, 5, {}, {}},
            {PackTestKind::notes, 0, {6, 7}, {}},   {PackTestKind::texts, 0, {8, 9, 10}, {}},
            {PackTestKind::holder, 0, {}, {holder}}};
}

// --- One choice -------------------------------------------------------------

TEST(ChoiceOfEveryKind, Pack)
{
    const std::vector<PackTestChoiceShadow> shadows = packTestEveryKind();
    CHECK(shadows.size() == std::size_t{PackTestChoice::kindCount});
    const std::vector<PackTestChoice> choices = packTestBuild(shadows);
    for (std::size_t i = 0; i < choices.size(); ++i)
    {
        CHECK(choices[i].kind() == static_cast<PackTestKind>(i));
        CHECK(packTestMatches(choices[i], shadows[i]));
        // The first two have the same type and no content. Only the kind tells
        // them apart.
        for (std::size_t j = 0; j < choices.size(); ++j)
        {
            CHECK((choices[i] == choices[j]) == (i == j));
        }
    }
}

TEST(ChoicesOfTheSameKindCompareTheirValues, Pack)
{
    const auto number = [](double value) { return PackTestChoice::make(PackTestKind::number, double{value}); };
    CHECK(number(1.5) == number(1.5));
    CHECK(number(1.5) != number(2.5));

    const auto texts = [](int count) {
        return packTestBuild(
            PackTestChoiceShadow{PackTestKind::texts, 0, std::vector<int>(static_cast<std::size_t>(count), 4), {}});
    };
    CHECK(texts(2) == texts(2));
    CHECK(texts(2) != texts(3));
    CHECK(texts(0) != texts(1));

    // A required member of the note that only one of them has.
    PackTestNote zero;
    zero.setMargin(Decimal::parse("0.00"));
    const PackTestChoice choice = PackTestChoice::make(PackTestKind::note, std::move(zero));
    CHECK(choice == PackTestChoice::make(PackTestKind::note, PackTestNote{}));
    CHECK(choice.as<PackTestNote>(PackTestKind::note).margin().toString() == "0.00");
}

// For the default alternative of a class, which can be of any sort.
template <const PackChoiceLayout &Layout> class PackTestDefaultChoice final : public PackedChoice<Layout>
{
  public:
    PackTestDefaultChoice() = default;

    template <typename T>
    PackTestDefaultChoice(unsigned index, T &&value) : PackedChoice<Layout>{index, std::move(value)}
    {
    }

    unsigned index() const noexcept
    {
        return this->packIndex();
    }

    template <typename T> const T &as(unsigned index) const noexcept
    {
        return this->template packGet<T>(index);
    }

    template <typename T> std::span<const T> listAs(unsigned index) const noexcept
    {
        return this->template packGetList<T>(index);
    }
};

constexpr PackAlternative kPackTestDefaultAlternatives[] = {packAlternative<Decimal>(), packAlternative<PackTestDate>(),
                                                            packAlternative<std::vector<PackTestNote>>(),
                                                            packAlternative<PackTestNote>()};
extern const PackChoiceLayout kPackTestDefaultDecimal;
extern const PackChoiceLayout kPackTestDefaultDate;
extern const PackChoiceLayout kPackTestDefaultList;
extern const PackChoiceLayout kPackTestDefaultNote;
const PackChoiceLayout kPackTestDefaultDecimal = packChoiceLayout(kPackTestDefaultAlternatives, 0);
const PackChoiceLayout kPackTestDefaultDate = packChoiceLayout(kPackTestDefaultAlternatives, 1);
const PackChoiceLayout kPackTestDefaultList = packChoiceLayout(kPackTestDefaultAlternatives, 2);
const PackChoiceLayout kPackTestDefaultNote = packChoiceLayout(kPackTestDefaultAlternatives, 3);

TEST(DefaultAlternativeOfAChoice, Pack)
{
    CHECK(PackTestChoice{}.kind() == PackTestKind::loud);
    CHECK(PackTestChoice{} == PackTestChoice::make(PackTestKind::loud, PackTestNothing{}));

    const PackTestDefaultChoice<kPackTestDefaultDecimal> decimal;
    CHECK(decimal.index() == 0);
    CHECK(decimal.as<Decimal>(0).toString() == "0");
    const PackTestDefaultChoice<kPackTestDefaultDate> date;
    CHECK(date.index() == 1);
    CHECK(date.as<PackTestDate>(1).year == 1900);
    CHECK(date == PackTestDefaultChoice<kPackTestDefaultDate>{1, PackTestDate{}});
    const PackTestDefaultChoice<kPackTestDefaultList> list;
    CHECK(list.index() == 2);
    CHECK(list.listAs<PackTestNote>(2).empty());
    CHECK(list == PackTestDefaultChoice<kPackTestDefaultList>{2, std::vector<PackTestNote>{}});
    const PackTestDefaultChoice<kPackTestDefaultNote> note;
    CHECK(note.index() == 3);
    CHECK(note.as<PackTestNote>(3) == PackTestNote{});

    // None of them needs memory.
    const std::int64_t allocations = packTestAllocations([] {
        const PackTestDefaultChoice<kPackTestDefaultDecimal> first;
        const PackTestDefaultChoice<kPackTestDefaultDate> second;
        const PackTestDefaultChoice<kPackTestDefaultList> third;
        const PackTestDefaultChoice<kPackTestDefaultNote> fourth;
    });
    CHECK(allocations == 0);
}

// The getter of another alternative than the one a choice has is a mistake. It
// returns a default value and does not read the slot as the wrong type.
TEST(OtherAlternativesOfAChoiceHaveTheirDefault, Pack)
{
    PackTestNote loud;
    loud.setText(PackTestCounted{3});
    const PackTestChoice note = PackTestChoice::make(PackTestKind::note, std::move(loud));
    CHECK(note.as<double>(PackTestKind::number) == 0.0);
    CHECK(note.as<PackTestOwner>(PackTestKind::owner) == PackTestOwner{});
    CHECK(note.as<PackTestDate>(PackTestKind::date) == PackTestDate{});
    CHECK(note.as<PackTestCounted>(PackTestKind::counted) == PackTestCounted{});
    CHECK(note.as<PackTestHolder>(PackTestKind::holder) == PackTestHolder{});
    CHECK(note.listAs<PackTestNote>(PackTestKind::notes).empty());

    const PackTestChoice number = PackTestChoice::make(PackTestKind::number, 1.5);
    CHECK(number.as<PackTestNote>(PackTestKind::note) == PackTestNote{});
}

// A choice whose default alternative is a list that has at least one item.
extern const PackChoiceLayout kPackTestAtLeastOneChoiceLayout;

class PackTestAtLeastOneChoice final : public PackedChoice<kPackTestAtLeastOneChoiceLayout>
{
  public:
    PackTestAtLeastOneChoice() = default;

    template <typename T> PackTestAtLeastOneChoice(unsigned index, T &&value) : PackedChoice{index, std::move(value)}
    {
    }

    std::span<const PackTestCounted> texts() const noexcept
    {
        return packGetRequiredList<PackTestCounted>(0);
    }
};

constexpr PackAlternative kPackTestAtLeastOneAlternatives[] = {packAlternative<OneOrMore<PackTestCounted>>(),
                                                               packAlternative<double>()};
const PackChoiceLayout kPackTestAtLeastOneChoiceLayout = packChoiceLayout(kPackTestAtLeastOneAlternatives, 0);

TEST(ChoiceWithARequiredList, Pack)
{
    using Texts = OneOrMore<PackTestCounted>;
    const PackTestAtLeastOneChoice start;
    CHECK(start.texts().size() == 1);
    CHECK(start.texts()[0] == PackTestCounted{});
    CHECK(start == PackTestAtLeastOneChoice{0, Texts{}});
    CHECK(start == PackTestAtLeastOneChoice{0, Texts{PackTestCounted{}}});

    Texts two{PackTestCounted{1}};
    two.add(PackTestCounted{2});
    const PackTestAtLeastOneChoice choice{0, Texts{two}};
    CHECK(choice.texts().size() == 2);
    CHECK(choice.texts()[1].value() == 2);
    CHECK(choice != start);
    const PackTestAtLeastOneChoice copy = choice;
    CHECK(copy == choice);

    // Another alternative is active.
    const PackTestAtLeastOneChoice number{1, 1.5};
    CHECK(number.texts().size() == 1);
    CHECK(number.texts()[0] == PackTestCounted{});
    CHECK(number != start);
}

// The same rule as for a required member: a zero is equal to the default, and is
// still written as it was read.
TEST(DefaultAlternativeKeepsTheSpellingOfZero, Pack)
{
    using Choice = PackTestDefaultChoice<kPackTestDefaultDecimal>;
    for (const char *const zero : {"0.00", "-0.00", "-0", "0"})
    {
        const Choice choice{0, Decimal::parse(zero)};
        CHECK(choice.as<Decimal>(0).toString() == zero);
        CHECK(choice == Choice{});
        CHECK(Choice{} == choice);
        const Choice copy = choice;
        CHECK(copy.as<Decimal>(0).toString() == zero);
    }
}

TEST(OnlyLargeAlternativesAllocate, Pack)
{
    const std::int64_t small = packTestAllocations([] {
        const PackTestChoice nothing = PackTestChoice::make(PackTestKind::soft, PackTestNothing{});
        PackTestChoice number = PackTestChoice::make(PackTestKind::number, 2.5);
        const PackTestChoice note = PackTestChoice::make(PackTestKind::note, PackTestNote{});
        const PackTestChoice copy = number;
        number = nothing;
    });
    CHECK(small == 0);

    // A date needs one block. The box is built open, and packed before the
    // choice has it, so the open block is only needed for a moment.
    const PackTestChoice date = PackTestChoice::make(PackTestKind::date, PackTestDate{2026, 12, 17});
    const std::int64_t live = packTestLive();
    {
        const PackTestChoice made = PackTestChoice::make(PackTestKind::date, PackTestDate{2026, 12, 17});
        CHECK(packTestLive() == live + 1);
        CHECK(made == date);
    }
    // A copy of it needs another block, and moving does not need anything.
    CHECK(packTestAllocations([&date] { const PackTestChoice copy = date; }) == 1);
    CHECK(packTestAllocations([&date] {
              PackTestChoice copy = date;
              const PackTestChoice moved = std::move(copy);
              copy = PackTestChoice{};
          }) == 1);
}

// An element that is still open stays open in the choice, and is packed when the
// choice becomes a member of an element. A copy of a choice is a member already,
// so it is packed.
TEST(AlternativeIsPackedWhenTheChoiceBecomesAMember, Pack)
{
    PackTestNote note = packTestNote(2);
    CHECK(note.handle().isOpen());
    const std::byte *const block = note.handle().pointer();
    PackTestChoice choice = PackTestChoice::make(PackTestKind::note, std::move(note));
    CHECK(choice.as<PackTestNote>(PackTestKind::note).handle().isOpen());
    CHECK(choice.as<PackTestNote>(PackTestKind::note).handle().pointer() == block);
    CHECK(packTestMatches(choice.as<PackTestNote>(PackTestKind::note), 2));

    const PackTestChoice copy = choice;
    CHECK(copy.as<PackTestNote>(PackTestKind::note).handle().isPacked());
    CHECK(copy == choice);

    PackTestHolder holder;
    holder.addItem(std::move(choice));
    holder.setNeeded(PackTestChoice::make(PackTestKind::note, packTestNote(3)));
    CHECK(holder.items()[0].as<PackTestNote>(PackTestKind::note).handle().isPacked());
    CHECK(packTestMatches(holder.items()[0].as<PackTestNote>(PackTestKind::note), 2));
    CHECK(holder.needed().as<PackTestNote>(PackTestKind::note).handle().isPacked());
    CHECK(packTestMatches(holder.needed().as<PackTestNote>(PackTestKind::note), 3));

    // The items of a list are packed when the list is put in its box.
    std::vector<PackTestNote> notes;
    notes.push_back(packTestNote(3));
    notes.push_back(packTestNote(4));
    const PackTestChoice list = PackTestChoice::make(PackTestKind::notes, std::move(notes));
    for (const PackTestNote &item : list.listAs<PackTestNote>(PackTestKind::notes))
    {
        CHECK(item.handle().isPacked());
    }
    CHECK(packTestMatches(list.listAs<PackTestNote>(PackTestKind::notes)[1], 4));

    // A choice that holds an element that holds choices: every level is packed.
    PackTestHolder inner;
    inner.addItem(PackTestChoice::make(PackTestKind::note, packTestNote(5)));
    PackTestHolder outer;
    outer.addItem(PackTestChoice::make(PackTestKind::holder, std::move(inner)));
    const PackTestHolder &held = outer.items()[0].as<PackTestHolder>(PackTestKind::holder);
    CHECK(held.handle().isPacked());
    CHECK(held.items()[0].as<PackTestNote>(PackTestKind::note).handle().isPacked());
    CHECK(packTestMatches(held.items()[0].as<PackTestNote>(PackTestKind::note), 5));
}

// A choice whose element uses an arena is moved out of it, as a member element
// would be, when the choice goes to a parent without that arena.
TEST(ChoiceWithAnElementFromAnArena, Pack)
{
    PackTestHolder holder;
    {
        PackContext context;
        PackTestHolder inner{context};
        inner.addItem(PackTestChoice::make(PackTestKind::note, packTestNote(6)));
        inner.setNeeded(PackTestChoice::make(PackTestKind::date, PackTestDate{1, 2, 3}));
        const PackTestNote &note = inner.items()[0].as<PackTestNote>(PackTestKind::note);
        CHECK(note.handle().isPacked());
        CHECK((packLoadMask(note.handle().pointer(), kPackTestNoteLayoutValue) & kPackTag) != 0);
        holder.setMaybe(PackTestChoice::make(PackTestKind::holder, std::move(inner)));
    }
    const PackTestHolder &held = holder.maybe()->as<PackTestHolder>(PackTestKind::holder);
    const PackTestNote &note = held.items()[0].as<PackTestNote>(PackTestKind::note);
    CHECK((packLoadMask(note.handle().pointer(), kPackTestNoteLayoutValue) & kPackTag) == 0);
    CHECK(packTestMatches(note, 6));
    CHECK(held.needed().as<PackTestDate>(PackTestKind::date) == PackTestDate{1, 2, 3});
}

// --- Copies and moves -------------------------------------------------------

// From every kind to every other one.
TEST(AssigningAChoiceOverAnother, Pack)
{
    const std::vector<PackTestChoiceShadow> shadows = packTestEveryKind();
    const std::vector<PackTestChoice> choices = packTestBuild(shadows);
    const std::int64_t alive = PackTestCounted::alive;
    const std::int64_t live = packTestLive();
    bool good = true;
    for (std::size_t i = 0; i < choices.size(); ++i)
    {
        for (std::size_t j = 0; j < choices.size(); ++j)
        {
            PackTestChoice target = choices[i];
            target = choices[j];
            good = good && packTestMatches(target, shadows[j]);

            PackTestChoice source = choices[i];
            target = std::move(source);
            good = good && packTestMatches(target, shadows[i]);
            // A choice that was moved from can be used again.
            source = choices[j];
            good = good && packTestMatches(source, shadows[j]);

            const PackTestChoice moved = std::move(source);
            good = good && packTestMatches(moved, shadows[j]) && target == choices[i];
        }
        good = good && packTestMatches(choices[i], shadows[i]);
    }
    const std::int64_t leaked = packTestLive() - live;
    CHECK(good);
    CHECK(leaked == 0);
    CHECK(PackTestCounted::alive == alive);
    CHECK(PackTestCounted::misplaced == 0);
    CHECK(PackTestSelf::misplaced == 0);
}

TEST(AssigningAChoiceToItself, Pack)
{
    for (const PackTestChoiceShadow &shadow : packTestEveryKind())
    {
        PackTestChoice choice = packTestBuild(shadow);
        // Through a reference, so that compilers do not warn about it.
        PackTestChoice &same = choice;
        choice = same;
        CHECK(packTestMatches(choice, shadow));
        choice = std::move(same);
        CHECK(packTestMatches(choice, shadow));
    }
}

// The old value is destroyed, and the new one is a part of it.
TEST(AssigningAPartOfAChoiceToIt, Pack)
{
    const PackTestChoiceShadow shadow = packTestEveryKind().back();
    const PackTestChoiceShadow part = shadow.holder.front().items[1];

    PackTestChoice copied = packTestBuild(shadow);
    copied = copied.as<PackTestHolder>(PackTestKind::holder).items()[1];
    CHECK(packTestMatches(copied, part));

    PackTestChoice moved = packTestBuild(shadow);
    // The getters return views to const, but the choice is not const.
    moved = std::move(const_cast<PackTestChoice &>(moved.as<PackTestHolder>(PackTestKind::holder).items()[1]));
    CHECK(packTestMatches(moved, part));
}

// --- Random changes ---------------------------------------------------------

// Makes random changes to an element that holds choices, and the same ones to its
// shadow.
class PackTestHolderMutator
{
  public:
    explicit PackTestHolderMutator(unsigned seed) : m_random{seed}
    {
    }

    PackTestHolder holder;
    PackTestHolderShadow shadow;

    void change()
    {
        switch (pick(10))
        {
        case 0:
            shadow.maybe = randomChoice(true);
            holder.setMaybe(packTestBuild(*shadow.maybe));
            break;
        case 1:
            shadow.maybe.reset();
            holder.setMaybe(std::nullopt);
            break;
        case 2:
            shadow.needed = randomChoice(true);
            holder.setNeeded(packTestBuild(shadow.needed));
            break;
        case 3:
            shadow.needed = PackTestChoiceShadow{};
            holder.setNeeded(PackTestChoice{});
            break;
        case 4:
        case 5:
            shadow.items.push_back(randomChoice(true));
            holder.addItem(packTestBuild(shadow.items.back()));
            break;
        case 6:
            shadow.items.resize(static_cast<std::size_t>(pick(4)), randomChoice(false));
            holder.setItems(packTestBuild(shadow.items));
            break;
        case 7:
            shadow.texts.push_back(pick(100));
            holder.addText(PackTestCounted{shadow.texts.back()});
            break;
        case 8:
            // Puts a choice over another one that is in the same element.
            if (!shadow.items.empty())
            {
                const std::size_t from = static_cast<std::size_t>(pick(static_cast<int>(shadow.items.size())));
                shadow.needed = PackTestChoiceShadow{shadow.items[from]};
                holder.setNeeded(holder.items()[from]);
            }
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

    // Only the outer choices can have a holder, so that they do not get larger and
    // larger.
    PackTestChoiceShadow randomChoice(bool outer)
    {
        PackTestChoiceShadow choice;
        choice.kind = static_cast<PackTestKind>(pick(PackTestChoice::kindCount - (outer ? 0 : 1)));
        switch (choice.kind)
        {
        case PackTestKind::soft:
        case PackTestKind::loud:
        case PackTestKind::self:
            break;
        case PackTestKind::notes:
        case PackTestKind::texts:
            choice.numbers.resize(static_cast<std::size_t>(pick(4)), pick(100));
            break;
        case PackTestKind::holder: {
            PackTestHolderShadow content;
            content.needed = randomChoice(false);
            content.items.resize(static_cast<std::size_t>(pick(3)), randomChoice(false));
            choice.holder.push_back(content);
            break;
        }
        default:
            choice.number = pick(100);
            break;
        }
        return choice;
    }

    void copyAndMove()
    {
        PackTestHolder &same = holder;
        switch (pick(4))
        {
        case 0:
            holder = same;
            break;
        case 1: {
            PackTestHolder other = holder;
            holder = std::move(other);
            break;
        }
        case 2:
            // Goes on with a packed element, which the next setter opens.
            holder.packSettle(nullptr);
            break;
        default:
            holder = PackTestHolder{};
            shadow = PackTestHolderShadow{};
            break;
        }
    }

    std::mt19937 m_random;
};

TEST(RandomChangesToChoicesMatchOrdinaryMembers, Pack)
{
    constexpr unsigned seeds = 40;
    constexpr int steps = 100;
    // Checked after each step, but reported once, as in PackTest.cpp. The counts
    // are taken after the string exists, because in a debug build of the Microsoft
    // library even an empty string allocates.
    std::string failure;
    const std::int64_t alive = PackTestCounted::alive;
    const std::int64_t live = packTestLive();
    for (unsigned seed = 0; seed < seeds && failure.empty(); ++seed)
    {
        PackTestHolderMutator mutator{seed};
        for (int step = 0; step < steps && failure.empty(); ++step)
        {
            const PackTestHolderShadow shadowBefore = mutator.shadow;
            const PackTestHolder before = packTestBuild(shadowBefore);
            mutator.change();
            const PackTestHolder built = packTestBuild(mutator.shadow);
            const bool changed = !(mutator.shadow == shadowBefore);
            if (!packTestMatches(mutator.holder, mutator.shadow) || mutator.holder != built ||
                !(PackTestHolder{mutator.holder} == built) ||
                !(PackTestHolder{kPackPackedCopy, mutator.holder} == built) || (mutator.holder != before) != changed ||
                PackTestCounted::misplaced != 0 || PackTestSelf::misplaced != 0)
            {
                failure = "seed " + std::to_string(seed) + ", step " + std::to_string(step);
            }
        }
    }
    const std::int64_t leaked = packTestLive() - live;
    CHECK(failure == "");
    CHECK(leaked == 0);
    CHECK(PackTestCounted::alive == alive);
}

// --- Failing allocations ----------------------------------------------------

TEST(FailedCopyOfAChoiceLeavesNothingBehind, Pack)
{
    const std::vector<PackTestChoiceShadow> shadows = packTestEveryKind();
    for (const PackTestChoiceShadow &startShadow : shadows)
    {
        const PackTestChoice start = packTestBuild(startShadow);
        for (const PackTestChoiceShadow &shadow : shadows)
        {
            const PackTestChoice expected = packTestBuild(shadow);
            const std::int64_t ofACopy = packTestAllocations([&expected] { const PackTestChoice copy = expected; });
            const int assigned = packTestFailEach(
                start, expected, [&expected] { return expected; },
                [](PackTestChoice &choice, const PackTestChoice &argument) { choice = argument; });
            CHECK(assigned == ofACopy);
        }
    }
}

TEST(FailedFactoryLeavesNothingBehind, Pack)
{
    const PackTestChoice start = packTestBuild(packTestEveryKind()[2]);

    // The open block of the box, and the packed one.
    const PackTestChoice date = packTestBuild(PackTestChoiceShadow{PackTestKind::date, 4, {}, {}});
    const int ofADate = packTestFailEach(
        start, date, [] { return PackTestDate{4, 2, 3}; },
        [](PackTestChoice &choice, PackTestDate &argument) {
            choice = PackTestChoice::make(PackTestKind::date, std::move(argument));
        });
    CHECK(ofADate == 2);

    // The note stays open, and is only moved into the slot.
    const PackTestChoice note = packTestBuild(PackTestChoiceShadow{PackTestKind::note, 4, {}, {}});
    const int ofANote = packTestFailEach(
        start, note, [] { return packTestNote(4); },
        [](PackTestChoice &choice, PackTestNote &argument) {
            choice = PackTestChoice::make(PackTestKind::note, std::move(argument));
        });
    CHECK(ofANote == 0);

    // The open block of the box, the memory of its list, the blocks of the two
    // notes, and the packed block of the box.
    const PackTestChoice notes = packTestBuild(PackTestChoiceShadow{PackTestKind::notes, 0, {4, 5}, {}});
    const int ofNotes = packTestFailEach(
        start, notes,
        [] {
            std::vector<PackTestNote> argument;
            argument.push_back(packTestNote(4));
            argument.push_back(packTestNote(5));
            return argument;
        },
        [](PackTestChoice &choice, std::vector<PackTestNote> &argument) {
            choice = PackTestChoice::make(PackTestKind::notes, std::move(argument));
        });
    // With 4-byte pointers the sizes are different, and one allocation less is
    // needed.
    CHECK(ofNotes == (sizeof(void *) == 8 ? 5 : 4));
}

TEST(FailedChangeOfAnElementWithChoices, Pack)
{
    const PackTestHolderShadow shadow = packTestEveryKind().back().holder.front();
    const PackTestHolder start = packTestBuild(shadow);
    const std::int64_t ofACopy = packTestAllocations([&start] { const PackTestHolder copy = start; });
    const int copied = packTestFailEach(
        PackTestHolder{}, start, [&start] { return start; },
        [](PackTestHolder &holder, const PackTestHolder &argument) { holder = argument; });
    CHECK(copied == ofACopy);

    PackTestHolder expected = start;
    expected.addItem(packTestBuild(PackTestChoiceShadow{PackTestKind::counted, 3, {}, {}}));
    const int added = packTestFailEach(
        start, expected, [] { return packTestBuild(PackTestChoiceShadow{PackTestKind::counted, 3, {}, {}}); },
        [](PackTestHolder &holder, PackTestChoice &argument) {
            packAdd<PackTestChoice>(holder.handle(), kPackTestHolderLayoutValue, PackTestHolder::itemsBit,
                                    std::move(argument));
        });
    CHECK(added == 1);
}
