// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Shape tests for the generated complex types: sequence order
// unrepresentable, variant exclusivity, maxOccurs rejection,
// default-construction validity, and the strict-structure parse boundary
// (wrong order / unknown names / missing required content reject with the
// right ErrorCode).

#include "cpul/cpulTestHarness.h"

#include "mx/core/CompactString.h"
#include "mx/core/Cursor.h"
#include "mx/core/Decimal.h"
#include "mx/core/Diagnostic.h"
#include "mx/core/Emitter.h"
#include "mx/core/Error.h"
#include "mx/core/Language.h"
#include "mx/core/NameToken.h"
#include "mx/core/OneOrMore.h"
#include "mx/core/ParseContext.h"
#include "mx/core/SerializeOptions.h"
#include "mx/core/Token.h"
#include "mx/core/Xml.h"
#include "mx/core/generated/AboveBelow.h"
#include "mx/core/generated/AccordionMiddle.h"
#include "mx/core/generated/Attributes.h"
#include "mx/core/generated/Beam.h"
#include "mx/core/generated/BeamLevel.h"
#include "mx/core/generated/BeamValue.h"
#include "mx/core/generated/Color.h"
#include "mx/core/generated/Direction.h"
#include "mx/core/generated/DirectionType.h"
#include "mx/core/generated/DirectionTypeChoice.h"
#include "mx/core/generated/Divisions.h"
#include "mx/core/generated/Dynamics.h"
#include "mx/core/generated/Empty.h"
#include "mx/core/generated/FontFamily.h"
#include "mx/core/generated/FontSize.h"
#include "mx/core/generated/FontStyle.h"
#include "mx/core/generated/FontWeight.h"
#include "mx/core/generated/FormattedTextID.h"
#include "mx/core/generated/FullNoteGroup.h"
#include "mx/core/generated/HarmonicChoice.h"
#include "mx/core/generated/InstrumentSound.h"
#include "mx/core/generated/Key.h"
#include "mx/core/generated/KeyChoice.h"
#include "mx/core/generated/Lyric.h"
#include "mx/core/generated/MIDI128.h"
#include "mx/core/generated/MIDI16.h"
#include "mx/core/generated/MIDI16384.h"
#include "mx/core/generated/Mode.h"
#include "mx/core/generated/Mordent.h"
#include "mx/core/generated/MusicDataChoice.h"
#include "mx/core/generated/NonNegativeDecimal.h"
#include "mx/core/generated/Note.h"
#include "mx/core/generated/NoteTypeValue.h"
#include "mx/core/generated/NumberLevel.h"
#include "mx/core/generated/NumberOfLines.h"
#include "mx/core/generated/NumeralValue.h"
#include "mx/core/generated/Octave.h"
#include "mx/core/generated/OrnamentsGroupChoice.h"
#include "mx/core/generated/PartwiseMeasure.h"
#include "mx/core/generated/Percent.h"
#include "mx/core/generated/Pitch.h"
#include "mx/core/generated/Semitones.h"
#include "mx/core/generated/SoundID.h"
#include "mx/core/generated/StaffNumber.h"
#include "mx/core/generated/StartNote.h"
#include "mx/core/generated/Step.h"
#include "mx/core/generated/Tenths.h"
#include "mx/core/generated/TimeOnly.h"
#include "mx/core/generated/TremoloMarks.h"
#include "mx/core/generated/TrillBeats.h"
#include "mx/core/generated/TrillStep.h"
#include "mx/core/generated/TwoNoteTurn.h"
#include "mx/core/generated/Wedge.h"
#include "mx/core/generated/YesNo.h"

#include <optional>
#include <sstream>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

using namespace mx::core;

// A document holds a great many of these, so their size matters. It is the
// same on every platform.
static_assert(sizeof(CompactString) == 8);
static_assert(sizeof(Token) == 8);
static_assert(sizeof(NameToken) == 8);
static_assert(sizeof(Language) == 8);
static_assert(sizeof(Mode) == 8);
static_assert(sizeof(InstrumentSound) == 8);
static_assert(sizeof(FontFamily) == 8);

// An element or a group is one handle, however many members the schema gives it. A
// choice also has the index of its alternative. A class that adds attributes to
// another one has a second handle for them.
static_assert(sizeof(Note) == 8);
static_assert(sizeof(FullNoteGroup) == 8);
static_assert(sizeof(MusicDataChoice) == 16);
static_assert(sizeof(HarmonicChoice) == 16);
static_assert(sizeof(Mordent) == 16);

