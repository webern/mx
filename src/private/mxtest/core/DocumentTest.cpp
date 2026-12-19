// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Rejection tests: hand-authored invalid documents must refuse to parse,
// each asserting the right ErrorCode and a meaningful path. Plus the
// Document round-trip surface: version gating, root dispatch,
// root-namespace preservation, and mechanical default-construction probes.

#include "cpul/cpulTestHarness.h"

#include "mx/core/CompactString.h"
#include "mx/core/Cursor.h"
#include "mx/core/Diagnostic.h"
#include "mx/core/Error.h"
#include "mx/core/Lexical.h"
#include "mx/core/Pack.h"
#include "mx/core/ParseContext.h"
#include "mx/core/Token.h"
#include "mx/core/generated/DefaultsProbe.h"
#include "mx/core/generated/Document.h"
#include "mx/core/generated/PartwiseMeasure.h"
#include "mx/core/generated/PartwisePart.h"
#include "mx/core/generated/ScoreHeaderGroup.h"
#include "mx/core/generated/Version.h"

#include "mxpugi/mxpugi.hpp"

#include <algorithm>
#include <cstddef>
#include <ios>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace mx::core;

inline Error documentTestParseExpectingError(const char *xml)
{
    auto result = parseString(xml, ParseContext{});
    CHECK(!result.ok());
    if (result.ok())
    {
        return Error{ErrorCode::invalidDocument, {}, "unexpected success"};
    }
    return result.error();
}

constexpr const char *kDocumentTestMinimalScore =
    "<score-partwise version=\"3.0\">"
    "<part-list><score-part id=\"P1\"><part-name>Music</part-name></score-part>"
    "</part-list>"
    "<part id=\"P1\"><measure number=\"1\"></measure></part>"
    "</score-partwise>";

TEST(RejectsDuplicatePitch, Document)
{
    // A note with two <pitch> elements is the cardinal invalid-document
    // probe: the second pitch cannot be consumed by any later field.
    const Error e = documentTestParseExpectingError(
        "<score-partwise><part-list><score-part id=\"P1\"><part-name>M</part-name></score-part></part-list>"
        "<part id=\"P1\"><measure number=\"1\"><note>"
        "<pitch><step>C</step><octave>4</octave></pitch>"
        "<pitch><step>D</step><octave>4</octave></pitch>"
        "<duration>1</duration>"
        "</note></measure></part></score-partwise>");
    CHECK(e.code == ErrorCode::wrongElementOrder);
    CHECK_EQUAL(std::string{"/score-partwise/part[1]/measure[1]/note[1]/duration[1]"}, e.path);
    CHECK_EQUAL(std::string{"expected <duration> in <note> but found <pitch>; <duration> appears later"}, e.message);
}

TEST(RejectsOctaveBeforeStep, Document)
{
    const Error e = documentTestParseExpectingError(
        "<score-partwise><part-list><score-part id=\"P1\"><part-name>M</part-name></score-part></part-list>"
        "<part id=\"P1\"><measure number=\"1\"><note>"
        "<pitch><octave>4</octave><step>C</step></pitch>"
        "<duration>1</duration>"
        "</note></measure></part></score-partwise>");
    CHECK(e.code == ErrorCode::wrongElementOrder);
    CHECK_EQUAL(std::string{"/score-partwise/part[1]/measure[1]/note[1]/pitch[1]/step[1]"}, e.path);
    CHECK_EQUAL(std::string{"expected <step> in <pitch> but found <octave>; <step> appears later"}, e.message);
}

TEST(RejectsDuplicateStep, Document)
{
    // The second <step> sits where <octave> belongs. The message names what the parser found
    // there, not the element before <octave>.
    const Error e = documentTestParseExpectingError(
        "<score-partwise><part-list><score-part id=\"P1\"><part-name>M</part-name></score-part></part-list>"
        "<part id=\"P1\"><measure number=\"1\"><note>"
        "<pitch><step>C</step><step>D</step><octave>4</octave></pitch>"
        "<duration>1</duration>"
        "</note></measure></part></score-partwise>");
    CHECK(e.code == ErrorCode::wrongElementOrder);
    CHECK_EQUAL(std::string{"/score-partwise/part[1]/measure[1]/note[1]/pitch[1]/octave[1]"}, e.path);
    CHECK_EQUAL(std::string{"expected <octave> in <pitch> but found <step>; <octave> appears later"}, e.message);
}

