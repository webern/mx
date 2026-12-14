// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxbench/SelfTest.h"

#include "mx/api/Diagnostics.h"
#include "mx/api/MusicXml.h"
#include "mx/xml/Xml.h"
#include "mxbench/AllocationCounter.h"
#include "mxbench/AllocationStacks.h"
#include "mxbench/GeneratedScore.h"
#include "mxbench/Json.h"
#include "mxbench/Steps.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <new>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace mxbench
{

// Pointers are stored here so the compiler cannot remove an allocation and
// its delete as a pair.
void *volatile gSelfTestSink = nullptr;

void *selfTestKeep(void *block)
{
    gSelfTestSink = block;
    return block;
}

// A small score with two parts, chords, beams, a slur and a direction.
constexpr const char *kSelfTestMusicXml = R"(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<!DOCTYPE score-partwise PUBLIC "-//Recordare//DTD MusicXML 4.0 Partwise//EN" "http://www.musicxml.org/dtds/partwise.dtd">
<score-partwise version="4.0">
  <part-list>
    <score-part id="P1"><part-name>Flute</part-name></score-part>
    <score-part id="P2"><part-name>Piano</part-name></score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes>
        <divisions>2</divisions>
        <key><fifths>-1</fifths></key>
        <time><beats>4</beats><beat-type>4</beat-type></time>
        <clef><sign>G</sign><line>2</line></clef>
      </attributes>
      <direction placement="above">
        <direction-type><words>Allegro</words></direction-type>
        <sound tempo="120"/>
      </direction>
      <note><pitch><step>F</step><octave>5</octave></pitch><duration>1</duration><type>eighth</type>
        <beam number="1">begin</beam><notations><slur type="start" number="1"/></notations></note>
      <note><pitch><step>G</step><octave>5</octave></pitch><duration>1</duration><type>eighth</type>
        <beam number="1">end</beam><notations><slur type="stop" number="1"/></notations></note>
      <note><pitch><step>A</step><octave>5</octave></pitch><duration>2</duration><type>quarter</type></note>
      <note><rest/><duration>4</duration><type>half</type></note>
    </measure>
  </part>
  <part id="P2">
    <measure number="1">
      <attributes>
        <divisions>2</divisions>
        <key><fifths>-1</fifths></key>
        <time><beats>4</beats><beat-type>4</beat-type></time>
        <clef><sign>F</sign><line>4</line></clef>
      </attributes>
      <note><pitch><step>F</step><octave>3</octave></pitch><duration>8</duration><type>whole</type></note>
      <note><chord/><pitch><step>A</step><octave>3</octave></pitch><duration>8</duration><type>whole</type></note>
      <note><chord/><pitch><step>C</step><octave>4</octave></pitch><duration>8</duration><type>whole</type></note>
    </measure>
  </part>
</score-partwise>
)";

class SelfTestReport
{
  public:
    void check(bool passed, const std::string &name)
    {
        std::cout << (passed ? "pass  " : "FAIL  ") << name << '\n';
        if (!passed)
        {
            ++m_failures;
        }
    }

    // Compares every total with what is expected.
    void checkTotals(const AllocationTotals &actual, const AllocationTotals &expected, const std::string &name)
    {
        const bool passed =
            actual.allocations == expected.allocations && actual.allocatedBytes == expected.allocatedBytes &&
            actual.peakLiveBytes == expected.peakLiveBytes && actual.retainedBytes == expected.retainedBytes;
        check(passed, name);
        if (!passed)
        {
            std::cout << "      expected " << describe(expected) << "\n      actual   " << describe(actual) << '\n';
        }
    }

    int failures() const
    {
        return m_failures;
    }

    static std::string describe(const AllocationTotals &totals)
    {
        return "allocations=" + std::to_string(totals.allocations) +
               " allocatedBytes=" + std::to_string(totals.allocatedBytes) +
               " peakLiveBytes=" + std::to_string(totals.peakLiveBytes) +
               " retainedBytes=" + std::to_string(totals.retainedBytes);
    }

  private:
    int m_failures = 0;
};

AllocationTotals selfTestTotals(std::uint64_t allocations, std::uint64_t allocatedBytes, std::uint64_t peakLiveBytes,
                                std::int64_t retainedBytes)
{
    AllocationTotals totals;
    totals.allocations = allocations;
    totals.allocatedBytes = allocatedBytes;
    totals.peakLiveBytes = peakLiveBytes;
    totals.retainedBytes = retainedBytes;
    return totals;
}