// Returns the XML text of a pitch, without indentation or line breaks.
inline std::string shapeTestToXml(const Pitch &p)
{
    SerializeOptions options;
    options.write.flags = mx::xml::SaveFlags::raw;
    std::ostringstream text;
    Emitter out{text, options, DiagnosticHandler{}};
    serializePitch(p, out, "pitch");
    CHECK(out.finish());
    return text.str();
}

inline ErrorCode shapeTestParsePitchExpectingError(const char *xml)
{
    Cursor in{ParseContext{}};
    CHECK(in.openString(xml));
    try
    {
        parsePitch(in, in.context());
    }
    catch (const ParseError &e)
    {
        return e.error().code;
    }
    FAIL("expected a ParseError");
    return ErrorCode::invalidDocument;
}

// One optional attribute of a generated class: its getter, its setter, and a
// value that is not the default one.
template <typename Get, typename Set, typename T> struct ShapeAttribute
{
    Get get;
    Set set;
    T value;
};

template <typename Get, typename Set, typename T>
ShapeAttribute(Get get, Set set, T value) -> ShapeAttribute<Get, Set, T>;

// Sets every attribute in `attributes` and then clears each one, checking that
// the others keep their values.
template <typename Element, typename... Attributes>
void checkShapeAttributes(const std::tuple<Attributes...> &attributes)
{
    Element element;
    const auto holds = [&element](const auto &attribute) {
        const auto view = (element.*attribute.get)();
        return view.has_value() && view.value() == attribute.value;
    };
    const auto isAbsent = [&element](const auto &attribute) {
        using T = std::remove_cvref_t<decltype(attribute.value)>;
        const auto view = (element.*attribute.get)();
        return !view.has_value() && view.value() == T{};
    };
    const auto set = [&element](const auto &attribute) { (element.*attribute.set)(attribute.value); };
    const auto clear = [&element](const auto &attribute) { (element.*attribute.set)(std::nullopt); };

    std::apply([&](const auto &...a) { CHECK((isAbsent(a) && ...)); }, attributes);
    std::apply([&](const auto &...a) { (set(a), ...); }, attributes);
    std::apply([&](const auto &...a) { CHECK((holds(a) && ...)); }, attributes);

    const Element full = element;
    CHECK(full != Element{});
    const auto clearAndRestore = [&](const auto &attribute) {
        clear(attribute);
        CHECK(isAbsent(attribute));
        CHECK(element != full);
        set(attribute);
        CHECK(element == full);
    };
    std::apply([&](const auto &...a) { (clearAndRestore(a), ...); }, attributes);

    std::apply([&](const auto &...a) { (clear(a), ...); }, attributes);
    std::apply([&](const auto &...a) { CHECK((isAbsent(a) && ...)); }, attributes);
    CHECK(element == Element{});
    CHECK(full != element);
}

TEST(OptionalAttributesSetAndClear, Shapes)
{
    const Decimal number{12.5};
    checkShapeAttributes<Note>(std::tuple{
        ShapeAttribute{&Note::printLeger, &Note::setPrintLeger, YesNo::no()},
        ShapeAttribute{&Note::dynamics, &Note::setDynamics, NonNegativeDecimal{number}},
        ShapeAttribute{&Note::endDynamics, &Note::setEndDynamics, NonNegativeDecimal{number}},
        ShapeAttribute{&Note::attack, &Note::setAttack, Divisions{number}},
        ShapeAttribute{&Note::release, &Note::setRelease, Divisions{number}},
        ShapeAttribute{&Note::timeOnly, &Note::setTimeOnly, TimeOnly::parse("1, 3")},
        ShapeAttribute{&Note::pizzicato, &Note::setPizzicato, YesNo::no()},
        ShapeAttribute{&Note::defaultX, &Note::setDefaultX, Tenths{number}},
        ShapeAttribute{&Note::defaultY, &Note::setDefaultY, Tenths{Decimal::parse("+1.50")}},
        ShapeAttribute{&Note::relativeX, &Note::setRelativeX, Tenths{number}},
        ShapeAttribute{&Note::relativeY, &Note::setRelativeY, Tenths{number}},
        ShapeAttribute{&Note::fontFamily, &Note::setFontFamily, FontFamily{{"Maestro", "music"}}},
        ShapeAttribute{&Note::fontStyle, &Note::setFontStyle, FontStyle::italic()},
        ShapeAttribute{&Note::fontSize, &Note::setFontSize, FontSize::parse("12")},
        ShapeAttribute{&Note::fontWeight, &Note::setFontWeight, FontWeight::bold()},
        ShapeAttribute{&Note::color, &Note::setColor, Color{1, 2, 3}},
        ShapeAttribute{&Note::printDot, &Note::setPrintDot, YesNo::no()},
        ShapeAttribute{&Note::printLyric, &Note::setPrintLyric, YesNo::no()},
        ShapeAttribute{&Note::printObject, &Note::setPrintObject, YesNo::no()},
        ShapeAttribute{&Note::printSpacing, &Note::setPrintSpacing, YesNo::no()},
        ShapeAttribute{&Note::id, &Note::setID, Token{"note-1"}},
    });
}

