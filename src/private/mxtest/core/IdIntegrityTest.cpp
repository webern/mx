// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Document-wide ID rules: xs:ID values are unique and xs:IDREF values name
// an xs:ID of the right element. Reading reports; writing renames a
// duplicate so the document we emit is valid.

#include "cpul/cpulTestHarness.h"

#include "mx/core/Diagnostic.h"
#include "mx/core/IdIntegrity.h"
#include "mx/core/ParseContext.h"
#include "mx/core/SerializeOptions.h"
#include "mx/core/generated/Document.h"
#include "mx/core/generated/PartList.h"
#include "mx/core/generated/PartListChoice.h"
#include "mx/core/generated/ScoreHeaderGroup.h"
#include "mx/core/generated/ScorePart.h"

#include <sstream>
#include <string>
#include <vector>

using namespace mx::core;

inline std::string idIntegrityScore(const std::string &partList, const std::string &parts)
{
    return "<score-partwise version=\"4.0\"><part-list>" + partList + "</part-list>" + parts + "</score-partwise>";
}

inline std::string idIntegrityScorePart(const std::string &id)
{
    return "<score-part id=\"" + id + "\"><part-name>Music</part-name></score-part>";
}

inline std::string idIntegrityInstrumentPart(const std::string &partId, const std::string &instrumentId)
{
    return "<score-part id=\"" + partId + "\"><part-name>Music</part-name><score-instrument id=\"" + instrumentId +
           "\"><instrument-name>x</instrument-name></score-instrument></score-part>";
}

// What is reported about ids when the XML is read. Other diagnostics are left
// out.
inline std::vector<Diagnostic> idIntegrityCheck(const std::string &xml)
{
    std::vector<Diagnostic> out;
    const ParseContext context{[&out](const Diagnostic &diagnostic) {
        if (diagnostic.code == DiagnosticCode::duplicateId || diagnostic.code == DiagnosticCode::danglingIdReference)
        {
            out.push_back(diagnostic);
        }
    }};
    CHECK(parseString(xml, context).ok());
    return out;
}

struct IdIntegrityWritten
{
    std::string xml;
    std::vector<Diagnostic> diagnostics;
};

// Reads the XML into a core document and writes that document again. Only the
// diagnostics of the write are returned.
inline IdIntegrityWritten idIntegrityWrite(const std::string &xml)
{
    const auto parsed = parseString(xml, ParseContext{});
    REQUIRE(parsed.ok());
    IdIntegrityWritten out;
    std::ostringstream stream;
    SerializeOptions options;
    options.write.flags = mx::xml::SaveFlags::raw;
    CHECK(serialize(parsed.value(), stream, options,
                    [&out](const Diagnostic &diagnostic) { out.diagnostics.push_back(diagnostic); }));
    out.xml = stream.str();
    return out;
}

inline bool idIntegrityContains(const std::string &haystack, const std::string &needle)
{
    return haystack.find(needle) != std::string::npos;
}

TEST(CleanDocumentReportsNothing, IdIntegrity)
{
    const auto diagnostics = idIntegrityCheck(
        idIntegrityScore(idIntegrityScorePart("P1"), "<part id=\"P1\"><measure number=\"1\"/></part>"));
    CHECK_EQUAL(std::size_t{0}, diagnostics.size());
}

TEST(ReportsDuplicateId, IdIntegrity)
{
    const auto diagnostics = idIntegrityCheck(idIntegrityScore(idIntegrityScorePart("P1") + idIntegrityScorePart("P1"),
                                                               "<part id=\"P1\"><measure number=\"1\"/></part>"));
    CHECK_EQUAL(std::size_t{1}, diagnostics.size());
    CHECK(diagnostics.at(0).code == DiagnosticCode::duplicateId);
    CHECK_EQUAL(std::string{"/score-partwise/part-list[1]/score-part[2]"}, diagnostics.at(0).path);
    // The message names the element that got there first.
    CHECK_EQUAL(std::string{"duplicate ID \"P1\"; an earlier <score-part> already uses it"}, diagnostics.at(0).message);
}

