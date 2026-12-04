// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The api round-trip comparison converts the source to the one divisions value mx writes for the
// whole score (see normalizeDivisions). Most of these tests pair a small hand-written source with
// a hand-written stand-in for what mx writes, so they test the comparison and not the product. A
// written side that leaves one length unconverted must fail, so the comparison cannot hide a bug in
// mx.

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/MusicXml.h"
#include "mx/api/ScoreData.h"
#include "mxpugi/mxpugi.hpp"
#include "mxtest/apiroundtrip/Divisions.h"
#include "mxtest/corert/Compare.h"
#include "mxtest/file/PathRoot.h"

#include <cstddef>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace divisionsCompareTest
{
inline std::string partwise(const std::string &inParts)
{
    return "<score-partwise version=\"4.0\">" + inParts + "</score-partwise>";
}

inline std::string part(const std::string &inId, const std::string &inMeasures)
{
    return "<part id=\"" + inId + "\">" + inMeasures + "</part>";
}

inline std::string measure(const std::string &inNumber, const std::string &inContent)
{
    return "<measure number=\"" + inNumber + "\">" + inContent + "</measure>";
}

inline std::string divisions(const std::string &inValue)
{
    return "<attributes><divisions>" + inValue + "</divisions></attributes>";
}

inline std::string note(const std::string &inDuration)
{
    return "<note><pitch><step>C</step><octave>4</octave></pitch><duration>" + inDuration + "</duration></note>";
}

// A second part declaring 24 divisions with one note a quarter long. With a first part at 8 the
// score needs 24, so this part never changes.
inline std::string partAt24()
{
    return part("P2", measure("1", divisions("24") + note("24")));
}

inline std::string toText(const mxpugi::xml_document &inDoc)
{
    std::ostringstream out;
    inDoc.save(out, "", mxpugi::format_raw);
    return out.str();
}

// The source, normalized for comparison and converted to the score's divisions.
inline std::string normalizedSource(const std::string &inSource)
{
    mxpugi::xml_document doc;
    if (!doc.load_string(inSource.c_str()))
    {
        return "unparseable";
    }
    mxtest::corert::normalizeForComparison(doc);
    mxtest::apiroundtrip::normalizeDivisions(doc.document_element());
    return toText(doc);
}

// True when converting the source changes nothing.
inline bool isLeftAlone(const std::string &inSource)
{
    mxpugi::xml_document doc;
    if (!doc.load_string(inSource.c_str()))
    {
        return false;
    }
    mxtest::corert::normalizeForComparison(doc);
    return toText(doc) == normalizedSource(inSource);
}

// The comparison of the converted source with the written document.
inline mxtest::corert::CompareFailure compare(const std::string &inSource, const std::string &inWritten)
{
    mxpugi::xml_document expected;
    mxpugi::xml_document actual;
    if (!expected.load_string(inSource.c_str()) || !actual.load_string(inWritten.c_str()))
    {
        return mxtest::corert::CompareFailure{true, "unparseable"};
    }
    mxtest::corert::normalizeForComparison(expected);
    mxtest::corert::normalizeForComparison(actual);
    mxtest::apiroundtrip::normalizeDivisions(expected.document_element());
    return mxtest::corert::compareElements(expected.document_element(), actual.document_element());
}

inline bool comparesEqual(const std::string &inSource, const std::string &inWritten)
{
    return !compare(inSource, inWritten).isFailure;
}

// True when the comparison fails, and fails at a path that ends with inPathEnd.
inline bool failsAt(const std::string &inSource, const std::string &inWritten, const std::string &inPathEnd)
{
    const auto failure = compare(inSource, inWritten);
    return failure.isFailure && failure.detail.find(inPathEnd + ":") != std::string::npos;
}

// A source whose first part, at 8 divisions, holds inContent after a half note, against a second
// part at 24. The written side has the same content at 24 divisions, holding inWrittenContent.
inline std::pair<std::string, std::string> offsetPair(const std::string &inContent, const std::string &inWrittenContent)
{
    const std::string source = partwise(part("P1", measure("1", divisions("8") + note("16") + inContent)) + partAt24());
    const std::string written =
        partwise(part("P1", measure("1", divisions("24") + note("48") + inWrittenContent)) + partAt24());
    return {source, written};
}

// The XSD's elements and attributes typed `divisions` or derived from it, as (owner element, name,
// is attribute), resolved by following named types, groups and attribute groups to the elements
// that use them.
using XsdItem = std::tuple<std::string, std::string, bool>;

class XsdDivisionsItems
{
  public:
    explicit XsdDivisionsItems(mxpugi::xml_node inSchema) : mySchema{inSchema}
    {
        findDerivedTypes();
        collectItems();
        findUnhandledUses();
    }

    const std::set<XsdItem> &items() const
    {
        return myItems;
    }

    bool isEmpty() const
    {
        return myItems.empty();
    }

    // Places in the schema that use a divisions type in a way this walk does not follow, such as
    // a divisions-typed item without an owner element, a ref to a divisions-typed declaration, or
    // a union, list or anonymous type built on a divisions type. Each one could hide a value from
    // the list, so the test requires none.
    const std::vector<std::string> &problems() const
    {
        return myProblems;
    }

  private:
    mxpugi::xml_node mySchema;
    std::set<std::string> myTypes;
    std::set<XsdItem> myItems;
    std::vector<std::string> myProblems;

    // Every node with the given name, anywhere in the schema.
    void findAll(mxpugi::xml_node inNode, const std::string &inName, std::vector<mxpugi::xml_node> &outNodes) const
    {
        for (mxpugi::xml_node c = inNode.first_child(); c; c = c.next_sibling())
        {
            if (c.type() != mxpugi::node_element)
            {
                continue;
            }
            if (inName == c.name())
            {
                outNodes.push_back(c);
            }
            findAll(c, inName, outNodes);
        }
    }

    std::vector<mxpugi::xml_node> findAll(const std::string &inName) const
    {
        std::vector<mxpugi::xml_node> nodes;
        findAll(mySchema, inName, nodes);
        return nodes;
    }

    // The base of a derivation (restriction or extension) directly under inNode, or empty.
    static std::string derivationBase(mxpugi::xml_node inNode)
    {
        for (const char *const derivation : {"xs:restriction", "xs:extension"})
        {
            if (const auto d = inNode.child(derivation))
            {
                return d.attribute("base").value();
            }
        }
        return "";
    }

    // The simple types that restrict `divisions`, and the complex types whose simple content
    // extends or restricts one of those, repeated until nothing new is found.
    void findDerivedTypes()
    {
        myTypes.insert("divisions");
        bool isGrowing = true;
        while (isGrowing)
        {
            isGrowing = false;
            for (const auto &t : findAll("xs:simpleType"))
            {
                if (t.attribute("name") && myTypes.count(derivationBase(t)) &&
                    myTypes.insert(t.attribute("name").value()).second)
                {
                    isGrowing = true;
                }
            }
            for (const auto &t : findAll("xs:complexType"))
            {
                const auto content = t.child("xs:simpleContent");
                if (t.attribute("name") && content && myTypes.count(derivationBase(content)) &&
                    myTypes.insert(t.attribute("name").value()).second)
                {
                    isGrowing = true;
                }
            }
        }
    }

    // The names of the elements whose type is inType or a complex type derived from it.
    void elementsOfType(const std::string &inType, std::set<std::string> &outOwners,
                        std::set<std::string> &ioSeen) const
    {
        if (!ioSeen.insert("type:" + inType).second)
        {
            return;
        }
        for (const auto &e : findAll("xs:element"))
        {
            if (inType == e.attribute("type").value() && e.attribute("name"))
            {
                outOwners.insert(e.attribute("name").value());
            }
        }
        for (const auto &t : findAll("xs:complexType"))
        {
            const auto content = t.child("xs:complexContent");
            if (t.attribute("name") && content && inType == derivationBase(content))
            {
                elementsOfType(t.attribute("name").value(), outOwners, ioSeen);
            }
        }
    }

    // The names of the elements whose content includes inNode.
    void ownersOf(mxpugi::xml_node inNode, std::set<std::string> &outOwners, std::set<std::string> &ioSeen) const
    {
        for (mxpugi::xml_node n = inNode; n && n != mySchema; n = n.parent())
        {
            const std::string name = n.name();
            const auto defined = n.attribute("name");
            if (name == "xs:complexType" && defined)
            {
                elementsOfType(defined.value(), outOwners, ioSeen);
                return;
            }
            if (name == "xs:complexType")
            {
                // An anonymous type belongs to the element around it.
                outOwners.insert(n.parent().attribute("name").value());
                return;
            }
            if ((name == "xs:group" || name == "xs:attributeGroup") && defined)
            {
                if (!ioSeen.insert(name + ":" + defined.value()).second)
                {
                    return;
                }
                for (const auto &use : findAll(name))
                {
                    if (std::string{defined.value()} == use.attribute("ref").value())
                    {
                        ownersOf(use.parent(), outOwners, ioSeen);
                    }
                }
                return;
            }
        }
    }

    void collectItems()
    {
        for (const char *const kind : {"xs:element", "xs:attribute"})
        {
            for (const auto &item : findAll(kind))
            {
                if (!item.attribute("name") || !myTypes.count(item.attribute("type").value()))
                {
                    continue;
                }
                std::set<std::string> owners;
                std::set<std::string> seen;
                ownersOf(item.parent(), owners, seen);
                const std::string itemName = item.attribute("name").value();
                if (owners.empty() || owners.count(""))
                {
                    myProblems.push_back(std::string{kind} + " " + itemName + " has no owner element");
                }
                for (const auto &owner : owners)
                {
                    myItems.insert(XsdItem{owner, itemName, std::string{kind} == "xs:attribute"});
                }
            }
        }
    }

    // The named simple or complex type that inNode is part of, or empty when the nearest type
    // around it is anonymous.
    static std::string enclosingNamedType(mxpugi::xml_node inNode)
    {
        for (mxpugi::xml_node n = inNode; n; n = n.parent())
        {
            const std::string name = n.name();
            if (name == "xs:simpleType" || name == "xs:complexType")
            {
                return n.attribute("name").value();
            }
        }
        return "";
    }

    static std::vector<std::string> splitWords(const std::string &inText)
    {
        std::vector<std::string> words;
        std::istringstream in{inText};
        std::string word;
        while (in >> word)
        {
            words.push_back(word);
        }
        return words;
    }

    void findUnhandledUses()
    {
        // A ref borrows a global declaration's type, which collectItems does not follow.
        std::set<std::string> globals;
        for (mxpugi::xml_node c = mySchema.first_child(); c; c = c.next_sibling())
        {
            if (myTypes.count(c.attribute("type").value()))
            {
                globals.insert(std::string{c.name()} + ":" + c.attribute("name").value());
            }
        }
        for (const char *const kind : {"xs:element", "xs:attribute"})
        {
            for (const auto &use : findAll(kind))
            {
                if (use.attribute("ref") && globals.count(std::string{kind} + ":" + use.attribute("ref").value()))
                {
                    myProblems.push_back(std::string{kind} + " ref=" + use.attribute("ref").value());
                }
            }
        }

        // A derivation from a divisions type is followed only when it defines a named type that
        // findDerivedTypes found. Unions and lists of a divisions type are not followed at all.
        for (const char *const name : {"xs:restriction", "xs:extension", "xs:union", "xs:list"})
        {
            for (const auto &n : findAll(name))
            {
                std::vector<std::string> named = splitWords(n.attribute("memberTypes").value());
                named.push_back(n.attribute("itemType").value());
                for (const auto &t : named)
                {
                    if (myTypes.count(t))
                    {
                        myProblems.push_back(std::string{name} + " uses " + t);
                    }
                }
                const std::string base = n.attribute("base").value();
                if (myTypes.count(base) && !myTypes.count(enclosingNamedType(n)))
                {
                    myProblems.push_back(std::string{name} + " base=" + base + " in a type that is not followed");
                }
            }
        }
    }
};

// The product test's score: two parts that each hold harmonies, one at 4 divisions and one at 12,
// with an offset in the last measure. Without the two parts' divisions it is the pinned corpus
// file mjbsuite/chords_simple.xml, which round-trips.
inline std::string chordsPart(const std::string &inId, const std::string &inDivisions, const std::string &inOffset)
{
    const std::string harmonyC =
        "<harmony><root><root-step>C</root-step></root><kind text=\"maj7\">major-seventh</kind><staff>1</staff>"
        "</harmony>";
    const std::string harmonyD = "<harmony><root><root-step>D</root-step></root><kind text=\"m\">minor</kind>"
                                 "<bass><bass-step>C</bass-step><bass-alter>1</bass-alter></bass><staff>1</staff>"
                                 "</harmony>";
    const std::string harmonyB = "<harmony><root><root-step>B</root-step></root><kind text=\"dim7\">"
                                 "diminished-seventh</kind><offset>" +
                                 inOffset + "</offset><staff>1</staff></harmony>";
    return part(inId, measure("1", divisions(inDivisions) + harmonyC) + measure("2", harmonyD) +
                          measure("3", "<forward><duration>" + inDivisions + "</duration></forward>" + harmonyB));
}

inline std::string chordsScore()
{
    return "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"no\"?>"
           "<score-partwise version=\"3.0\"><part-list>"
           "<score-part id=\"P1\"><part-name>P1</part-name></score-part>"
           "<score-part id=\"P2\"><part-name>P2</part-name></score-part>"
           "</part-list>" +
           chordsPart("P1", "4", "2") + chordsPart("P2", "12", "6") + "</score-partwise>";
}
} // namespace divisionsCompareTest