bool selfTestIsAligned(const void *block, std::size_t alignment)
{
    return reinterpret_cast<std::uintptr_t>(block) % alignment == 0;
}

void selfTestCounter(SelfTestReport &report)
{
    {
        AllocationScope scope;
        void *a = selfTestKeep(::operator new(10));
        void *b = selfTestKeep(::operator new(20));
        void *c = selfTestKeep(::operator new(30));
        ::operator delete(a);
        const AllocationTotals held = scope.finish();
        ::operator delete(b, 20);
        ::operator delete(c);
        const AllocationTotals freed = scope.finish();
        report.checkTotals(held, selfTestTotals(3, 60, 60, 50), "three allocations, one freed");
        report.checkTotals(freed, selfTestTotals(3, 60, 60, 0), "all three freed, sized and unsized");
    }
    {
        AllocationScope scope;
        void *a = selfTestKeep(::operator new(100));
        ::operator delete(a);
        void *b = selfTestKeep(::operator new(50));
        // Finished first: the order a call's arguments are evaluated in is not fixed,
        // and building the label allocates.
        const AllocationTotals totals = scope.finish();
        report.checkTotals(totals, selfTestTotals(2, 150, 100, 50), "peak is the high-water mark");
        ::operator delete(b);
    }
    {
        void *before = selfTestKeep(::operator new(1000));
        AllocationScope scope;
        ::operator delete(before);
        const AllocationTotals totals = scope.finish();
        report.checkTotals(totals, selfTestTotals(0, 0, 0, -1000), "freeing older memory makes retained negative");
    }
    {
        AllocationScope scope;
        void *a = selfTestKeep(::operator new[](40));
        void *b = selfTestKeep(::operator new[](24));
        ::operator delete[](a);
        ::operator delete[](b, 24);
        const AllocationTotals totals = scope.finish();
        report.checkTotals(totals, selfTestTotals(2, 64, 64, 0), "array forms");
    }
    {
        AllocationScope scope;
        void *a = selfTestKeep(::operator new(64, std::align_val_t{64}));
        void *b = selfTestKeep(::operator new(100, std::align_val_t{4096}));
        void *c = selfTestKeep(::operator new[](48, std::align_val_t{128}));
        const bool aligned = selfTestIsAligned(a, 64) && selfTestIsAligned(b, 4096) && selfTestIsAligned(c, 128);
        const AllocationTotals held = scope.finish();
        ::operator delete(a, std::align_val_t{64});
        ::operator delete(b, 100, std::align_val_t{4096});
        ::operator delete[](c, std::align_val_t{128});
        const AllocationTotals freed = scope.finish();
        report.check(aligned, "aligned forms return aligned blocks");
        report.checkTotals(held, selfTestTotals(3, 212, 212, 212), "aligned forms are counted");
        report.checkTotals(freed, selfTestTotals(3, 212, 212, 0), "aligned deletes, sized and unsized");
    }
    {
        AllocationScope scope;
        void *a = selfTestKeep(::operator new(32, std::nothrow));
        void *b = selfTestKeep(::operator new[](16, std::nothrow));
        void *c = selfTestKeep(::operator new(8, std::align_val_t{32}, std::nothrow));
        void *d = selfTestKeep(::operator new[](8, std::align_val_t{256}, std::nothrow));
        const bool usable = a && b && c && d && selfTestIsAligned(c, 32) && selfTestIsAligned(d, 256);
        const AllocationTotals held = scope.finish();
        ::operator delete(a, std::nothrow);
        ::operator delete[](b, std::nothrow);
        ::operator delete(c, std::align_val_t{32}, std::nothrow);
        ::operator delete[](d, std::align_val_t{256}, std::nothrow);
        const AllocationTotals freed = scope.finish();
        report.check(usable, "nothrow forms return usable blocks");
        report.checkTotals(held, selfTestTotals(4, 64, 64, 64), "nothrow forms are counted");
        report.checkTotals(freed, selfTestTotals(4, 64, 64, 0), "nothrow deletes");
    }
    {
        AllocationScope scope;
        auto *values = new std::uint64_t[5]{};
        selfTestKeep(values);
        delete[] values;
        const AllocationTotals totals = scope.finish();
        report.checkTotals(totals, selfTestTotals(1, 40, 40, 0), "new-expressions");
    }
    {
        // The string's buffer is allocated inside the standard library,
        // which has to call the counter too.
        AllocationScope scope;
        std::string text(100, 'x');
        selfTestKeep(text.data());
        const AllocationTotals held = scope.finish();
        report.check(held.allocations == 1 && held.allocatedBytes > 100 &&
                         held.retainedBytes == static_cast<std::int64_t>(held.allocatedBytes),
                     "the standard library's allocations are counted");
    }
    {
        void *uncounted = nullptr;
        AllocationScope scope;
        {
            UncountedAllocations pause;
            uncounted = selfTestKeep(::operator new(1000));
        }
        const AllocationTotals held = scope.finish();
        ::operator delete(uncounted);
        const AllocationTotals freed = scope.finish();
        report.checkTotals(held, selfTestTotals(0, 0, 0, 0), "uncounted allocations are not counted");
        report.checkTotals(freed, selfTestTotals(0, 0, 0, 0), "their deletes are not counted either");
    }
}

