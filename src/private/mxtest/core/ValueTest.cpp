// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Construction-safety tests for representative generated value types:
// clamping on construct and set, named-factory enums, structural bespoke
// shapes, and union dispatch.

#include "cpul/cpulTestHarness.h"

#include "mx/core/Decimal.h"
#include "mx/core/Language.h"
#include "mx/core/Lexical.h"
#include "mx/core/NameToken.h"
#include "mx/core/Token.h"
#include "mx/core/generated/AboveBelow.h"
#include "mx/core/generated/ActuateType.h"
#include "mx/core/generated/CSSFontSize.h"
#include "mx/core/generated/Color.h"
#include "mx/core/generated/CommaSeparatedText.h"
#include "mx/core/generated/EndingNumber.h"
#include "mx/core/generated/FontFamily.h"
#include "mx/core/generated/FontSize.h"
#include "mx/core/generated/InstrumentSound.h"
#include "mx/core/generated/MIDI128.h"
#include "mx/core/generated/MIDI16.h"
#include "mx/core/generated/MIDI16384.h"
#include "mx/core/generated/Mode.h"
#include "mx/core/generated/NonNegativeInteger.h"
#include "mx/core/generated/NoteTypeValue.h"
#include "mx/core/generated/NumberOrNormal.h"
#include "mx/core/generated/Octave.h"
#include "mx/core/generated/PositiveDivisions.h"
#include "mx/core/generated/PositiveInteger.h"
#include "mx/core/generated/PositiveIntegerOrEmpty.h"
#include "mx/core/generated/RotationDegrees.h"
#include "mx/core/generated/ShowType.h"
#include "mx/core/generated/SmuflAccidentalGlyphName.h"
#include "mx/core/generated/SmuflCodaGlyphName.h"
#include "mx/core/generated/SmuflWavyLineGlyphName.h"
#include "mx/core/generated/SoundID.h"
#include "mx/core/generated/TimeOnly.h"
#include "mx/core/generated/TypeType.h"
#include "mx/core/generated/XMLSpace.h"
#include "mx/core/generated/YyyyMmDd.h"

#include <bit>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <string>
#include <utility>
#include <vector>

using namespace mx::core;

TEST(EnumFactoriesAndWire, Values)
{
    CHECK_EQUAL(std::string_view{"above"}, AboveBelow::above().toString());
    CHECK_EQUAL(std::string_view{"below"}, AboveBelow::below().toString());
    CHECK(AboveBelow::above() == AboveBelow{});
    CHECK(AboveBelow::above().tag() == AboveBelow::Tag::above);
}

TEST(EnumStrictAndLenientParse, Values)
{
    AboveBelow v;
    CHECK(AboveBelow::tryParse("below", v));
    CHECK(v == AboveBelow::below());
    CHECK(!AboveBelow::tryParse("sideways", v));
    // Lenient falls back to the first variant.
    CHECK(AboveBelow::parse("sideways") == AboveBelow::above());
    CHECK_EQUAL(std::string_view{"1024th"}, NoteTypeValue::_1024th().toString());
}

TEST(NumberClampOnConstructAndSet, Values)
{
    CHECK_EQUAL(1, MIDI16{0}.value());
    CHECK_EQUAL(16, MIDI16{99}.value());
    CHECK_EQUAL(7, MIDI16{7}.value());
    // The natural zero is the clamped default.
    CHECK_EQUAL(1, MIDI16{}.value());
    MIDI16 c{5};
    c.setValue(-3);
    CHECK_EQUAL(1, c.value());
}

TEST(NumberLexicalThenClampParse, Values)
{
    // The established corpus policy: lexically-strict parse, then clamp.
    CHECK_EQUAL(1, MIDI16::parse("0").value());
    CHECK_EQUAL(1, MIDI16::parse("garbage").value()); // 0, clamped
    MIDI16 v;
    CHECK(MIDI16::tryParse("12", v));
    CHECK_EQUAL(12, v.value());
    CHECK(!MIDI16::tryParse("12abc", v));
    CHECK_EQUAL(0, Octave::parse("-4").value());
    CHECK_EQUAL(9, Octave::parse("99").value());
}