TEST(RejectsGraceNoteDuration, Document)
{
    // <duration> is a <note> child, but the <grace/> form of a note does not have one. Nothing is
    // out of order, so the message names the element before it instead.
    const Error e = documentTestParseExpectingError(
        "<score-partwise><part-list><score-part id=\"P1\"><part-name>M</part-name></score-part></part-list>"
        "<part id=\"P1\"><measure number=\"1\"><note>"
        "<grace/><pitch><step>C</step><octave>4</octave></pitch>"
        "<duration>1</duration>"
        "</note></measure></part></score-partwise>");
    CHECK(e.code == ErrorCode::wrongElementOrder);
    CHECK_EQUAL(std::string{"/score-partwise/part[1]/measure[1]/note[1]/duration[1]"}, e.path);
    CHECK_EQUAL(std::string{"element <duration> cannot come after <pitch> in <note>; <note> allows <duration> "
                            "elsewhere, but not here given the elements before it"},
                e.message);
}

TEST(RejectsRepeatedType, Document)
{
    const Error e = documentTestParseExpectingError(
        "<score-partwise><part-list><score-part id=\"P1\"><part-name>M</part-name></score-part></part-list>"
        "<part id=\"P1\"><measure number=\"1\"><note>"
        "<pitch><step>C</step><octave>4</octave></pitch>"
        "<duration>1</duration><type>quarter</type><type>half</type>"
        "</note></measure></part></score-partwise>");
    CHECK(e.code == ErrorCode::wrongElementOrder);
    CHECK_EQUAL(std::string{"/score-partwise/part[1]/measure[1]/note[1]/type[2]"}, e.path);
    CHECK_EQUAL(
        std::string{"element <type> cannot follow another <type> in <note>; <note> does not allow another <type> here"},
        e.message);
}

TEST(RejectsUnknownElement, Document)
{
    const Error e = documentTestParseExpectingError(
        "<score-partwise><part-list><score-part id=\"P1\"><part-name>M</part-name></score-part></part-list>"
        "<part id=\"P1\"><measure number=\"1\"><banana/></measure></part></score-partwise>");
    CHECK(e.code == ErrorCode::unknownElement);
    CHECK_EQUAL(std::string{"/score-partwise/part[1]/measure[1]/banana[1]"}, e.path);
}

TEST(RejectsPrefixedElement, Document)
{
    // <x:note> is not <note>. The path has the name as the file spells it, and the two are counted
    // separately.
    const Error e = documentTestParseExpectingError(
        "<score-partwise xmlns:x=\"http://example.com/ns\">"
        "<part-list><score-part id=\"P1\"><part-name>M</part-name></score-part></part-list>"
        "<part id=\"P1\"><measure number=\"1\"><note><rest/><duration>1</duration></note><x:note/></measure></part>"
        "</score-partwise>");
    CHECK(e.code == ErrorCode::unknownElement);
    CHECK_EQUAL(std::string{"/score-partwise/part[1]/measure[1]/x:note[1]"}, e.path);
}

TEST(RejectsUnknownAttribute, Document)
{
    const Error e = documentTestParseExpectingError("<score-partwise><part-list><score-part id=\"P1\" banana=\"1\">"
                                                    "<part-name>M</part-name></score-part></part-list>"
                                                    "<part id=\"P1\"><measure number=\"1\"/></part></score-partwise>");
    CHECK(e.code == ErrorCode::unknownAttribute);
    CHECK_EQUAL(std::string{"/score-partwise/part-list[1]/score-part[1]"}, e.path);
}

