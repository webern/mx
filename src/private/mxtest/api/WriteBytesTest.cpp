// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Checks of the exact bytes that mx writes, and of what happens when the destination of a write
// fails. The expected documents record what mx does, which includes a few things that are not
// well-formed XML. Most other tests read a written document back, and a reader accepts many
// spellings of the same document, so a change to the bytes is only noticed here.

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_API_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/Diagnostics.h"
#include "mx/api/MusicXml.h"
#include "mx/api/ScoreData.h"
#include "mxbench/GeneratedScore.h"
#include "mxtest/file/PathRoot.h"
#include "mxtest/file/StupidFileFunctions.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <ios>
#include <ostream>
#include <sstream>
#include <streambuf>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace mx::api;

// Makes every byte visible in a failure message: a byte that is not printable ASCII becomes \xNN.
std::string writeBytesVisible(std::string_view bytes)
{
    constexpr std::string_view hex = "0123456789ABCDEF";
    std::string out;
    for (const char c : bytes)
    {
        const auto byte = static_cast<unsigned char>(c);
        if (c == '\\')
        {
            out += "\\\\";
        }
        else if (byte >= 0x20 && byte < 0x7F)
        {
            out += c;
        }
        else
        {
            out += "\\x";
            out += hex[byte >> 4];
            out += hex[byte & 0x0F];
        }
    }
    return out;
}

// The line of bytes that holds the position, with every byte visible. A long line is cut to the part
// near the position.
std::string writeBytesLineAt(std::string_view bytes, size_t position)
{
    if (position >= bytes.size())
    {
        return "(the end)";
    }
    constexpr size_t context = 40;
    const auto lineFeed = position == 0 ? std::string_view::npos : bytes.rfind('\n', position - 1);
    const size_t lineStart = lineFeed == std::string_view::npos ? 0 : lineFeed + 1;
    const size_t lineEnd = std::min(bytes.find('\n', position), bytes.size() - 1) + 1;
    const size_t start = position - lineStart > context ? position - context : lineStart;
    const size_t end = lineEnd - position > context ? position + context : lineEnd;
    return (start > lineStart ? "..." : "") + writeBytesVisible(bytes.substr(start, end - start)) +
           (end < lineEnd ? "..." : "");
}

// Says where two strings of bytes first differ, and shows that line of each. Returns an empty string
// when they are the same.
std::string writeBytesDifference(std::string_view expected, std::string_view actual)
{
    if (expected == actual)
    {
        return {};
    }
    const auto mismatch = std::mismatch(expected.begin(), expected.end(), actual.begin(), actual.end());
    const auto position = static_cast<size_t>(mismatch.first - expected.begin());
    const auto line = 1 + std::count(expected.begin(), mismatch.first, '\n');
    std::ostringstream out;
    out << "first difference at line " << line << ", byte " << position << "\n"
        << "expected (" << expected.size() << " bytes): " << writeBytesLineAt(expected, position) << "\n"
        << "actual (" << actual.size() << " bytes): " << writeBytesLineAt(actual, position);
    return out.str();
}

// Compares two strings of bytes. A failure shows the first line that is different.
#define CHECK_BYTES(expected, actual) CHECK(writeBytesDifference(expected, actual) == "")

// Writes a document and requires that the write succeeds. A string stream does not change line
// endings, so the bytes are the same on every platform.
std::string writeBytesOf(const MusicXml &document)
{
    std::ostringstream out;
    REQUIRE(document.writeToStream(out).ok());
    return out.str();
}

std::string writeBytesOf(const ScoreData &score)
{
    const auto document = fromScore(score);
    REQUIRE(document.ok());
    return writeBytesOf(document.value());
}

// A score without mx's <software> element. That element holds the commit mx was built from, so it is
// different in every build.
ScoreData writeBytesUnstampedScore()
{
    ScoreData score;
    score.encoding.writeMxVersion = false;
    return score;
}

// Replaces the commit in mx's <software> element with the word SHA.
std::string writeBytesMaskStamp(std::string xml)
{
    constexpr std::string_view marker = "<software>https://github.com/webern/mx version=";
    const auto found = xml.find(marker);
    REQUIRE(found != std::string::npos);
    const auto start = found + marker.size();
    const auto end = xml.find("</software>", start);
    REQUIRE(end != std::string::npos);
    REQUIRE(end > start);
    return xml.replace(start, end - start, "SHA");
}

// Reads a document and writes it again without making a ScoreData, then masks the commit.
std::string writeBytesRewritten(const std::string &xml, Diagnostics &readDiagnostics, Diagnostics &writeDiagnostics)
{
    std::istringstream in{xml};
    const auto document = MusicXml::fromStream(in, readDiagnostics);
    REQUIRE(document.ok());
    std::ostringstream out;
    REQUIRE(document.value().writeToStream(out, writeDiagnostics).ok());
    return writeBytesMaskStamp(out.str());
}

std::string writeBytesRewritten(const std::string &xml)
{
    Diagnostics readDiagnostics;
    Diagnostics writeDiagnostics;
    const auto out = writeBytesRewritten(xml, readDiagnostics, writeDiagnostics);
    CHECK(readDiagnostics.all().empty());
    CHECK(writeDiagnostics.all().empty());
    return out;
}

// Reads a whole file without changing its line endings.
std::string writeBytesReadFile(const std::string &path)
{
    std::ifstream in{path, std::ios::binary};
    REQUIRE(in.is_open());
    std::ostringstream contents;
    contents << in.rdbuf();
    return contents.str();
}

// --- characters ---------------------------------------------------------------

using WriteBytesFields = std::vector<std::pair<std::string, std::string>>;

