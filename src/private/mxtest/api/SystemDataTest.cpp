// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// ScoreData::systems and ScoreData::pages: how they are written to and read from <print>, and what
// the writer and reader do with entries they cannot use as given.

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/MusicXml.h"
#include "mx/core/generated/Document.h"
#include "mx/core/generated/LayoutGroup.h"
#include "mx/core/generated/MusicDataChoice.h"
#include "mx/core/generated/PartwiseMeasure.h"
#include "mx/core/generated/PartwisePart.h"
#include "mx/core/generated/Print.h"
#include "mx/core/generated/ScorePartwise.h"
#include "mx/core/generated/StaffLayout.h"
#include "mx/core/generated/StaffNumber.h"
#include "mx/core/generated/Tenths.h"
#include "mx/core/generated/YesNo.h"
#include "mxtest/api/RoundTrip.h"

#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace mx::api;

namespace systemDataTest
{
// A score with one part for each ID in inPartIds, each with inMeasureCount measures of one whole
// note on one staff.
inline ScoreData makeScore(int inMeasureCount, const std::vector<std::string> &inPartIds = {"P1"})
{
    ScoreData score;
    for (const auto &id : inPartIds)
    {
        PartData part;
        part.uniqueId = id;
        part.name = "Part " + id;
        for (int m = 0; m < inMeasureCount; ++m)
        {
            NoteData note;
            note.pitchData.step = Step::c;
            note.pitchData.octave = 5;
            note.durationData.durationName = DurationName::whole;
            note.durationData.durationTimeTicks = 4 * DEFAULT_TICKS_PER_QUARTER;
            StaffData staff;
            staff.voices[0].notes.push_back(note);
            MeasureData measure;
            measure.staves.push_back(staff);
            part.measures.push_back(measure);
        }
        score.parts.push_back(part);
    }
    return score;
}

inline SystemData system(MeasureIndex inFirstMeasureIndex, bool inKeepTogether = false)
{
    SystemData out;
    out.firstMeasureIndex = inFirstMeasureIndex;
    out.keepTogether = inKeepTogether;
    return out;
}

inline PageData page(MeasureIndex inFirstMeasureIndex, std::optional<std::string> inPageNumber = std::nullopt)
{
    PageData out;
    out.firstMeasureIndex = inFirstMeasureIndex;
    out.pageNumber = std::move(inPageNumber);
    return out;
}

// The <print> of one measure of one part, or nullptr if there is none.
inline const mx::core::Print *findPrint(const MusicXml &inDocument, int inPartIndex, int inMeasureIndex)
{
    const auto &score = inDocument.getCoreDocument().asScorePartwise();
    const auto &measure = score.part()[inPartIndex].measure()[inMeasureIndex];
    for (const auto &mdc : measure.musicData())
    {
        if (mdc.isPrint())
        {
            return &mdc.asPrint();
        }
    }
    return nullptr;
}

// The new-system attribute of one measure of one part: "yes", "no", or "" when it is absent.
inline std::string newSystem(const MusicXml &inDocument, int inPartIndex, int inMeasureIndex)
{
    const auto *print = findPrint(inDocument, inPartIndex, inMeasureIndex);
    if (print == nullptr || !print->newSystem().has_value())
    {
        return "";
    }
    return print->newSystem()->tag() == mx::core::YesNo::Tag::yes ? "yes" : "no";
}

// The number of diagnostics with this code and severity whose message contains inText.
inline int countDiagnostics(const Diagnostics &inDiagnostics, DiagnosticCode inCode, Severity inSeverity,
                            const std::string &inText = "")
{
    int count = 0;
    for (const auto &diagnostic : inDiagnostics.all())
    {
        if (diagnostic.code == inCode && diagnostic.severity == inSeverity &&
            diagnostic.message.find(inText) != std::string::npos)
        {
            ++count;
        }
    }
    return count;
}

// Writes inScore and returns the document, reporting into ioDiagnostics. Empty when it fails.
inline std::optional<MusicXml> write(const ScoreData &inScore, Diagnostics &ioDiagnostics)
{
    auto result = fromScore(inScore, ioDiagnostics);
    if (!result.ok())
    {
        return std::nullopt;
    }
    return std::optional<MusicXml>{std::move(result).value()};
}

// Reads a score from inXml, reporting into ioDiagnostics.
inline ScoreData read(const std::string &inXml, Diagnostics &ioDiagnostics)
{
    std::istringstream stream{inXml};
    auto document = MusicXml::fromStream(stream);
    if (!document.ok())
    {
        return ScoreData{};
    }
    auto score = getScore(document.value(), ioDiagnostics);
    return score.ok() ? score.value() : ScoreData{};
}

// One part of a score for makePartsXml: its ID, and the <print> each of its measures begins with.
// An empty string means the measure does not have a <print>.
struct XmlPart
{
    std::string id;
    std::vector<std::string> prints;
};

// A score with the given parts, each measure holding one whole note.
inline std::string makePartsXml(const std::vector<XmlPart> &inParts)
{
    std::string xml = R"(<?xml version="1.0" encoding="UTF-8"?>
<score-partwise version="4.0"><part-list>)";
    for (const auto &part : inParts)
    {
        xml += "<score-part id=\"" + part.id + "\"><part-name>" + part.id + "</part-name></score-part>";
    }
    xml += "</part-list>";
    for (const auto &part : inParts)
    {
        xml += "<part id=\"" + part.id + "\">";
        int number = 1;
        for (const auto &print : part.prints)
        {
            xml += "<measure number=\"" + std::to_string(number) + "\">" + print;
            if (number == 1)
            {
                xml += "<attributes><divisions>1</divisions></attributes>";
            }
            xml += "<note><pitch><step>C</step><octave>5</octave></pitch><duration>4</duration><voice>1</voice>"
                   "<type>whole</type></note></measure>";
            ++number;
        }
        xml += "</part>";
    }
    xml += "</score-partwise>";
    return xml;
}