// #590: mx must convert a direction's offset like every duration. A written side that converts the
// durations but keeps the offset fails at the offset; one that converts it passes.
TEST(directionOffsetMustBeConverted, DivisionsCompare)
{
    using namespace divisionsCompareTest;
    const auto raw =
        offsetPair(R"(<direction><direction-type><words>a</words></direction-type><offset>4</offset></direction>)",
                   R"(<direction><direction-type><words>a</words></direction-type><offset>4</offset></direction>)");
    CHECK(failsAt(raw.first, raw.second, "/direction/offset"));
    const auto converted =
        offsetPair(R"(<direction><direction-type><words>a</words></direction-type><offset>4</offset></direction>)",
                   R"(<direction><direction-type><words>a</words></direction-type><offset>12</offset></direction>)");
    CHECK(comparesEqual(converted.first, converted.second));
}

T_END

TEST(harmonyOffsetMustBeConverted, DivisionsCompare)
{
    using namespace divisionsCompareTest;
    const std::string harmony = R"(<harmony><root><root-step>C</root-step></root><kind>major</kind><offset>)";
    const auto raw = offsetPair(harmony + "4</offset></harmony>", harmony + "4</offset></harmony>");
    CHECK(failsAt(raw.first, raw.second, "/harmony/offset"));
    const auto converted = offsetPair(harmony + "4</offset></harmony>", harmony + "12</offset></harmony>");
    CHECK(comparesEqual(converted.first, converted.second));
}

