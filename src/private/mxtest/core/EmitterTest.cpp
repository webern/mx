// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The Emitter on its own, given events by hand: the attributes of the root,
// the ids and their diagnostics, and mx's stamp in headers that the generated
// serializers never write. AttributionTest and IdIntegrityTest cover the stamp
// and the ids of whole documents.

#include "cpul/cpulTestHarness.h"

#include "mx/core/Attribution.h"
#include "mx/core/Diagnostic.h"
#include "mx/core/Emitter.h"
#include "mx/core/SerializeOptions.h"
#include "mx/core/Xml.h"

#include <cstddef>
#include <functional>
#include <ios>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace mx::core;

struct EmitterTestResult
{
    std::string xml;
    std::vector<Diagnostic> diagnostics;
};

// Runs `events` on an Emitter and returns the raw text and the diagnostics.
inline EmitterTestResult emitterTestRun(SerializeOptions options, const std::function<void(Emitter &)> &events)
{
    EmitterTestResult result;
    std::ostringstream stream;
    options.write.flags = mx::xml::SaveFlags::raw;
    const DiagnosticHandler handler = [&result](const Diagnostic &diagnostic) {
        result.diagnostics.push_back(diagnostic);
    };
    Emitter out{stream, options, handler};
    events(out);
    CHECK(out.finish());
    result.xml = stream.str();
    return result;
}

inline void emitterTestElement(Emitter &out, const char *tag, const char *attribute, std::string_view value)
{
    out.start(tag);
    out.attribute(attribute, value);
    out.end();
}

// The start tag of a root element that has two extra attributes.
// `modelVersion` is the version that the root's serializer writes, or null
// when the document does not have one.
inline std::string emitterTestRoot(const char *modelVersion, std::optional<std::string> rootVersion)
{
    SerializeOptions options;
    options.rootVersion = std::move(rootVersion);
    return emitterTestRun(options,
                          [modelVersion](Emitter &out) {
                              out.addRootAttribute("xmlns:xsi", "a");
                              out.addRootAttribute("xmlns:xlink", "b");
                              out.start("score-partwise");
                              if (modelVersion)
                              {
                                  out.attribute("version", modelVersion);
                              }
                              out.start("part-list");
                              out.end();
                              out.end();
                          })
        .xml;
}

TEST(RootVersionAndExtraAttributes, Emitter)
{
    CHECK_EQUAL(std::string{"<score-partwise version=\"3.0\" xmlns:xsi=\"a\" xmlns:xlink=\"b\"><part-list/>"
                            "</score-partwise>"},
                emitterTestRoot("3.0", std::nullopt));
    CHECK_EQUAL(std::string{"<score-partwise xmlns:xsi=\"a\" xmlns:xlink=\"b\"><part-list/></score-partwise>"},
                emitterTestRoot(nullptr, std::nullopt));
    CHECK_EQUAL(std::string{"<score-partwise version=\"4.0\" xmlns:xsi=\"a\" xmlns:xlink=\"b\"><part-list/>"
                            "</score-partwise>"},
                emitterTestRoot("3.0", "4.0"));
    CHECK_EQUAL(std::string{"<score-partwise xmlns:xsi=\"a\" xmlns:xlink=\"b\" version=\"4.0\"><part-list/>"
                            "</score-partwise>"},
                emitterTestRoot(nullptr, "4.0"));
}

TEST(RootAttributesOnARootWithoutChildren, Emitter)
{
    SerializeOptions options;
    options.rootVersion = "4.0";
    CHECK_EQUAL(std::string{"<score-partwise version=\"4.0\"/>"}, emitterTestRun(options, [](Emitter &out) {
                                                                      out.start("score-partwise");
                                                                      out.end();
                                                                  }).xml);
}

TEST(OnlyTheRootGetsTheRootVersion, Emitter)
{
    SerializeOptions options;
    options.rootVersion = "4.0";
    const std::string expected = "<root version=\"4.0\"><child version=\"1\"/></root>";
    CHECK_EQUAL(expected, emitterTestRun(options, [](Emitter &out) {
                              out.start("root");
                              emitterTestElement(out, "child", "version", "1");
                              out.end();
                          }).xml);
}