// Writes each pair as a <miscellaneous-field>, whose name attribute is the first string and whose text
// is the second. Returns the lines that mx writes for them, with their indentation and line feeds.
std::string writeBytesFields(const WriteBytesFields &fields)
{
    auto score = writeBytesUnstampedScore();
    for (const auto &[key, value] : fields)
    {
        score.encoding.miscellaneousFields.emplace_back(key, value);
    }
    Diagnostics diagnostics;
    const auto document = fromScore(score, diagnostics);
    REQUIRE(document.ok());
    std::ostringstream out;
    REQUIRE(document.value().writeToStream(out, diagnostics).ok());
    // mx does not report the characters it escapes, or the ones it removes.
    CHECK(diagnostics.all().empty());

    const std::string xml = out.str();
    constexpr std::string_view open = "    <miscellaneous>\n";
    const auto found = xml.find(open);
    REQUIRE(found != std::string::npos);
    const auto start = found + open.size();
    const auto end = xml.find("    </miscellaneous>\n", start);
    REQUIRE(end != std::string::npos);
    return xml.substr(start, end - start);
}

// The same string as the name and as the text.
std::string writeBytesField(const std::string &both)
{
    return writeBytesFields({{both, both}});
}

// The line that mx writes for a work title. mx::core writes the text of an element like <work-title>,
// which does not have attributes, with a different function from the text of <miscellaneous-field>.
std::string writeBytesWorkTitle(const std::string &title)
{
    auto score = writeBytesUnstampedScore();
    score.workTitle = title;
    const auto xml = writeBytesOf(score);
    constexpr std::string_view open = "  <work>\n";
    const auto found = xml.find(open);
    REQUIRE(found != std::string::npos);
    const auto start = found + open.size();
    const auto end = xml.find("  </work>\n", start);
    REQUIRE(end != std::string::npos);
    return xml.substr(start, end - start);
}

// The line that mx writes for a name and a text that are already escaped.
std::string writeBytesFieldLine(const std::string &name, const std::string &text)
{
    return "      <miscellaneous-field name=\"" + name + "\">" + text + "</miscellaneous-field>\n";
}

// > is escaped in text and not in an attribute value, and " the other way round.
TEST(markupCharactersAreEscaped, WriteBytes)
{
    const std::string expected =
        R"(      <miscellaneous-field name="a&amp;b&lt;c>d&quot;e'f">a&amp;b&lt;c&gt;d"e'f</miscellaneous-field>)"
        "\n";
    CHECK_BYTES(expected, writeBytesField("a&b<c>d\"e'f"));
}

T_END

// Tab, line feed and carriage return are written as they are in text, and as character references in
// an attribute value, where a reader would turn them into spaces.
TEST(whitespaceCharacters, WriteBytes)
{
    CHECK_BYTES(writeBytesFieldLine("T&#09;T&#10;N&#13;R&#13;&#10;E", "T\tT\nN\rR\r\nE"),
                writeBytesField("T\tT\nN\rR\r\nE"));
}

T_END

// XML does not allow the other characters below 0x20, not even as character references, so mx removes
// them. 0x7F is allowed.
TEST(controlCharactersAreRemoved, WriteBytes)
{
    for (int i = 0; i < 0x20; ++i)
    {
        const char c = static_cast<char>(i);
        std::string attribute;
        std::string text;
        switch (c)
        {
        case '\t':
            attribute = "&#09;";
            text = c;
            break;
        case '\n':
            attribute = "&#10;";
            text = c;
            break;
        case '\r':
            attribute = "&#13;";
            text = c;
            break;
        default:
            break;
        }
        CAPTURE(i);
        CHECK_BYTES(writeBytesFieldLine("a" + attribute + "z", "a" + text + "z"),
                    writeBytesField(std::string{"a"} + c + "z"));
        CHECK_BYTES("    <work-title>a" + text + "z</work-title>\n", writeBytesWorkTitle(std::string{"a"} + c + "z"));
    }
    CHECK_BYTES(writeBytesFieldLine("a\x7Fz", "a\x7Fz"), writeBytesField("a\x7Fz"));
}

T_END

// An element whose text loses every character is written like one whose text was empty.
TEST(textThatBecomesEmpty, WriteBytes)
{
    const std::string expected = "      <miscellaneous-field name=\"\" />\n";
    CHECK_BYTES(expected, writeBytesField(""));
    CHECK_BYTES(expected, writeBytesField("\x01\x02"));
}

T_END

// Characters outside of ASCII are written as UTF-8, never as character references: a Latin letter, a
// musical symbol, a lyric undertie and a C1 control character.
TEST(validUtf8IsCopied, WriteBytes)
{
    const std::string text = "caf\xC3\xA9 \xF0\x9D\x84\x9E \xE2\x80\xBF \xC2\x85";
    CHECK_BYTES(writeBytesFieldLine(text, text), writeBytesField(text));
}

T_END

// Apart from the control characters above, mx does not check that XML allows each character, and it
// does not check that a string is valid UTF-8. The documents it writes for these strings are not
// well-formed.
TEST(invalidUtf8IsCopied, WriteBytes)
{
    const std::vector<std::string> texts = {
        "\xFF",         // never appears in UTF-8
        "\xC3",         // the first byte of a character, without the second
        "\xED\xA0\x80", // a surrogate, U+D800
        "\xEF\xBF\xBE", // U+FFFE, which XML does not allow
    };
    for (const auto &text : texts)
    {
        CHECK_BYTES(writeBytesFieldLine("a" + text + "z", "a" + text + "z"), writeBytesField("a" + text + "z"));
        CHECK_BYTES(writeBytesFieldLine(text, text), writeBytesField(text));
    }
}

T_END