std::uint64_t gSelfTestObserverCalls = 0;
std::uint64_t gSelfTestObserverBytes = 0;

void selfTestObserver(std::size_t size)
{
    ++gSelfTestObserverCalls;
    gSelfTestObserverBytes += size;
    // Allocates with operator new, which must not call the observer again
    // or count the allocation.
    ::operator delete(selfTestKeep(::operator new(7)));
}

void selfTestObserverHook(SelfTestReport &report)
{
    gSelfTestObserverCalls = 0;
    gSelfTestObserverBytes = 0;
    setAllocationObserver(selfTestObserver);
    AllocationScope scope;
    void *a = selfTestKeep(::operator new(10));
    void *b = selfTestKeep(::operator new(20, std::align_val_t{64}));
    const AllocationTotals totals = scope.finish();
    setAllocationObserver(nullptr);
    ::operator delete(a);
    ::operator delete(b, std::align_val_t{64});
    report.check(gSelfTestObserverCalls == 2 && gSelfTestObserverBytes == 30,
                 "the observer sees each counted allocation once, with its size");
    report.checkTotals(totals, selfTestTotals(2, 30, 30, 30), "the observer's own allocations are not counted");
}

void selfTestXmlTree(SelfTestReport &report, bool xmlTreeCounted)
{
    if (!xmlTreeCounted)
    {
        std::cout << "skip  the XML tree's allocations (the XML backend is not pugixml)\n";
        return;
    }
    AllocationScope scope;
    AllocationTotals loaded;
    bool parsed = false;
    {
        mx::xml::Document document;
        parsed = static_cast<bool>(document.loadString(kSelfTestMusicXml));
        loaded = scope.finish();
    }
    const AllocationTotals destroyed = scope.finish();
    report.check(parsed, "pugixml parses the test score");
    report.check(loaded.allocations > 0 && loaded.retainedBytes > 0, "the XML tree's allocations are counted");
    report.check(destroyed.retainedBytes == 0, "the XML tree's frees are counted");
}

void selfTestStepsRepeat(SelfTestReport &report, const std::string &subjectName)
{
    Subject subject;
    std::string error;
    if (isGeneratedScoreName(subjectName))
    {
        if (!loadSubject(subjectName, "", subject, error))
        {
            report.check(false, "load " + subjectName + ": " + error);
            return;
        }
    }
    else
    {
        subject.name = subjectName;
        subject.text = kSelfTestMusicXml;
    }

    for (const StepId step : allSteps())
    {
        const PreparedStep prepared = PreparedStep::prepare(step, subject);
        const StepMeasurement first = measureStep(prepared, 1, nullptr);
        const StepMeasurement second = measureStep(prepared, 1, nullptr);
        const std::string name = subjectName + " " + std::string{stepName(step)};
        if (first.status != StepStatus::ok || second.status != StepStatus::ok)
        {
            report.check(false, name + " runs: " + (first.error.empty() ? second.error : first.error));
            continue;
        }
        report.check(first.allocations.allocations > 0, name + " allocates");
        report.checkTotals(second.allocations, first.allocations, name + " gives the same counts twice");
    }
}