TEST(RemovesCharactersThatXmlForbids, Emitter)
{
    const auto result = emitterTestRun({}, [](Emitter &out) {
        out.addRootAttribute("xmlns:a", "b\x01"
                                        "c");
        out.start("root");
        setAttribute(out, "k", "\x02v\t");
        writeTextElement(out, "some", "x\x03y");
        // The text is there, but none of it can be written.
        writeTextElement(out, "none", "\x04");
        writeTextElement(out, "empty", "");
        out.end();
    });
    CHECK_EQUAL(std::string{"<root k=\"v&#09;\" xmlns:a=\"bc\"><some>xy</some><none/><empty/></root>"}, result.xml);
}

TEST(PathCountsSiblingsWithTheSameName, Emitter)
{
    const auto result = emitterTestRun({}, [](Emitter &out) {
        // Not a literal, so its address is different from that of the other
        // "part". Compilers can do this to two equal literals too.
        static const std::string part = "part";
        out.start("score-partwise");
        emitterTestElement(out, "part-list", "x", "");
        out.start("part");
        emitterTestElement(out, "measure", "id", "M");
        out.end();
        out.start(part.c_str());
        // The first part's measure does not count here.
        emitterTestElement(out, "measure", "number", "1");
        emitterTestElement(out, "print", "x", "");
        emitterTestElement(out, "measure", "number", "2");
        emitterTestElement(out, "measure", "id", "M");
        out.end();
        out.end();
    });
    REQUIRE(result.diagnostics.size() == 1);
    CHECK_EQUAL(std::string{"/score-partwise/part[2]/measure[3]"}, result.diagnostics.at(0).path);
}

// Writes one <note> for each id. Returns the ids as they were written,
// separated by spaces, and the messages of the diagnostics.
inline std::string emitterTestIds(const std::vector<std::string> &ids, std::vector<std::string> &messages)
{
    const auto result = emitterTestRun({}, [&ids](Emitter &out) {
        out.start("measure");
        for (const std::string &id : ids)
        {
            emitterTestElement(out, "note", "id", id);
        }
        out.end();
    });
    for (const Diagnostic &diagnostic : result.diagnostics)
    {
        CHECK(DiagnosticCode::duplicateId == diagnostic.code);
        messages.push_back(diagnostic.path + " " + diagnostic.message);
    }

    const std::string before = "<note id=\"";
    std::string written;
    for (std::size_t at = result.xml.find(before); at != std::string::npos; at = result.xml.find(before, at))
    {
        at += before.size();
        written += (written.empty() ? "" : " ") + result.xml.substr(at, result.xml.find('"', at) - at);
    }
    return written;
}

TEST(RenamesADuplicateId, Emitter)
{
    std::vector<std::string> messages;
    CHECK_EQUAL(std::string{"P1 P1-2"}, emitterTestIds({"P1", "P1"}, messages));
    REQUIRE(messages.size() == 1);
    CHECK_EQUAL(std::string{"/measure/note[2] duplicate ID \"P1\"; renamed to \"P1-2\""}, messages.at(0));
}

TEST(RenameSkipsAnIdThatIsTaken, Emitter)
{
    std::vector<std::string> messages;
    CHECK_EQUAL(std::string{"P1-2 P1 P1-3"}, emitterTestIds({"P1-2", "P1", "P1"}, messages));
    REQUIRE(messages.size() == 1);
    CHECK_EQUAL(std::string{"/measure/note[3] duplicate ID \"P1\"; renamed to \"P1-3\""}, messages.at(0));
}