// Text that looks like XML is still text.
TEST(markupInAStringIsEscaped, WriteBytes)
{
    const std::string expected =
        R"(      <miscellaneous-field name="]]>">]]&gt;</miscellaneous-field>
      <miscellaneous-field name="&lt;!-- x -->">&lt;!-- x --&gt;</miscellaneous-field>
      <miscellaneous-field name="&lt;?pi?>">&lt;?pi?&gt;</miscellaneous-field>
      <miscellaneous-field name="&amp;amp;">&amp;amp;</miscellaneous-field>
      <miscellaneous-field name="&amp;#65;">&amp;#65;</miscellaneous-field>
)";
    CHECK_BYTES(expected, writeBytesFields({{"]]>", "]]>"},
                                            {"<!-- x -->", "<!-- x -->"},
                                            {"<?pi?>", "<?pi?>"},
                                            {"&amp;", "&amp;"},
                                            {"&#65;", "&#65;"}}));
}

T_END

TEST(spacesAreKept, WriteBytes)
{
    CHECK_BYTES(writeBytesFieldLine("  a  b  ", "  a  b  "), writeBytesField("  a  b  "));
    CHECK_BYTES(writeBytesFieldLine("   ", "   "), writeBytesField("   "));
}

T_END

// The writer collects its output in a buffer of a few thousand bytes. A string that is longer than the
// buffer takes a different path through it.
TEST(longStrings, WriteBytes)
{
    std::string text;
    for (int i = 0; i < 40000; ++i)
    {
        text += static_cast<char>('a' + i % 26);
    }
    CHECK_BYTES(writeBytesFieldLine(text, text), writeBytesField(text));
}

T_END

// Each repeat adds an odd number of bytes to the output, 25 in the attribute value and 19 in the
// text, so the end of the writer's buffer falls in a different place in the pattern each time, such as
// inside an escape or between the two bytes of a character.
TEST(longStringsWithEscapes, WriteBytes)
{
    std::string input;
    std::string attribute;
    std::string text;
    for (int i = 0; i < 4000; ++i)
    {
        input += "ab&<\"\xC3\xA9>\t";
        attribute += "ab&amp;&lt;&quot;\xC3\xA9>&#09;";
        text += "ab&amp;&lt;\"\xC3\xA9&gt;\t";
    }
    CHECK_BYTES(writeBytesFieldLine(attribute, text), writeBytesField(input));
}

T_END

// --- documents made from a ScoreData --------------------------------------------

TEST(emptyScore, WriteBytes)
{
    const std::string expected =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<!DOCTYPE score-partwise PUBLIC "-//Recordare//DTD MusicXML 4.0 Partwise//EN" "http://www.musicxml.org/dtds/partwise.dtd">
<score-partwise version="4.0">
  <part-list>
    <score-part id="X">
      <part-name />
    </score-part>
  </part-list>
  <part id="X">
    <measure number="" />
  </part>
</score-partwise>
)";
    CHECK_BYTES(expected, writeBytesOf(writeBytesUnstampedScore()));
}

T_END

TEST(timewiseScore, WriteBytes)
{
    auto score = writeBytesUnstampedScore();
    score.musicXmlType = "timewise";
    auto &part = score.parts.emplace_back();
    part.uniqueId = "P1";
    part.measures.emplace_back();

    const std::string expected =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<!DOCTYPE score-timewise PUBLIC "-//Recordare//DTD MusicXML 4.0 Timewise//EN" "http://www.musicxml.org/dtds/timewise.dtd">
<score-timewise version="4.0">
  <part-list>
    <score-part id="P1">
      <part-name />
    </score-part>
  </part-list>
  <measure number="1">
    <part id="P1">
      <attributes>
        <divisions>420</divisions>
      </attributes>
    </part>
  </measure>
</score-timewise>
)";
    CHECK_BYTES(expected, writeBytesOf(score));
}

T_END

// By default mx adds a <software> element that names itself and the commit it was built from.
TEST(stampedScore, WriteBytes)
{
    const std::string expected =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<!DOCTYPE score-partwise PUBLIC "-//Recordare//DTD MusicXML 4.0 Partwise//EN" "http://www.musicxml.org/dtds/partwise.dtd">
<score-partwise version="4.0">
  <identification>
    <encoding>
      <software>https://github.com/webern/mx version=SHA</software>
    </encoding>
  </identification>
  <part-list>
    <score-part id="X">
      <part-name />
    </score-part>
  </part-list>
  <part id="X">
    <measure number="" />
  </part>
</score-partwise>
)";
    CHECK_BYTES(expected, writeBytesMaskStamp(writeBytesOf(ScoreData{})));
}

T_END

NoteData writeBytesNote(int tick, DurationName name, int ticks, Step step, int octave)
{
    NoteData note;
    note.tickTimePosition = tick;
    note.durationData.durationName = name;
    note.durationData.durationTimeTicks = ticks;
    note.pitchData.step = step;
    note.pitchData.octave = octave;
    return note;
}

NoteData writeBytesRest(int tick, DurationName name, int ticks)
{
    NoteData note;
    note.isRest = true;
    note.tickTimePosition = tick;
    note.durationData.durationName = name;
    note.durationData.durationTimeTicks = ticks;
    return note;
}

ClefData writeBytesClef(ClefSymbol symbol, int line, int tick)
{
    ClefData clef;
    clef.symbol = symbol;
    clef.line = line;
    clef.isOctaveChangeSpecified = false;
    clef.tickTimePosition = tick;
    return clef;
}