// A one-part score, part "P1", whose measures begin with inPrints.
inline std::string makeXml(const std::vector<std::string> &inPrints)
{
    return makePartsXml({XmlPart{"P1", inPrints}});
}
} // namespace systemDataTest

// A system that keeps together writes new-system="no" on each of its measures after the first, in
// every part, up to the next system or to the end of the score.
TEST(keepTogetherWrite, SystemData)
{
    using namespace systemDataTest;
    auto in = makeScore(6, {"P1", "P2"});
    in.systems = {system(0, true), system(3, true)};

    Diagnostics diagnostics;
    const auto written = write(in, diagnostics);
    REQUIRE(written.has_value());
    const auto &document = *written;
    for (int part = 0; part < 2; ++part)
    {
        CHECK_EQUAL("", newSystem(document, part, 0));
        CHECK_EQUAL("no", newSystem(document, part, 1));
        CHECK_EQUAL("no", newSystem(document, part, 2));
        CHECK_EQUAL("yes", newSystem(document, part, 3));
        CHECK_EQUAL("no", newSystem(document, part, 4));
        CHECK_EQUAL("no", newSystem(document, part, 5));
    }
    CHECK(diagnostics.all().empty());

    const auto out = mxtest::roundTrip(in);
    CHECK(in.systems == out.systems);
    CHECK(out.pages.empty());
}

T_END;

// A system of one measure has no other measures to keep together, so it writes nothing for it.
TEST(keepTogetherOneMeasure, SystemData)
{
    using namespace systemDataTest;
    auto in = makeScore(2);
    in.systems = {system(0), system(1, true)};

    Diagnostics diagnostics;
    const auto written = write(in, diagnostics);
    REQUIRE(written.has_value());
    const auto &document = *written;
    CHECK_EQUAL("yes", newSystem(document, 0, 1));

    const auto out = mxtest::roundTrip(in);
    REQUIRE(out.systems.size() == 2);
    CHECK(!out.systems.at(1).keepTogether);
}

T_END;