TEST(ReportsDuplicateAcrossElementKinds, IdIntegrity)
{
    // xs:ID is unique across the document, not within one kind of element.
    const auto diagnostics = idIntegrityCheck(
        idIntegrityScore(idIntegrityScorePart("P1"), "<part id=\"P1\"><measure id=\"P1\" number=\"1\"/></part>"));
    CHECK_EQUAL(std::size_t{1}, diagnostics.size());
    CHECK(diagnostics.at(0).code == DiagnosticCode::duplicateId);
    CHECK_EQUAL(std::string{"/score-partwise/part[1]/measure[1]"}, diagnostics.at(0).path);
}

TEST(ReportsCollisionMadeByRepair, IdIntegrity)
{
    // "1P1" is not a legal NCName. Token repair drops the leading digit and
    // lands on an id another element already holds, so two ids that differ
    // in the file are one id in the parsed document.
    const auto diagnostics = idIntegrityCheck(idIntegrityScore(idIntegrityScorePart("P1") + idIntegrityScorePart("1P1"),
                                                               "<part id=\"P1\"><measure number=\"1\"/></part>"));
    CHECK_EQUAL(std::size_t{1}, diagnostics.size());
    CHECK(diagnostics.at(0).code == DiagnosticCode::duplicateId);
    CHECK(idIntegrityContains(diagnostics.at(0).message, "duplicate ID \"P1\""));
}

TEST(ReportsDanglingReference, IdIntegrity)
{
    const auto diagnostics = idIntegrityCheck(
        idIntegrityScore(idIntegrityScorePart("P1"), "<part id=\"P9\"><measure number=\"1\"/></part>"));
    CHECK_EQUAL(std::size_t{1}, diagnostics.size());
    CHECK(diagnostics.at(0).code == DiagnosticCode::danglingIdReference);
    CHECK_EQUAL(std::string{"/score-partwise/part[1]"}, diagnostics.at(0).path);
    CHECK(idIntegrityContains(diagnostics.at(0).message, "does not match an ID in the document"));
}

TEST(ReportsReferenceToWrongElement, IdIntegrity)
{
    // The id exists, but a <part> has to name a <score-part>. XSD cannot say
    // that, so the schema says it in prose and we check it here.
    const auto diagnostics = idIntegrityCheck(
        idIntegrityScore(idIntegrityInstrumentPart("P1", "I1"), "<part id=\"I1\"><measure number=\"1\"/></part>"));
    CHECK_EQUAL(std::size_t{1}, diagnostics.size());
    CHECK(diagnostics.at(0).code == DiagnosticCode::danglingIdReference);
    CHECK(idIntegrityContains(diagnostics.at(0).message, "names a <score-instrument>, not a <score-part>"));
}

TEST(ReferenceToRightElementIsQuiet, IdIntegrity)
{
    const auto diagnostics = idIntegrityCheck(idIntegrityScore(
        idIntegrityInstrumentPart("P1", "I1"), "<part id=\"P1\"><measure number=\"1\">"
                                               "<note><rest/><duration>1</duration><instrument id=\"I1\"/></note>"
                                               "</measure></part>"));
    CHECK_EQUAL(std::size_t{0}, diagnostics.size());
}

TEST(ReadingChangesNothing, IdIntegrity)
{
    // Renaming on import would break the parse/serialize round trip, so the
    // duplicate survives the read.
    const std::string xml = idIntegrityScore(idIntegrityScorePart("P1") + idIntegrityScorePart("P1"),
                                             "<part id=\"P1\"><measure number=\"1\"/></part>");
    const auto parsed = parseString(xml, ParseContext{});
    REQUIRE(parsed.ok());
    const PartList &partList = parsed.value().asScorePartwise().scoreHeader().partList();
    CHECK_EQUAL(std::string{"P1"}, partList.scorePart().id().value());
    REQUIRE(partList.choice().size() == 1);
    CHECK_EQUAL(std::string{"P1"}, partList.choice()[0].asScorePart().id().value());
}

TEST(WriteRenamesDuplicate, IdIntegrity)
{
    const auto written = idIntegrityWrite(idIntegrityScore(idIntegrityScorePart("P1") + idIntegrityScorePart("P1"),
                                                           "<part id=\"P1\"><measure number=\"1\"/></part>"));
    CHECK_EQUAL(std::size_t{1}, written.diagnostics.size());
    CHECK(written.diagnostics.at(0).code == DiagnosticCode::duplicateId);
    CHECK_EQUAL(std::string{"/score-partwise/part-list[1]/score-part[2]"}, written.diagnostics.at(0).path);
    CHECK(idIntegrityContains(written.diagnostics.at(0).message, "renamed to \"P1-2\""));
    CHECK(idIntegrityContains(written.xml, "<score-part id=\"P1\">"));
    CHECK(idIntegrityContains(written.xml, "<score-part id=\"P1-2\">"));
    // The first element keeps the id, so the reference still resolves.
    CHECK(idIntegrityContains(written.xml, "<part id=\"P1\">"));
}