// These types are stored in one or two bytes. A number that does not fit in them must be clamped, not
// cut down to its low bits: 300 is 44 in one byte, and 70000 is 4464 in two.
TEST(NarrowNumberClampsBeforeItIsStored, Values)
{
    ValueParseOutcome outcome = ValueParseOutcome::valid;
    CHECK_EQUAL(128, MIDI128::parse("300", outcome).value());
    CHECK(ValueParseOutcome::adjusted == outcome);
    CHECK_EQUAL(1, MIDI128::parse("-1", outcome).value());
    CHECK(ValueParseOutcome::adjusted == outcome);
    CHECK_EQUAL(128, MIDI128::parse("128", outcome).value());
    CHECK(ValueParseOutcome::valid == outcome);

    CHECK_EQUAL(16384, MIDI16384::parse("70000", outcome).value());
    CHECK(ValueParseOutcome::adjusted == outcome);
    CHECK_EQUAL(1, MIDI16384::parse("-1", outcome).value());
    CHECK(ValueParseOutcome::adjusted == outcome);
    CHECK_EQUAL(16384, MIDI16384::parse("16384", outcome).value());
    CHECK(ValueParseOutcome::valid == outcome);

    MIDI128 program{300};
    CHECK_EQUAL(128, program.value());
    program.setValue(257);
    CHECK_EQUAL(128, program.value());
    // The value is written as a number, not as the character with that code.
    CHECK_EQUAL(std::string{"65"}, MIDI128{65}.toString());
}

// PositiveInteger and NonNegativeInteger stand in for xs:positiveInteger and xs:nonNegativeInteger
// where the schema uses them directly (<staff>, <staves>, ...), so the bare primitives clamp like
// any named number type.
TEST(PrimitiveIntegerClampOnConstructAndSet, Values)
{
    CHECK_EQUAL(1, PositiveInteger{0}.value());
    CHECK_EQUAL(1, PositiveInteger{-3}.value());
    CHECK_EQUAL(5, PositiveInteger{5}.value());
    CHECK_EQUAL(1, PositiveInteger{}.value());
    PositiveInteger positive{4};
    positive.setValue(0);
    CHECK_EQUAL(1, positive.value());

    CHECK_EQUAL(0, NonNegativeInteger{-1}.value());
    CHECK_EQUAL(0, NonNegativeInteger{0}.value());
    CHECK_EQUAL(3, NonNegativeInteger{3}.value());
    CHECK_EQUAL(0, NonNegativeInteger{}.value());
    NonNegativeInteger nonNegative{4};
    nonNegative.setValue(-7);
    CHECK_EQUAL(0, nonNegative.value());
}

TEST(PrimitiveIntegerParseOutcome, Values)
{
    ValueParseOutcome outcome = ValueParseOutcome::valid;
    CHECK_EQUAL(1, PositiveInteger::parse("0", outcome).value());
    CHECK(ValueParseOutcome::adjusted == outcome);
    CHECK_EQUAL(3, PositiveInteger::parse("3", outcome).value());
    CHECK(ValueParseOutcome::valid == outcome);
    CHECK_EQUAL(1, PositiveInteger::parse("garbage", outcome).value());
    CHECK(ValueParseOutcome::invalid == outcome);

    CHECK_EQUAL(0, NonNegativeInteger::parse("-1", outcome).value());
    CHECK(ValueParseOutcome::adjusted == outcome);
    CHECK_EQUAL(0, NonNegativeInteger::parse("0", outcome).value());
    CHECK(ValueParseOutcome::valid == outcome);
    CHECK_EQUAL(0, NonNegativeInteger::parse("garbage", outcome).value());
    CHECK(ValueParseOutcome::invalid == outcome);

    CHECK_EQUAL(std::string{"7"}, PositiveInteger{7}.toString());
    CHECK_EQUAL(std::string{"0"}, NonNegativeInteger{0}.toString());
}

TEST(DecimalClampAndTextFace, Values)
{
    // Exclusive bound: clamps just past it.
    CHECK(PositiveDivisions{Decimal{0.0}}.value().value() > 0.0);
    CHECK(PositiveDivisions::parse("-3").value().value() > 0.0);
    // An in-range parse keeps its exact spelling.
    CHECK_EQUAL(std::string{"1.50"}, PositiveDivisions::parse("1.50").toString());
    CHECK_EQUAL(std::string{"-180"}, RotationDegrees::parse("-700").toString());
}

