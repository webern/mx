// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// With SerializeOptions::stampAttribution, serialize puts mx's own <software>
// into <encoding>: it creates <identification> and <encoding> when they are
// missing, preserves the user's own software, and never accumulates stamps
// across round trips.

#include "cpul/cpulTestHarness.h"

#include "mx/core/Attribution.h"
#include "mx/core/Emitter.h"
#include "mx/core/ParseContext.h"
#include "mx/core/Version.h"
#include "mx/core/generated/Document.h"
#include "mx/core/generated/Encoding.h"
#include "mx/core/generated/EncodingChoice.h"
#include "mx/core/generated/Identification.h"
#include "mx/core/generated/ScoreHeaderGroup.h"
#include "mx/core/generated/ScorePartwise.h"

#include "mx/xml/Xml.h"
#include "mxpugi/mxpugi.hpp"

#include <sstream>
#include <string>
#include <string_view>
#include <utility>

using namespace mx::core;

// The document as text, with mx's stamp.
inline std::string attributionTestText(const Document &document)
{
    SerializeOptions options;
    options.stampAttribution = true;
    std::ostringstream out;
    CHECK(serialize(document, out, options));
    return out.str();
}

// The same as a tree, for the tests that look for single elements.
inline mxpugi::xml_document attributionTestWrite(const Document &document)
{
    mxpugi::xml_document out;
    CHECK(out.load_string(attributionTestText(document).c_str()));
    return out;
}

// Count <software> descendants whose text equals the given value.
inline int attributionCountSoftware(const mxpugi::xml_node &node, std::string_view text)
{
    int count = 0;
    for (const mxpugi::xml_node child : node.children())
    {
        if (std::string_view{child.name()} == "software" && std::string_view{child.text().get()} == text)
        {
            ++count;
        }
        count += attributionCountSoftware(child, text);
    }
    return count;
}

// Count mx stamps regardless of which version they carry (prefix match).
inline int attributionCountMxStamps(const mxpugi::xml_node &node)
{
    int count = 0;
    for (const mxpugi::xml_node child : node.children())
    {
        if (std::string_view{child.name()} == "software" &&
            std::string_view{child.text().get()}.starts_with(kMxSoftwareMarker))
        {
            ++count;
        }
        count += attributionCountMxStamps(child);
    }
    return count;
}

TEST(StampsIntoEmptyDocument, Attribution)
{
    Document doc; // default ScorePartwise, no <identification>
    const mxpugi::xml_document out = attributionTestWrite(doc);

    const std::string expected = mxSoftwareAttribution();
    CHECK(expected == std::string{"https://github.com/webern/mx version="} + gitSha);

    // Stamped at the schema-correct path, exactly once.
    const mxpugi::xml_node encoding = out.document_element().child("identification").child("encoding");
    CHECK(std::string_view{encoding.child("software").text().get()} == expected);
    CHECK(attributionCountSoftware(out.document_element(), expected) == 1);
}

TEST(PreservesUserSoftware, Attribution)
{
    Document doc;
    ScorePartwise score = doc.asScorePartwise();
    ScoreHeaderGroup header = score.scoreHeader();
    Identification identification;
    Encoding encoding;
    encoding.addChoice(EncodingChoice::software("Finale"));
    identification.setEncoding(encoding);
    header.setIdentification(identification);
    score.setScoreHeader(header);
    doc.setRoot(Document::Root{score});

    const mxpugi::xml_document out = attributionTestWrite(doc);

    CHECK(attributionCountSoftware(out.document_element(), "Finale") == 1);
    CHECK(attributionCountSoftware(out.document_element(), mxSoftwareAttribution()) == 1);
}

TEST(DoesNotAccumulateAcrossRoundTrips, Attribution)
{
    Document doc;

    // Parsing mx's own output, then re-writing, must still yield one stamp.
    mx::xml::Document first;
    CHECK(first.loadString(attributionTestText(doc)));
    const auto reparsed = parse(first, ParseContext{});
    CHECK(reparsed.ok());
    if (reparsed.ok())
    {
        const mxpugi::xml_document second = attributionTestWrite(reparsed.value());
        CHECK(attributionCountSoftware(second.document_element(), mxSoftwareAttribution()) == 1);
    }
}