TEST(RenameWithoutDocumentEventsCanTakeALaterId, Emitter)
{
    // emitterTestIds does not give the Emitter any DocumentEvents, so it cannot
    // know about the third note when it writes the second. The third is the one
    // that has to give way.
    std::vector<std::string> messages;
    CHECK_EQUAL(std::string{"P1 P1-2 P1-2-2"}, emitterTestIds({"P1", "P1", "P1-2"}, messages));
    REQUIRE(messages.size() == 2);
    CHECK_EQUAL(std::string{"/measure/note[2] duplicate ID \"P1\"; renamed to \"P1-2\""}, messages.at(0));
    CHECK_EQUAL(std::string{"/measure/note[3] duplicate ID \"P1-2\"; renamed to \"P1-2-2\""}, messages.at(1));
}

TEST(RenameWithDocumentEventsAvoidsLaterIds, Emitter)
{
    int calls = 0;
    const DocumentEvents events = [&calls](Emitter &out) {
        ++calls;
        out.declaration("1.0", "UTF-8", "no");
        out.addRootAttribute("xmlns:a", "b");
        out.doctype("measure");
        out.start("measure");
        for (const char *id : {"N", "N", "N-2", "N"})
        {
            out.start("note");
            out.attribute("id", id);
            // Neither of these is the id of an element.
            emitterTestElement(out, "staff", "id", "N-3");
            writeTextElement(out, "voice", "N-4");
            out.end();
        }
        out.end();
    };
    std::ostringstream stream;
    SerializeOptions options;
    options.write.flags = mx::xml::SaveFlags::raw;
    Emitter out{stream, options, DiagnosticHandler{}, events};
    events(out);
    CHECK(out.finish());

    const auto note = [](const std::string &id) {
        return "<note id=\"" + id + "\"><staff id=\"N-3\"/><voice>N-4</voice></note>";
    };
    CHECK_EQUAL("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"no\"?><!DOCTYPE measure>"
                "<measure xmlns:a=\"b\">" +
                    note("N") + note("N-3") + note("N-2") + note("N-4") + "</measure>",
                stream.str());
    // Once to write, and once to collect the ids, although there are two
    // duplicates.
    CHECK_EQUAL(2, calls);
}

TEST(DocumentEventsAreNotNeededWithoutADuplicate, Emitter)
{
    int calls = 0;
    const DocumentEvents events = [&calls](Emitter &out) {
        ++calls;
        out.start("measure");
        emitterTestElement(out, "note", "id", "N");
        emitterTestElement(out, "note", "id", "N-2");
        out.end();
    };
    std::ostringstream stream;
    Emitter out{stream, SerializeOptions{}, DiagnosticHandler{}, events};
    events(out);
    CHECK(out.finish());
    CHECK_EQUAL(1, calls);
}

TEST(OtherAttributesOfAnElementWithAnIdAreNotIds, Emitter)
{
    const auto result = emitterTestRun({}, [](Emitter &out) {
        out.start("measure");
        for (const char *id : {"N", "M"})
        {
            out.start("note");
            out.attribute("release", "N");
            out.attribute("id", id);
            out.end();
        }
        // The id of a <part> is a reference to a <score-part>.
        emitterTestElement(out, "part", "x", "N");
        out.end();
    });
    CHECK_EQUAL(std::string{"<measure><note release=\"N\" id=\"N\"/><note release=\"N\" id=\"M\"/><part x=\"N\"/>"
                            "</measure>"},
                result.xml);
    CHECK_EQUAL(std::size_t{0}, result.diagnostics.size());
}

TEST(RenamesWithoutAHandler, Emitter)
{
    const SerializeOptions options;
    const DiagnosticHandler noHandler;
    std::ostringstream stream;
    Emitter out{stream, options, noHandler};
    out.start("measure");
    emitterTestElement(out, "note", "id", "N");
    emitterTestElement(out, "note", "id", "N");
    emitterTestElement(out, "part", "id", "does-not-exist");
    out.end();
    CHECK(out.finish());
    CHECK_EQUAL(std::string{"<measure>\n  <note id=\"N\" />\n  <note id=\"N-2\" />\n"
                            "  <part id=\"does-not-exist\" />\n</measure>\n"},
                stream.str());
}

