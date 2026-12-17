// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Tests for the 8-byte string that mx::core stores, and for the types made of
// one. Text of up to 7 bytes is in the object and longer text is on the heap,
// so the tests use lengths on both sides of that limit.

#include "cpul/cpulTestHarness.h"

#include "mx/core/CompactString.h"
#include "mx/core/Language.h"
#include "mx/core/NameToken.h"
#include "mx/core/Token.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace mx::core;

// Texts of every length from 0 to 16, and two longer ones. The last one has a
// NUL byte near the start and bytes that are negative when char is signed.
inline std::vector<std::string> compactStringTestTexts()
{
    const std::string letters = "abcdefghijklmnop";
    std::vector<std::string> texts;
    for (std::size_t size = 0; size <= letters.size(); ++size)
    {
        texts.push_back(letters.substr(0, size));
    }
    texts.push_back(std::string(1000, 'x'));
    texts.push_back(std::string{"a\0b\xFF\xFE", 5});
    texts.push_back(std::string{"a\0b\xFF\xFE and more", 14});
    return texts;
}

// True when the text is inside the object.
inline bool compactStringTestIsInPlace(const CompactString &s)
{
    const char *const begin = reinterpret_cast<const char *>(&s);
    const char *const text = s.view().data();
    return text >= begin && text < begin + sizeof(s);
}

TEST(HoldsTextOfEveryLength, CompactString)
{
    for (const std::string &text : compactStringTestTexts())
    {
        const CompactString s{text};
        CHECK(s.view() == text);
        CHECK_EQUAL(text.size(), s.view().size());
        CHECK_EQUAL(text.size() <= 7, compactStringTestIsInPlace(s));
    }
}

TEST(DefaultIsEmpty, CompactString)
{
    const CompactString s;
    CHECK(s.view().empty());
    CHECK(s == CompactString{""});
    CHECK(s == CompactString{std::string_view{}}); // data() is null
}

TEST(ConvertsFromAndToTheUsualStrings, CompactString)
{
    const std::string text = "Violoncello";
    const CompactString fromLiteral = "Violoncello";
    const CompactString fromString = text;
    const CompactString fromView = std::string_view{text};
    const std::optional<CompactString> fromOptional = std::optional<std::string>{text};
    CHECK(fromLiteral == text);
    CHECK(fromString == std::string_view{text});
    CHECK("Violoncello" == fromView);
    CHECK(fromOptional == fromLiteral);
    const std::string_view view = fromLiteral;
    CHECK(view == text);
    CHECK(std::string{fromLiteral} == text);
}

TEST(CopiesAreDeep, CompactString)
{
    for (const std::string &text : compactStringTestTexts())
    {
        std::optional<CompactString> original{text};
        const CompactString copy{*original};
        CompactString assigned{"something else that is long"};
        assigned = *original;
        CHECK(copy.view().data() != original->view().data());
        original.reset();
        CHECK(copy == text);
        CHECK(assigned == text);
    }
}

TEST(MovedFromIsEmpty, CompactString)
{
    for (const std::string &text : compactStringTestTexts())
    {
        CompactString original{text};
        CompactString moved{std::move(original)};
        CHECK(moved == text);
        CHECK(original == CompactString{});
        CHECK(original.view().empty());

        CompactString assigned{"something else that is long"};
        assigned = std::move(moved);
        CHECK(assigned == text);
        CHECK(moved == CompactString{});

        // A moved-from string can be used again.
        moved = text;
        CHECK(moved == text);
    }
}

TEST(SelfAssignmentKeepsTheText, CompactString)
{
    for (const std::string &text : compactStringTestTexts())
    {
        CompactString s{text};
        CompactString &same = s;
        s = same;
        CHECK(s == text);
        s = std::move(same);
        CHECK(s == text);
    }
}

TEST(CanBeAssignedAPartOfItself, CompactString)
{
    // The view refers to the memory that the assignment replaces.
    for (const std::string &text : compactStringTestTexts())
    {
        if (text.empty())
        {
            continue;
        }
        CompactString s{text};
        s = s.view().substr(1);
        CHECK(s == text.substr(1));
    }
}

TEST(EqualWhenTheTextIsEqual, CompactString)
{
    const std::vector<std::string> texts = compactStringTestTexts();
    for (const std::string &a : texts)
    {
        for (const std::string &b : texts)
        {
            CHECK_EQUAL(a == b, CompactString{a} == CompactString{b});
            CHECK_EQUAL(a == b, CompactString{a} == b);
        }
    }
    // Same length, different text.
    CHECK(CompactString{"abc"} != CompactString{"abd"});
    CHECK(CompactString{"abcdefghi"} != CompactString{"abcdefghj"});
}

TEST(SurvivesAGrowingVector, CompactString)
{
    std::vector<CompactString> strings;
    const std::vector<std::string> texts = compactStringTestTexts();
    for (int i = 0; i < 10; ++i)
    {
        strings.insert(strings.end(), texts.begin(), texts.end());
    }
    strings.erase(strings.begin(), strings.begin() + static_cast<std::ptrdiff_t>(texts.size()));
    for (std::size_t i = 0; i < strings.size(); ++i)
    {
        CHECK(strings[i] == texts[i % texts.size()]);
    }
}

// A type of two bytes, as small as an enumeration may be.
enum class CompactStringTestEnum : std::uint16_t
{
    zero = 0,
    one = 1,
    largest = 0xFFFF
};

TEST(HoldsTextOrAValue, CompactStringOr)
{
    using Either = CompactStringOr<CompactStringTestEnum>;
    for (const auto value : {CompactStringTestEnum::zero, CompactStringTestEnum::one, CompactStringTestEnum::largest})
    {
        Either either{value};
        CHECK(!either.isText());
        CHECK(either.value() == value);
        CHECK(either.text().empty());

        const Either copy{either};
        CHECK(copy == either);
        CHECK(copy.value() == value);
        Either assigned{CompactString{"a text that is on the heap"}};
        CHECK(assigned != either);
        assigned = either;
        CHECK(assigned == either);

        const Either moved{std::move(either)};
        CHECK(moved.value() == value);
        CHECK(either.isText());
        CHECK(either.text().empty());

        for (const std::string &text : compactStringTestTexts())
        {
            CHECK(Either{CompactString{text}} != moved);
        }
    }
    for (const std::string &text : compactStringTestTexts())
    {
        const Either either{CompactString{text}};
        CHECK(either.isText());
        CHECK(either.text() == text);
        CHECK(either.value() == CompactStringTestEnum::zero);
        const Either copy{either};
        CHECK(copy == either);
    }
}

// Setting a wrapper to a part of its own text is safe, whether or not the text
// has to be repaired on the way.
TEST(WrappersCanBeSetToTheirOwnText, CompactString)
{
    for (const std::string_view text : {"abc", "abcdefghijkl"})
    {
        Token token{text};
        token.setValue(token.value().substr(1));
        CHECK(token.value() == text.substr(1));

        Token repaired{"a1" + std::string{text}};
        repaired.setValue(repaired.value().substr(1)); // begins with a digit
        CHECK(repaired.value() == text);

        NameToken name{text};
        name.setValue(name.value().substr(1));
        CHECK(name.value() == text.substr(1));
    }
    Language language{"en-Latn-GB"};
    language.setValue(language.value().substr(0, 2));
    CHECK(language.value() == "en");
}