// Writes a score as MusicXML, with the diagnostics of the write. Returns an
// empty string when it cannot be written.
std::string selfTestWrite(mx::api::ScoreData score, mx::api::Diagnostics &diagnostics)
{
    auto document = mx::api::fromScore(std::move(score), diagnostics);
    if (!document)
    {
        return {};
    }
    std::ostringstream out;
    if (!document.value().writeToStream(out, diagnostics))
    {
        return {};
    }
    return std::move(out).str();
}

// FNV-1a, a hash that is simple enough to be the same everywhere.
std::uint64_t selfTestHash(const std::string &text)
{
    std::uint64_t hash = 0xcbf29ce484222325ULL;
    for (const char c : text)
    {
        hash ^= static_cast<unsigned char>(c);
        hash *= 0x100000001b3ULL;
    }
    return hash;
}

bool selfTestNameRoundTrips(const GeneratedScoreParameters &parameters)
{
    const auto parsed = parseGeneratedScoreName(generatedScoreName(parameters));
    return parsed.has_value() && *parsed == parameters;
}

// Checks of the generated score: its name, that it is the same every time,
// and that mx writes it and reads it back without changing it.
void selfTestGeneratedScore(SelfTestReport &report)
{
    report.check(selfTestNameRoundTrips(GeneratedScoreParameters{}) && selfTestNameRoundTrips({1, 1}) &&
                     selfTestNameRoundTrips({70, 3}),
                 "a generated score's name reads back as its parameters");
    report.check(generatedScoreName({33, 18}) == "generated:parts=33,measures=18",
                 "a generated score's name has the documented form");
    report.check(!parseGeneratedScoreName("generated:") && !parseGeneratedScoreName("generated:parts=0,measures=1") &&
                     !parseGeneratedScoreName("generated:parts=2,") && !parseGeneratedScoreName("generated:size=3") &&
                     !parseGeneratedScoreName("parts=2,measures=2"),
                 "names that are not valid are refused");

    // 33 parts are one of each instrument, and 18 measures reach the second
    // section, where the meter, key and tempo change.
    const GeneratedScoreParameters parameters{33, 18};
    const mx::api::ScoreData score = makeGeneratedScore(parameters);
    report.check(score.parts.size() == 33 && score.getNumMeasures() == 18,
                 "the generated score has the parts and measures it was asked for");

    mx::api::Diagnostics firstDiagnostics;
    const std::string first = selfTestWrite(score, firstDiagnostics);
    mx::api::Diagnostics secondDiagnostics;
    const std::string second = selfTestWrite(makeGeneratedScore(parameters), secondDiagnostics);
    report.check(!first.empty(), "the generated score is written");
    report.check(first == second, "the same parameters give the same MusicXML");
    report.check(!firstDiagnostics.hasSeverityOrWorse(mx::api::Severity::warning),
                 "the generated score is written without warnings");
    for (const auto &diagnostic : firstDiagnostics.all())
    {
        std::cout << "      " << mx::api::formatDiagnostic(diagnostic) << '\n';
    }

    // Pinned so that a change to the generator, or to how mx writes it, is
    // noticed. Update both numbers when the change is intended.
    constexpr std::size_t expectedSize = 1017243;
    constexpr std::uint64_t expectedHash = 17006058603334970566ULL;
    const bool pinned = first.size() == expectedSize && selfTestHash(first) == expectedHash;
    report.check(pinned, "the generated score's MusicXML has the pinned size and hash");
    if (!pinned)
    {
        std::cout << "      size " << first.size() << " hash " << selfTestHash(first) << '\n';
    }

    // Read the file back and write it again: mx should not change anything.
    std::istringstream in{first};
    auto document = mx::api::MusicXml::fromStream(in);
    if (!document)
    {
        report.check(false, "the generated score reads back: " + document.error().message);
        return;
    }
    auto read = mx::api::getScore(document.value());
    if (!read)
    {
        report.check(false, "the generated score reads back: " + read.error().message);
        return;
    }
    mx::api::ScoreData readScore = std::move(read).value();
    readScore.encoding.writeMxVersion = false;
    mx::api::Diagnostics rewriteDiagnostics;
    const std::string rewritten = selfTestWrite(std::move(readScore), rewriteDiagnostics);
    report.check(rewritten == first, "the generated score is written the same after it is read back");
}

// --- allocation stacks --------------------------------------------------------