T_END

TEST(soundOffsetMustBeConverted, DivisionsCompare)
{
    using namespace divisionsCompareTest;
    const auto raw = offsetPair(R"(<sound tempo="60"><offset>-4</offset></sound>)",
                                R"(<sound tempo="60"><offset>-4</offset></sound>)");
    CHECK(failsAt(raw.first, raw.second, "/sound/offset"));
    const auto converted = offsetPair(R"(<sound tempo="60"><offset>-4</offset></sound>)",
                                      R"(<sound tempo="60"><offset>-12</offset></sound>)");
    CHECK(comparesEqual(converted.first, converted.second));
}

T_END

TEST(listeningOffsetMustBeConverted, DivisionsCompare)
{
    using namespace divisionsCompareTest;
    const std::string listening = R"(<listening><other-listening type="x">y</other-listening><offset>)";
    const auto raw = offsetPair(listening + "4</offset></listening>", listening + "4</offset></listening>");
    CHECK(failsAt(raw.first, raw.second, "/listening/offset"));
    const auto converted = offsetPair(listening + "4</offset></listening>", listening + "12</offset></listening>");
    CHECK(comparesEqual(converted.first, converted.second));
}

T_END

// Every length the schema has, in a part at 1 division with a second part at 2, doubles, and the
// divisions attributes of <sound> and <barline> become 2.
TEST(everyLengthConverted, DivisionsCompare)
{
    using namespace divisionsCompareTest;
    // The values, in order: <divisions>, the divisions attribute of <sound>, attack, release,
    // make-time, the offset of a bend's <release>, a note's <duration>, the two bezier offsets of
    // a slur and of a tie, the <duration> of a backup, a forward and a figured bass, and the
    // divisions attribute of <barline>.
    const auto content = [](const std::vector<std::string> &v) {
        return divisions(v[0]) + R"(<sound divisions=")" + v[1] + R"(" segno="s"/>)" + R"(<note attack=")" + v[2] +
               R"(" release=")" + v[3] + R"("><grace make-time=")" + v[4] +
               R"("/><pitch><step>C</step><octave>4</octave></pitch><notations><technical><bend>)"
               R"(<bend-alter>1</bend-alter><release offset=")" +
               v[5] + R"("/></bend></technical></notations></note>)" +
               "<note><pitch><step>D</step><octave>4</octave></pitch><duration>" + v[6] +
               R"(</duration><notations><slur type="start" bezier-offset=")" + v[7] + R"(" bezier-offset2=")" + v[8] +
               R"("/><tied type="start" bezier-offset=")" + v[9] + R"(" bezier-offset2=")" + v[10] +
               R"("/></notations></note>)" + "<backup><duration>" + v[11] + "</duration></backup><forward><duration>" +
               v[12] + "</duration></forward>" +
               "<figured-bass><figure><figure-number>6</figure-number></figure><duration>" + v[13] +
               "</duration></figured-bass>" + R"(<barline location="right" divisions=")" + v[14] +
               R"("><segno/></barline>)";
    };
    const std::vector<std::string> sourceValues = {"1",   "1", "1",   "-1", "1", "1", "1", "1",
                                                   "1.5", "1", "1.5", "1",  "1", "1", "1"};
    const std::vector<std::string> writtenValues = {"2", "2", "2", "-2", "2", "2", "2", "2",
                                                    "3", "2", "3", "2",  "2", "2", "2"};
    const std::string other = part("P2", measure("1", divisions("2") + note("2")));
    const auto score = [&](const std::vector<std::string> &v) {
        return partwise(part("P1", measure("1", content(v))) + other);
    };
    const std::string source = score(sourceValues);
    CHECK(comparesEqual(source, score(writtenValues)));

    // Each value is converted: a written side that leaves any one of them at the source's value
    // fails.
    for (std::size_t i = 0; i < sourceValues.size(); ++i)
    {
        auto oneUnconverted = writtenValues;
        oneUnconverted[i] = sourceValues[i];
        INFO("value " << i << " left unconverted");
        CHECK(!comparesEqual(source, score(oneUnconverted)));
    }
}