// A page that does not begin with a listed system is written as given and reported. It begins a
// system that the list does not have, which ends the keep-together run of the system before it.
TEST(unalignedPage, SystemData)
{
    using namespace systemDataTest;
    auto in = makeScore(5);
    in.systems = {system(0, true)};
    in.pages = {page(3, "2")};

    Diagnostics diagnostics;
    const auto written = write(in, diagnostics);
    REQUIRE(written.has_value());
    const auto &document = *written;
    CHECK_EQUAL("no", newSystem(document, 0, 1));
    CHECK_EQUAL("no", newSystem(document, 0, 2));
    const auto *print = findPrint(document, 0, 3);
    REQUIRE(print != nullptr);
    CHECK(!print->newSystem().has_value());
    REQUIRE(print->newPage().has_value());
    CHECK(mx::core::YesNo::Tag::yes == print->newPage()->tag());
    CHECK(findPrint(document, 0, 4) == nullptr);
    CHECK_EQUAL(1, countDiagnostics(diagnostics, DiagnosticCode::specConflict, Severity::warning, "measure index 3"));

    const auto out = mxtest::roundTrip(in);
    CHECK(out.systems == (std::vector<SystemData>{system(0, true), system(3)}));
    CHECK(in.pages == out.pages);
}

T_END;

// The first page can have a number without a page break.
TEST(firstPageNumber, SystemData)
{
    using namespace systemDataTest;
    auto in = makeScore(2, {"P1", "P2"});
    in.pages = {page(0, "1")};

    Diagnostics diagnostics;
    const auto written = write(in, diagnostics);
    REQUIRE(written.has_value());
    const auto &document = *written;
    const auto *print = findPrint(document, 0, 0);
    REQUIRE(print != nullptr);
    CHECK(!print->newPage().has_value());
    CHECK(!print->newSystem().has_value());
    REQUIRE(print->pageNumber().has_value());
    CHECK_EQUAL("1", *print->pageNumber());
    CHECK(findPrint(document, 1, 0) == nullptr);
    CHECK(diagnostics.all().empty());

    const auto out = mxtest::roundTrip(in);
    CHECK(in.pages == out.pages);
    CHECK(out.systems == (std::vector<SystemData>{system(0)}));
}

T_END;

// The writer sorts systems and pages that are out of measure order, and reports it.
TEST(outOfOrderWrite, SystemData)
{
    using namespace systemDataTest;
    auto in = makeScore(4);
    in.systems = {system(2), system(0), system(1)};
    in.pages = {page(2, "2"), page(0, "1")};

    Diagnostics diagnostics;
    write(in, diagnostics);
    CHECK_EQUAL(2, countDiagnostics(diagnostics, DiagnosticCode::valueAdjusted, Severity::warning, "measure order"));

    const auto out = mxtest::roundTrip(in);
    CHECK(out.systems == (std::vector<SystemData>{system(0), system(1), system(2)}));
    CHECK(out.pages == (std::vector<PageData>{page(0, "1"), page(2, "2")}));
}

T_END;

// Two systems, or two pages, that begin at one measure are written as one. A setting that both
// give takes the later value.
TEST(duplicateWrite, SystemData)
{
    using namespace systemDataTest;
    auto in = makeScore(3);
    auto first = system(1);
    first.layout.systemDistance = 10.0;
    first.layout.margins = LeftRight{5.0, 6.0};
    first.staffDistances["P1"][0] = 70.0;
    auto second = system(1, true);
    second.layout.systemDistance = 20.0;
    in.systems = {system(0), first, second};
    in.pages = {page(1, "a"), page(1, "b")};

    Diagnostics diagnostics;
    write(in, diagnostics);
    CHECK_EQUAL(2, countDiagnostics(diagnostics, DiagnosticCode::valueAdjusted, Severity::warning, "written as one"));
    CHECK_EQUAL(1, countDiagnostics(diagnostics, DiagnosticCode::droppedData, Severity::error, "system-distance"));
    CHECK_EQUAL(1, countDiagnostics(diagnostics, DiagnosticCode::droppedData, Severity::error, "page-number"));
    CHECK_EQUAL(1, countDiagnostics(diagnostics, DiagnosticCode::droppedData, Severity::error, "keepTogether"));

    auto expected = system(1, true);
    expected.layout.systemDistance = 20.0;
    expected.layout.margins = LeftRight{5.0, 6.0};
    expected.staffDistances["P1"][0] = 70.0;
    const auto out = mxtest::roundTrip(in);
    CHECK(out.systems == (std::vector<SystemData>{system(0), expected}));
    CHECK(out.pages == (std::vector<PageData>{page(1, "b")}));
}

T_END;