TEST(FormatDoubleBoundedShortestRoundTrip, Values)
{
    // Issue #248: the numeric face is the shortest fixed-notation round-trip
    // capped at 8 fractional digits, so client arithmetic noise a few ULPs
    // from a clean value is not amplified to 16-17 significant digits.
    CHECK_EQUAL(std::string{"6.096"}, formatDouble(6.095999999999998));
    CHECK_EQUAL(std::string{"6.096"}, Decimal{6.095999999999998}.toString());
    // Clean literals are unchanged.
    CHECK_EQUAL(std::string{"7.2319"}, formatDouble(7.2319));
    CHECK_EQUAL(std::string{"0.5"}, formatDouble(0.5));
    CHECK_EQUAL(std::string{"40"}, formatDouble(40.0));
    CHECK_EQUAL(std::string{"6.096"}, formatDouble(6.096));
    // A value needing more than 8 places is rounded at 8.
    CHECK_EQUAL(std::string{"0.33333333"}, formatDouble(1.0 / 3.0));
    // Capped spellings trim trailing zeros (and any orphaned point).
    CHECK_EQUAL(std::string{"0.12"}, formatDouble(0.1200000000001));
    // Magnitudes that round to zero at 8 places emit "0".
    CHECK_EQUAL(std::string{"0"}, formatDouble(0.0000000001));
    CHECK_EQUAL(std::string{"0"}, formatDouble(0.0000000024));
    // Negative zero normalizes, whether authored or produced by rounding.
    CHECK_EQUAL(std::string{"0"}, formatDouble(-0.0));
    CHECK_EQUAL(std::string{"0"}, formatDouble(-0.0000000001));
}

TEST(DecimalParsedTextFaceVerbatim, Values)
{
    // The 8-digit cap applies to the numeric face only: a Decimal parsed
    // from text re-emits its exact input spelling.
    CHECK_EQUAL(std::string{"6.0959999999999983"}, Decimal::parse("6.0959999999999983").toString());
}

TEST(DecimalKeepsOnlySpellingsItCannotFormat, Values)
{
    // The digit form holds these. The digits, the sign and the count of digits
    // after the point are enough to write them again.
    CHECK(Decimal::isFormattedSpelling("0"));
    CHECK(Decimal::isFormattedSpelling("-12.5"));
    CHECK(Decimal::isFormattedSpelling("0.00000001"));
    CHECK(Decimal::isFormattedSpelling("123456789012345"));
    CHECK(Decimal::isFormattedSpelling("-40.00"));
    CHECK(Decimal::isFormattedSpelling("10.0"));
    CHECK(Decimal::isFormattedSpelling("0.50"));
    CHECK(Decimal::isFormattedSpelling("0.00"));
    CHECK(Decimal::isFormattedSpelling("-0"));
    CHECK(Decimal::isFormattedSpelling("-0.00"));
    // Any other spelling is stored, and toString gives it back.
    CHECK(!Decimal::isFormattedSpelling("+3"));
    CHECK(!Decimal::isFormattedSpelling(""));
    CHECK(!Decimal::isFormattedSpelling("-"));
    CHECK(!Decimal::isFormattedSpelling("1.2.3"));
    CHECK(!Decimal::isFormattedSpelling("007"));
    CHECK(!Decimal::isFormattedSpelling(".5"));
    CHECK(!Decimal::isFormattedSpelling("1."));
    CHECK(!Decimal::isFormattedSpelling("0.000000001"));
    CHECK(!Decimal::isFormattedSpelling("1234567890123456"));
    CHECK(!Decimal::isFormattedSpelling("123456789012345.0"));
    for (const char *text : {"0", "-12.5", "1.50", "-40.00", "0.00", "+3", "-0", "-0.00", "007", ".5", "1.", "1e2",
                             "0.000000001", "123456789012345.0"})
    {
        CHECK_EQUAL(std::string{text}, Decimal::parse(text).toString());
    }
    // Copies keep the stored spelling; a numeric change drops it.
    Decimal d = Decimal::parse("2.250");
    Decimal copy = d;
    CHECK_EQUAL(std::string{"2.250"}, copy.toString());
    copy = Decimal::parse("4.0");
    CHECK_EQUAL(std::string{"4.0"}, copy.toString());
    copy.setValue(2.25);
    CHECK_EQUAL(std::string{"2.25"}, copy.toString());
    CHECK_EQUAL(std::string{"2.250"}, d.toString());
    CHECK(d == copy);
}

// Tells 0 from -0 and compares NaN, which == does not.
std::uint64_t decimalTestBits(double value)
{
    return std::bit_cast<std::uint64_t>(value);
}