// The first measure of the choir: two voices, a slur, a lyric, a tie from a chord, and directions.
MeasureData writeBytesChoirMeasureOne()
{
    MeasureData measure;
    measure.number = "1";
    measure.timeSignature = TimeChoice{TimeSignatureData{"4", "4"}};
    measure.timeSignature.isImplicit = false;
    KeyData key;
    key.fifths = 1;
    key.mode = KeyMode::major;
    measure.keys.push_back(key);

    auto &staff = measure.staves.emplace_back();
    staff.clefs.push_back(writeBytesClef(ClefSymbol::g, 2, 0));

    DirectionData tempo;
    tempo.placement = Placement::above;
    WordsData words;
    words.text = "Andante & dolce";
    words.fontData.fontFamily = {"Edwin \"Text\"", "serif"};
    words.fontData.style = FontStyle::italic;
    words.fontData.sizeType = FontSizeType::point;
    words.fontData.sizePoint = 10.5;
    tempo.directionTypes.emplace_back(std::vector<WordsChoice>{WordsChoice{words}});
    tempo.isSoundDataSpecified = true;
    tempo.soundData.tempo = 72.5;
    staff.directions.push_back(tempo);

    DirectionData dynamic;
    dynamic.placement = Placement::below;
    dynamic.directionTypes.emplace_back(MarkData{StandardDynamic::mf});
    staff.directions.push_back(dynamic);

    auto &upper = staff.voices[0].notes;
    auto note = writeBytesNote(0, DurationName::quarter, 18, Step::g, 5);
    note.durationData.durationDots = 1;
    note.positionData.isDefaultXSpecified = true;
    note.positionData.defaultX = 12.5;
    note.stem = Stem::up;
    note.noteAttachmentData.curveStarts.emplace_back(CurveType::slur);
    note.noteAttachmentData.curveStarts.back().number = SpannerNumber{1};
    LyricData lyric;
    lyric.text = "r\xC3\xAAve";
    lyric.verseNumber = "1";
    lyric.verseName = "Verse \"one\"";
    lyric.syllabic = LyricSyllabic::single;
    note.lyrics.push_back(lyric);
    upper.push_back(note);

    note = writeBytesNote(18, DurationName::eighth, 6, Step::f, 5);
    note.pitchData.alter = 1;
    note.stem = Stem::up;
    note.noteAttachmentData.curveStops.emplace_back(CurveType::slur);
    note.noteAttachmentData.curveStops.back().number = SpannerNumber{1};
    note.noteAttachmentData.marks.emplace_back(MarkType::staccato);
    upper.push_back(note);

    for (const auto &[step, octave] : {std::pair{Step::b, 4}, std::pair{Step::d, 5}})
    {
        note = writeBytesNote(24, DurationName::half, 24, step, octave);
        note.isChord = true;
        note.isTieStart = true;
        note.stem = Stem::up;
        upper.push_back(note);
    }

    auto &lower = staff.voices[1].notes;
    lower.push_back(writeBytesRest(0, DurationName::half, 24));
    note = writeBytesNote(24, DurationName::half, 24, Step::g, 4);
    note.stem = Stem::down;
    lower.push_back(note);
    return measure;
}

// The second measure of the choir: the end of the ties, a beamed triplet and a repeat.
MeasureData writeBytesChoirMeasureTwo()
{
    MeasureData measure;
    measure.number = "2";
    measure.timeSignature = TimeChoice{TimeSignatureData{"4", "4"}};
    auto &notes = measure.staves.emplace_back().voices[0].notes;
    for (const auto &[step, octave] : {std::pair{Step::b, 4}, std::pair{Step::d, 5}})
    {
        auto note = writeBytesNote(0, DurationName::quarter, 12, step, octave);
        note.isChord = true;
        note.isTieStop = true;
        notes.push_back(note);
    }

    constexpr std::array beams = {Beam::begin, Beam::extend, Beam::end};
    constexpr std::array steps = {Step::c, Step::d, Step::e};
    for (int i = 0; i < 3; ++i)
    {
        const auto index = static_cast<size_t>(i);
        auto note = writeBytesNote(12 + 4 * i, DurationName::eighth, 4, steps.at(index), 5);
        note.durationData.timeModificationActualNotes = 3;
        note.durationData.timeModificationNormalNotes = 2;
        note.beams.emplace_back(beams.at(index));
        notes.push_back(note);
    }
    TupletStart start;
    start.number = SpannerNumber{1};
    start.actualNumber = 3;
    start.actualDurationName = DurationName::eighth;
    start.normalNumber = 2;
    start.normalDurationName = DurationName::eighth;
    start.bracket = Bool::yes;
    notes.at(2).noteAttachmentData.tupletStarts.push_back(start);
    TupletStop stop;
    stop.number = SpannerNumber{1};
    notes.at(4).noteAttachmentData.tupletStops.push_back(stop);

    auto natural = writeBytesNote(24, DurationName::quarter, 12, Step::f, 5);
    natural.pitchData.accidental = Accidental::natural;
    notes.push_back(natural);
    notes.push_back(writeBytesRest(36, DurationName::quarter, 12));

    BarlineData barline;
    barline.tickTimePosition = TICK_TIME_INFINITY;
    barline.location = HorizontalAlignment::right;
    barline.barlineType = BarlineType::lightHeavy;
    barline.repeat = true;
    barline.repeatDirection = RepeatDirection::backward;
    measure.barlines.push_back(barline);
    return measure;
}

// A cello part of two measures, with a change of clef in the middle of the second.
PartData writeBytesCello()
{
    PartData part;
    part.uniqueId = "P2";
    part.name = "Violoncello";
    part.abbreviation = "Vc.";
    part.instrumentData.uniqueId = "P2-I1";
    part.instrumentData.name = "Violoncello";
    part.instrumentData.soundID = SoundID::stringsCello;
    part.instrumentData.midiData.channel = 2;
    part.instrumentData.midiData.program = 43;

    auto &first = part.measures.emplace_back();
    first.number = "1";
    first.timeSignature = TimeChoice{TimeSignatureData{"4", "4"}};
    first.timeSignature.isImplicit = false;
    KeyData key;
    key.fifths = 1;
    key.mode = KeyMode::major;
    first.keys.push_back(key);
    auto &firstStaff = first.staves.emplace_back();
    firstStaff.clefs.push_back(writeBytesClef(ClefSymbol::f, 4, 0));
    firstStaff.voices[0].notes.push_back(writeBytesNote(0, DurationName::whole, 48, Step::g, 2));

    auto &second = part.measures.emplace_back();
    second.number = "2";
    second.timeSignature = TimeChoice{TimeSignatureData{"4", "4"}};
    auto &secondStaff = second.staves.emplace_back();
    secondStaff.clefs.push_back(writeBytesClef(ClefSymbol::c, 4, 24));
    secondStaff.voices[0].notes.push_back(writeBytesNote(0, DurationName::half, 24, Step::d, 3));
    secondStaff.voices[0].notes.push_back(writeBytesNote(24, DurationName::half, 24, Step::b, 3));
    return part;
}

