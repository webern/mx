// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The Cursor (see mx/core/Cursor.h), the error helpers that ask it for paths
// and names, and the functions that read a whole document through it. How it
// moves is the reader's work, and XmlReaderTest.cpp checks that.

#include "cpul/cpulTestHarness.h"

#include "mx/core/Cursor.h"
#include "mx/core/Diagnostic.h"
#include "mx/core/Error.h"
#include "mx/core/ParseContext.h"
#include "mx/core/Xml.h"
#include "mx/core/generated/Document.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

using namespace mx::core;

// A score whose measure has the given content.
inline std::string cursorTestScore(const std::string &scoreParts, const std::string &measureContent)
{
    return "<score-partwise version=\"4.0\"><part-list>" + scoreParts +
           "</part-list><part id=\"P1\"><measure number=\"1\">" + measureContent + "</measure></part></score-partwise>";
}

inline std::string cursorTestScorePart(const std::string &id)
{
    return "<score-part id=\"" + id + "\"><part-name>M</part-name></score-part>";
}

// Each diagnostic of reading the document, as its path and its message.
inline std::vector<std::string> cursorTestDiagnostics(const std::string &xml)
{
    std::vector<std::string> out;
    const ParseContext context{
        [&out](const Diagnostic &diagnostic) { out.push_back(diagnostic.path + ": " + diagnostic.message); }};
    if (const auto parsed = parseString(xml, context); !parsed.ok())
    {
        out.push_back(parsed.error().path + ": error: " + parsed.error().message);
    }
    return out;
}

inline Error cursorTestError(const std::function<void()> &throws)
{
    try
    {
        throws();
    }
    catch (const ParseError &e)
    {
        return e.error();
    }
    FAIL("expected a ParseError");
    return Error{};
}

TEST(PathsAndNamesAtEveryStep, Cursor)
{
    Cursor in{ParseContext{}};
    REQUIRE(in.openString("<a><b/><c><d/></c><!--x--><b/><x:b/></a>"));
    CHECK_EQUAL(std::string{"/a"}, in.path());
    CHECK_EQUAL(std::string{"/"}, in.parentPath());
    CHECK_EQUAL(std::string{}, in.parentName());
    CHECK_EQUAL(std::string{}, in.previousName());

    in.descend();
    CHECK_EQUAL(std::string{"/a/b[1]"}, in.path());
    CHECK_EQUAL(std::string{"/a"}, in.parentPath());
    CHECK_EQUAL(std::string{"a"}, in.parentName());
    CHECK_EQUAL(std::string{}, in.previousName());

    in.next();
    CHECK_EQUAL(std::string{"/a/c[1]"}, in.path());
    CHECK_EQUAL(std::string{"b"}, in.previousName());

    in.descend();
    CHECK_EQUAL(std::string{"/a/c[1]/d[1]"}, in.path());
    CHECK_EQUAL(std::string{"c"}, in.parentName());
    CHECK_EQUAL(std::string{}, in.previousName());

    // At the end, path() is about the parent, and the last child is the one
    // before.
    in.next();
    CHECK(!in.atElement());
    CHECK_EQUAL(std::string{"/a/c[1]"}, in.path());
    CHECK_EQUAL(std::string{"/a/c[1]"}, in.parentPath());
    CHECK_EQUAL(std::string{"d"}, in.previousName());

    in.ascend();
    CHECK_EQUAL(std::string{"/a/c[1]"}, in.path());
    CHECK_EQUAL(std::string{"a"}, in.parentName());
    CHECK_EQUAL(std::string{"b"}, in.previousName());

    // The second <b>, although <c> is between them.
    in.next();
    CHECK_EQUAL(std::string{"/a/b[2]"}, in.path());
    CHECK_EQUAL(std::string{"c"}, in.previousName());

    // Nothing goes into this <b>, and the names still follow.
    in.next();
    CHECK_EQUAL(std::string{"/a/x:b[1]"}, in.path());
    CHECK_EQUAL(std::string{"b"}, in.previousName());

    in.next();
    in.ascend();
    CHECK_EQUAL(std::string{"/a"}, in.path());
    in.finish();
    CHECK(!in.atElement());
}

TEST(ChildrenAreCountedAgainInEachParent, Cursor)
{
    Cursor in{ParseContext{}};
    REQUIRE(in.openString("<a><b><c/><c/></b><b><c/></b><b/></a>"));
    std::string paths;
    for (in.descend(); in.atElement(); in.next())
    {
        for (in.descend(); in.atElement(); in.next())
        {
            paths += in.path() + " ";
        }
        in.ascend();
    }
    CHECK_EQUAL(std::string{"/a/b[1]/c[1] /a/b[1]/c[2] /a/b[2]/c[1] "}, paths);
}