T_END

// A part already at the score's divisions is not changed.
TEST(partAtScoreDivisionsUnchanged, DivisionsCompare)
{
    using namespace divisionsCompareTest;
    const std::string source = partwise(part("P1", measure("1", divisions("8") + note("8"))) + partAt24());
    const std::string written = partwise(part("P1", measure("1", divisions("24") + note("24"))) + partAt24());
    CHECK(comparesEqual(source, written));
    CHECK(normalizedSource(source).find(partAt24()) != std::string::npos);
}

T_END

// A score whose parts all declare one divisions value is left as written, even where a part
// repeats it.
TEST(uniformDivisionsLeftAlone, DivisionsCompare)
{
    using namespace divisionsCompareTest;
    CHECK(isLeftAlone(
        partwise(part("P1", measure("1", divisions("4") + note("4")) + measure("2", divisions("4") + note("4"))) +
                 part("P2", measure("1", divisions("4") + note("4"))))));
    CHECK(isLeftAlone(partwise(part("P1", measure("1", note("4"))))));
}

T_END

// A part that changes from 1 to 8 divisions: the score needs 8. Durations before the change are
// multiplied by 8, those after are kept, and the later <divisions> are removed because mx writes
// only the first. An <attributes> left empty goes too; one that also holds a key keeps the key.
TEST(midPartChange, DivisionsCompare)
{
    using namespace divisionsCompareTest;
    const std::string key = "<key><fifths>0</fifths></key>";
    const std::string source = partwise(
        part("P1", measure("1", divisions("1") + note("1")) + measure("2", divisions("8") + note("8")) +
                       measure("3", "<attributes><divisions>8</divisions>" + key + "</attributes>" + note("8"))));
    const std::string written =
        partwise(part("P1", measure("1", divisions("8") + note("8")) + measure("2", note("8")) +
                                measure("3", "<attributes>" + key + "</attributes>" + note("8"))));
    CHECK(comparesEqual(source, written));

    // A writer that leaves the first duration in the old divisions fails.
    const std::string unconverted =
        partwise(part("P1", measure("1", divisions("8") + note("1")) + measure("2", note("8")) +
                                measure("3", "<attributes>" + key + "</attributes>" + note("8"))));
    CHECK(failsAt(source, unconverted, "/note/duration"));

    // A writer that emits a later <divisions> fails too.
    const std::string extra =
        partwise(part("P1", measure("1", divisions("8") + note("8")) + measure("2", divisions("8") + note("8")) +
                                measure("3", "<attributes>" + key + "</attributes>" + note("8"))));
    CHECK(!comparesEqual(source, extra));
}