TEST(StringAttributesMoveWithTheirElement, Shapes)
{
    // One text is short enough to be inside the element, and one is not. Both
    // are in the block of the element, so moving the element moves them.
    Lyric original;
    original.setName("verse");
    original.setID(Token{"a-long-identifier"});
    const Lyric copy{original};
    Lyric moved{std::move(original)};
    CHECK(moved == copy);
    CHECK(*moved.name() == "verse");
    CHECK(moved.id()->value() == "a-long-identifier");
    CHECK(!original.name());

    original = std::move(moved);
    CHECK(original == copy);
    CHECK(!moved.name());
}

TEST(InheritedOptionalAttributesSetAndClear, Shapes)
{
    // Mordent inherits most of its attributes from EmptyTrillSound and adds
    // three of its own.
    const Decimal number{12.5};
    checkShapeAttributes<Mordent>(std::tuple{
        ShapeAttribute{&Mordent::long_, &Mordent::setLong, YesNo::no()},
        ShapeAttribute{&Mordent::approach, &Mordent::setApproach, AboveBelow::below()},
        ShapeAttribute{&Mordent::departure, &Mordent::setDeparture, AboveBelow::below()},
        ShapeAttribute{&Mordent::defaultX, &Mordent::setDefaultX, Tenths{number}},
        ShapeAttribute{&Mordent::defaultY, &Mordent::setDefaultY, Tenths{number}},
        ShapeAttribute{&Mordent::relativeX, &Mordent::setRelativeX, Tenths{number}},
        ShapeAttribute{&Mordent::relativeY, &Mordent::setRelativeY, Tenths{number}},
        ShapeAttribute{&Mordent::fontFamily, &Mordent::setFontFamily, FontFamily{{"Maestro", "music"}}},
        ShapeAttribute{&Mordent::fontStyle, &Mordent::setFontStyle, FontStyle::italic()},
        ShapeAttribute{&Mordent::fontSize, &Mordent::setFontSize, FontSize::parse("12")},
        ShapeAttribute{&Mordent::fontWeight, &Mordent::setFontWeight, FontWeight::bold()},
        ShapeAttribute{&Mordent::color, &Mordent::setColor, Color{1, 2, 3}},
        ShapeAttribute{&Mordent::placement, &Mordent::setPlacement, AboveBelow::below()},
        ShapeAttribute{&Mordent::startNote, &Mordent::setStartNote, StartNote::main()},
        ShapeAttribute{&Mordent::trillStep, &Mordent::setTrillStep, TrillStep::half()},
        ShapeAttribute{&Mordent::twoNoteTurn, &Mordent::setTwoNoteTurn, TwoNoteTurn::half()},
        ShapeAttribute{&Mordent::accelerate, &Mordent::setAccelerate, YesNo::no()},
        ShapeAttribute{&Mordent::beats, &Mordent::setBeats, TrillBeats{number}},
        ShapeAttribute{&Mordent::secondBeat, &Mordent::setSecondBeat, Percent{number}},
        ShapeAttribute{&Mordent::lastBeat, &Mordent::setLastBeat, Percent{number}},
    });
}

TEST(SequenceOrderIsStructural, Shapes)
{
    // Fields are written in schema order regardless of mutation order: a
    // wrong order is unrepresentable.
    Pitch p;
    p.setOctave(Octave{4});
    p.setAlter(Semitones{Decimal{1.0}});
    p.setStep(Step::c());
    CHECK_EQUAL(std::string{"<pitch><step>C</step><alter>1</alter><octave>4</octave></pitch>"}, shapeTestToXml(p));
}

TEST(DefaultConstructionIsValid, Shapes)
{
    // The natural zero serializes schema-valid content recursively.
    CHECK_EQUAL(std::string{"<pitch><step>A</step><octave>0</octave></pitch>"}, shapeTestToXml(Pitch{}));
}