// The stacks checks look for these two by name, so the compiler must keep
// them as real functions: not inlined, and the outer one does work after the
// call so that the call is not turned into a jump. GCC's noipa also keeps it
// from making specialized copies of them or folding them together, which
// would change the frames the checks expect. Clang does not have noipa.
#if defined(__GNUC__) && !defined(__clang__)
#define MXBENCH_SELFTEST_KEPT_FUNCTION [[gnu::noinline, gnu::noipa]]
#else
#define MXBENCH_SELFTEST_KEPT_FUNCTION [[gnu::noinline]]
#endif

volatile int gSelfTestStacksCalls = 0;

MXBENCH_SELFTEST_KEPT_FUNCTION void selfTestStacksAllocate(int count, std::size_t size)
{
    for (int i = 0; i < count; ++i)
    {
        ::operator delete(selfTestKeep(::operator new(size)));
    }
}

MXBENCH_SELFTEST_KEPT_FUNCTION void selfTestStacksOuter(int count, std::size_t size)
{
    selfTestStacksAllocate(count, size);
    gSelfTestStacksCalls = gSelfTestStacksCalls + 1;
}

class SelfTestIdleProbe final : public StepProbe
{
  public:
    void begin() override
    {
    }

    void end() override
    {
    }
};

// One line of a folded-stacks file: the frames, root first, and the value.
struct SelfTestFoldedLine
{
    std::vector<std::string> frames;
    std::uint64_t value = 0;
};