TEST(AttributeIsTheFirstWithTheName, Cursor)
{
    Cursor in{ParseContext{}};
    REQUIRE(in.openString("<a x=\"1\" y=\"2\" x=\"3\"/>"));
    REQUIRE(in.attribute("x"));
    CHECK_EQUAL(std::string{"1"}, in.attribute("x")->value);
    CHECK(!in.attribute("z"));
}

TEST(MissingOrMisplacedFindsTheLaterElement, Cursor)
{
    Cursor in{ParseContext{}};
    REQUIRE(in.openString("<pitch><octave>4</octave><alter/><step>C</step></pitch>"));
    in.descend();
    const Error error = cursorTestError([&in] { throwMissingOrMisplaced(in, "step"); });
    CHECK(error.code == ErrorCode::wrongElementOrder);
    CHECK_EQUAL(std::string{"/pitch/step[1]"}, error.path);
    CHECK_EQUAL(std::string{"expected <step> in <pitch> but found <octave>; <step> appears later"}, error.message);
}

TEST(MissingOrMisplacedReportsAnAbsentElement, Cursor)
{
    // With another child in its place, and with no child left.
    for (const std::string xml : {"<a><pitch><octave>4</octave></pitch></a>", "<a><pitch/></a>"})
    {
        Cursor in{ParseContext{}};
        REQUIRE(in.openString(xml));
        in.descend();
        in.descend();
        const Error error = cursorTestError([&in] { throwMissingOrMisplaced(in, "step"); });
        CHECK(error.code == ErrorCode::missingRequiredElement);
        CHECK_EQUAL(std::string{"/a/pitch[1]"}, error.path);
        CHECK_EQUAL(std::string{"missing required element <step> in <pitch>"}, error.message);
    }
}

TEST(MissingOrMisplacedCountsOnlyTheElementItFinds, Cursor)
{
    // A <step> has gone by already, so the later one is the second.
    Cursor in{ParseContext{}};
    REQUIRE(in.openString("<a><step/><b/><c/><b/><step/><step/></a>"));
    in.descend();
    in.next();
    const Error error = cursorTestError([&in] { throwMissingOrMisplaced(in, "step"); });
    CHECK(error.code == ErrorCode::wrongElementOrder);
    CHECK_EQUAL(std::string{"/a/step[2]"}, error.path);
}

// How long it takes to find out that a <pitch> with 100,000 children does not
// have a <step>. The children have the same name, or all have different ones.
inline std::chrono::duration<double> cursorTestTimeWithoutStep(bool differentNames)
{
    std::string children;
    for (int i = 0; i < 100000; ++i)
    {
        // Starting at 1,000,000 gives every name the same length.
        children += "<e" + std::to_string(1000000 + (differentNames ? i : 0)) + "/>";
    }
    const std::string xml = cursorTestScore(cursorTestScorePart("P1"), "<note><pitch>" + children + "</pitch></note>");
    const auto start = std::chrono::steady_clock::now();
    const auto parsed = parseString(xml, ParseContext{});
    const std::chrono::duration<double> time = std::chrono::steady_clock::now() - start;
    REQUIRE(!parsed.ok());
    CHECK(parsed.error().code == ErrorCode::missingRequiredElement);
    CHECK_EQUAL(std::string{"/score-partwise/part[1]/measure[1]/note[1]/pitch[1]"}, parsed.error().path);
    return time;
}

TEST(ManyDifferentNamesAreNotSlowerThanOne, Cursor)
{
    // The two documents have the same size and should take about the same time.
    // If each name were compared with all the names before it, the second one
    // would take hundreds of times as long. The limit is far from both, so that a
    // busy machine does not make the test fail.
    const auto sameName = cursorTestTimeWithoutStep(false);
    const auto differentNames = cursorTestTimeWithoutStep(true);
    CHECK(differentNames < 50 * sameName);
}

TEST(IdFindingsComeAfterTheRepairsAndDuplicatesComeFirst, Cursor)
{
    // The reference in <part> to P9 comes before the duplicate in the measure.
    // "1P1" is repaired to P1, which is reported before the collision is.
    const std::vector<std::string> expected{
        "/score-partwise/part-list[1]/score-part[2]: invalid value \"1P1\" in attribute \"id\"; using \"P1\"; the "
        "repaired ID may duplicate another ID in the document",
        "/score-partwise/part[1]/measure[1]/note[1]/pitch[1]/octave[1]: value \"12\" adjusted to \"9\"",
        "/score-partwise/part-list[1]/score-part[2]: duplicate ID \"P1\"; an earlier <score-part> already uses it",
        "/score-partwise/part[1]/measure[1]/note[1]: duplicate ID \"P1\"; an earlier <score-part> already uses it",
        "/score-partwise/part[1]: ID reference \"P9\" in attribute \"id\" does not match an ID in the document",
    };
    const auto found = cursorTestDiagnostics(
        "<score-partwise><part-list>" + cursorTestScorePart("P1") + cursorTestScorePart("1P1") +
        "</part-list><part id=\"P9\"><measure number=\"1\"><note id=\"P1\"><pitch><step>C</step><octave>12</octave>"
        "</pitch><duration>1</duration></note></measure></part></score-partwise>");
    REQUIRE(found.size() == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        CHECK_EQUAL(expected[i], found[i]);
    }
}