TEST(OneOrMoreAddConsumesDefaultPlaceholder, Shapes)
{
    OneOrMore<int> items;
    items.add(7);
    CHECK_EQUAL(std::size_t{1}, items.items().size());
    CHECK_EQUAL(7, items.front());

    items.add(8);
    CHECK_EQUAL(std::size_t{2}, items.items().size());
    CHECK_EQUAL(8, items.items().back());
}

TEST(OneOrMoreAddPreservesExplicitFirstItem, Shapes)
{
    OneOrMore<int> items{0};
    items.add(7);
    CHECK_EQUAL(std::size_t{2}, items.items().size());
    CHECK_EQUAL(0, items.items().front());
    CHECK_EQUAL(7, items.items().back());
}

TEST(OneOrMoreEmptySetItemsCreatesPlaceholder, Shapes)
{
    OneOrMore<int> items{1};
    items.setItems({});
    items.add(7);
    CHECK_EQUAL(std::size_t{1}, items.items().size());
    CHECK_EQUAL(7, items.front());
}

TEST(VariantExclusivity, Shapes)
{
    // Exactly one alternative by construction; duplicate alternative TYPES
    // (Empty/Empty) are distinguished positionally, never by type.
    HarmonicChoice natural = HarmonicChoice::natural(Empty{});
    HarmonicChoice artificial = HarmonicChoice::artificial(Empty{});
    CHECK(natural.isNatural());
    CHECK(!natural.isArtificial());
    CHECK(natural.kind() == HarmonicChoice::Kind::natural);
    CHECK(natural != artificial); // index discriminates equal payloads
}

TEST(MaxOccursAppendRejected, Shapes)
{
    Note note;
    for (int i = 0; i < 8; ++i)
    {
        CHECK(note.addBeam(Beam{}).ok());
    }
    const auto rejected = note.addBeam(Beam{});
    CHECK(!rejected.ok());
    CHECK(rejected.error().code == ErrorCode::tooManyElements);
    CHECK_EQUAL(std::size_t{8}, note.beam().size());
}

TEST(NullableChoiceNaturalZeroIsEmpty, Shapes)
{
    // key's choice can be satisfied empty (non-traditional-key*): its
    // natural zero is the empty alternative, so a default <key/> is valid.
    Key key;
    CHECK(key.choice().isNonTraditionalKey());
    CHECK_EQUAL(std::size_t{0}, key.choice().asNonTraditionalKey().size());
}

TEST(RequiredRepeatHasADefaultItem, Shapes)
{
    // <direction> needs at least one <direction-type>, so a new one has it. The
    // first that is added takes its place.
    Direction direction;
    CHECK_EQUAL(std::size_t{1}, direction.directionType().size());
    Direction same;
    same.addDirectionType(DirectionType{});
    CHECK(direction == same);

    DirectionType wedge;
    wedge.setChoice(DirectionTypeChoice::wedge(Wedge{}));
    direction.addDirectionType(wedge);
    CHECK_EQUAL(std::size_t{1}, direction.directionType().size());
    direction.addDirectionType(wedge);
    CHECK_EQUAL(std::size_t{2}, direction.directionType().size());
    CHECK(direction != same);

    direction.setDirectionType(OneOrMore<DirectionType>{});
    CHECK_EQUAL(std::size_t{1}, direction.directionType().size());
    CHECK(direction == same);
}

TEST(RequiredListAlternativeHasADefaultItem, Shapes)
{
    const DirectionTypeChoice choice;
    CHECK(choice.isRehearsal());
    CHECK_EQUAL(std::size_t{1}, choice.asRehearsal().size());
    CHECK(choice == DirectionTypeChoice::rehearsal(OneOrMore<FormattedTextID>{FormattedTextID{}}));
}

TEST(InheritedAttributesAreComparedToo, Shapes)
{
    Mordent first;
    first.setPlacement(AboveBelow::below());
    Mordent second = first;
    CHECK(first == second);
    second.setPlacement(std::nullopt);
    CHECK(first != second);
    second.setPlacement(AboveBelow::below());
    second.setLong(YesNo::yes());
    CHECK(first != second);

    // As a part of another element, each of the two handles is packed and kept.
    OrnamentsGroupChoice choice = OrnamentsGroupChoice::mordent(second);
    CHECK(choice.asMordent() == second);
}