TEST(DecimalFromDoubleKeepsEveryBit, Values)
{
    // Some of these fit the digit form and some do not. It must not matter.
    constexpr double infinity = std::numeric_limits<double>::infinity();
    const std::vector<double> values{0.0,
                                     -0.0,
                                     1.0,
                                     -80.0,
                                     12.5,
                                     0.1,
                                     -0.07,
                                     0.29, // 0.29 * 100 is a little less than 29
                                     0.00000001,
                                     0.000000001,
                                     1.0 / 3.0,
                                     0.1 + 0.2,
                                     6.095999999999998,
                                     9999999.99999999,
                                     123456789.12345678,
                                     999999999999999.0,
                                     999999999999999.5,
                                     1e15,
                                     -1e15,
                                     1e300,
                                     std::numeric_limits<double>::max(),
                                     std::numeric_limits<double>::denorm_min(),
                                     std::numeric_limits<double>::quiet_NaN(),
                                     infinity,
                                     -infinity};
    for (const double value : values)
    {
        const Decimal made{value};
        CHECK_EQUAL(formatDouble(value), made.toString());
        CHECK_EQUAL(decimalTestBits(value), decimalTestBits(made.value()));
        Decimal set = Decimal::parse("+3");
        set.setValue(value);
        CHECK_EQUAL(formatDouble(value), set.toString());
        CHECK_EQUAL(decimalTestBits(value), decimalTestBits(set.value()));
    }
    CHECK(Decimal{-0.0} == Decimal{0.0});
    CHECK(Decimal::parse("-0") == Decimal{});
}

TEST(DecimalKeepsTextWithoutTheSpaceAroundIt, Values)
{
    CHECK_EQUAL("1.50", Decimal::parse(" 1.50\n").toString());
    CHECK_EQUAL("+3", Decimal::parse(" +3\n").toString());
}

TEST(DecimalDigitFormHasTheValueOfStrtod, Values)
{
    for (const char *text :
         {"0", "-0", "0.00", "-0.00", "1", "-1", "0.1", "-0.07", "0.3", "1.50", "-40.00", "10.0", "3.14159265",
          "0.00000001", "-0.00000001", "9999999.99999999", "1234567.12345678", "999999999999999", "-123456789012345"})
    {
        CHECK(Decimal::isFormattedSpelling(text));
        const Decimal parsed = Decimal::parse(text);
        CHECK_EQUAL(decimalTestBits(std::strtod(text, nullptr)), decimalTestBits(parsed.value()));
        CHECK_EQUAL(std::string{text}, parsed.toString());
    }
}

TEST(DecimalCopiesAndMovesInEveryState, Values)
{
    // Zero, the digit form, kept text, and a number without text that does not
    // fit the digit form.
    const std::vector<Decimal> states{Decimal{}, Decimal::parse("-1.50"), Decimal::parse("+2.5"), Decimal{1.0 / 3.0}};
    // The vector holds copies, so a copy that loses the text would lose it here.
    CHECK_EQUAL("+2.5", states.at(2).toString());
    const auto same = [](const Decimal &a, const Decimal &b) {
        return a.toString() == b.toString() && decimalTestBits(a.value()) == decimalTestBits(b.value());
    };
    for (const Decimal &from : states)
    {
        Decimal copy{from};
        CHECK(same(copy, from));
        const Decimal moved{std::move(copy)};
        CHECK(same(moved, from));
        CHECK(same(copy, Decimal{})); // a move leaves the source zero

        Decimal self{from};
        const Decimal &alias = self; // through a reference, so that compilers do not warn
        self = alias;
        CHECK(same(self, from));
        self = std::move(const_cast<Decimal &>(alias));
        CHECK(same(self, from));

        for (const Decimal &to : states)
        {
            Decimal copied{to};
            copied = from;
            CHECK(same(copied, from));
            Decimal source{from};
            Decimal target{to};
            target = std::move(source);
            CHECK(same(target, from));
            CHECK(same(source, Decimal{}));
            target.setValue(0.1 + 0.2); // a copy does not share the heap block of the original
            CHECK(same(copied, from));

            Decimal unchanged{to};
            CHECK(!Decimal::tryParse("abc", unchanged));
            CHECK(same(unchanged, to));
        }
    }
}

TEST(ColorStructural, Values)
{
    Color c;
    CHECK_EQUAL(std::string{"#000000"}, c.toString());
    CHECK_EQUAL(std::string{"#FF0080"}, Color(0xFF, 0x00, 0x80).toString());
    CHECK_EQUAL(std::string{"#40800080"}, Color(0x40, 0x80, 0x00, 0x80).toString());
    Color parsed;
    CHECK(Color::tryParse("#FFEE00", parsed));
    CHECK_EQUAL(0xEE, parsed.green());
    CHECK(!parsed.alpha());
    CHECK(!Color::tryParse("#ff0000", parsed)); // lowercase is pattern-invalid
    CHECK_EQUAL(std::string{"#000000"}, Color::parse("garbage").toString());
}