// This is not well-formed XML, but the reader lets it through.
TEST(LastOfTwoAttributesWithTheSameNameCounts, Document)
{
    const auto result = parseString("<score-partwise><part-list><score-part id=\"P1\"><part-name>M</part-name>"
                                    "</score-part></part-list><part id=\"P2\" id=\"P1\">"
                                    "<measure number=\"1\" width=\"5\" width=\"6\"></measure></part></score-partwise>",
                                    ParseContext{});
    CHECK(result.ok());
    std::ostringstream out;
    CHECK(serialize(result.value(), out));
    CHECK(out.str().find("<part id=\"P1\">") != std::string::npos);
    CHECK(out.str().find("<measure number=\"1\" width=\"6\"") != std::string::npos);
}

TEST(RejectsMissingRequiredChild, Document)
{
    // part-list requires score-part.
    const Error e = documentTestParseExpectingError("<score-partwise><part-list></part-list>"
                                                    "<part id=\"P1\"><measure number=\"1\"/></part></score-partwise>");
    CHECK(e.code == ErrorCode::missingRequiredElement);
    CHECK_EQUAL(std::string{"/score-partwise/part-list[1]"}, e.path);
}

TEST(RejectsMissingRequiredAttribute, Document)
{
    // score-part requires id, and no import default is configured for it.
    const Error e = documentTestParseExpectingError(
        "<score-partwise><part-list><score-part><part-name>M</part-name></score-part></part-list>"
        "<part id=\"P1\"><measure number=\"1\"/></part></score-partwise>");
    CHECK(e.code == ErrorCode::missingRequiredAttribute);
    CHECK_EQUAL(std::string{"/score-partwise/part-list[1]/score-part[1]"}, e.path);
}

TEST(RejectsTooManyFermatas, Document)
{
    // A <barline> can have two fermatas, one above and one below. The path is of the first one
    // that does not fit.
    const Error e = documentTestParseExpectingError(
        "<score-partwise><part-list><score-part id=\"P1\"><part-name>M</part-name></score-part></part-list>"
        "<part id=\"P1\"><measure number=\"1\"><barline>"
        "<fermata/><fermata/><fermata/><fermata/>"
        "</barline></measure></part></score-partwise>");
    CHECK(e.code == ErrorCode::tooManyElements);
    CHECK_EQUAL(std::string{"/score-partwise/part[1]/measure[1]/barline[1]/fermata[3]"}, e.path);
}

TEST(RepairsOutOfVocabularyXmlAndXlinkAttributes, Document)
{
    // #398: xml:lang, xml:space and the xlink attributes are constrained now.
    // An out-of-vocabulary value is repaired to the type's natural value and
    // reported, the same leniency every other value type applies -- a
    // document-level REFUSAL would turn a 3.x file into an unparseable one.
    std::vector<Diagnostic> diagnostics;
    const std::string xml = "<score-partwise version=\"4.0\">"
                            "<credit page=\"1\">"
                            "<link xlink:href=\"http://x\" xlink:type=\"bogus\" xlink:show=\"sometimes\"/>"
                            "<credit-words xml:lang=\"not a language\" xml:space=\"sometimes\">Hello</credit-words>"
                            "</credit>"
                            "<part-list><score-part id=\"P1\"><part-name>M</part-name></score-part></part-list>"
                            "<part id=\"P1\"><measure number=\"1\"/></part></score-partwise>";
    const ParseContext context{[&diagnostics](const Diagnostic &diagnostic) { diagnostics.push_back(diagnostic); }};
    auto result = parseString(xml, context);
    CHECK(result.ok());

    const auto reported = [&diagnostics](const std::string &message) {
        return std::any_of(diagnostics.begin(), diagnostics.end(),
                           [&message](const Diagnostic &diagnostic) { return diagnostic.message == message; });
    };
    CHECK_EQUAL(std::size_t{4}, diagnostics.size());
    CHECK(reported("invalid value \"bogus\" in attribute \"xlink:type\"; using \"simple\""));
    CHECK(reported("invalid value \"sometimes\" in attribute \"xlink:show\"; using \"new\""));
    CHECK(reported("invalid value \"not a language\" in attribute \"xml:lang\"; using \"\""));
    CHECK(reported("invalid value \"sometimes\" in attribute \"xml:space\"; using \"default\""));
    for (const Diagnostic &diagnostic : diagnostics)
    {
        CHECK(DiagnosticCode::invalidValue == diagnostic.code);
    }
}