TEST(NoteHasTheWidestMask, Shapes)
{
    // A note keeps the members of the groups and choices at its head in its own
    // block, which takes its mask to 8 bytes.
    CHECK_EQUAL(8, int{kNoteLayout.maskBytes});
}

TEST(PresenceFlag, Shapes)
{
    FullNoteGroup fn;
    CHECK(!fn.chord());
    fn.setChord(true);
    CHECK(fn.chord());
}

TEST(EnumsAndBoundedIntegersAreSmall, Shapes)
{
    // An enum takes one byte, or two when it has more than 256 values.
    CHECK_EQUAL(1u, sizeof(NoteTypeValue));
    CHECK_EQUAL(2u, sizeof(SoundID));

    // A bounded integer takes one byte, or two when its upper bound is too large for one.
    CHECK_EQUAL(1u, sizeof(AccordionMiddle));
    CHECK_EQUAL(1u, sizeof(BeamLevel));
    CHECK_EQUAL(1u, sizeof(MIDI16));
    CHECK_EQUAL(1u, sizeof(MIDI128));
    CHECK_EQUAL(1u, sizeof(NumberLevel));
    CHECK_EQUAL(1u, sizeof(NumberOfLines));
    CHECK_EQUAL(1u, sizeof(NumeralValue));
    CHECK_EQUAL(1u, sizeof(Octave));
    CHECK_EQUAL(1u, sizeof(TremoloMarks));
    CHECK_EQUAL(2u, sizeof(MIDI16384));

    // The schema does not give a staff number an upper limit.
    CHECK_EQUAL(sizeof(int), sizeof(StaffNumber));
}

TEST(BoxedChoiceValueSemantics, Shapes)
{
    MusicDataChoice a = MusicDataChoice::note(Note{});
    MusicDataChoice b = a; // deep copy, value semantics
    CHECK(a == b);
    Note louder;
    louder.setDynamics(NonNegativeDecimal{Decimal{80.0}});
    b = MusicDataChoice::note(std::move(louder));
    CHECK(a != b);
    CHECK(a.isNote());
    // The copy did not alias: mutating b's pointee left a untouched.
    CHECK(!a.asNote().dynamics());
}

TEST(MisplacedFirstElementMessage, Shapes)
{
    // With no element before it, the message says the element cannot come first.
    Cursor in{ParseContext{}};
    REQUIRE(in.openString("<pitch><octave>4</octave></pitch>"));
    in.descend();
    std::string message;
    try
    {
        throwMisplacedElement(in);
    }
    catch (const ParseError &e)
    {
        CHECK(ErrorCode::wrongElementOrder == e.error().code);
        message = e.error().message;
    }
    CHECK_EQUAL(std::string{"element <octave> cannot come first in <pitch>; <pitch> allows <octave> elsewhere, but "
                            "not here"},
                message);
}

TEST(StrictStructureParse, Shapes)
{
    // Wrong sequence order: known name in the wrong position.
    CHECK(shapeTestParsePitchExpectingError("<pitch><octave>4</octave><step>C</step></pitch>") ==
          ErrorCode::wrongElementOrder);
    // Unknown element and attribute names are errors, never data.
    CHECK(shapeTestParsePitchExpectingError("<pitch><step>C</step><octave>4</octave><banana/></pitch>") ==
          ErrorCode::unknownElement);
    CHECK(shapeTestParsePitchExpectingError("<pitch banana=\"1\"><step>C</step><octave>4</octave></pitch>") ==
          ErrorCode::unknownAttribute);
    // Missing required child (octave alone: step truly absent).
    CHECK(shapeTestParsePitchExpectingError("<pitch><octave>4</octave></pitch>") == ErrorCode::missingRequiredElement);
    CHECK(shapeTestParsePitchExpectingError("<pitch></pitch>") == ErrorCode::missingRequiredElement);
    // Duplicate of a maxOccurs=1 element.
    CHECK(shapeTestParsePitchExpectingError("<pitch><step>C</step><step>D</step><octave>4</octave></pitch>") ==
          ErrorCode::wrongElementOrder);
    // A round trip of valid input parses cleanly (values lenient).
    Cursor in{ParseContext{}};
    CHECK(in.openString("<pitch><step>G</step><alter>-1</alter><octave>11</octave></pitch>"));
    const Pitch p = parsePitch(in, in.context());
    CHECK(p.step() == Step::g());
    CHECK_EQUAL(9, p.octave().value()); // out-of-range value clamps
}
