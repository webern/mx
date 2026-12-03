// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Runs the direction placement alignment on one measure of a real corpus file after an api round
// trip. The source writes a direction after a later voice of its staff, and mx writes it after an
// earlier one with a <forward>.

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/MusicXml.h"
#include "mxpugi/mxpugi.hpp"
#include "mxtest/corert/Compare.h"
#include "mxtest/corert/DirectionPlacement.h"
#include "mxtest/file/Path.h"

#include <sstream>
#include <string>
#include <utility>

namespace directionPlacementCorpusTest
{
// The measure with the given number in the first part, without its <print>. The <print> elements
// of this file differ after the round trip for reasons that have nothing to do with directions,
// and the api round-trip compares them as part of the whole file anyway.
inline mxpugi::xml_node measureWithoutPrint(mxpugi::xml_document &inDoc, const char *inNumber)
{
    mxpugi::xml_node measure =
        inDoc.document_element().child("part").find_child_by_attribute("measure", "number", inNumber);
    while (measure.child("print"))
    {
        measure.remove_child(measure.child("print"));
    }
    return measure;
}
} // namespace directionPlacementCorpusTest

// Measure 67, lower staff: the source writes the "legato" words after voice 6, with an offset back
// to beat 2. mx writes them after the chord that ends voice 5's first beat, with a <forward> to
// reach the same spot. If the writer ever picks the source's layout here (see #576), the first
// check below starts to fail and this test needs another measure.
TEST(blackNoteStudyMeasure67, DirectionPlacementCorpus)
{
    using namespace directionPlacementCorpusTest;
    const std::string path = mxtest::getResourcesDirectoryPath() + "foundsuite/Black Note Study Op 10 no 5.xml";

    auto docResult = mx::api::MusicXml::fromFile(path);
    REQUIRE(docResult.ok());
    const auto scoreResult = mx::api::getScore(std::move(docResult).value());
    REQUIRE(scoreResult.ok());
    auto writtenResult = mx::api::fromScore(scoreResult.value());
    REQUIRE(writtenResult.ok());
    std::ostringstream written;
    REQUIRE(std::move(writtenResult).value().writeToStream(written).ok());

    mxpugi::xml_document expected;
    mxpugi::xml_document actual;
    REQUIRE(expected.load_file(path.c_str(), mxpugi::parse_default | mxpugi::parse_doctype));
    REQUIRE(actual.load_string(written.str().c_str(), mxpugi::parse_default | mxpugi::parse_doctype));
    mxtest::corert::normalizeForComparison(expected);
    mxtest::corert::normalizeForComparison(actual);

    const mxpugi::xml_node expectedMeasure = measureWithoutPrint(expected, "67");
    const mxpugi::xml_node actualMeasure = measureWithoutPrint(actual, "67");
    REQUIRE(expectedMeasure);
    REQUIRE(actualMeasure);

    CHECK(mxtest::corert::compareElements(expectedMeasure, actualMeasure).isFailure);
    mxtest::corert::alignDirectionPlacement(expectedMeasure, actualMeasure);
    CHECK_EQUAL(std::string{}, mxtest::corert::compareElements(expectedMeasure, actualMeasure).detail);
}

T_END

#endif