// A system or page that begins outside the score is not written.
TEST(outsideScoreWrite, SystemData)
{
    using namespace systemDataTest;
    auto in = makeScore(3);
    in.systems = {system(-1), system(0), system(1), system(3)};
    in.pages = {page(7, "2")};

    Diagnostics diagnostics;
    write(in, diagnostics);
    CHECK_EQUAL(3, countDiagnostics(diagnostics, DiagnosticCode::droppedData, Severity::error, "not written"));

    const auto out = mxtest::roundTrip(in);
    CHECK(out.systems == (std::vector<SystemData>{system(0), system(1)}));
    CHECK(out.pages.empty());
}

T_END;

// A staff distance for a part ID that no part has, or for a staff the part does not have, is not
// written.
TEST(unknownPartOrStaffWrite, SystemData)
{
    using namespace systemDataTest;
    auto in = makeScore(2);
    auto sys = system(1);
    sys.staffDistances["P1"][0] = 80.0;
    sys.staffDistances["P1"][1] = 90.0;
    sys.staffDistances["P1"][-1] = 95.0;
    sys.staffDistances["nobody"][0] = 100.0;
    in.systems = {system(0), sys};

    Diagnostics diagnostics;
    const auto written = write(in, diagnostics);
    REQUIRE(written.has_value());
    const auto &document = *written;
    CHECK_EQUAL(3, countDiagnostics(diagnostics, DiagnosticCode::droppedData, Severity::error));
    const auto *print = findPrint(document, 0, 1);
    REQUIRE(print != nullptr);
    CHECK_EQUAL(1, static_cast<int>(print->layout().staffLayout().size()));

    const auto out = mxtest::roundTrip(in);
    REQUIRE(out.systems.size() == 2);
    CHECK(out.systems.at(1).staffDistances == (std::map<std::string, std::map<int, double>>{{"P1", {{0, 80.0}}}}));
}

T_END;

// When two parts share an ID, its staff distances are written in the first of them.
TEST(sharedPartIdWrite, SystemData)
{
    using namespace systemDataTest;
    auto in = makeScore(1, {"P1", "P1"});
    auto sys = system(0);
    sys.staffDistances["P1"][0] = 50.0;
    in.systems = {sys};

    Diagnostics diagnostics;
    const auto written = write(in, diagnostics);
    REQUIRE(written.has_value());
    const auto &document = *written;
    CHECK_EQUAL(1, countDiagnostics(diagnostics, DiagnosticCode::duplicateId, Severity::warning, "staff distances"));
    const auto *top = findPrint(document, 0, 0);
    REQUIRE(top != nullptr);
    CHECK_EQUAL(1, static_cast<int>(top->layout().staffLayout().size()));
    CHECK(findPrint(document, 1, 0) == nullptr);
}

T_END;

// A part ID that MusicXML cannot use is repaired for the file, and the staff distances keyed by it
// still go to that part.
TEST(repairedPartIdWrite, SystemData)
{
    using namespace systemDataTest;
    auto in = makeScore(1, {"", "two words"});
    auto sys = system(0);
    sys.staffDistances[""][0] = 50.0;
    sys.staffDistances["two words"][0] = 60.0;
    in.systems = {sys};

    Diagnostics diagnostics;
    const auto written = write(in, diagnostics);
    REQUIRE(written.has_value());
    const auto &document = *written;
    for (int part = 0; part < 2; ++part)
    {
        const auto *print = findPrint(document, part, 0);
        REQUIRE(print != nullptr);
        REQUIRE(print->layout().staffLayout().size() == 1);
        REQUIRE(print->layout().staffLayout().front().staffDistance().has_value());
        CHECK_DOUBLES_EQUAL(part == 0 ? 50.0 : 60.0,
                            print->layout().staffLayout().front().staffDistance()->value().value(), 0.0001);
    }
    CHECK_EQUAL(0, countDiagnostics(diagnostics, DiagnosticCode::droppedData, Severity::error));
}

T_END;

// A file without breaks or layout reads with empty systems and pages.
TEST(noLayoutRead, SystemData)
{
    using namespace systemDataTest;
    Diagnostics diagnostics;
    const auto score = read(makeXml({"", "", ""}), diagnostics);
    REQUIRE(score.parts.size() == 1);
    CHECK(score.systems.empty());
    CHECK(score.pages.empty());
}