T_END

// A part that changes from 1 to 2 divisions in the middle of a measure, after a quarter note. A
// <backup> after the change counts in the new divisions, even though it reaches back before the
// change, so it stays as written while the note before the change doubles.
TEST(midMeasureChange, DivisionsCompare)
{
    using namespace divisionsCompareTest;
    const std::string backup = "<backup><duration>2</duration></backup>";
    const std::string source =
        partwise(part("P1", measure("1", divisions("1") + note("1") + divisions("2") + backup + note("2"))));
    const std::string written = partwise(part("P1", measure("1", divisions("2") + note("2") + backup + note("2"))));
    CHECK(comparesEqual(source, written));

    // The note before the change left in the old divisions fails.
    const std::string unconverted = partwise(part("P1", measure("1", divisions("2") + note("1") + backup + note("2"))));
    CHECK(failsAt(source, unconverted, "/note/duration"));

    // A backup converted as if it were in the old divisions fails too.
    const std::string doubledBackup = partwise(
        part("P1", measure("1", divisions("2") + note("2") + "<backup><duration>4</duration></backup>" + note("2"))));
    CHECK(failsAt(source, doubledBackup, "/backup/duration"));
}

T_END

// Whenever the conversion would need rounding or a guess, the source is left exactly as it was.
TEST(declinesLeaveSourceAlone, DivisionsCompare)
{
    using namespace divisionsCompareTest;
    // A decimal <divisions>.
    CHECK(isLeftAlone(partwise(part("P1", measure("1", divisions("2.5") + note("5"))) + partAt24())));
    // A score scale too large for an int: 65536 * 65537 is more than 2^31.
    CHECK(isLeftAlone(partwise(part("P1", measure("1", divisions("65536") + note("65536"))) +
                               part("P2", measure("1", divisions("65537") + note("65537"))))));
    // A length before the part's first <divisions>.
    CHECK(isLeftAlone(partwise(part("P1", measure("1", note("1") + divisions("8") + note("8"))) + partAt24())));
    // A declaration that differs from the divisions in effect.
    CHECK(isLeftAlone(partwise(
        part("P1", measure("1", divisions("8") + R"(<sound divisions="4" segno="s"/>)" + note("8"))) + partAt24())));
    // A length that does not come out whole: 0.25 * 3.
    CHECK(isLeftAlone(partwise(part("P1", measure("1", divisions("8") + note("0.25"))) + partAt24())));
    // A length beyond the int range once converted.
    CHECK(isLeftAlone(partwise(part("P1", measure("1", divisions("8") + note("1000000000"))) + partAt24())));
    // A source left alone still fails against a converted written side.
    const std::string decimal = partwise(part("P1", measure("1", divisions("2.5") + note("5"))) + partAt24());
    const std::string written = partwise(part("P1", measure("1", divisions("48") + note("96"))) + partAt24());
    CHECK(!comparesEqual(decimal, written));
}