TEST(DateStructural, Values)
{
    CHECK_EQUAL(std::string{"1900-01-01"}, YyyyMmDd{}.toString());
    CHECK_EQUAL(std::string{"2026-06-11"}, YyyyMmDd(2026, 6, 11).toString());
    // Clamp to real calendar ranges, leap years honored.
    CHECK_EQUAL(std::string{"2023-02-28"}, YyyyMmDd(2023, 2, 31).toString());
    CHECK_EQUAL(std::string{"2024-02-29"}, YyyyMmDd(2024, 2, 31).toString());
    YyyyMmDd d;
    CHECK(YyyyMmDd::tryParse("2002-01-25", d));
    CHECK_EQUAL(2002, d.year());
    CHECK(!YyyyMmDd::tryParse("2002-13-25", d));
    CHECK(!YyyyMmDd::tryParse("not-a-date", d));
}

TEST(CommaSeparatedTextStructural, Values)
{
    CommaSeparatedText t{std::vector<std::string>{"Times", "serif"}};
    CHECK_EQUAL(std::string{"Times, serif"}, t.toString());
    CHECK_EQUAL(std::size_t{2}, t.items().size());
    // Items repair: embedded commas become spaces, blanks drop.
    CommaSeparatedText repaired{std::vector<std::string>{"a,b", ""}};
    CHECK_EQUAL(std::string{"a b"}, repaired.toString());
    // Wire fidelity: a parsed value keeps its exact spelling.
    CHECK_EQUAL(std::string{"Times,serif"}, CommaSeparatedText::parse("Times,serif").toString());
}

TEST(CommaSeparatedTextAddItemReplacesPlaceholder, Values)
{
    CommaSeparatedText t;
    CHECK_EQUAL(std::string{"-"}, t.toString());
    t.addItem("Times");
    CHECK_EQUAL(std::string{"Times"}, t.toString());
    t.addItem("serif");
    CHECK_EQUAL(std::string{"Times, serif"}, t.toString());
}

TEST(CommaSeparatedTextAddItemKeepsExplicitDash, Values)
{
    CommaSeparatedText t{std::vector<std::string>{"-"}};
    t.addItem("Times");
    CHECK_EQUAL(std::string{"-, Times"}, t.toString());
}

TEST(CommaSeparatedTextAddBlankItemKeepsPlaceholder, Values)
{
    CommaSeparatedText t;
    t.addItem("");
    CHECK_EQUAL(std::string{"-"}, t.toString());
    t.addItem("Times");
    CHECK_EQUAL(std::string{"Times"}, t.toString());
}

TEST(CommaSeparatedTextEmptySetItemsCreatesPlaceholder, Values)
{
    CommaSeparatedText t{std::vector<std::string>{"Times", "serif"}};
    t.setItems({});
    t.addItem("Arial");
    CHECK_EQUAL(std::size_t{1}, t.items().size());
    CHECK_EQUAL(std::string{"Arial"}, t.toString());
}

TEST(FontFamilyAddItemReplacesPlaceholder, Values)
{
    FontFamily f;
    f.addItem("Arial");
    CHECK_EQUAL(std::string{"Arial"}, f.toString());
}

TEST(FontFamilyKeepsOnlyItsText, Values)
{
    // The placeholder and a "-" that was given read the same. Only the
    // placeholder is replaced by the next item.
    FontFamily given = FontFamily::parse("-");
    CHECK(given == FontFamily{});
    given.addItem("Arial");
    CHECK_EQUAL(std::string{"-, Arial"}, given.toString());
    CHECK(FontFamily{}.items() == std::vector<std::string>{"-"});

    // Equal items are equal, however they are separated.
    const FontFamily tight = FontFamily::parse("Maestro,music");
    const FontFamily spaced = FontFamily::parse("Maestro, music");
    CHECK(tight == spaced);
    CHECK_EQUAL(std::string{"Maestro,music"}, tight.toString());
    CHECK(tight.items() == spaced.items());
    CHECK(tight != FontFamily::parse("Maestro"));
    CHECK(FontFamily::parse("Maestro") != tight);
    CHECK(tight != FontFamily::parse("Maestro,  music")); // a space in the name

    // Adding an item writes the whole list again.
    FontFamily added = tight;
    added.addItem("serif");
    CHECK_EQUAL(std::string{"Maestro, music, serif"}, added.toString());

    // Text that is not a list is repaired into one item.
    CHECK_EQUAL(std::string{"a  b"}, FontFamily::parse("a,,b").toString());
    CHECK_EQUAL(std::string{"a "}, FontFamily::parse("a,").toString());
    CHECK_EQUAL(std::string{"-"}, FontFamily::parse("").toString());
}