std::vector<SelfTestFoldedLine> selfTestReadFolded(const std::string &path, std::vector<std::string> &rawLines)
{
    std::vector<SelfTestFoldedLine> lines;
    std::ifstream in{path};
    std::string text;
    while (std::getline(in, text))
    {
        rawLines.push_back(text);
        const std::size_t space = text.rfind(' ');
        if (space == std::string::npos)
        {
            continue;
        }
        SelfTestFoldedLine line;
        line.value = std::stoull(text.substr(space + 1));
        const std::string stack = text.substr(0, space);
        std::size_t start = 0;
        for (;;)
        {
            const std::size_t end = stack.find(';', start);
            line.frames.push_back(stack.substr(start, end - start));
            if (end == std::string::npos)
            {
                break;
            }
            start = end + 1;
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

bool selfTestStartsWith(const std::string &text, const std::string &prefix)
{
    return text.compare(0, prefix.size(), prefix) == 0;
}

// Records stacks around work(), writes them and reads them back.
template <typename Work>
bool selfTestRecordStacks(Work work, std::vector<SelfTestFoldedLine> &counts, std::vector<SelfTestFoldedLine> &bytes,
                          std::vector<std::string> &rawCounts, AllocationTotals &counted, std::string &error)
{
    const std::filesystem::path directory = std::filesystem::temp_directory_path();
    const std::string countPath = (directory / "mxbench-selftest-heap-count.folded").string();
    const std::string bytesPath = (directory / "mxbench-selftest-heap-bytes.folded").string();
    if (!startAllocationStacks(error))
    {
        return false;
    }
    {
        AllocationScope scope;
        work();
        counted = scope.finish();
    }
    stopAllocationStacks();
    if (!writeAllocationStacks(countPath, bytesPath, error))
    {
        return false;
    }
    std::vector<std::string> rawBytes;
    counts = selfTestReadFolded(countPath, rawCounts);
    bytes = selfTestReadFolded(bytesPath, rawBytes);
    std::filesystem::remove(countPath);
    std::filesystem::remove(bytesPath);
    return true;
}

std::uint64_t selfTestFoldedSum(const std::vector<SelfTestFoldedLine> &lines)
{
    std::uint64_t sum = 0;
    for (const auto &line : lines)
    {
        sum += line.value;
    }
    return sum;
}

// How symbols become the names in the folded stacks.
void selfTestFunctionNames(SelfTestReport &report)
{
    report.check(allocationStacksFunctionName("_ZN2mx3barEi") == "mx::bar(int)", "a mangled name is demangled");
    report.check(allocationStacksFunctionName("_ZN2mx3barEi.constprop.0") == "mx::bar(int)" &&
                     allocationStacksFunctionName("_ZN2mx3barEi.isra.0.cold") == "mx::bar(int)" &&
                     allocationStacksFunctionName("_ZN2mx3barEi.part.1") == "mx::bar(int)" &&
                     allocationStacksFunctionName("_ZN2mx3barEi.lto_priv.0") == "mx::bar(int)" &&
                     allocationStacksFunctionName("main.cold") == "main",
                 "a compiler-made copy of a function has the function's name");
    report.check(allocationStacksFunctionName("_ZN2mx3fooIiEEvT_") == "mx::foo<int>(int)" &&
                     allocationStacksFunctionName("_ZN2mx3fooIiEEmT_") == "mx::foo<int>(int)" &&
                     allocationStacksFunctionName("_ZN12_GLOBAL__N_13bazIiEEvT_") ==
                         "(anonymous namespace)::baz<int>(int)" &&
                     allocationStacksFunctionName("_ZN2mx1AclIiEEvT_") == "mx::A::operator()<int>(int)",
                 "a function template's return type is dropped");
    report.check(allocationStacksFunctionName("_Znwm") == "operator new(unsigned long)" &&
                     allocationStacksFunctionName("_ZN2mx1AcvbEv") == "mx::A::operator bool()" &&
                     allocationStacksFunctionName("_ZN2mx3quxIiEEPFvvET_") == "void (*mx::qux<int>(int))()" &&
                     allocationStacksFunctionName("mxbench+0x1f") == "mxbench+0x1f",
                 "names with spaces that are not return types are kept whole");
}

// These checks name functions, so they need symbols. The selftest runs on
// the Release build, which keeps them: on Linux mxbench reads its own
// symbol table, and on macOS dladdr finds them.
void selfTestAllocationStacks(SelfTestReport &report)
{
    std::vector<SelfTestFoldedLine> counts;
    std::vector<SelfTestFoldedLine> bytes;
    std::vector<std::string> rawCounts;
    AllocationTotals counted;
    std::string error;
    const auto work = [] { selfTestStacksOuter(5, 48); };
    if (!selfTestRecordStacks(work, counts, bytes, rawCounts, counted, error))
    {
        report.check(false, "allocation stacks are recorded: " + error);
        return;
    }

    const std::string leafName = "mxbench::selfTestStacksAllocate(";
    const std::string outerName = "mxbench::selfTestStacksOuter(";
    std::uint64_t leafCount = 0;
    std::uint64_t leafBytes = 0;
    bool callerAboveLeaf = true;
    bool counterTrimmed = true;
    bool rootIsMain = true;
    for (std::size_t i = 0; i < counts.size(); ++i)
    {
        const auto &frames = counts[i].frames;
        if (!frames.empty() && selfTestStartsWith(frames.back(), leafName))
        {
            leafCount += counts[i].value;
            leafBytes += i < bytes.size() ? bytes[i].value : 0;
            callerAboveLeaf =
                callerAboveLeaf && frames.size() >= 2 && selfTestStartsWith(frames[frames.size() - 2], outerName);
        }
        for (const auto &frame : frames)
        {
            if (selfTestStartsWith(frame, "mxbench::counted") || selfTestStartsWith(frame, "operator new") ||
                selfTestStartsWith(frame, "mxbench::allocationStacks"))
            {
                counterTrimmed = false;
            }
        }
        rootIsMain = rootIsMain && !frames.empty() && frames.front() == "main";
    }
    report.check(leafCount == 5 && leafBytes == 240,
                 "a function that allocates 5 times 48 bytes is the leaf of stacks with 5 allocations and 240 bytes");
    if (leafCount != 5 || leafBytes != 240)
    {
        std::cout << "      found count=" << leafCount << " bytes=" << leafBytes << " in:\n";
        for (const auto &line : rawCounts)
        {
            std::cout << "      " << line << '\n';
        }
    }
    report.check(leafCount > 0 && callerAboveLeaf, "its caller is the frame below it");
    report.check(counterTrimmed, "the counter's and the recorder's frames are trimmed");
    report.check(rootIsMain, "every stack starts at main");
    report.check(selfTestFoldedSum(counts) == counted.allocations && selfTestFoldedSum(bytes) == counted.allocatedBytes,
                 "the stacks add up to what the counter counted");

    // A real step, which also allocates through pugixml's hooks, and a
    // second recording of it to check that the output is the same.
    Subject subject;
    subject.name = "selftest-score";
    subject.text = kSelfTestMusicXml;
    const PreparedStep prepared = PreparedStep::prepare(StepId::read, subject);
    const auto runStep = [&] {
        StepInput input = prepared.freshInput();
        SelfTestIdleProbe probe;
        std::string ignored;
        prepared.run(input, probe, ignored);
    };
    // The first run pays for one-time setup, which a second would not.
    if (prepared.status() == StepStatus::ok)
    {
        runStep();
    }
    std::vector<std::vector<std::string>> recordings;
    bool addsUp = true;
    for (int i = 0; i < 2 && prepared.status() == StepStatus::ok; ++i)
    {
        std::vector<std::string> raw;
        if (!selfTestRecordStacks(runStep, counts, bytes, raw, counted, error))
        {
            report.check(false, "allocation stacks of a step are recorded: " + error);
            return;
        }
        addsUp = addsUp && selfTestFoldedSum(counts) == counted.allocations &&
                 selfTestFoldedSum(bytes) == counted.allocatedBytes;
        recordings.push_back(std::move(raw));
    }
    report.check(recordings.size() == 2 && addsUp, "the stacks of a read add up to what the counter counted");
    report.check(recordings.size() == 2 && recordings[0] == recordings[1] && !recordings[0].empty(),
                 "recording the same read twice writes the same stacks");
}

// Checks of what goes into a results file: names, which a run must not
// repeat, and strings, which must always make valid JSON.
void selfTestResultsText(SelfTestReport &report)
{
    const auto measuresOnly = canonicalGeneratedScoreName("generated:measures=10");
    const auto full = canonicalGeneratedScoreName("generated:parts=33,measures=10");
    const auto reordered = canonicalGeneratedScoreName("generated:measures=10,parts=33");
    report.check(measuresOnly && full && reordered && *measuresOnly == "generated:parts=33,measures=10" &&
                     *full == *measuresOnly && *reordered == *measuresOnly,
                 "names of the same generated score are written the same way");
    report.check(!canonicalGeneratedScoreName("generated:parts=0") && !canonicalGeneratedScoreName("generated:"),
                 "a generated score name that is not valid has no canonical name");

    report.check(jsonString("plain") == "\"plain\"", "a plain string is quoted");
    report.check(jsonString("a\"b\\c\n\x01") == "\"a\\\"b\\\\c\\n\\u0001\"",
                 "quotes, backslashes and control characters are escaped");
    // é (2 bytes), € (3 bytes) and the G clef (4 bytes) are valid UTF-8.
    const std::string valid = "\xC3\xA9 \xE2\x82\xAC \xF0\x9D\x84\x9E";
    report.check(jsonString(valid) == "\"" + valid + "\"", "valid UTF-8 is kept as it is");
    // A Latin-1 é, a lone continuation byte, an overlong '/', a surrogate, a
    // code point past U+10FFFF and a sequence cut short at the end.
    report.check(jsonString("caf\xE9") == "\"caf\\ufffd\"", "a byte that is not UTF-8 becomes U+FFFD");
    report.check(jsonString("\x80") == "\"\\ufffd\"" && jsonString("\xC0\xAF") == "\"\\ufffd\\ufffd\"" &&
                     jsonString("\xED\xA0\x80") == "\"\\ufffd\\ufffd\\ufffd\"" &&
                     jsonString("\xF4\x90\x80\x80") == "\"\\ufffd\\ufffd\\ufffd\\ufffd\"" &&
                     jsonString("a\xE2\x82") == "\"a\\ufffd\\ufffd\"",
                 "stray, overlong, surrogate, too large and cut-short sequences become U+FFFD");
}

int runSelfTest()
{
    const bool xmlTreeCounted = installXmlTreeCounting();
    SelfTestReport report;
    selfTestCounter(report);
    selfTestObserverHook(report);
    selfTestXmlTree(report, xmlTreeCounted);
    selfTestStepsRepeat(report, "selftest-score");
    selfTestStepsRepeat(report, generatedScoreName(GeneratedScoreParameters{2, 4}));
    selfTestGeneratedScore(report);
    selfTestFunctionNames(report);
    selfTestAllocationStacks(report);
    selfTestResultsText(report);

    if (report.failures() > 0)
    {
        std::cout << "selftest: " << report.failures() << " check(s) failed\n";
        return 1;
    }
    std::cout << "selftest: all checks passed\n";
    return 0;
}

} // namespace mxbench
