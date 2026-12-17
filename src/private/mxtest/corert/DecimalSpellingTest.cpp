// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// A Decimal gives back the exact text that it was parsed from. The core round trip cannot check that, because
// it removes zeros from the end of a decimal and compares numbers within a tolerance. These tests compare the
// text itself, and the bits of the number, for every decimal in the corpus and for a large set of made-up ones.

#include "cpul/cpulTestHarness.h"
#include "mx/core/Decimal.h"
#include "mx/core/Lexical.h"
#include "mxpugi/mxpugi.hpp"
#include "mxtest/corert/CoreRoundtripImpl.h"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <random>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

// Parses `text` into `decimal` and says what is wrong with the result, or gives an empty string when it is
// right. `spelling` is `text` without the whitespace around it. The two numbers are compared by their bits,
// since == does not see the difference between 0 and -0.
std::string decimalSpellingProblem(std::string_view text, std::string_view spelling, mx::core::Decimal &decimal)
{
    const std::string quoted = "\"" + std::string{text} + "\"";
    double expected = 0.0;
    if (!mx::core::Decimal::tryParse(text, decimal) || !mx::core::tryParseDouble(text, expected))
    {
        return quoted + " does not parse";
    }
    const std::string written = decimal.toString();
    if (written != spelling)
    {
        return quoted + " is written as \"" + written + "\"";
    }
    if (std::bit_cast<std::uint64_t>(decimal.value()) != std::bit_cast<std::uint64_t>(expected))
    {
        return quoted + " has another value than tryParseDouble gives";
    }
    return {};
}

// Reports all the problems of a test at once. One mistake can change many thousands of spellings, so only the
// first ones are shown.
void decimalSpellingReport(const std::vector<std::string> &problems)
{
    constexpr std::size_t maxShown = 20;
    std::string shown;
    for (std::size_t i = 0; i < problems.size() && i < maxShown; ++i)
    {
        shown += problems[i] + "\n";
    }
    INFO(shown);
    CHECK(problems.size() == 0);
}

// Adds the attribute values and the text of `node`, and of everything below it.
void decimalSpellingCollect(const mxpugi::xml_node &node, std::unordered_set<std::string> &texts)
{
    for (const mxpugi::xml_attribute &attribute : node.attributes())
    {
        texts.insert(attribute.value());
    }
    for (const mxpugi::xml_node &child : node.children())
    {
        if (child.type() == mxpugi::node_pcdata || child.type() == mxpugi::node_cdata)
        {
            texts.insert(child.value());
        }
        else
        {
            decimalSpellingCollect(child, texts);
        }
    }
}

// Takes every text that reads as a number, instead of a list of the elements and attributes that are decimals,
// so that none are missed. Some of them, such as a measure number, are not decimals in MusicXML, which does no
// harm.
TEST_CASE("decimal-spelling-corpus", "[decimal-spelling]")
{
    std::unordered_set<std::string> texts;
    for (const std::string &path : mxtest::corert::discoverInputFiles())
    {
        mxpugi::xml_document doc;
        INFO(path);
        REQUIRE(doc.load_file(path.c_str()));
        decimalSpellingCollect(doc.document_element(), texts);
    }

    std::vector<std::string> problems;
    std::size_t decimalCount = 0;
    // One Decimal takes all the spellings, so each parse also has to replace what the one before it left.
    mx::core::Decimal decimal;
    for (const std::string &text : texts)
    {
        double value = 0.0;
        if (!mx::core::tryParseDouble(text, value))
        {
            continue;
        }
        ++decimalCount;
        const std::string problem = decimalSpellingProblem(text, mx::core::trimWhitespace(text), decimal);
        if (!problem.empty())
        {
            problems.push_back(problem);
        }
    }
    decimalSpellingReport(problems);
    // The corpus has many more than this. A small count means that the test did not find them.
    CHECK(decimalCount > 10000);
}

// The shape of a made-up spelling: how many digits of each kind it has.
struct DecimalSpellingShape
{
    std::string_view sign;
    int leadingZeros;   // zeros before the first digit of the integer part
    int integerDigits;  // digits of the integer part after those zeros
    int fractionDigits; // digits after the point, or -1 when there is no point
    int trailingZeros;  // how many of the fraction digits are zeros at the end
};

// Which digits fill a shape. The smallest and the largest number of a shape are where rounding would go wrong
// first.
enum class DecimalSpellingFill
{
    smallest, // zeros, with a 1 only where the shape needs a digit that is not zero
    largest,  // nines
    random,
};