TEST(RejectsNewerVersion, Document)
{
    const std::string xml = "<score-partwise version=\"5.0\"/>";
    auto result = parseString(xml, ParseContext{});
    CHECK(!result.ok());
    CHECK(result.error().code == ErrorCode::unsupportedVersion);
    // The root is the one element without an index.
    CHECK_EQUAL(std::string{"/score-partwise"}, result.error().path);
}

TEST(RejectsUnknownRoot, Document)
{
    const Error e = documentTestParseExpectingError("<concerto/>");
    CHECK(e.code == ErrorCode::invalidDocument);
    CHECK_EQUAL(std::string{"/"}, e.path);
}

TEST(RejectsDocumentWithoutARoot, Document)
{
    // Opening such a document fails, so only a Cursor that was not opened gets this far.
    Cursor in{ParseContext{}};
    const auto result = parse(in);
    REQUIRE(!result.ok());
    CHECK(result.error().code == ErrorCode::invalidDocument);
    CHECK_EQUAL(std::string{"/"}, result.error().path);
}

TEST(VersionGateBoundary, Document)
{
    // Exactly the supported version is fine; only NEWER rejects.
    CHECK(!musicXmlVersionExceeds(SupportedMusicXMLVersion, SupportedMusicXMLVersion));
    CHECK(musicXmlVersionExceeds("4.1", SupportedMusicXMLVersion));
    CHECK(musicXmlVersionExceeds("5.0", SupportedMusicXMLVersion));
    CHECK(!musicXmlVersionExceeds("3.1", SupportedMusicXMLVersion));
}

inline std::string documentTestSerialize(const Document &document)
{
    std::ostringstream out;
    CHECK(serialize(document, out));
    return out.str();
}

// The root element of the XML that a document is written as. `doc` owns it.
inline mxpugi::xml_node documentTestWrittenRoot(const Document &document, mxpugi::xml_document &doc)
{
    CHECK(doc.load_string(documentTestSerialize(document).c_str()));
    return doc.document_element();
}

TEST(RoundTripMinimalScore, Document)
{
    auto parsed = parseString(kDocumentTestMinimalScore, ParseContext{});
    CHECK(parsed.ok());
    CHECK(parsed.value().isScorePartwise());
    auto reparsed = parseString(documentTestSerialize(parsed.value()), ParseContext{});
    CHECK(reparsed.ok());
    CHECK(parsed.value() == reparsed.value());
}

constexpr const char *kDocumentTestScoreWithNotes =
    "<score-partwise version=\"4.0\">"
    "<part-list><score-part id=\"P1\"><part-name>Music</part-name></score-part>"
    "<score-part id=\"P2\"><part-name>Bass</part-name></score-part></part-list>"
    "<part id=\"P1\"><measure number=\"1\">"
    "<note><pitch><step>C</step><octave>4</octave></pitch><duration>1</duration><type>quarter</type></note>"
    "<note><rest/><duration>1</duration></note>"
    "</measure></part>"
    "<part id=\"P2\"><measure number=\"1\">"
    "<note><pitch><step>E</step><alter>-1</alter><octave>2</octave></pitch><duration>2</duration></note>"
    "</measure></part>"
    "</score-partwise>";

// Builds a copy of `from` member by member, with `context`, so that its blocks are
// in the arena of `context`.
inline ScorePartwise documentTestRootWith(PackContext &context, const ScorePartwise &from)
{
    ScorePartwise root{context};
    root.setVersion(CompactString{from.version().value()});
    root.setScoreHeader(from.scoreHeader());
    for (const PartwisePart &fromPart : from.part())
    {
        PartwisePart part{context};
        part.setID(fromPart.id());
        for (const PartwiseMeasure &measure : fromPart.measure())
        {
            part.addMeasure(measure);
        }
        root.addPart(std::move(part));
    }
    return root;
}

