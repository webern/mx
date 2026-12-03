// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Runs the direction placement alignment on single measures of real corpus files after an api round
// trip. In each, the source writes a direction after a later voice of its staff, and mx writes it
// after the first voice. Both voices end where the direction is, so neither layout needs a
// <forward>. The writer keeps a direction after the first voice when that voice already reaches
// it, so these measures are expected to keep differing in layout only.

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
// The measure with the given number in the part with the given id, without its <print>. A <print>
// can differ after the round trip for reasons that have nothing to do with directions, and the api
// round-trip compares it as part of the whole file anyway.
inline mxpugi::xml_node measureWithoutPrint(mxpugi::xml_document &inDoc, const char *inPartId, const char *inNumber)
{
    mxpugi::xml_node measure = inDoc.document_element()
                                   .find_child_by_attribute("part", "id", inPartId)
                                   .find_child_by_attribute("measure", "number", inNumber);
    while (measure.child("print"))
    {
        measure.remove_child(measure.child("print"));
    }
    return measure;
}

// Round-trips the file through mx::api and checks one measure: the written measure differs from
// the source before the direction placement alignment and matches it after.
inline void checkMeasure(const std::string &inRelativePath, const char *inPartId, const char *inNumber)
{
    const std::string path = mxtest::getResourcesDirectoryPath() + inRelativePath;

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

    const mxpugi::xml_node expectedMeasure = measureWithoutPrint(expected, inPartId, inNumber);
    const mxpugi::xml_node actualMeasure = measureWithoutPrint(actual, inPartId, inNumber);
    REQUIRE(expectedMeasure);
    REQUIRE(actualMeasure);

    std::ostringstream expectedText;
    std::ostringstream actualText;
    expectedMeasure.print(expectedText, "", mxpugi::format_raw);
    actualMeasure.print(actualText, "", mxpugi::format_raw);
    INFO("source measure: " << expectedText.str());
    INFO("written measure: " << actualText.str());
    CHECK(mxtest::corert::compareElements(expectedMeasure, actualMeasure).isFailure);
    mxtest::corert::alignDirectionPlacement(expectedMeasure, actualMeasure);
    CHECK_EQUAL(std::string{}, mxtest::corert::compareElements(expectedMeasure, actualMeasure).detail);
}
} // namespace directionPlacementCorpusTest

// Part 15, measure 38: both voices end at the end of the measure. The source writes a wedge stop
// after voice 2, and mx writes it after voice 1.
TEST(actorPreludePart15Measure38, DirectionPlacementCorpus)
{
    directionPlacementCorpusTest::checkMeasure("recsuite/ActorPreludeSample.xml", "P15", "38");
}

T_END

// Part 16, measure 38: the same layout in the next part.
TEST(actorPreludePart16Measure38, DirectionPlacementCorpus)
{
    directionPlacementCorpusTest::checkMeasure("recsuite/ActorPreludeSample.xml", "P16", "38");
}

T_END

// Part 5, the measure numbered INDEX129_MOVEMENT5_MEASURE22: both voices end at the end of the
// measure. The source writes a wedge stop after voice 2, and mx writes it after voice 1.
TEST(freezingPart5Measure22, DirectionPlacementCorpus)
{
    directionPlacementCorpusTest::checkMeasure("mjbsuite/freezing.xml", "P5", "INDEX129_MOVEMENT5_MEASURE22");
}

T_END

#endif