T_END;

// Each measure after the first of a system has new-system="no", so the system keeps together.
TEST(keepTogetherRead, SystemData)
{
    using namespace systemDataTest;
    Diagnostics diagnostics;
    const auto score = read(makeXml({"", R"(<print new-system="no"/>)", R"(<print new-system="no"/>)"}), diagnostics);
    CHECK(score.systems == (std::vector<SystemData>{system(0, true)}));
    CHECK(diagnostics.all().empty());
}

T_END;

// When only some measures of a system have new-system="no", the system does not keep together.
TEST(partialKeepTogetherRead, SystemData)
{
    using namespace systemDataTest;
    Diagnostics diagnostics;
    const auto score = read(makeXml({"", "", R"(<print new-system="no"/>)"}), diagnostics);
    CHECK(score.systems.empty());
    CHECK_EQUAL(1, countDiagnostics(diagnostics, DiagnosticCode::droppedData, Severity::error, "only some"));
}

T_END;

// new-page="no" does not have a place in ScoreData, so it is not read.
TEST(newPageNoRead, SystemData)
{
    using namespace systemDataTest;
    Diagnostics diagnostics;
    const auto score = read(makeXml({"", R"(<print new-page="no"/>)", ""}), diagnostics);
    CHECK(score.pages.empty());
    CHECK_EQUAL(1, countDiagnostics(diagnostics, DiagnosticCode::droppedData, Severity::error, "new-page"));
}

T_END;

// Layout in a measure that does not begin a system or page is not read.
TEST(layoutNotAtStartRead, SystemData)
{
    using namespace systemDataTest;
    Diagnostics diagnostics;
    const auto score = read(makeXml({"",
                                     "<print><system-layout><system-distance>90</system-distance></system-layout>"
                                     "<staff-layout><staff-distance>70</staff-distance></staff-layout></print>",
                                     R"(<print page-number="4"/>)"}),
                            diagnostics);
    CHECK(score.systems.empty());
    CHECK(score.pages.empty());
    CHECK_EQUAL(3, countDiagnostics(diagnostics, DiagnosticCode::droppedData, Severity::error, "not read"));
}

T_END;

// A page break begins a system and a page, and the layout in its <print> belongs to both.
TEST(pageBreakRead, SystemData)
{
    using namespace systemDataTest;
    Diagnostics diagnostics;
    const auto score =
        read(makeXml({"",
                      R"(<print new-page="yes" page-number="2"><system-layout><top-system-distance>80)"
                      R"(</top-system-distance></system-layout><staff-layout number="1"><staff-distance>65)"
                      R"(</staff-distance></staff-layout></print>)",
                      ""}),
             diagnostics);
    auto expected = system(1);
    expected.layout.topSystemDistance = 80.0;
    expected.staffDistances["P1"][0] = 65.0;
    CHECK(score.systems == (std::vector<SystemData>{system(0), expected}));
    CHECK(score.pages == (std::vector<PageData>{page(1, "2")}));
    CHECK(diagnostics.all().empty());
}

T_END;

// A staff index is checked against the most staves that any measure of the part has, which is the
// staff count the part is written with.
TEST(staffCountOfPartWrite, SystemData)
{
    using namespace systemDataTest;
    auto in = makeScore(2);
    in.parts.front().measures.at(1).staves.push_back(in.parts.front().measures.at(1).staves.front());
    auto sys = system(0);
    sys.staffDistances["P1"][1] = 75.0;
    in.systems = {sys};

    Diagnostics diagnostics;
    const auto written = write(in, diagnostics);
    REQUIRE(written.has_value());
    CHECK_EQUAL(0, countDiagnostics(diagnostics, DiagnosticCode::droppedData, Severity::error));
    const auto *print = findPrint(*written, 0, 0);
    REQUIRE(print != nullptr);
    REQUIRE(print->layout().staffLayout().size() == 1);
    REQUIRE(print->layout().staffLayout().front().number().has_value());
    CHECK_EQUAL(2, print->layout().staffLayout().front().number()->value());
}

T_END;