TEST(DocumentKeepsTheContextOfItsRoot, Document)
{
    auto parsed = parseString(kDocumentTestScoreWithNotes, ParseContext{});
    CHECK(parsed.ok());
    const std::string written = documentTestSerialize(parsed.value());

    PackContext context;
    ScorePartwise root = documentTestRootWith(context, parsed.value().asScorePartwise());
    CHECK(context.arenaBytes() > 0);
    Document document{std::move(root), std::move(context)};
    CHECK(document == parsed.value());
    CHECK_EQUAL(written, documentTestSerialize(document));

    // A copy does not share the arena, so it outlives the document.
    std::optional<Document> copy;
    copy.emplace(document);
    document = Document{};
    CHECK(*copy == parsed.value());
    CHECK_EQUAL(written, documentTestSerialize(*copy));

    // Moving the document moves the arena with it.
    Document moved = std::move(*copy);
    copy.reset();
    CHECK_EQUAL(written, documentTestSerialize(moved));
    Document assigned;
    assigned = std::move(moved);
    CHECK_EQUAL(written, documentTestSerialize(assigned));
}

// Without the context, the document takes the blocks of the root out of the
// arena, so the context can go first.
TEST(DocumentWithoutTheContextOfItsRoot, Document)
{
    auto parsed = parseString(kDocumentTestScoreWithNotes, ParseContext{});
    CHECK(parsed.ok());
    const std::string written = documentTestSerialize(parsed.value());

    std::optional<Document> document;
    {
        PackContext context;
        document.emplace(documentTestRootWith(context, parsed.value().asScorePartwise()));
    }
    CHECK(*document == parsed.value());
    CHECK_EQUAL(written, documentTestSerialize(*document));

    // The same for a root that is set later.
    {
        PackContext context;
        document->setRoot(documentTestRootWith(context, parsed.value().asScorePartwise()));
    }
    CHECK(*document == parsed.value());
    CHECK_EQUAL(written, documentTestSerialize(*document));
}

// A parsed document keeps the arena that the parser built it in. Its copy and the
// members that are taken from it do not need that arena.
TEST(MembersOfAParsedDocumentOutliveIt, Document)
{
    std::optional<ScorePartwise> root;
    std::optional<PartwisePart> part;
    std::string written;
    {
        auto parsed = parseString(kDocumentTestScoreWithNotes, ParseContext{});
        CHECK(parsed.ok());
        written = documentTestSerialize(parsed.value());
        root.emplace(parsed.value().asScorePartwise());
        part.emplace(parsed.value().asScorePartwise().part()[1]);
    }
    CHECK(part->id() == Token{"P2"});
    CHECK_EQUAL(std::size_t{1}, part->measure().size());
    const Document document{std::move(*root)};
    CHECK_EQUAL(written, documentTestSerialize(document));
}

TEST(SerializeReportsAFailedStream, Document)
{
    std::ostringstream out;
    out.setstate(std::ios::badbit);
    CHECK(!serialize(Document{}, out));
    CHECK_EQUAL(std::string{}, out.str());
}

TEST(RootNamespacePreserved, Document)
{
    const std::string xml = "<score-partwise xmlns:xlink=\"http://www.w3.org/1999/xlink\" version=\"3.0\">"
                            "<part-list><score-part id=\"P1\"><part-name>M</part-name></score-part></part-list>"
                            "<part id=\"P1\"><measure number=\"1\"/></part></score-partwise>";
    auto parsed = parseString(xml, ParseContext{});
    CHECK(parsed.ok());
    CHECK_EQUAL(std::size_t{1}, parsed.value().rootExtraAttributes().size());
    mxpugi::xml_document out;
    const mxpugi::xml_attribute ns = documentTestWrittenRoot(parsed.value(), out).attribute("xmlns:xlink");
    CHECK_EQUAL(std::string{"http://www.w3.org/1999/xlink"}, std::string{ns.value()});
}