TEST(ReplacesAStampFromADifferentVersion, Attribution)
{
    // A file written by some other mx version carries a different-sha stamp.
    Document doc;
    ScorePartwise score = doc.asScorePartwise();
    ScoreHeaderGroup header = score.scoreHeader();
    Identification identification;
    Encoding encoding;
    const std::string staleStamp = "https://github.com/webern/mx version=0000staleomx0";
    encoding.addChoice(EncodingChoice::software(staleStamp));
    identification.setEncoding(encoding);
    header.setIdentification(identification);
    score.setScoreHeader(header);
    doc.setRoot(Document::Root{score});

    const mxpugi::xml_document out = attributionTestWrite(doc);

    // The stale stamp is gone, replaced by exactly one current-version stamp.
    CHECK(attributionCountSoftware(out.document_element(), staleStamp) == 0);
    CHECK(attributionCountSoftware(out.document_element(), mxSoftwareAttribution()) == 1);
    CHECK(attributionCountMxStamps(out.document_element()) == 1);
}

Document parseAttributionTestScore(const char *xml)
{
    mx::xml::Document in;
    REQUIRE(in.loadString(xml));
    auto parsed = parse(in, ParseContext{});
    REQUIRE(parsed.ok());
    return std::move(parsed).value();
}

std::string attributionChildNames(const mxpugi::xml_node &node)
{
    std::string names;
    for (const mxpugi::xml_node child : node.children())
    {
        if (child.type() == mxpugi::node_element)
        {
            names += std::string{names.empty() ? "" : " "} + child.name();
        }
    }
    return names;
}

TEST(PlacesANewIdentificationBetweenTheTitleAndTheDefaults, Attribution)
{
    const Document doc = parseAttributionTestScore(R"(<score-partwise version="4.0">
  <movement-title>Nocturne</movement-title>
  <defaults><scaling><millimeters>7</millimeters><tenths>40</tenths></scaling></defaults>
  <part-list><score-part id="P1"><part-name>Piano</part-name></score-part></part-list>
  <part id="P1"><measure number="1"/></part>
</score-partwise>)");

    const mxpugi::xml_document out = attributionTestWrite(doc);

    CHECK_EQUAL(std::string{"movement-title identification defaults part-list part"},
                attributionChildNames(out.document_element()));
    CHECK_EQUAL(std::string{"encoding"}, attributionChildNames(out.document_element().child("identification")));
}

TEST(PlacesANewEncodingBetweenTheCreatorAndTheSource, Attribution)
{
    const Document doc = parseAttributionTestScore(R"(<score-partwise version="4.0">
  <identification>
    <creator type="composer">Clara Schumann</creator>
    <rights>Public domain</rights>
    <source>Autograph manuscript</source>
    <miscellaneous><miscellaneous-field name="note">x</miscellaneous-field></miscellaneous>
  </identification>
  <part-list><score-part id="P1"><part-name>Piano</part-name></score-part></part-list>
  <part id="P1"><measure number="1"/></part>
</score-partwise>)");

    const mxpugi::xml_document out = attributionTestWrite(doc);

    CHECK_EQUAL(std::string{"creator rights encoding source miscellaneous"},
                attributionChildNames(out.document_element().child("identification")));
    CHECK(attributionCountSoftware(out.document_element(), mxSoftwareAttribution()) == 1);
}

TEST(StampsATimewiseScore, Attribution)
{
    const Document doc = parseAttributionTestScore(R"(<score-timewise version="4.0">
  <part-list><score-part id="P1"><part-name>Piano</part-name></score-part></part-list>
  <measure number="1"><part id="P1"/></measure>
</score-timewise>)");

    const mxpugi::xml_document out = attributionTestWrite(doc);

    CHECK_EQUAL(std::string{"identification part-list measure"}, attributionChildNames(out.document_element()));
    CHECK(attributionCountSoftware(out.document_element(), mxSoftwareAttribution()) == 1);
}

// The tests below check the exact text. `header` is the content of the root
// up to <part-list>.
inline std::string attributionTestPartwise(const std::string &header)
{
    return "<score-partwise version=\"4.0\">\n" + header +
           "  <part-list>\n"
           "    <score-part id=\"P1\">\n"
           "      <part-name>Piano</part-name>\n"
           "    </score-part>\n"
           "  </part-list>\n"
           "  <part id=\"P1\">\n"
           "    <measure number=\"1\" />\n"
           "  </part>\n"
           "</score-partwise>\n";
}

// Reads a score with the header `before` and checks that it is written with
// the header `after`.
inline void checkAttributionHeader(const std::string &before, const std::string &after)
{
    const Document doc = parseAttributionTestScore(attributionTestPartwise(before).c_str());
    const std::string prolog = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"no\"?>\n"
                               "<!DOCTYPE score-partwise PUBLIC \"-//Recordare//DTD MusicXML 4.0 Partwise//EN\" "
                               "\"http://www.musicxml.org/dtds/partwise.dtd\">\n";
    CHECK_EQUAL(prolog + attributionTestPartwise(after), attributionTestText(doc));
}