// A small score for choir and cello that uses the most common parts of MusicXML.
ScoreData writeBytesCompleteScore()
{
    auto score = writeBytesUnstampedScore();
    score.ticksPerQuarter = 12;
    score.workTitle = "Night & Day";
    score.workNumber = "Op. 1";
    score.movementTitle = "Prelude";
    score.composer = "A. Composer";
    score.copyright = "\xC2\xA9 2026 A. Composer";
    score.copyrightType = "music & \"words\"";
    score.encoding.encoder = "An Encoder";
    score.encoding.software.emplace_back("Notation Program 1.0");
    score.encoding.miscellaneousFields.emplace_back("edition", "first");

    PageTextData title;
    title.text = "Night & Day";
    title.pageNumber = 1;
    title.creditTypes = {"title"};
    title.justify = HorizontalAlignment::center;
    title.positionData.isDefaultXSpecified = true;
    title.positionData.defaultX = 600.25;
    title.positionData.isDefaultYSpecified = true;
    title.positionData.defaultY = 1500;
    title.fontData.sizeType = FontSizeType::point;
    title.fontData.sizePoint = 24;
    score.pageTextItems.push_back(title);

    PartGroupData group;
    group.firstPartIndex = 0;
    group.lastPartIndex = 1;
    group.number = 1;
    group.name = "Ensemble";
    group.bracketType = BracketType::bracket;
    group.groupBarline = GroupBarline::yes;
    score.partGroups.push_back(group);

    auto &choir = score.parts.emplace_back();
    choir.uniqueId = "P1";
    choir.name = "Choir";
    choir.abbreviation = "Ch.";
    choir.instrumentData.uniqueId = "P1-I1";
    choir.instrumentData.name = "Choir";
    choir.instrumentData.soundID = SoundID::voiceVocals;
    choir.instrumentData.midiData.channel = 1;
    choir.instrumentData.midiData.program = 53;
    choir.measures.push_back(writeBytesChoirMeasureOne());
    choir.measures.push_back(writeBytesChoirMeasureTwo());

    score.parts.push_back(writeBytesCello());
    return score;
}

// The expected document is a file, so that it can be read as MusicXML. When mx is changed on purpose
// to write something else, copy the written file that the failure names over the golden file, and
// review the difference.
TEST(completeScore, WriteBytes)
{
    Diagnostics diagnostics;
    const auto document = fromScore(writeBytesCompleteScore(), diagnostics);
    REQUIRE(document.ok());
    CHECK(diagnostics.all().empty());
    const auto actual = writeBytesOf(document.value());

    const std::string goldenPath =
        std::string{MX_REPO_ROOT_PATH} + "/src/private/mxtest/api/golden/complete-score.musicxml";
    const std::string actualPath = mxtest::getTestOutputFullDirectoryPath() + "complete-score.musicxml";
    const auto expected = writeBytesReadFile(goldenPath);
    if (expected != actual)
    {
        std::ofstream{actualPath, std::ios::binary} << actual;
    }
    INFO("golden file:  " << goldenPath);
    INFO("written file: " << actualPath);
    CHECK_BYTES(expected, actual);
}

T_END

// A large document with many kinds of notation, checked by its size and hash. Its strings are short and
// do not need escapes; longStrings and longStringsWithEscapes cover those.
TEST(generatedScore, WriteBytes)
{
    const auto actual = writeBytesOf(mxbench::makeGeneratedScore(mxbench::kPinnedScoreParameters));
    const std::string actualPath = mxtest::getTestOutputFullDirectoryPath() + "generated-score.musicxml";
    if (actual.size() != mxbench::kPinnedScoreSize || mxbench::generatedScoreHash(actual) != mxbench::kPinnedScoreHash)
    {
        std::ofstream{actualPath, std::ios::binary} << actual;
    }
    INFO("written file: " << actualPath);
    CHECK_EQUAL(mxbench::kPinnedScoreSize, actual.size());
    CHECK_EQUAL(mxbench::kPinnedScoreHash, mxbench::generatedScoreHash(actual));
}

T_END

TEST(writingTwiceGivesTheSameBytes, WriteBytes)
{
    const auto document = fromScore(writeBytesCompleteScore());
    REQUIRE(document.ok());
    const auto first = writeBytesOf(document.value());
    CHECK_BYTES(first, writeBytesOf(document.value()));
}

T_END

// --- documents that were read -----------------------------------------------------

// The rest of a score with one part and one measure, as it is in the source document.
constexpr const char *const kWriteBytesSourceBody =
    R"(<part-list><score-part id="P1"><part-name>A</part-name></score-part></part-list>)"
    R"(<part id="P1"><measure number="1"/></part>)";

// How mx writes it.
constexpr const char *const kWriteBytesWrittenBody = R"(  <part-list>
    <score-part id="P1">
      <part-name>A</part-name>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1" />
  </part>
</score-partwise>
)";

constexpr const char *const kWriteBytesPartwiseProlog =
    R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<!DOCTYPE score-partwise PUBLIC "-//Recordare//DTD MusicXML 4.0 Partwise//EN" "http://www.musicxml.org/dtds/partwise.dtd">
)";