// Writes a number of the shape. The first integer digit is never zero, and neither is the fraction digit before
// the trailing zeros, so that the spelling has exactly the count of zeros that the shape says.
//
// The random digits come from `%`, because std::uniform_int_distribution gives different numbers in each
// standard library, and a failure should be the same one everywhere.
std::string decimalSpellingMake(const DecimalSpellingShape &shape, DecimalSpellingFill fill, std::mt19937 &random)
{
    const auto digit = [&](bool notZero) {
        switch (fill)
        {
        case DecimalSpellingFill::smallest:
            return notZero ? '1' : '0';
        case DecimalSpellingFill::largest:
            return '9';
        case DecimalSpellingFill::random:
            break;
        }
        return static_cast<char>(notZero ? '1' + random() % 9 : '0' + random() % 10);
    };
    std::string out{shape.sign};
    out.append(static_cast<std::size_t>(shape.leadingZeros), '0');
    for (int i = 0; i < shape.integerDigits; ++i)
    {
        out += digit(i == 0);
    }
    if (shape.fractionDigits >= 0)
    {
        out += '.';
        const int otherDigits = shape.fractionDigits - shape.trailingZeros;
        for (int i = 0; i < otherDigits; ++i)
        {
            out += digit(i == otherDigits - 1);
        }
        out.append(static_cast<std::size_t>(shape.trailingZeros), '0');
    }
    return out;
}

// Decimal has a compact form for common spellings and keeps the text of the others. Which form it takes depends
// on the counts in DecimalSpellingShape, so this goes through all the combinations of them, up to a few more
// digits than the compact form can hold: 8 after the point and 15 in all.
TEST_CASE("decimal-spelling-fuzz", "[decimal-spelling]")
{
    constexpr int maxIntegerDigits = 17;
    constexpr int maxFractionDigits = 10;

    std::mt19937 random{20260};
    std::vector<std::string> problems;
    std::size_t plainCount = 0;
    std::size_t otherCount = 0;
    mx::core::Decimal decimal;
    const auto check = [&](std::string_view text, std::string_view spelling) {
        ++(mx::core::Decimal::isFormattedSpelling(spelling) ? plainCount : otherCount);
        const std::string problem = decimalSpellingProblem(text, spelling, decimal);
        if (!problem.empty())
        {
            problems.push_back(problem);
        }
    };
    const auto checkShape = [&](const DecimalSpellingShape &shape) {
        for (const auto fill : {DecimalSpellingFill::smallest, DecimalSpellingFill::largest})
        {
            const std::string spelling = decimalSpellingMake(shape, fill, random);
            check(spelling, spelling);
        }
        // The compact form is made with arithmetic, so it gets more random numbers than a kept text does.
        const std::string sample = decimalSpellingMake(shape, DecimalSpellingFill::smallest, random);
        const int randomFills = mx::core::Decimal::isFormattedSpelling(sample) ? 50 : 3;
        for (int i = 0; i < randomFills; ++i)
        {
            const std::string spelling = decimalSpellingMake(shape, DecimalSpellingFill::random, random);
            check(spelling, spelling);
            check(" \r\n\t" + spelling + "\n ", spelling);
        }
        constexpr const char *exponents[] = {"e0", "E5", "e+12", "e-07"};
        std::string spelling = decimalSpellingMake(shape, DecimalSpellingFill::random, random);
        spelling += exponents[random() % 4];
        check(spelling, spelling);
    };

    for (const std::string_view sign : {"", "-", "+"})
    {
        for (int leadingZeros = 0; leadingZeros <= 2; ++leadingZeros)
        {
            for (int integerDigits = 0; integerDigits <= maxIntegerDigits; ++integerDigits)
            {
                const bool hasInteger = leadingZeros + integerDigits > 0;
                if (hasInteger)
                {
                    checkShape({sign, leadingZeros, integerDigits, -1, 0});
                }
                // A number needs a digit on one side of the point.
                for (int fractionDigits = hasInteger ? 0 : 1; fractionDigits <= maxFractionDigits; ++fractionDigits)
                {
                    for (int trailingZeros = 0; trailingZeros <= fractionDigits; ++trailingZeros)
                    {
                        checkShape({sign, leadingZeros, integerDigits, fractionDigits, trailingZeros});
                    }
                }
            }
        }
    }
    decimalSpellingReport(problems);
    // Both forms have to get a good share of the spellings, or the test does not check what it should.
    CHECK(plainCount > 10000);
    CHECK(otherCount > 10000);
}