TEST(AReferenceMayComeBeforeItsId, Cursor)
{
    // The reference is only known to resolve once the element after it has been
    // seen.
    Cursor in{ParseContext{[](const Diagnostic &diagnostic) { FAIL(diagnostic.message); }}};
    REQUIRE(in.openString("<a><instrument id=\"I1\"/><score-instrument id=\"I1\"/></a>"));
    for (in.descend(); in.atElement(); in.next())
    {
    }
    in.ascend();
    in.finish();
}

TEST(AReferenceToAnotherKindOfElementIsReported, Cursor)
{
    std::vector<std::string> messages;
    Cursor in{ParseContext{[&messages](const Diagnostic &diagnostic) { messages.push_back(diagnostic.message); }}};
    REQUIRE(in.openString("<a><instrument id=\" 1I \"/><score-part id=\"I\"/></a>"));
    for (in.descend(); in.atElement(); in.next())
    {
    }
    in.ascend();
    in.finish();
    REQUIRE(messages.size() == 1);
    CHECK_EQUAL(std::string{"ID reference \"I\" in attribute \"id\" names a <score-part>, not a <score-instrument>"},
                messages[0]);
}

TEST(ADocumentThatFailsHasNoIdFindings, Cursor)
{
    const auto found =
        cursorTestDiagnostics(cursorTestScore(cursorTestScorePart("P1") + cursorTestScorePart("P1"), "<banana/>"));
    REQUIRE(found.size() == 1);
    CHECK_EQUAL(std::string{"/score-partwise/part[1]/measure[1]/banana[1]: error: unknown element <banana>"}, found[0]);
}

TEST(AnIdThatMxDoesNotKeepIsNotChecked, Cursor)
{
    // <step> has only text in the model, so what is inside it is ignored.
    // So is a second root.
    const auto found = cursorTestDiagnostics(
        cursorTestScore(cursorTestScorePart("P1"), "<note><pitch><step>C<note id=\"P1\"/></step><octave>4</octave>"
                                                   "</pitch><duration>1</duration></note>") +
        "<score-part id=\"P1\"/>");
    CHECK(found.empty());
}

TEST(FileTextAndStreamGiveTheSameDocument, Cursor)
{
    const std::string xml = cursorTestScore(cursorTestScorePart("P1"), "<note><rest/><duration>1</duration></note>");
    const auto fromString = parseString(xml, ParseContext{});
    REQUIRE(fromString.ok());

    std::istringstream stream{xml};
    const auto fromStream = parseStream(stream, ParseContext{});
    REQUIRE(fromStream.ok());
    CHECK(fromString.value() == fromStream.value());

    const std::filesystem::path path = std::filesystem::temp_directory_path() / "mx-cursor-test.xml";
    std::ofstream{path, std::ios::binary} << xml;
    const auto fromFile = parseFile(path.string().c_str(), ParseContext{});
    std::filesystem::remove(path);
    REQUIRE(fromFile.ok());
    CHECK(fromString.value() == fromFile.value());
}

TEST(InputThatCannotBeReadOrIsNotXml, Cursor)
{
    const auto missing = parseFile("/mx/there/is/no/such/file.xml", ParseContext{});
    REQUIRE(!missing.ok());
    CHECK(missing.error().code == ErrorCode::unreadableInput);
    CHECK_EQUAL(std::string{"File was not found"}, missing.error().message);
    CHECK_EQUAL(std::string{}, missing.error().path);

    // The file is not well-formed after the root of a score that is also
    // not valid, and that is the error.
    const auto malformed =
        parseString("<score-partwise version=\"99.0\"><banana/></score-partwise><b>", ParseContext{});
    REQUIRE(!malformed.ok());
    CHECK(malformed.error().code == ErrorCode::malformedXml);
    CHECK_EQUAL(std::string{"Start-end tags mismatch"}, malformed.error().message);
    CHECK_EQUAL(std::string{}, malformed.error().path);
    CHECK_EQUAL(std::ptrdiff_t{59}, malformed.error().offset);
}

// A reader can go through the text while mx parses it, or parse all of it when
// it is opened. The first kind finds a syntax error only after mx has seen what
// comes before it. Most of the tests below have the same result with both kinds.
// The others ask this function which kind this build has.
inline bool cursorTestReaderFindsErrorsLate()
{
    mx::xml::Reader reader;
    return static_cast<bool>(reader.openString("<a></b>"));
}