// What mx adds to a document that does not have an <identification>.
constexpr const char *const kWriteBytesStamp = R"(  <identification>
    <encoding>
      <software>https://github.com/webern/mx version=SHA</software>
    </encoding>
  </identification>
)";

// The version goes after the attributes that the root element already has.
TEST(rootWithoutVersion, WriteBytes)
{
    const auto xml = std::string{R"(<score-partwise xmlns:xlink="http://www.w3.org/1999/xlink" xmlns:foo="urn:foo">)"} +
                     kWriteBytesSourceBody + "</score-partwise>";
    const auto expected =
        std::string{kWriteBytesPartwiseProlog} +
        R"(<score-partwise xmlns:xlink="http://www.w3.org/1999/xlink" xmlns:foo="urn:foo" version="4.0">)" + "\n" +
        kWriteBytesStamp + kWriteBytesWrittenBody;
    CHECK_BYTES(expected, writeBytesRewritten(xml));
}

T_END

// A version that is there is replaced by the version mx writes, and goes first.
TEST(rootWithAnOlderVersion, WriteBytes)
{
    const auto xml =
        std::string{
            R"(<score-partwise xmlns:xlink="http://www.w3.org/1999/xlink" version="3.1" xmlns:foo="urn:a&amp;b">)"} +
        kWriteBytesSourceBody + "</score-partwise>";
    const auto expected =
        std::string{kWriteBytesPartwiseProlog} +
        R"(<score-partwise version="4.0" xmlns:xlink="http://www.w3.org/1999/xlink" xmlns:foo="urn:a&amp;b">)" + "\n" +
        kWriteBytesStamp + kWriteBytesWrittenBody;
    CHECK_BYTES(expected, writeBytesRewritten(xml));
}

T_END

// mx's own <software> element from an earlier write is replaced, and the new one goes last.
TEST(earlierStampIsReplaced, WriteBytes)
{
    const auto xml = std::string{R"(<score-partwise version="4.0"><identification><encoding>)"
                                 R"(<software>https://github.com/webern/mx version=old</software>)"
                                 R"(<software>Other</software><encoding-date>2020-01-02</encoding-date>)"
                                 R"(</encoding></identification>)"} +
                     kWriteBytesSourceBody + "</score-partwise>";
    const auto expected = std::string{kWriteBytesPartwiseProlog} + R"(<score-partwise version="4.0">
  <identification>
    <encoding>
      <software>Other</software>
      <encoding-date>2020-01-02</encoding-date>
      <software>https://github.com/webern/mx version=SHA</software>
    </encoding>
  </identification>
)" + kWriteBytesWrittenBody;
    CHECK_BYTES(expected, writeBytesRewritten(xml));
}

T_END

// An <encoding> that mx adds goes where the MusicXML schema wants it.
TEST(stampWithoutEncoding, WriteBytes)
{
    const auto xml = std::string{R"(<score-partwise version="4.0"><work><work-title>T</work-title></work>)"
                                 R"(<identification><rights>R</rights><source>S</source><miscellaneous>)"
                                 R"(<miscellaneous-field name="k">v</miscellaneous-field>)"
                                 R"(</miscellaneous></identification>)"} +
                     kWriteBytesSourceBody + "</score-partwise>";
    const auto expected = std::string{kWriteBytesPartwiseProlog} + R"(<score-partwise version="4.0">
  <work>
    <work-title>T</work-title>
  </work>
  <identification>
    <rights>R</rights>
    <encoding>
      <software>https://github.com/webern/mx version=SHA</software>
    </encoding>
    <source>S</source>
    <miscellaneous>
      <miscellaneous-field name="k">v</miscellaneous-field>
    </miscellaneous>
  </identification>
)" + kWriteBytesWrittenBody;
    CHECK_BYTES(expected, writeBytesRewritten(xml));
}

T_END

// So does an <identification> that mx adds.
TEST(stampWithoutIdentification, WriteBytes)
{
    const auto xml = std::string{R"(<score-partwise version="4.0"><movement-title>M</movement-title><defaults/>)"} +
                     kWriteBytesSourceBody + "</score-partwise>";
    const auto expected = std::string{kWriteBytesPartwiseProlog} +
                          "<score-partwise version=\"4.0\">\n  <movement-title>M</movement-title>\n" +
                          kWriteBytesStamp + "  <defaults />\n" + kWriteBytesWrittenBody;
    CHECK_BYTES(expected, writeBytesRewritten(xml));
}

T_END

// Two parts with the same id. The second <score-part> gets a new one. Each <part> refers to an id and
// does not define one, so both keep P1. The read reports the repeated id, and so does the write.
TEST(repeatedIdIsRenamed, WriteBytes)
{
    const std::string xml =
        R"(<score-partwise version="4.0"><part-list>)"
        R"(<score-part id="P1"><part-name>A</part-name></score-part>)"
        R"(<score-part id="P1"><part-name>B</part-name></score-part></part-list>)"
        R"(<part id="P1"><measure number="1"/></part><part id="P1"><measure number="1"/></part></score-partwise>)";
    const auto expected = std::string{kWriteBytesPartwiseProlog} + "<score-partwise version=\"4.0\">\n" +
                          kWriteBytesStamp + R"(  <part-list>
    <score-part id="P1">
      <part-name>A</part-name>
    </score-part>
    <score-part id="P1-2">
      <part-name>B</part-name>
    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1" />
  </part>
  <part id="P1">
    <measure number="1" />
  </part>
</score-partwise>
)";
    Diagnostics readDiagnostics;
    Diagnostics writeDiagnostics;
    CHECK_BYTES(expected, writeBytesRewritten(xml, readDiagnostics, writeDiagnostics));
    REQUIRE(readDiagnostics.all().size() == 1);
    CHECK(readDiagnostics.all()[0].code == DiagnosticCode::duplicateId);
    REQUIRE(writeDiagnostics.all().size() == 1);
    CHECK(writeDiagnostics.all()[0].code == DiagnosticCode::duplicateId);
}