// XML Schema allows xsi:schemaLocation and xsi:noNamespaceSchemaLocation on
// any element without the schema declaring them. The root keeps its own and
// writes them back (#580).
TEST(RootSchemaLocationPreserved, Document)
{
    const std::string xml = "<score-partwise version=\"4.0\""
                            " xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\""
                            " xsi:noNamespaceSchemaLocation=\"http://www.musicxml.org/xsd/musicxml.xsd\">"
                            "<part-list><score-part id=\"P1\"><part-name>M</part-name></score-part></part-list>"
                            "<part id=\"P1\"><measure number=\"1\"/></part></score-partwise>";
    auto parsed = parseString(xml, ParseContext{});
    CHECK(parsed.ok());
    CHECK_EQUAL(std::size_t{2}, parsed.value().rootExtraAttributes().size());
    mxpugi::xml_document out;
    const mxpugi::xml_attribute location =
        documentTestWrittenRoot(parsed.value(), out).attribute("xsi:noNamespaceSchemaLocation");
    CHECK_EQUAL(std::string{"http://www.musicxml.org/xsd/musicxml.xsd"}, std::string{location.value()});
    auto reparsed = parseString(documentTestSerialize(parsed.value()), ParseContext{});
    CHECK(reparsed.ok());
    CHECK(parsed.value() == reparsed.value());
}

// Below the root a schema location is accepted but not kept. The cases cover
// an element with attributes of its own (<measure>), one without
// (<attributes>), and an empty element (<chord/>).
TEST(InnerSchemaLocationAccepted, Document)
{
    const std::string xml = "<score-partwise version=\"4.0\""
                            " xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\">"
                            "<part-list><score-part id=\"P1\"><part-name>M</part-name></score-part></part-list>"
                            "<part id=\"P1\"><measure number=\"1\" xsi:noNamespaceSchemaLocation=\"musicxml.xsd\">"
                            "<attributes xsi:schemaLocation=\"http://example.com/ns example.xsd\">"
                            "<divisions>1</divisions></attributes>"
                            "<note><pitch><step>C</step><octave>4</octave></pitch><duration>1</duration></note>"
                            "<note><chord xsi:noNamespaceSchemaLocation=\"musicxml.xsd\"/>"
                            "<pitch><step>E</step><octave>4</octave></pitch><duration>1</duration></note>"
                            "</measure></part></score-partwise>";
    auto parsed = parseString(xml, ParseContext{});
    CHECK(parsed.ok());
    mxpugi::xml_document out;
    const mxpugi::xml_node measure = documentTestWrittenRoot(parsed.value(), out).child("part").child("measure");
    CHECK(measure);
    CHECK(!measure.attribute("xsi:noNamespaceSchemaLocation"));
}

// Other xsi: attributes are still unknown attributes. MusicXML has no
// nillable elements, so xsi:nil is never valid.
TEST(OtherSchemaInstanceAttributeRejected, Document)
{
    const std::string xml = "<score-partwise version=\"4.0\""
                            " xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\">"
                            "<part-list><score-part id=\"P1\"><part-name>M</part-name></score-part></part-list>"
                            "<part id=\"P1\"><measure number=\"1\">"
                            "<note><pitch><step>C</step><octave>4</octave></pitch><duration>1</duration></note>"
                            "<note><chord xsi:nil=\"true\"/><pitch><step>E</step><octave>4</octave></pitch>"
                            "<duration>1</duration></note>"
                            "</measure></part></score-partwise>";
    auto parsed = parseString(xml, ParseContext{});
    CHECK(!parsed.ok());
}

TEST(DefaultsRoundTripEveryType, Document)
{
    // Mechanical probe: every generated type's natural zero must
    // survive its own strict parser. Throws (and fails the case) if not.
    roundTripDefaults();
    CHECK(true);
}