TEST(TimeOnlyAddValueReplacesPlaceholder, Values)
{
    TimeOnly t;
    CHECK_EQUAL(std::string{"1"}, t.toString());
    t.addValue(3);
    CHECK_EQUAL(std::string{"3"}, t.toString());
    t.addValue(5);
    CHECK_EQUAL(std::string{"3, 5"}, t.toString());
}

TEST(TimeOnlyAddValueKeepsExplicitOne, Values)
{
    TimeOnly t{std::vector<int>{1}};
    t.addValue(4);
    CHECK_EQUAL(std::string{"1, 4"}, t.toString());
}

TEST(TimeOnlyEmptySetValuesCreatesPlaceholder, Values)
{
    TimeOnly t{std::vector<int>{2, 6}};
    t.setValues({});
    t.addValue(7);
    CHECK_EQUAL(std::size_t{1}, t.values().size());
    CHECK_EQUAL(std::string{"7"}, t.toString());
}

TEST(EndingNumberAddValueStartsEmpty, Values)
{
    EndingNumber e;
    e.addValue(2);
    CHECK_EQUAL(std::string{"2"}, e.toString());
}

TEST(TimeOnlyAndEndingNumberStructural, Values)
{
    CHECK_EQUAL(std::string{"1"}, TimeOnly{}.toString());
    TimeOnly t{std::vector<int>{2, 0, 3}};
    CHECK_EQUAL(std::string{"2, 1, 3"}, t.toString()); // 0 clamps to 1
    TimeOnly parsed;
    CHECK(TimeOnly::tryParse("1,3", parsed));
    CHECK_EQUAL(std::string{"1,3"}, parsed.toString()); // fidelity
    CHECK(!TimeOnly::tryParse("0,3", parsed));

    CHECK_EQUAL(std::string{""}, EndingNumber{}.toString());
    EndingNumber e;
    CHECK(EndingNumber::tryParse("  ", e)); // the blank-ending case
    CHECK_EQUAL(std::string{"  "}, e.toString());
    CHECK(EndingNumber::tryParse("1, 2", e));
    CHECK_EQUAL(std::size_t{2}, e.values().size());
}

TEST(SmuflPrefixedStructural, Values)
{
    SmuflCodaGlyphName coda;
    CHECK_EQUAL(std::string{"coda"}, coda.toString()); // optional suffix
    coda.setSuffix("Square");
    CHECK_EQUAL(std::string{"codaSquare"}, coda.toString());
    SmuflCodaGlyphName parsed;
    CHECK(SmuflCodaGlyphName::tryParse("codaJapanese", parsed));
    CHECK_EQUAL(std::string{"Japanese"}, parsed.suffix());
    CHECK(!SmuflCodaGlyphName::tryParse("segnoSerpent", parsed));

    SmuflAccidentalGlyphName acc;
    CHECK_EQUAL(std::string{"accX"}, acc.toString()); // required suffix placeholder
    SmuflAccidentalGlyphName kievan{SmuflAccidentalGlyphName::Prefix::kievanAccidental, "Sharp"};
    CHECK_EQUAL(std::string{"kievanAccidentalSharp"}, kievan.toString());
    // A suffix repaired to name characters cannot break the pattern.
    SmuflAccidentalGlyphName dirty{SmuflAccidentalGlyphName::Prefix::acc, "Sagittal 5v7!"};
    CHECK_EQUAL(std::string{"accSagittal5v7"}, dirty.toString());
}

TEST(SmuflWavyStructural, Values)
{
    SmuflWavyLineGlyphName w;
    CHECK_EQUAL(std::string{"wiggleX"}, w.toString());
    SmuflWavyLineGlyphName g{SmuflWavyLineGlyphName::Kind::guitarVibratoStroke, ""};
    CHECK_EQUAL(std::string{"guitarVibratoStroke"}, g.toString());
    SmuflWavyLineGlyphName parsed;
    CHECK(SmuflWavyLineGlyphName::tryParse("guitarWideVibratoStroke", parsed));
    CHECK_EQUAL(std::string{"Wide"}, parsed.part());
    CHECK(SmuflWavyLineGlyphName::tryParse("wiggleTrill", parsed));
    CHECK(!SmuflWavyLineGlyphName::tryParse("vibrato", parsed));
}