T_END

// Comments and processing instructions are not kept. A CDATA section, a character reference and an
// entity are written as the characters they stand for. mx does not know &unknown;, so it keeps it as
// text.
TEST(sourceSpellingsAreNotKept, WriteBytes)
{
    const std::string xml = R"(<?xml version="1.0"?><!-- c --><?pi x?><score-partwise version="4.0"><!-- c -->)"
                            R"(<work><work-title><![CDATA[a<b&c]]></work-title></work><part-list><score-part id="P1">)"
                            R"(<part-name>A &#169; &amp; &quot;q&quot; &apos;s&apos; &#x1D11E; &unknown;</part-name>)"
                            R"(</score-part></part-list><part id="P1">)"
                            R"(<measure number="1" text="a&#9;b&#10;c&quot;d&apos;e&gt;f"/></part></score-partwise>)";
    const auto expected = std::string{kWriteBytesPartwiseProlog} + R"(<score-partwise version="4.0">
  <work>
    <work-title>a&lt;b&amp;c</work-title>
  </work>
)" + kWriteBytesStamp + R"(  <part-list>
    <score-part id="P1">
)" + "      <part-name>A \xC2\xA9 &amp; \"q\" 's' \xF0\x9D\x84\x9E &amp;unknown;</part-name>\n" +
                          R"(    </score-part>
  </part-list>
  <part id="P1">
    <measure number="1" text="a&#09;b&#10;c&quot;d'e>f" />
  </part>
</score-partwise>
)";
    CHECK_BYTES(expected, writeBytesRewritten(xml));
}

T_END

TEST(timewiseDocument, WriteBytes)
{
    const std::string xml =
        R"(<score-timewise version="2.0"><part-list><score-part id="P1"><part-name>A</part-name></score-part>)"
        R"(</part-list><measure number="1"><part id="P1"/></measure></score-timewise>)";
    const std::string expected =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<!DOCTYPE score-timewise PUBLIC "-//Recordare//DTD MusicXML 4.0 Timewise//EN" "http://www.musicxml.org/dtds/timewise.dtd">
<score-timewise version="4.0">
  <identification>
    <encoding>
      <software>https://github.com/webern/mx version=SHA</software>
    </encoding>
  </identification>
  <part-list>
    <score-part id="P1">
      <part-name>A</part-name>
    </score-part>
  </part-list>
  <measure number="1">
    <part id="P1" />
  </measure>
</score-timewise>
)";
    CHECK_BYTES(expected, writeBytesRewritten(xml));
}

T_END

// --- destinations that fail ---------------------------------------------------------

// Accepts a number of bytes and then refuses the rest, as a full disk would. It takes the part of a
// chunk that still fits, so what it receives does not depend on the size of the writer's chunks.
class WriteBytesLimitedBuffer : public std::streambuf
{
  public:
    explicit WriteBytesLimitedBuffer(size_t limit) : myReceived{}, myLimit{limit}
    {
    }

    const std::string &received() const
    {
        return myReceived;
    }

  protected:
    int_type overflow(int_type c) override
    {
        if (traits_type::eq_int_type(c, traits_type::eof()) || myReceived.size() >= myLimit)
        {
            return traits_type::eof();
        }
        myReceived.push_back(traits_type::to_char_type(c));
        return c;
    }

    std::streamsize xsputn(const char *bytes, std::streamsize count) override
    {
        const auto accepted = std::min(myLimit - myReceived.size(), static_cast<size_t>(count));
        myReceived.append(bytes, accepted);
        return static_cast<std::streamsize>(accepted);
    }

  private:
    std::string myReceived;
    size_t myLimit;
};

MusicXml writeBytesDocument()
{
    auto document = fromScore(mxbench::makeGeneratedScore({2, 4}));
    REQUIRE(document.ok());
    return std::move(document).value();
}

// Accepts every byte and fails only when it is flushed, as a buffered file on a full disk would.
class WriteBytesUnsyncableBuffer : public std::stringbuf
{
  protected:
    int sync() override
    {
        return -1;
    }
};

void writeBytesCheckStreamFailed(const Result<void> &result)
{
    REQUIRE(!result.ok());
    CHECK(result.error().code == ResultCode::ioError);
    CHECK_EQUAL("writeToStream: could not write to the stream", result.error().message);
}

TEST(streamThatHasAlreadyFailed, WriteBytes)
{
    std::ostringstream stream;
    stream.setstate(std::ios_base::badbit);
    const auto result = writeBytesDocument().writeToStream(stream);
    writeBytesCheckStreamFailed(result);
    CHECK(stream.str().empty());
    CHECK(stream.bad());
}

T_END

// What arrived before the failure is the beginning of the document.
TEST(streamThatFailsDuringTheWrite, WriteBytes)
{
    const auto document = writeBytesDocument();
    const auto complete = writeBytesOf(document);
    REQUIRE(complete.size() > 20000);
    for (const size_t limit : std::initializer_list<size_t>{0, 1, 100, 2047, 2048, 5000, 20000, complete.size() - 1})
    {
        CAPTURE(limit);
        WriteBytesLimitedBuffer buffer{limit};
        std::ostream stream{&buffer};
        const auto result = document.writeToStream(stream);
        writeBytesCheckStreamFailed(result);
        CHECK(stream.bad());
        CHECK(complete.starts_with(buffer.received()));
        CHECK_EQUAL(limit, buffer.received().size());
    }
}

T_END

TEST(streamThatFailsOnlyWhenFlushed, WriteBytes)
{
    const auto document = writeBytesDocument();
    for (const auto exceptions : {std::ios_base::goodbit, std::ios_base::badbit})
    {
        CAPTURE(exceptions);
        WriteBytesUnsyncableBuffer buffer;
        std::ostream stream{&buffer};
        stream.exceptions(exceptions);
        const auto result = document.writeToStream(stream);
        writeBytesCheckStreamFailed(result);
        CHECK_BYTES(writeBytesOf(document), buffer.str());
    }
}