// new-system="no" on the first measure of a system does not mean anything there, so it is not read.
TEST(keepTogetherOnFirstMeasureRead, SystemData)
{
    using namespace systemDataTest;
    Diagnostics diagnostics;
    const auto score = read(makeXml({R"(<print new-system="no"/>)", "", ""}), diagnostics);
    CHECK(score.systems.empty());
    CHECK_EQUAL(1, countDiagnostics(diagnostics, DiagnosticCode::droppedData, Severity::error, "first measure"));
}

T_END;

// A program may leave the system layout and page number out of a hidden top part and write them in
// the first part that is shown. They are read from the first part that has them.
TEST(scoreLayoutFromLowerPartRead, SystemData)
{
    using namespace systemDataTest;
    Diagnostics diagnostics;
    const auto score = read(makePartsXml({XmlPart{"P1", {"", R"(<print new-system="yes"/>)"}},
                                          XmlPart{"P2",
                                                  {R"(<print page-number="2"><system-layout><top-system-distance>230)"
                                                   R"(</top-system-distance></system-layout></print>)",
                                                   R"(<print new-system="yes"/>)"}}}),
                            diagnostics);
    auto first = system(0);
    first.layout.topSystemDistance = 230.0;
    CHECK(score.systems == (std::vector<SystemData>{first, system(1)}));
    CHECK(score.pages == (std::vector<PageData>{page(0, "2")}));
    CHECK(diagnostics.all().empty());
}

T_END;

// When two parts give different system layouts for one measure, the first is read and the other
// is reported.
TEST(scoreLayoutDisagreesRead, SystemData)
{
    using namespace systemDataTest;
    Diagnostics diagnostics;
    const auto score = read(makePartsXml({XmlPart{"P1",
                                                  {R"(<print><system-layout><system-distance>90)"
                                                   R"(</system-distance></system-layout></print>)"}},
                                          XmlPart{"P2",
                                                  {R"(<print><system-layout><system-distance>95)"
                                                   R"(</system-distance></system-layout></print>)"}}}),
                            diagnostics);
    REQUIRE(score.systems.size() == 1);
    REQUIRE(score.systems.front().layout.systemDistance.has_value());
    CHECK_DOUBLES_EQUAL(90.0, *score.systems.front().layout.systemDistance, 0.0001);
    CHECK_EQUAL(1, countDiagnostics(diagnostics, DiagnosticCode::droppedData, Severity::error, "system-layout"));
}

T_END;

// The breaks come from the top part. A lower part with other breaks is reported.
TEST(lowerPartBreaksDifferRead, SystemData)
{
    using namespace systemDataTest;
    Diagnostics diagnostics;
    const auto score = read(makePartsXml({XmlPart{"P1", {"", "", R"(<print new-page="yes"/>)"}},
                                          XmlPart{"P2", {"", R"(<print new-system="yes"/>)", ""}}}),
                            diagnostics);
    CHECK(score.systems == (std::vector<SystemData>{system(0), system(2)}));
    CHECK(score.pages == (std::vector<PageData>{page(2)}));
    CHECK_EQUAL(1, countDiagnostics(diagnostics, DiagnosticCode::droppedData, Severity::error, "part 2 has a"));
    CHECK_EQUAL(
        2, countDiagnostics(diagnostics, DiagnosticCode::valueAdjusted, Severity::warning, "part 2 does not have"));
}

T_END;

// Two <score-part> elements that share an ID are both read, from the first <part> with that ID. Their
// staff distances go under one key, and the second value is reported.
TEST(sharedPartIdRead, SystemData)
{
    using namespace systemDataTest;
    Diagnostics diagnostics;
    const auto score = read(makePartsXml({XmlPart{"P1",
                                                  {R"(<print><staff-layout><staff-distance>70)"
                                                   R"(</staff-distance></staff-layout></print>)"}},
                                          XmlPart{"P1",
                                                  {R"(<print><staff-layout><staff-distance>80)"
                                                   R"(</staff-distance></staff-layout></print>)"}}}),
                            diagnostics);
    REQUIRE(score.parts.size() == 2);
    REQUIRE(score.systems.size() == 1);
    CHECK(score.systems.front().staffDistances == (std::map<std::string, std::map<int, double>>{{"P1", {{0, 70.0}}}}));
    CHECK_EQUAL(1, countDiagnostics(diagnostics, DiagnosticCode::droppedData, Severity::error,
                                    "more than one part has the ID"));
}

T_END;

#endif