T_END

// In a timewise score a part continues from one measure to the next.
TEST(timewise, DivisionsCompare)
{
    using namespace divisionsCompareTest;
    const auto score = [](const std::string &p1m1, const std::string &p2m1, const std::string &p1m2,
                          const std::string &p2m2) {
        return "<score-timewise version=\"4.0\">" + measure("1", part("P1", p1m1) + part("P2", p2m1)) +
               measure("2", part("P1", p1m2) + part("P2", p2m2)) + "</score-timewise>";
    };
    const std::string source = score(divisions("1") + note("1"), divisions("2") + note("2"), note("1"), note("2"));
    const std::string written = score(divisions("2") + note("2"), divisions("2") + note("2"), note("2"), note("2"));
    CHECK(comparesEqual(source, written));
    const std::string unconverted = score(divisions("2") + note("2"), divisions("2") + note("2"), note("1"), note("2"));
    CHECK(failsAt(source, unconverted, "/note/duration"));
}

T_END

// The list of divisions-typed values matches the MusicXML schema, so a value the list misses fails
// here rather than slipping past the comparison.
TEST(fieldListMatchesXsd, DivisionsCompare)
{
    using namespace divisionsCompareTest;
    const std::string path = std::string{MX_REPO_ROOT_PATH} + "/docs/musicxml-4.0-ed15c23.xsd";
    mxpugi::xml_document xsd;
    REQUIRE(xsd.load_file(path.c_str()));
    const XsdDivisionsItems fromXsd{xsd.document_element()};
    REQUIRE(!fromXsd.isEmpty());
    for (const auto &problem : fromXsd.problems())
    {
        INFO("the XSD uses a divisions type in a way the test does not follow: " << problem);
        CHECK(false);
    }

    std::set<XsdItem> fromList;
    for (const auto &field : mxtest::apiroundtrip::divisionsFields())
    {
        fromList.insert(XsdItem{field.owner, field.name, field.isAttribute});
    }

    for (const auto &item : fromXsd.items())
    {
        INFO("in the XSD, missing from divisionsFields: " << std::get<0>(item) << " " << std::get<1>(item)
                                                          << (std::get<2>(item) ? " (attribute)" : ""));
        CHECK(fromList.count(item) == 1);
    }
    for (const auto &item : fromList)
    {
        INFO("in divisionsFields, not in the XSD: " << std::get<0>(item) << " " << std::get<1>(item)
                                                    << (std::get<2>(item) ? " (attribute)" : ""));
        CHECK(fromXsd.items().count(item) == 1);
    }
}