T_END

// When the caller asked the stream to throw, the exception does not leave writeToStream.
TEST(streamThatThrows, WriteBytes)
{
    WriteBytesLimitedBuffer buffer{0};
    std::ostream stream{&buffer};
    stream.exceptions(std::ios_base::badbit | std::ios_base::failbit);
    const auto result = writeBytesDocument().writeToStream(stream);
    writeBytesCheckStreamFailed(result);
    CHECK(buffer.received().empty());
}

T_END

TEST(fileInADirectoryThatDoesNotExist, WriteBytes)
{
    const auto directory = mxtest::getTestOutputFullDirectoryPath() + "writeBytesMissingDirectory";
    const auto path = directory + "/score.musicxml";
    REQUIRE(!std::filesystem::exists(directory));
    const auto result = writeBytesDocument().writeToFile(path);
    REQUIRE(!result.ok());
    CHECK(result.error().code == ResultCode::ioError);
    CHECK_EQUAL("writeToFile: could not write '" + path + "'", result.error().message);
    CHECK(!std::filesystem::exists(directory));
}

T_END

TEST(pathThatIsNotAFile, WriteBytes)
{
    const auto document = writeBytesDocument();
    for (const auto &path : {std::string{}, mxtest::getTestOutputFullDirectoryPath()})
    {
        CAPTURE(path);
        const auto result = document.writeToFile(path);
        REQUIRE(!result.ok());
        CHECK(result.error().code == ResultCode::ioError);
        CHECK_EQUAL("writeToFile: could not write '" + path + "'", result.error().message);
    }
}

T_END

// A file gets the same bytes as a stream, with line feeds and not CRLF on every platform.
TEST(fileHasTheSameBytesAsAStream, WriteBytes)
{
    const auto document = fromScore(writeBytesCompleteScore());
    REQUIRE(document.ok());
    const auto path = mxtest::getTestOutputFullDirectoryPath() + "writeBytesNewFile.musicxml";
    std::filesystem::remove(path);
    REQUIRE(document.value().writeToFile(path).ok());
    CHECK_BYTES(writeBytesOf(document.value()), writeBytesReadFile(path));
    std::filesystem::remove(path);
}

T_END

// writeToFile makes the same changes to a document that was read as writeToStream does: it states the
// version, adds the <software> element, and renames and reports the repeated id.
TEST(fileOfADocumentThatWasRead, WriteBytes)
{
    std::istringstream in{R"(<score-partwise version="3.1"><part-list>)"
                          R"(<score-part id="P1"><part-name>A</part-name></score-part>)"
                          R"(<score-part id="P1"><part-name>B</part-name></score-part></part-list>)"
                          R"(<part id="P1"><measure number="1"/></part></score-partwise>)"};
    const auto document = MusicXml::fromStream(in);
    REQUIRE(document.ok());

    Diagnostics streamDiagnostics;
    std::ostringstream stream;
    REQUIRE(document.value().writeToStream(stream, streamDiagnostics).ok());
    REQUIRE(stream.str().find(R"(<score-partwise version="4.0">)") != std::string::npos);
    REQUIRE(stream.str().find("<software>https://github.com/webern/mx version=") != std::string::npos);
    REQUIRE(stream.str().find(R"(<score-part id="P1-2">)") != std::string::npos);

    const auto path = mxtest::getTestOutputFullDirectoryPath() + "writeBytesReadDocument.musicxml";
    std::filesystem::remove(path);
    Diagnostics fileDiagnostics;
    REQUIRE(document.value().writeToFile(path, fileDiagnostics).ok());
    CHECK_BYTES(stream.str(), writeBytesReadFile(path));
    std::filesystem::remove(path);

    for (const auto *diagnostics : {&streamDiagnostics, &fileDiagnostics})
    {
        REQUIRE(diagnostics->all().size() == 1);
        CHECK(diagnostics->all()[0].code == DiagnosticCode::duplicateId);
    }
}

T_END

// Linux has a file that can be opened and is always full. The small document fits in the C library's
// buffer, so it fails only when the file is flushed; the large one fails earlier.
TEST(fileOnAFullDisk, WriteBytes)
{
    const std::string path = "/dev/full";
    if (!std::filesystem::exists(path))
    {
        return;
    }
    const auto small = fromScore(writeBytesUnstampedScore());
    REQUIRE(small.ok());
    const auto large = writeBytesDocument();
    for (const auto *document : {&small.value(), &large})
    {
        const auto result = document->writeToFile(path);
        REQUIRE(!result.ok());
        CHECK(result.error().code == ResultCode::ioError);
        CHECK_EQUAL("writeToFile: could not write '" + path + "'", result.error().message);

        std::ofstream stream{path, std::ios::binary};
        REQUIRE(stream.good());
        writeBytesCheckStreamFailed(document->writeToStream(stream));
    }
}

T_END

// Nothing is left of a longer file that was there before.
TEST(fileIsReplaced, WriteBytes)
{
    const auto document = fromScore(writeBytesCompleteScore());
    REQUIRE(document.ok());
    const auto expected = writeBytesOf(document.value());
    const auto path = mxtest::getTestOutputFullDirectoryPath() + "writeBytesExistingFile.musicxml";
    std::ofstream{path, std::ios::binary} << std::string(expected.size() * 2, 'x');
    REQUIRE(writeBytesReadFile(path).size() == expected.size() * 2);
    REQUIRE(document.value().writeToFile(path).ok());
    CHECK_BYTES(expected, writeBytesReadFile(path));
    std::filesystem::remove(path);
}

T_END

#endif