TEST(UnionDispatch, Values)
{
    FontSize fs;
    CHECK(fs.isDecimal()); // first member's natural zero
    FontSize css = FontSize::cssFontSize(CSSFontSize::parse("small"));
    CHECK(css.isCSSFontSize());
    CHECK_EQUAL(std::string{"small"}, css.toString());
    FontSize parsed;
    CHECK(FontSize::tryParse("14.5", parsed));
    CHECK(parsed.isDecimal());
    CHECK(FontSize::tryParse("x-large", parsed));
    CHECK(parsed.isCSSFontSize());
    CHECK(!FontSize::tryParse("enormous", parsed));
    // Lenient falls back to the first member's lenient parse.
    CHECK(FontSize::parse("enormous").isDecimal());

    NumberOrNormal n = NumberOrNormal::normal();
    CHECK(n.isNormal());
    CHECK_EQUAL(std::string{"normal"}, n.toString());

    // The primitive member's implied bounds clamp inside the union too.
    PositiveIntegerOrEmpty p = PositiveIntegerOrEmpty::positiveInteger(0);
    CHECK_EQUAL(std::string{"1"}, p.toString());
    PositiveIntegerOrEmpty e;
    CHECK(PositiveIntegerOrEmpty::tryParse("", e));
    CHECK(e.isEmpty());
    CHECK_EQUAL(std::string{""}, e.toString());

    // The open string member absorbs unknown identifiers, last.
    InstrumentSound s = InstrumentSound::parse("brass.alphorn");
    CHECK(s.isSoundID());
    InstrumentSound open = InstrumentSound::parse("custom.thing");
    CHECK(open.isString());
    CHECK_EQUAL(std::string{"custom.thing"}, open.toString());
    CHECK(open.asString() == "custom.thing");
    CHECK(open.kind() == InstrumentSound::Kind::string);
    CHECK(s.kind() == InstrumentSound::Kind::soundID);
    CHECK(s.asSoundID() == SoundID::brassAlphorn());
    CHECK_EQUAL(std::string{"brass.alphorn"}, s.toString());
    CHECK(InstrumentSound{}.asSoundID() == SoundID{});
    // The text of a sound ID, given as a string, stays a string.
    CHECK(InstrumentSound::string("brass.alphorn") != s);
    CHECK(InstrumentSound::string("") != InstrumentSound{});
}

TEST(ModePlainString, Values)
{
    Mode m{std::string{"dorian"}};
    CHECK_EQUAL(std::string{"dorian"}, m.value());
    CHECK_EQUAL(std::string{"dorian"}, Mode::parse("dorian").value());
}

TEST(TokenRepairsToNCName, Values)
{
    // xs:ID / xs:IDREF: the natural zero is a valid non-empty NCName, and
    // every door repairs (spaces and '#'/'!' stripped, a leading digit
    // dropped, emptiness becomes the placeholder "X").
    CHECK_EQUAL(std::string{"X"}, Token{}.toString());
    CHECK_EQUAL(std::string{"hasspacesandbad"}, Token{"has spaces and #bad!"}.toString());
    CHECK_EQUAL(std::string{"note"}, Token{"1note"}.toString()); // NCName forbids leading digit
    CHECK_EQUAL(std::string{"X"}, Token{""}.toString());
    Token t;
    t.setValue("P 1");
    CHECK_EQUAL(std::string{"P1"}, t.toString());
    Token parsed;
    CHECK(Token::tryParse("P1", parsed));
    CHECK(!Token::tryParse("1P", parsed));  // leading digit
    CHECK(!Token::tryParse("P 1", parsed)); // space
    CHECK(!Token::tryParse("", parsed));    // empty
    ValueParseOutcome outcome = ValueParseOutcome::invalid;
    CHECK_EQUAL(std::string{"P1"}, Token::parse(" P1 ", outcome).toString());
    CHECK(ValueParseOutcome::valid == outcome); // surrounding whitespace is not a repair
    CHECK_EQUAL(std::string{"P1"}, Token::parse("P 1", outcome).toString());
    CHECK(ValueParseOutcome::invalid == outcome);
}