T_END

// The product, for real: mx reads a harmony offset in the part at 4 divisions and writes it under
// the score's 12 without converting it (#590), so the comparison fails at that offset. The other
// part, already at 12, matches. When #590 is fixed, the first part matches too and this test should
// change to expect that.
TEST(productHarmonyOffsetCaught, DivisionsCompare)
{
    using namespace divisionsCompareTest;
    std::istringstream stream{chordsScore()};
    auto document = mx::api::MusicXml::fromStream(stream);
    REQUIRE(document.ok());
    const auto score = mx::api::getScore(document.value());
    REQUIRE(score.ok());
    CHECK_EQUAL(12, score.value().ticksPerQuarter);
    auto rewritten = mx::api::fromScore(score.value());
    REQUIRE(rewritten.ok());
    std::ostringstream out;
    REQUIRE(std::move(rewritten).value().writeToStream(out).ok());

    mxpugi::xml_document expected;
    mxpugi::xml_document actual;
    REQUIRE(expected.load_string(chordsScore().c_str()));
    REQUIRE(actual.load_string(out.str().c_str()));
    mxtest::corert::normalizeForComparison(expected);
    mxtest::corert::normalizeForComparison(actual);
    mxtest::apiroundtrip::normalizeDivisions(expected.document_element());

    // Compare the parts only; the header is not what this test is about.
    const auto expectedP1 = expected.document_element().find_child_by_attribute("part", "id", "P1");
    const auto actualP1 = actual.document_element().find_child_by_attribute("part", "id", "P1");
    const auto expectedP2 = expected.document_element().find_child_by_attribute("part", "id", "P2");
    const auto actualP2 = actual.document_element().find_child_by_attribute("part", "id", "P2");
    REQUIRE((expectedP1 && actualP1 && expectedP2 && actualP2));

    const auto p2 = mxtest::corert::compareElements(expectedP2, actualP2);
    INFO(p2.detail);
    CHECK(!p2.isFailure);

    const auto p1 = mxtest::corert::compareElements(expectedP1, actualP1);
    INFO(p1.detail);
    CHECK(p1.isFailure);
    CHECK(p1.detail.find("/harmony/offset:") != std::string::npos);
    CHECK(p1.detail.find("expected '6'") != std::string::npos);
}

T_END

#endif