TEST(ReferenceCanComeBeforeItsId, Emitter)
{
    const auto result = emitterTestRun({}, [](Emitter &out) {
        out.start("score-part");
        out.attribute("id", "P1");
        emitterTestElement(out, "instrument-link", "id", "I1");
        emitterTestElement(out, "score-instrument", "id", "I1");
        out.end();
    });
    CHECK_EQUAL(std::size_t{0}, result.diagnostics.size());
}

TEST(ReportsReferencesThatDoNotResolve, Emitter)
{
    const auto result = emitterTestRun({}, [](Emitter &out) {
        out.start("score-partwise");
        emitterTestElement(out, "score-instrument", "id", "I1");
        emitterTestElement(out, "part", "id", "P9");
        emitterTestElement(out, "part", "id", "I1");
        // Reported first, although it comes last.
        emitterTestElement(out, "score-instrument", "id", "I1");
        out.end();
    });
    REQUIRE(result.diagnostics.size() == 3);
    CHECK(DiagnosticCode::duplicateId == result.diagnostics.at(0).code);

    CHECK(DiagnosticCode::danglingIdReference == result.diagnostics.at(1).code);
    CHECK_EQUAL(std::string{"/score-partwise/part[1]"}, result.diagnostics.at(1).path);
    CHECK_EQUAL(std::string{"ID reference \"P9\" in attribute \"id\" does not match an ID in the document"},
                result.diagnostics.at(1).message);

    CHECK(DiagnosticCode::danglingIdReference == result.diagnostics.at(2).code);
    CHECK_EQUAL(std::string{"/score-partwise/part[2]"}, result.diagnostics.at(2).path);
    CHECK_EQUAL(std::string{"ID reference \"I1\" in attribute \"id\" names a <score-instrument>, not a <score-part>"},
                result.diagnostics.at(2).message);
}

TEST(StampsARootWithoutChildren, Emitter)
{
    SerializeOptions options;
    options.stampAttribution = true;
    options.rootVersion = "4.0";
    // The root's attributes have to come before the elements of the stamp.
    const std::string expected = "<score-partwise xmlns:a=\"b\" version=\"4.0\"><identification><encoding><software>" +
                                 mxSoftwareAttribution() + "</software></encoding></identification></score-partwise>";
    CHECK_EQUAL(expected, emitterTestRun(options, [](Emitter &out) {
                              out.addRootAttribute("xmlns:a", "b");
                              out.start("score-partwise");
                              out.end();
                          }).xml);
}

TEST(StampsOnlyTheHeader, Emitter)
{
    // <score-part> can have an <identification> too. A stamp in there is left
    // alone, and so is one that is not in an <encoding>.
    SerializeOptions options;
    options.stampAttribution = true;
    const std::string oldStamp = std::string{kMxSoftwareMarker} + " version=old";
    const std::string expected = "<score-partwise><identification><encoding><software>" + mxSoftwareAttribution() +
                                 "</software></encoding><miscellaneous><software>" + oldStamp +
                                 "</software></miscellaneous></identification><part-list><score-part><identification>"
                                 "<encoding><software>" +
                                 oldStamp +
                                 "</software></encoding></identification></score-part></part-list></score-partwise>";
    CHECK_EQUAL(expected, emitterTestRun(options, [&oldStamp](Emitter &out) {
                              out.start("score-partwise");
                              out.start("identification");
                              out.start("miscellaneous");
                              writeTextElement(out, "software", oldStamp);
                              out.end();
                              out.end();
                              out.start("part-list");
                              out.start("score-part");
                              out.start("identification");
                              out.start("encoding");
                              writeTextElement(out, "software", oldStamp);
                              out.end();
                              out.end();
                              out.end();
                              out.end();
                              out.end();
                          }).xml);
}

TEST(FinishReportsAFailedStream, Emitter)
{
    const SerializeOptions options;
    const DiagnosticHandler noHandler;
    std::ostringstream stream;
    stream.setstate(std::ios::failbit);
    Emitter out{stream, options, noHandler};
    out.start("pitch");
    out.end();
    CHECK(!out.finish());
}
