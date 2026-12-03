// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Runs the direction placement alignment on single measures of real corpus files after an api round
// trip. In each, the source writes a direction among the notes of a later voice of its staff, and mx
// writes it somewhere else that reaches the same time.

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

// Part 2, measure 5, upper staff: the source writes a wedge stop after the sixth eighth of voice 2,
// in the middle of voice 1's fourth quarter.
TEST(mahlerMeasure5, DirectionPlacementCorpus)
{
    directionPlacementCorpusTest::checkMeasure("recsuite/MahlFaGe4Sample.xml", "P2", "5");
}

T_END

// Part 14, measure 27: the source writes a crescendo wedge among the hidden notes of voice 2,
// inside voice 1's whole note.
TEST(actorPreludeMeasure27, DirectionPlacementCorpus)
{
    directionPlacementCorpusTest::checkMeasure("recsuite/ActorPreludeSample.xml", "P14", "27");
}

T_END

// Part 14, measure 28: the same with a diminuendo wedge, inside voice 1's dotted half note.
TEST(actorPreludeMeasure28, DirectionPlacementCorpus)
{
    directionPlacementCorpusTest::checkMeasure("recsuite/ActorPreludeSample.xml", "P14", "28");
}

T_END

#endif