TEST(WriteRenameSkipsAnIdUsedLater, IdIntegrity)
{
    const auto written = idIntegrityWrite(
        idIntegrityScore(idIntegrityScorePart("P1") + idIntegrityScorePart("P1") + idIntegrityScorePart("P1-2"),
                         "<part id=\"P1\"><measure number=\"1\"/></part>"));
    REQUIRE(written.diagnostics.size() == 1);
    CHECK_EQUAL(std::string{"duplicate ID \"P1\"; renamed to \"P1-3\""}, written.diagnostics.at(0).message);
    CHECK(idIntegrityContains(written.xml, "<score-part id=\"P1\">"));
    CHECK(idIntegrityContains(written.xml, "<score-part id=\"P1-3\">"));
    CHECK(idIntegrityContains(written.xml, "<score-part id=\"P1-2\">"));
}

TEST(WriteRenameLeavesEveryPartWithItsOwnMusic, IdIntegrity)
{
    // The second "P1" must not become "P1-2", because <part id="P1-2"> has the
    // music of the tuba.
    const std::string tuba = "<score-part id=\"P1-2\"><part-name>Tuba</part-name></score-part>";
    const std::string tubaMusic = "<part id=\"P1-2\"><measure number=\"7\"/></part>";
    const auto written =
        idIntegrityWrite(idIntegrityScore(idIntegrityScorePart("P1") + idIntegrityScorePart("P1") + tuba,
                                          "<part id=\"P1\"><measure number=\"1\"/></part>" + tubaMusic));
    CHECK_EQUAL(std::size_t{1}, written.diagnostics.size());
    CHECK(idIntegrityContains(written.xml, tuba));
    CHECK(idIntegrityContains(written.xml, tubaMusic));
}

TEST(WriteRenamesSeveralDuplicatesToDifferentIds, IdIntegrity)
{
    // "P1-2" is taken by an instrument, which is another kind of element.
    const auto written =
        idIntegrityWrite(idIntegrityScore(idIntegrityScorePart("P1") + idIntegrityScorePart("P1") +
                                              idIntegrityScorePart("P1") + idIntegrityInstrumentPart("P2", "P1-2"),
                                          "<part id=\"P1\"><measure number=\"1\"/></part>"));
    REQUIRE(written.diagnostics.size() == 2);
    CHECK_EQUAL(std::string{"duplicate ID \"P1\"; renamed to \"P1-3\""}, written.diagnostics.at(0).message);
    CHECK_EQUAL(std::string{"duplicate ID \"P1\"; renamed to \"P1-4\""}, written.diagnostics.at(1).message);
}

TEST(WriteReportsDanglingReferenceWithoutChangingIt, IdIntegrity)
{
    const auto written = idIntegrityWrite(
        idIntegrityScore(idIntegrityScorePart("P1"), "<part id=\"P9\"><measure number=\"1\"/></part>"));
    CHECK_EQUAL(std::size_t{1}, written.diagnostics.size());
    CHECK(written.diagnostics.at(0).code == DiagnosticCode::danglingIdReference);
    CHECK_EQUAL(std::string{"/score-partwise/part[1]"}, written.diagnostics.at(0).path);
    CHECK(idIntegrityContains(written.xml, "<part id=\"P9\">"));
}

TEST(WriteRenamesWithoutAHandler, IdIntegrity)
{
    // The rename keeps the output valid, so it happens whether or not
    // anybody is listening.
    const std::string xml = idIntegrityScore(idIntegrityScorePart("P1") + idIntegrityScorePart("P1"),
                                             "<part id=\"P1\"><measure number=\"1\"/></part>");
    const auto parsed = parseString(xml, ParseContext{});
    REQUIRE(parsed.ok());
    std::ostringstream stream;
    CHECK(serialize(parsed.value(), stream));
    CHECK(idIntegrityContains(stream.str(), "<score-part id=\"P1-2\">"));
}
