// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Tests for OptRef, the view that the getter of an optional member returns.

#include "cpul/cpulTestHarness.h"

#include "mx/core/CompactString.h"
#include "mx/core/Decimal.h"
#include "mx/core/OptRef.h"
#include "mx/core/generated/Opus.h"
#include "mx/core/generated/Stem.h"
#include "mx/core/generated/Tenths.h"
#include "mx/core/generated/Work.h"

#include <optional>
#include <string>
#include <type_traits>
#include <utility>

using namespace mx::core;

// An element with one attribute, to take a view of it.
inline Stem optRefTestStem(double defaultX)
{
    Stem stem;
    stem.setDefaultX(Tenths{Decimal{defaultX}});
    return stem;
}

// A view cannot be made from any value or pointer.
static_assert(!std::is_constructible_v<OptRef<Tenths>, const Tenths *>);
static_assert(!std::is_constructible_v<OptRef<Tenths>, const Tenths &>);

TEST(ReadsLikeStdOptional, OptRef)
{
    const Tenths five{Decimal{5.0}};
    const Stem stem = optRefTestStem(5.0);
    const OptRef<Tenths> present = stem.defaultX();
    const OptRef<Tenths> absent;

    CHECK(present);
    CHECK(present.has_value());
    CHECK(*present == five);
    CHECK(&*present == &present.value());
    CHECK_EQUAL(5.0, present->value().value());
    CHECK(present.value_or(Tenths{}) == five);
    CHECK(absent.value_or(five) == five);

    // A view refers to the value in the element. It is not a copy.
    const OptRef<Tenths> again = stem.defaultX();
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
    const Stem withFive = optRefTestStem(5.0);
    const Stem alsoWithFive = optRefTestStem(5.0);
    const Stem withSix = optRefTestStem(6.0);
    const OptRef<Tenths> present = withFive.defaultX();
    const OptRef<Tenths> absent;

    CHECK(present == alsoWithFive.defaultX());
    CHECK(present != withSix.defaultX());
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

TEST(ElementGettersReturnViews, OptRef)
{
    // One member is a string and the other one is an element.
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