TEST(ImportedXmlAndXlinkVocabulary, Values)
{
    // The xml:space and xlink vocabularies come from the imported schemas
    // (docs/xml.xsd, docs/xlink.xsd), so the enums carry exactly the members
    // those schemas declare -- and an out-of-vocabulary value repairs to the
    // natural zero the way every other MusicXML enum does.
    CHECK_EQUAL(std::string_view{"default"}, XMLSpace{}.toString());
    CHECK_EQUAL(std::string_view{"preserve"}, XMLSpace::preserve().toString());
    CHECK_EQUAL(std::string_view{"simple"}, TypeType{}.toString());
    CHECK_EQUAL(std::string_view{"arc"}, TypeType::arc().toString());
    CHECK_EQUAL(std::string_view{"new"}, ShowType{}.toString());
    CHECK_EQUAL(std::string_view{"embed"}, ShowType::embed().toString());
    CHECK_EQUAL(std::string_view{"onLoad"}, ActuateType{}.toString());
    CHECK_EQUAL(std::string_view{"onRequest"}, ActuateType::onRequest().toString());
    ValueParseOutcome outcome = ValueParseOutcome::valid;
    CHECK_EQUAL(std::string_view{"preserve"}, XMLSpace::parse("preserve", outcome).toString());
    CHECK(ValueParseOutcome::valid == outcome);
    CHECK(TypeType::parse("sometimes", outcome) == TypeType{});
    CHECK(ValueParseOutcome::invalid == outcome);
    TypeType strict;
    CHECK(!TypeType::tryParse("sometimes", strict));
}

TEST(LanguageKeepsTheBuiltinPatternOrEmpty, Values)
{
    // xml:lang is the builtin xs:language pattern: a letter-led run of 1-8
    // letters, then hyphen-separated subtags of 1-8 letters or digits. The
    // empty string is legal -- the "un-declaration" xml.xsd unions in -- and
    // it is both the natural zero and the repair, so an out-of-grammar tag
    // is representable only as "no language stated".
    CHECK_EQUAL(std::string{""}, Language{}.toString());
    CHECK_EQUAL(std::string{"en"}, Language{"en"}.toString());
    CHECK_EQUAL(std::string{"en-US"}, Language{"en-US"}.toString());
    CHECK_EQUAL(std::string{"und"}, Language{"und"}.toString());
    CHECK_EQUAL(std::string{""}, Language{"not a language"}.toString());
    CHECK_EQUAL(std::string{""}, Language{"abcdefghijkl"}.toString()); // subtag over 8
    CHECK_EQUAL(std::string{""}, Language{"-en"}.toString());          // empty first subtag
    CHECK_EQUAL(std::string{""}, Language{"1en"}.toString());          // digit-led
    CHECK_EQUAL(std::string{""}, Language{"en_US"}.toString());        // not a tag separator
    Language parsed;
    CHECK(Language::tryParse("ja", parsed));
    CHECK(Language::tryParse("", parsed)); // the un-declaration
    CHECK(!Language::tryParse("not a language", parsed));
    CHECK(!Language::tryParse("en-US-x-123456789", parsed)); // subtag over 8
    ValueParseOutcome outcome = ValueParseOutcome::invalid;
    CHECK_EQUAL(std::string{"fr"}, Language::parse(" fr ", outcome).toString());
    CHECK(ValueParseOutcome::valid == outcome); // surrounding whitespace is not a repair
    CHECK_EQUAL(std::string{""}, Language::parse("not a language", outcome).toString());
    CHECK(ValueParseOutcome::invalid == outcome);
    Language tag;
    tag.setValue("de-CH");
    CHECK_EQUAL(std::string{"de-CH"}, tag.toString());
    tag.setValue("12");
    CHECK_EQUAL(std::string{""}, tag.toString());
}

TEST(NameTokenRepairsToNmtoken, Values)
{
    // xs:NMTOKEN is wider than an NCName: a leading digit is allowed
    // (<lyric number="1">), but whitespace and emptiness are not.
    CHECK_EQUAL(std::string{"X"}, NameToken{}.toString());
    CHECK_EQUAL(std::string{"1"}, NameToken{"1"}.toString()); // valid NMTOKEN
    CHECK_EQUAL(std::string{"verseone"}, NameToken{"verse one"}.toString());
    NameToken parsed;
    CHECK(NameToken::tryParse("1", parsed));
    CHECK(NameToken::tryParse("verse-1", parsed));
    CHECK(!NameToken::tryParse("verse one", parsed)); // space
    CHECK(!NameToken::tryParse("", parsed));          // empty
    ValueParseOutcome outcome = ValueParseOutcome::invalid;
    CHECK_EQUAL(std::string{"1"}, NameToken::parse(" 1 ", outcome).toString());
    CHECK(ValueParseOutcome::valid == outcome); // surrounding whitespace is not a repair
    CHECK_EQUAL(std::string{"verseone"}, NameToken::parse("verse one", outcome).toString());
    CHECK(ValueParseOutcome::invalid == outcome);
}