inline std::string attributionTestStamp()
{
    return "      <software>" + mxSoftwareAttribution() + "</software>\n";
}

TEST(TextOfAStampInADocumentWithoutAHeader, Attribution)
{
    checkAttributionHeader("", "  <identification>\n"
                               "    <encoding>\n" +
                                   attributionTestStamp() +
                                   "    </encoding>\n"
                                   "  </identification>\n");
}

TEST(TextOfAStampAfterTheCreator, Attribution)
{
    checkAttributionHeader("  <identification>\n"
                           "    <creator>Clara Schumann</creator>\n"
                           "  </identification>\n",
                           "  <identification>\n"
                           "    <creator>Clara Schumann</creator>\n"
                           "    <encoding>\n" +
                               attributionTestStamp() +
                               "    </encoding>\n"
                               "  </identification>\n");
}

TEST(TextOfAStampBeforeEachLaterElement, Attribution)
{
    // Each of these can be the first element after the place of the stamp.
    const std::string stampEncoding = "    <encoding>\n" + attributionTestStamp() + "    </encoding>\n";
    for (const std::string later :
         {"    <source>Autograph</source>\n", "    <relation>Facsimile</relation>\n",
          "    <miscellaneous>\n      <miscellaneous-field name=\"a\">b</miscellaneous-field>\n    </miscellaneous>\n"})
    {
        checkAttributionHeader("  <identification>\n" + later + "  </identification>\n",
                               "  <identification>\n" + stampEncoding + later + "  </identification>\n");
    }

    const std::string stampIdentification = "  <identification>\n" + stampEncoding + "  </identification>\n";
    for (const std::string later :
         {"  <defaults />\n", "  <credit page=\"1\">\n    <credit-words>Arabesque</credit-words>\n  </credit>\n"})
    {
        checkAttributionHeader(later, stampIdentification + later);
    }
}

TEST(TextOfAStampNextToSoftwareThatMentionsMx, Attribution)
{
    // Only a text that starts with the marker is a stamp.
    const std::string software = "      <software>Made with " + std::string{kMxSoftwareMarker} + "</software>\n";
    const std::string before = "  <identification>\n    <encoding>\n" + software;
    const std::string after = "    </encoding>\n  </identification>\n";
    checkAttributionHeader(before + after, before + attributionTestStamp() + after);
}

TEST(TextOfAStampThatReplacesTwoOldOnes, Attribution)
{
    checkAttributionHeader("  <identification>\n"
                           "    <encoding>\n"
                           "      <software>https://github.com/webern/mx version=old</software>\n"
                           "      <software>Finale</software>\n"
                           "      <software>https://github.com/webern/mx</software>\n"
                           "      <encoder>Clara</encoder>\n"
                           "    </encoding>\n"
                           "  </identification>\n",
                           "  <identification>\n"
                           "    <encoding>\n"
                           "      <software>Finale</software>\n"
                           "      <encoder>Clara</encoder>\n" +
                               attributionTestStamp() +
                               "    </encoding>\n"
                               "  </identification>\n");
}

TEST(TextOfAStampAfterSoftwareWithoutText, Attribution)
{
    checkAttributionHeader("  <identification>\n"
                           "    <encoding>\n"
                           "      <software></software>\n"
                           "    </encoding>\n"
                           "  </identification>\n",
                           "  <identification>\n"
                           "    <encoding>\n"
                           "      <software />\n" +
                               attributionTestStamp() +
                               "    </encoding>\n"
                               "  </identification>\n");
}

TEST(TextOfAStampInATimewiseScore, Attribution)
{
    const std::string expected = "<score-timewise version=\"4.0\">\n"
                                 "  <identification>\n"
                                 "    <encoding>\n" +
                                 attributionTestStamp() +
                                 "    </encoding>\n"
                                 "  </identification>\n"
                                 "  <part-list>\n"
                                 "    <score-part id=\"P1\">\n"
                                 "      <part-name>Piano</part-name>\n"
                                 "    </score-part>\n"
                                 "  </part-list>\n"
                                 "  <measure number=\"1\">\n"
                                 "    <part id=\"P1\" />\n"
                                 "  </measure>\n"
                                 "</score-timewise>\n";
    const Document doc = parseAttributionTestScore(R"(<score-timewise version="4.0">
  <part-list><score-part id="P1"><part-name>Piano</part-name></score-part></part-list>
  <measure number="1"><part id="P1"/></measure>
</score-timewise>)");
    const std::string text = attributionTestText(doc);
    CHECK_EQUAL(expected, text.substr(text.find("<score-timewise version")));
}