inline void cursorTestExpectSyntaxError(const std::string &xml, std::ptrdiff_t offset)
{
    INFO(xml);
    const auto parsed = parseString(xml, ParseContext{});
    REQUIRE(!parsed.ok());
    CHECK(parsed.error().code == ErrorCode::malformedXml);
    CHECK_EQUAL(std::string{"Start-end tags mismatch"}, parsed.error().message);
    CHECK_EQUAL(std::string{}, parsed.error().path);
    CHECK_EQUAL(offset, parsed.error().offset);
}

TEST(ASyntaxErrorIsReportedInsteadOfAnUnknownRoot, Cursor)
{
    // Inside the root, and after it.
    cursorTestExpectSyntaxError("<concerto><a></concerto>", 15);
    cursorTestExpectSyntaxError("<concerto/><a>", 13);
}

TEST(ASyntaxErrorIsReportedInsteadOfANewerVersion, Cursor)
{
    cursorTestExpectSyntaxError("<score-partwise version=\"99.0\"><a></score-partwise>", 36);
    cursorTestExpectSyntaxError("<score-partwise version=\"99.0\"/><a>", 34);
}

TEST(ASyntaxErrorBeforeASchemaErrorIsReported, Cursor)
{
    // <step> does not have an end tag. Because of that, the <octave> is missing
    // as well.
    const std::string xml = cursorTestScore(cursorTestScorePart("P1"), "<note><pitch><step>C</pitch></note><banana/>");
    cursorTestExpectSyntaxError(xml, static_cast<std::ptrdiff_t>(xml.find("pitch></note>")));
}

TEST(ASchemaErrorBeforeASyntaxErrorIsReported, Cursor)
{
    const std::string xml = cursorTestScore(cursorTestScorePart("P1"), "<banana/><note></rest>");
    if (!cursorTestReaderFindsErrorsLate())
    {
        cursorTestExpectSyntaxError(xml, static_cast<std::ptrdiff_t>(xml.find("rest>")));
        return;
    }
    const auto parsed = parseString(xml, ParseContext{});
    REQUIRE(!parsed.ok());
    CHECK(parsed.error().code == ErrorCode::unknownElement);
    CHECK_EQUAL(std::string{"/score-partwise/part[1]/measure[1]/banana[1]"}, parsed.error().path);
}

TEST(ASyntaxErrorIsFoundWhileLookingForAMissingElement, Cursor)
{
    // <step> has to come before <octave>. The message says whether it comes
    // later, so mx goes on to the end of <pitch>, and finds the syntax error.
    const std::string xml =
        cursorTestScore(cursorTestScorePart("P1"), "<note><pitch><octave>4</octave></banana></note>");
    cursorTestExpectSyntaxError(xml, static_cast<std::ptrdiff_t>(xml.find("banana>")));
}

TEST(AValueWithASyntaxErrorIsNotRepaired, Cursor)
{
    // The comment does not have an end, so the text of <step> is not known. An
    // empty <step> would be repaired, and that would be reported.
    const auto found = cursorTestDiagnostics(
        cursorTestScore(cursorTestScorePart("P1"), "<note><pitch><step><!--</step><octave>4</octave></pitch></note>"));
    REQUIRE(found.size() == 1);
    CHECK_EQUAL(std::string{": error: Error parsing comment"}, found[0]);
}

TEST(RepairsBeforeASyntaxErrorAreReported, Cursor)
{
    const auto found = cursorTestDiagnostics(cursorTestScore(
        cursorTestScorePart("P1"), "<note><pitch><step>C</step><octave>12</octave></pitch><duration>1</note>"));
    std::vector<std::string> expected;
    if (cursorTestReaderFindsErrorsLate())
    {
        expected.push_back(
            "/score-partwise/part[1]/measure[1]/note[1]/pitch[1]/octave[1]: value \"12\" adjusted to \"9\"");
    }
    expected.push_back(": error: Start-end tags mismatch");
    CHECK(expected == found);
}

TEST(ADocumentWithASyntaxErrorHasNoIdFindings, Cursor)
{
    // Two parts have the same id. The syntax error is in the score, and after
    // its end tag.
    const std::string scoreParts = cursorTestScorePart("P1") + cursorTestScorePart("P1");
    for (const std::string &xml : {cursorTestScore(scoreParts, "</note>"), cursorTestScore(scoreParts, "") + "<a>"})
    {
        INFO(xml);
        const auto found = cursorTestDiagnostics(xml);
        REQUIRE(found.size() == 1);
        CHECK_EQUAL(std::string{": error: Start-end tags mismatch"}, found[0]);
    }
}
