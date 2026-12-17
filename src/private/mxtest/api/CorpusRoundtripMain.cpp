// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Corpus api roundtrip harness.
//
// Runs the full api pipeline (createFromFile → getData → createFromScore →
// writeToStream) over corpus files and compares each output to its input with
// the shared normalize/compare machinery. The write mode does not compare: it
// keeps the written files for another program to check. Three modes:
//
//   regression <dataRoot> <baselineFile>
//       Run only the files listed in <baselineFile> (one data/-relative path
//       per non-comment line). Exit non-zero if any listed file fails. This
//       is the CI gate.
//
//   discovery <dataRoot>
//       Walk the whole corpus (same exclusion rules as corert: skip expected/,
//       testOutput/, generalxml/, smufl/, *.fixup.xml, *.features.xml and the
//       corpus.xml audit artifacts, and *.invalid markers).
//       Print one line per file: PASS|FAIL|SKIP<TAB>relpath<TAB>detail.
//       Exit 0 always. Use to grow the baseline list.
//
//   write <dataRoot> <outDir>
//       Walk the same files as discovery and write each one twice:
//       <outDir>/doc/<relpath> is the document as it was read, and
//       <outDir>/score/<relpath> is the document made from its ScoreData.
//       Exit non-zero if a file cannot be read or written, or if there are none.
//       scripts/check_wellformed.py checks what it wrote.

#include "mx/api/MusicXml.h"
#include "mx/core/Attribution.h"
#include "mxpugi/mxpugi.hpp"
#include "mxtest/apiroundtrip/Divisions.h"
#include "mxtest/apiroundtrip/MovablePlacement.h"
#include "mxtest/apiroundtrip/NotationsOrder.h"
#include "mxtest/apiroundtrip/StaffLayoutNumber.h"
#include "mxtest/apiroundtrip/SystemBreaks.h"
#include "mxtest/corert/Compare.h"
#include "mxtest/corert/Fixer.h"
#include "mxtest/import/Normalize.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace
{

bool isExcludedPath(const std::filesystem::path &p)
{
    static const std::vector<std::string> kExcluded = {"expected", "testOutput", "generalxml", "smufl"};
    for (const auto &seg : p)
    {
        for (const auto &ex : kExcluded)
        {
            if (seg.string() == ex)
                return true;
        }
    }
    return false;
}

// mx stamps its provenance <software> into <identification>/<encoding> on every
// api write (core::SerializeOptions::stampAttribution) -- an intended feature.
// Rather than strip it from the output, the round-trip *expects* it: add the same
// stamp to the original (expected) document so both carry it. The comparison then
// asserts the stamp is present and in its schema-correct slot -- a write that drops
// it or misplaces it now fails. Does what the Emitter does: create <identification>/
// <encoding> in schema position if absent, drop any prior mx stamp, then append the
// current one as encoding's last child.
void addMxAttribution(mxpugi::xml_node scoreRoot)
{
    mxpugi::xml_node identification = scoreRoot.child("identification");
    if (!identification)
    {
        // identification follows work/movement-*, precedes defaults/credit/part-list.
        mxpugi::xml_node before;
        for (mxpugi::xml_node c = scoreRoot.first_child(); c; c = c.next_sibling())
        {
            const std::string_view n{c.name()};
            if (n == "defaults" || n == "credit" || n == "part-list")
            {
                before = c;
                break;
            }
        }
        identification =
            before ? scoreRoot.insert_child_before("identification", before) : scoreRoot.append_child("identification");
    }

    mxpugi::xml_node encoding = identification.child("encoding");
    if (!encoding)
    {
        // encoding follows creator/rights, precedes source/relation/miscellaneous.
        mxpugi::xml_node before;
        for (mxpugi::xml_node c = identification.first_child(); c; c = c.next_sibling())
        {
            const std::string_view n{c.name()};
            if (n == "source" || n == "relation" || n == "miscellaneous")
            {
                before = c;
                break;
            }
        }
        encoding =
            before ? identification.insert_child_before("encoding", before) : identification.append_child("encoding");
    }

    for (mxpugi::xml_node sw = encoding.child("software"); sw;)
    {
        const mxpugi::xml_node next = sw.next_sibling("software");
        if (std::string_view{sw.text().get()}.starts_with(mx::core::kMxSoftwareMarker))
        {
            encoding.remove_child(sw);
        }
        sw = next;
    }
    encoding.append_child("software")
        .append_child(mxpugi::node_pcdata)
        .set_value(mx::core::mxSoftwareAttribution().c_str());
}

// mx::api flattens <encoding> into typed buckets (api::EncodingData) and re-emits
// its children in a fixed canonical order on write -- encoder, software,
// encoding-date, encoding-description, supports (see createEncoding in
// EncodingFunctions.cpp). A source whose <encoding> lists those children in any
// other order therefore round-trips with an identical child multiset but a
// different order (issue #220). That ordering is a deliberate property of the
// simplified api, not a fidelity loss, so the comparison treats <encoding> child
// order as insignificant: stable-sort both documents' <encoding> children into the
// api's canonical order before comparing. Genuine drops/adds/value changes still
// surface; only pure reordering is normalized away. The stable sort keeps the
// relative order within a child kind -- multiple <software>/<supports>, and mx's
// own trailing stamp <software> -- which the api does preserve, so the user
// software and the stamp stay aligned on both sides (otherwise the reorder
// misaligns them into a spurious <software> value mismatch).
//
// Must run after normalizeForComparison(): that strips inter-element whitespace, so
// <encoding>'s direct children are pure elements here.
void canonicalizeEncodingChildOrder(mxpugi::xml_node scoreRoot)
{
    mxpugi::xml_node encoding = scoreRoot.child("identification").child("encoding");
    if (!encoding)
        return;

    const auto rank = [](std::string_view name) -> int {
        if (name == "encoder")
            return 0;
        if (name == "software")
            return 1;
        if (name == "encoding-date")
            return 2;
        if (name == "encoding-description")
            return 3;
        if (name == "supports")
            return 4;
        return 5; // unknown children sort last, preserving their relative order
    };

    std::vector<mxpugi::xml_node> children;
    for (mxpugi::xml_node c = encoding.first_child(); c; c = c.next_sibling())
        children.push_back(c);

    std::stable_sort(children.begin(), children.end(), [&](const mxpugi::xml_node &a, const mxpugi::xml_node &b) {
        return rank(a.name()) < rank(b.name());
    });

    // append_move pulls each node to the end; visiting the sorted vector in order
    // leaves encoding's children in exactly that order.
    for (const auto &c : children)
        encoding.append_move(c);
}

// api::PageMarginsData::same() (PageMarginsData.h) collapses a <page-margins type="odd">/
// <page-margins type="even"> pair with identical values into one type="both" element on
// write -- documented on the class itself as deliberate, not a fidelity loss (many real-world
// files declare symmetric odd/even margins separately anyway). Collapse the expected side the
// same way before comparing so only a genuine drop or value mismatch surfaces.
//
// Must run after normalizeForComparison(): that strips inter-element whitespace and trailing
// zeros, so the two elements' children compare as plain text.
void collapseEqualPageMargins(mxpugi::xml_node el)
{
    if (std::string_view{el.name()} == "page-layout")
    {
        std::vector<mxpugi::xml_node> margins;
        for (mxpugi::xml_node c = el.child("page-margins"); c; c = c.next_sibling("page-margins"))
            margins.push_back(c);

        if (margins.size() == 2)
        {
            const std::string_view t0 = margins[0].attribute("type").value();
            const std::string_view t1 = margins[1].attribute("type").value();
            const bool isOddEvenPair = (t0 == "odd" && t1 == "even") || (t0 == "even" && t1 == "odd");

            const auto marginsEqual = [](mxpugi::xml_node a, mxpugi::xml_node b) {
                static const char *const kFields[] = {"left-margin", "right-margin", "top-margin", "bottom-margin"};
                for (const char *field : kFields)
                {
                    if (std::string_view{a.child(field).text().get()} != std::string_view{b.child(field).text().get()})
                        return false;
                }
                return true;
            };

            if (isOddEvenPair && marginsEqual(margins[0], margins[1]))
            {
                margins[0].attribute("type").set_value("both");
                el.remove_child(margins[1]);
            }
        }
    }

    for (mxpugi::xml_node c = el.first_child(); c; c = c.next_sibling())
    {
        if (c.type() == mxpugi::node_element)
            collapseEqualPageMargins(c);
    }
}

// MusicXML says a <print> is normally the first thing in a measure, and that a left barline comes
// first aside from <print>, <bookmark> and <link>. mx writes the <print> first, then the left
// barline, then <attributes>. A source may put the <print> after a left barline or after the
// <attributes>. Both orders mean the same thing, so the expected side moves such a <print> to the
// front of its measure. Only the leading run of the measure is looked at: the children before the
// first one that is not a <print>, <attributes>, <barline>, <bookmark> or <link>. A <print> that
// comes after notes or directions still has to match exactly.
//
// Must run after normalizeForComparison(): that strips inter-element whitespace, so a measure's
// direct children are pure elements here.
void moveLeadingPrintFirst(mxpugi::xml_node el)
{
    if (std::string_view{el.name()} == "measure")
    {
        const auto isLeading = [](std::string_view name) {
            return name == "print" || name == "attributes" || name == "barline" || name == "bookmark" || name == "link";
        };

        for (mxpugi::xml_node c = el.first_child(); c && isLeading(c.name()); c = c.next_sibling())
        {
            if (std::string_view{c.name()} == "print")
            {
                if (c != el.first_child())
                    el.prepend_move(c);
                break;
            }
        }
        return;
    }

    for (mxpugi::xml_node c = el.first_child(); c; c = c.next_sibling())
    {
        if (c.type() == mxpugi::node_element)
            moveLeadingPrintFirst(c);
    }
}

// mx writes every pedal mark in an explicit canonical form. A pedal line -- the change/continue/
// discontinue/resume/sostenuto types, or start/stop carrying line="yes" -- is written as
// line="yes"; a sign pedal (start/stop without line="yes") is written line="no" sign="yes". A
// source may instead use the bare shorthand (<pedal type="start"/>), which leans on those same
// spec defaults. The bare-vs-explicit spelling is not notation-semantic, so rewrite each <pedal>
// to mx's explicit form on both documents; a genuine line-vs-sign disagreement still fails,
// because the target form is derived from each element's own type/line values, not forced flat.
void canonicalizePedalDefaults(mxpugi::xml_node el)
{
    if (std::string_view{el.name()} == "pedal")
    {
        const std::string_view type = el.attribute("type").value();
        const std::string_view line = el.attribute("line").value();
        const bool isSignType = (type == "start" || type == "stop");
        const bool isLinePedal = !isSignType || line == "yes";

        if (!el.attribute("line"))
        {
            el.append_attribute("line");
        }

        if (isLinePedal)
        {
            el.attribute("line").set_value("yes");
        }
        else
        {
            el.attribute("line").set_value("no");
            if (!el.attribute("sign"))
            {
                el.append_attribute("sign");
            }
            el.attribute("sign").set_value("yes");
        }
    }

    for (mxpugi::xml_node c = el.first_child(); c; c = c.next_sibling())
    {
        if (c.type() == mxpugi::node_element)
        {
            canonicalizePedalDefaults(c);
        }
    }
}

// Runtime canonicalization of non-semantic direction spellings, applied to both the expected and
// the actual document just before comparison (the corpus input files are never edited). Adding
// pedal attributes can leave them out of order, so re-sort attributes afterward -- sortAttributes
// must run last (see Normalize.h).
void canonicalizeDirectionSpellings(mxpugi::xml_document &doc)
{
    canonicalizePedalDefaults(doc.document_element());
    mxtest::sortAttributes(doc);
}

// MusicXML lets octave-shift/@size be any positive integer, so a corpus file can carry a number
// that does not name a line a performer could read: 27, 11, 1. mx::api narrows each of those to
// the closest ottava it can draw -- 22 and up become 22, anything else above 8 becomes 15, and the
// rest become 8 -- because the api models the six ottava lines music notation has rather than the
// whole integer range. That narrowing is what the api is for, so the expected document is brought to the
// same value instead of the api growing a field to carry the original number back out.
//
// Only the expected side is narrowed. mx writes 8, 15, or 22, so a write that produced some other
// size still fails. The size of a stop is taken here from the stop's own attribute, while mx takes
// it from the start the stop closes, so a source whose stop contradicts its start still fails too.
void narrowOctaveShiftSizes(mxpugi::xml_node el)
{
    if (std::string_view{el.name()} == "octave-shift")
    {
        mxpugi::xml_attribute size = el.attribute("size");
        const int stated = size ? size.as_int(0) : 0;
        if (stated > 0)
        {
            size.set_value(stated >= 22 ? 22 : (stated > 8 ? 15 : 8));
        }
    }

    for (mxpugi::xml_node c = el.first_child(); c; c = c.next_sibling())
    {
        if (c.type() == mxpugi::node_element)
        {
            narrowOctaveShiftSizes(c);
        }
    }
}

bool hasSuffix(const std::string &name, std::string_view suffix)
{
    return name.size() >= suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool isFixupSidecar(const std::filesystem::path &p)
{
    return hasSuffix(p.filename().string(), ".fixup.xml");
}

// Skip the feature-audit tool's outputs (*.features.xml sidecars and the
// corpus.xml aggregate): they share data/'s .xml extension but are not scores.
bool isAuditArtifact(const std::filesystem::path &p)
{
    const std::string name = p.filename().string();
    return hasSuffix(name, ".features.xml") || name == "corpus.xml";
}

bool hasInvalidMarker(const std::filesystem::path &p)
{
    std::filesystem::path marker = p;
    marker += ".invalid";
    std::error_code ec;
    return std::filesystem::exists(marker, ec);
}

std::vector<std::string> discoverFiles(const std::string &dataRoot)
{
    std::vector<std::string> result;
    namespace fs = std::filesystem;
    const fs::path root(dataRoot);
    if (!fs::exists(root))
        return result;
    for (auto it = fs::recursive_directory_iterator(root); it != fs::recursive_directory_iterator(); ++it)
    {
        const auto &entry = *it;
        if (!entry.is_regular_file())
            continue;
        const fs::path &p = entry.path();
        const fs::path rel = fs::relative(p, root);
        const std::string ext = p.extension().string();
        if (ext != ".xml" && ext != ".musicxml")
            continue;
        if (isExcludedPath(rel) || isFixupSidecar(p) || isAuditArtifact(p) || hasInvalidMarker(p))
            continue;
        result.push_back(p.string());
    }
    std::sort(result.begin(), result.end());
    return result;
}

std::vector<std::string> readBaseline(const std::string &baselineFile)
{
    std::vector<std::string> result;
    std::ifstream f(baselineFile);
    if (!f.is_open())
    {
        std::cerr << "cannot open baseline file: " << baselineFile << std::endl;
        return result;
    }
    std::string line;
    while (std::getline(f, line))
    {
        if (line.empty() || line[0] == '#')
            continue;
        result.push_back(line);
    }
    return result;
}

struct RoundtripResult
{
    enum class Status
    {
        pass,
        fail,
        skip,
        loadFail,
        getDataFail,
        createFail
    };
    Status status = Status::fail;
    std::string detail;
};

RoundtripResult runRoundtrip(const std::string &absolutePath)
{
    RoundtripResult r;

    // Load via the api
    auto docResult = mx::api::MusicXml::fromFile(absolutePath);
    if (!docResult.ok())
    {
        r.status = RoundtripResult::Status::loadFail;
        r.detail = docResult.error().message;
        return r;
    }

    // Get score data
    const auto scoreResult = mx::api::getScore(std::move(docResult).value());
    if (!scoreResult.ok())
    {
        r.status = RoundtripResult::Status::getDataFail;
        r.detail = scoreResult.error().message;
        return r;
    }

    // Re-create from ScoreData
    auto doc2Result = mx::api::fromScore(scoreResult.value());
    if (!doc2Result.ok())
    {
        r.status = RoundtripResult::Status::createFail;
        r.detail = doc2Result.error().message;
        return r;
    }

    // Write to string
    std::ostringstream ss;
    const auto writeResult = std::move(doc2Result).value().writeToStream(ss);
    if (!writeResult.ok())
    {
        r.status = RoundtripResult::Status::fail;
        r.detail = writeResult.error().message;
        return r;
    }
    const std::string actualXml = ss.str();

    // Load actual XML with pugixml
    mxpugi::xml_document actualDoc;
    if (!actualDoc.load_string(actualXml.c_str(), mxpugi::parse_default | mxpugi::parse_doctype))
    {
        r.status = RoundtripResult::Status::fail;
        r.detail = "failed to parse written output as XML";
        return r;
    }

    // Load expected (original input) with pugixml
    mxpugi::xml_document expectedDoc;
    if (!expectedDoc.load_file(absolutePath.c_str(), mxpugi::parse_default | mxpugi::parse_doctype))
    {
        r.status = RoundtripResult::Status::fail;
        r.detail = "failed to reload expected input";
        return r;
    }

    // Every api write stamps mx's provenance into <identification>/<encoding>
    // (an intended feature). Expect it rather than strip it: add the same stamp to
    // the expected (original) document so both carry it. A write that drops the
    // stamp, or emits it in the wrong place, now fails the comparison.
    addMxAttribution(expectedDoc.document_element());

    // Normalize both and apply fixups to expected
    mxtest::corert::normalizeForComparison(expectedDoc);
    mxtest::corert::normalizeForComparison(actualDoc);
    mxtest::corert::Fixer fixer(absolutePath);
    fixer.applyToExpected(expectedDoc);

    // mx::api uses one divisions value for the whole score and writes every length in it. Convert
    // the expected side to that scale, exactly and without mx's help, so a length that mx does not
    // convert is a difference (#586). This runs before every step that compares times or content.
    mxtest::apiroundtrip::normalizeDivisions(expectedDoc.document_element());

    // The api re-emits <encoding> children in canonical order; treat that order as
    // insignificant by canonicalizing both sides before comparing (#220).
    canonicalizeEncodingChildOrder(expectedDoc.document_element());
    canonicalizeEncodingChildOrder(actualDoc.document_element());

    // The api collapses an equal-valued odd/even <page-margins> pair to type="both" on write
    // (#277); pre-collapse the expected side to match.
    collapseEqualPageMargins(expectedDoc.document_element());

    // The api does not write a break on the first measure, and writes a page break without a
    // system break. Remove those attributes on the expected side, with any <print> left empty.
    mxtest::apiroundtrip::normalizeSystemBreaks(expectedDoc.document_element());

    // The api writes a measure's <print> before its left barline and <attributes> (#476); move a
    // leading <print> on the expected side to match.
    moveLeadingPrintFirst(expectedDoc.document_element());

    // The api always writes the number of a <staff-layout>. Give the first one in each <defaults>
    // and <print> the number="1" that a missing number means.
    mxtest::apiroundtrip::numberFirstStaffLayout(expectedDoc.document_element());

    // Canonicalize non-semantic direction spellings (bare-vs-explicit pedal defaults) on both
    // sides so only genuine differences surface. Words direction-type boxing needs no
    // canonicalization: the api models each <direction-type> run as its own wordsRun, so the
    // writer reproduces the source's boxing exactly.
    canonicalizeDirectionSpellings(expectedDoc);
    canonicalizeDirectionSpellings(actualDoc);

    // mx::api narrows an octave-shift size to a size music notation has, so the expected document
    // states the narrowed size rather than the one the source wrote.
    narrowOctaveShiftSizes(expectedDoc.document_element());

    // A direction can be written after any voice of its staff that reaches its time, or after an
    // earlier voice with a <forward>, and so can a mid-measure clef or staff-details change. Where
    // the source picked another voice than the api writer and nothing else changed, adopt the
    // written layout on the expected side (#587). This matches elements by content, so it runs after
    // the other normalizations.
    mxtest::apiroundtrip::alignMovablePlacement(expectedDoc.document_element(), actualDoc.document_element());

    // The api writes the children of <notations> in one fixed order. Where the source orders them
    // differently without changing which spanner ends or begins first, adopt the written order on
    // the expected side (#507). This matches children by content, so it runs last.
    mxtest::apiroundtrip::alignNotationsChildOrder(expectedDoc.document_element(), actualDoc.document_element());

    // Compare
    const auto fail = mxtest::corert::compareElements(expectedDoc.document_element(), actualDoc.document_element());
    if (fail.isFailure)
    {
        r.status = RoundtripResult::Status::fail;
        r.detail = fail.detail;
        return r;
    }

    r.status = RoundtripResult::Status::pass;
    return r;
}

std::string statusString(RoundtripResult::Status s)
{
    switch (s)
    {
    case RoundtripResult::Status::pass:
        return "PASS";
    case RoundtripResult::Status::fail:
        return "FAIL";
    case RoundtripResult::Status::skip:
        return "SKIP";
    case RoundtripResult::Status::loadFail:
        return "LOADFAIL";
    case RoundtripResult::Status::getDataFail:
        return "GETDATAFAIL";
    case RoundtripResult::Status::createFail:
        return "CREATEFAIL";
    }
    return "UNKNOWN";
}

// Flatten a corpus-relative path to a single filename component by replacing
// every directory separator with "__". `lysuite/Saltarello.xml` becomes
// `lysuite__Saltarello.xml`. The classifier (audit/classify.py) reverses this.
std::string toFlatName(const std::string &rel)
{
    std::string out;
    out.reserve(rel.size() + 8);
    for (const char c : rel)
    {
        if (c == '/' || c == '\\')
            out += "__";
        else
            out += c;
    }
    return out;
}

// Write the fully-normalized expected (and, when available, actual) documents
// for one non-PASS file into `dumpDir` for offline diff analysis. This re-runs
// just enough of the pipeline to reproduce the documents `compareElements()`
// saw; `runRoundtrip()` is intentionally left untouched (it reports pass/fail
// and never needs to surface the documents). The duplicated pipeline work is
// acceptable: --dump is a developer tool, not a hot path.
//
// FAIL files yield both `<flat>.expected.xml` and `<flat>.actual.xml`.
// LOADFAIL/GETDATAFAIL/CREATEFAIL files have no actual document; they yield the
// expected file plus a `<flat>.status` sidecar recording the exact status code
// (the flat filename alone cannot distinguish the three pipeline-error kinds).
void dumpDocuments(const std::string &absolutePath, const std::string &relPath, const std::string &dumpDir,
                   RoundtripResult::Status status)
{
    namespace fs = std::filesystem;
    const std::string flat = toFlatName(relPath);
    const std::string expectedPath = (fs::path(dumpDir) / (flat + ".expected.xml")).string();
    const std::string actualPath = (fs::path(dumpDir) / (flat + ".actual.xml")).string();

    // Expected side: load the original input, add the mx stamp (every api write
    // emits it, so the comparison expects it), normalize, then apply fixups --
    // the same order runRoundtrip() uses for the expected document.
    mxpugi::xml_document expectedDoc;
    if (!expectedDoc.load_file(absolutePath.c_str(), mxpugi::parse_default | mxpugi::parse_doctype))
    {
        std::cerr << "dump: cannot load expected for " << relPath << "\n";
        return;
    }
    addMxAttribution(expectedDoc.document_element());
    mxtest::corert::normalizeForComparison(expectedDoc);
    mxtest::corert::Fixer fixer(absolutePath);
    fixer.applyToExpected(expectedDoc);
    mxtest::apiroundtrip::normalizeDivisions(expectedDoc.document_element());
    canonicalizeEncodingChildOrder(expectedDoc.document_element());
    collapseEqualPageMargins(expectedDoc.document_element());
    mxtest::apiroundtrip::normalizeSystemBreaks(expectedDoc.document_element());
    moveLeadingPrintFirst(expectedDoc.document_element());
    mxtest::apiroundtrip::numberFirstStaffLayout(expectedDoc.document_element());
    canonicalizeDirectionSpellings(expectedDoc);
    narrowOctaveShiftSizes(expectedDoc.document_element());
    if (!expectedDoc.save_file(expectedPath.c_str()))
        std::cerr << "dump: failed to write " << expectedPath << "\n";

    // Pipeline errors produced no actual document. Record the status so the
    // classifier can report the precise kind, then stop.
    if (status == RoundtripResult::Status::loadFail || status == RoundtripResult::Status::getDataFail ||
        status == RoundtripResult::Status::createFail)
    {
        const std::string statusPath = (fs::path(dumpDir) / (flat + ".status")).string();
        std::ofstream statusFile(statusPath);
        statusFile << statusString(status) << "\n";
        std::cerr << "dump: no actual for " << relPath << " (" << statusString(status) << ")\n";
        return;
    }

    // Actual side: re-run the api pipeline (load -> getScore -> fromScore
    // -> writeToStream), then normalize. The provenance stamp is kept (the
    // expected side has it added to match). Mirrors runRoundtrip().
    auto idResult = mx::api::MusicXml::fromFile(absolutePath);
    if (!idResult.ok())
    {
        std::cerr << "dump: no actual for " << relPath << " (fromFile failed)\n";
        return;
    }
    const auto scoreResult = mx::api::getScore(std::move(idResult).value());
    if (!scoreResult.ok())
    {
        std::cerr << "dump: no actual for " << relPath << " (getScore failed)\n";
        return;
    }
    auto id2Result = mx::api::fromScore(scoreResult.value());
    if (!id2Result.ok())
    {
        std::cerr << "dump: no actual for " << relPath << " (fromScore failed)\n";
        return;
    }
    std::ostringstream ss;
    const auto writeResult = std::move(id2Result).value().writeToStream(ss);
    if (!writeResult.ok())
    {
        std::cerr << "dump: no actual for " << relPath << " (writeToStream failed)\n";
        return;
    }

    mxpugi::xml_document actualDoc;
    if (!actualDoc.load_string(ss.str().c_str(), mxpugi::parse_default | mxpugi::parse_doctype))
    {
        std::cerr << "dump: no actual for " << relPath << " (output did not parse)\n";
        return;
    }
    mxtest::corert::normalizeForComparison(actualDoc);
    canonicalizeEncodingChildOrder(actualDoc.document_element());
    canonicalizeDirectionSpellings(actualDoc);
    if (!actualDoc.save_file(actualPath.c_str()))
        std::cerr << "dump: failed to write " << actualPath << "\n";

    // The movable placement and <notations> alignments need the actual side, so the expected file
    // is written again with them applied.
    mxtest::apiroundtrip::alignMovablePlacement(expectedDoc.document_element(), actualDoc.document_element());
    mxtest::apiroundtrip::alignNotationsChildOrder(expectedDoc.document_element(), actualDoc.document_element());
    if (!expectedDoc.save_file(expectedPath.c_str()))
        std::cerr << "dump: failed to write " << expectedPath << "\n";
}

// Writes document to path, making the directories it needs. Returns false, and
// says why, when that fails.
bool writeCorpusFile(const mx::api::MusicXml &document, const std::filesystem::path &path)
{
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    if (ec)
    {
        std::cout << "FAIL\t" << path.parent_path().string() << "\t" << ec.message() << "\n";
        return false;
    }
    const auto written = document.writeToFile(path.string());
    if (!written.ok())
    {
        std::cout << "FAIL\t" << path.string() << "\t" << written.error().message << "\n";
        return false;
    }
    return true;
}

// The write mode, for one file. Returns false when any step fails.
bool writeCorpusFileBothWays(const std::string &absolutePath, const std::filesystem::path &relPath,
                             const std::filesystem::path &outDir)
{
    const auto fail = [&relPath](const char *step, const std::string &message) {
        std::cout << "FAIL\t" << relPath.generic_string() << "\t" << step << ": " << message << "\n";
        return false;
    };
    const auto document = mx::api::MusicXml::fromFile(absolutePath);
    if (!document.ok())
    {
        return fail("fromFile", document.error().message);
    }
    const bool documentWritten = writeCorpusFile(document.value(), outDir / "doc" / relPath);
    const auto score = mx::api::getScore(document.value());
    if (!score.ok())
    {
        return fail("getScore", score.error().message);
    }
    const auto remade = mx::api::fromScore(score.value());
    if (!remade.ok())
    {
        return fail("fromScore", remade.error().message);
    }
    return writeCorpusFile(remade.value(), outDir / "score" / relPath) && documentWritten;
}

void printUsage(const char *program)
{
    std::cerr << "usage:\n"
              << "  " << program << " regression <dataRoot> <baselineFile>\n"
              << "  " << program << " discovery  <dataRoot> [--dump <dir>]\n"
              << "  " << program << " write      <dataRoot> <outDir>\n"
              << R"(
Reads MusicXML files with mx::api and writes them again.

modes:
  regression  Reads and writes each file in <baselineFile>, and compares the
              result with the original. These files are known to pass. Exits
              with 1 if any of them fails. 'make api-roundtrip' runs this.
  discovery   Does the same for every score in <dataRoot> and prints the result
              for each. Exits with 0 even when files fail. Use it to find files
              that can be added to <baselineFile>.
  write       Writes every score in <dataRoot> to <outDir> and does not compare
              anything. Exits with 1 if a file cannot be read or written.
              'make api-wellformed' runs this, then checks that the written
              files are well-formed XML.

arguments:
  <dataRoot>      The directory that holds the MusicXML files, which is data/ in
                  the mx repository. It is searched with its subdirectories, for
                  files that end in .xml or .musicxml. Files that are not scores
                  for this test, such as those with an .invalid marker, are left
                  out.
  <baselineFile>  A text file with one path on each line, relative to <dataRoot>.
                  Empty lines and lines that start with # are ignored. The one
                  in use is src/private/mxtest/api/roundtrip-baseline.txt.
  <outDir>        Where to put the written files. Each score is written twice, to
                  the same relative path in two subdirectories: doc/ has the
                  document as it was read, and score/ has the document made from
                  its ScoreData.
  --dump <dir>    For each file that fails, also save to <dir> the two documents
                  that were compared.
)";
}

} // namespace

int main(int argc, char *argv[])
{
    if (argc < 3)
    {
        printUsage(argv[0]);
        return 2;
    }

    const std::string mode = argv[1];
    const std::string dataRoot = argv[2];

    if (mode == "regression")
    {
        if (argc < 4)
        {
            std::cerr << "regression mode requires <baselineFile>" << std::endl;
            return 2;
        }
        const std::string baselineFile = argv[3];
        const auto pinnedList = readBaseline(baselineFile);
        if (pinnedList.empty())
        {
            std::cerr << "baseline file is empty or missing" << std::endl;
            return 2;
        }

        int passed = 0;
        int failed = 0;
        for (const auto &rel : pinnedList)
        {
            const std::string absPath = dataRoot + "/" + rel;
            const auto r = runRoundtrip(absPath);
            if (r.status == RoundtripResult::Status::pass)
            {
                ++passed;
                std::cout << "PASS\t" << rel << "\t" << std::endl;
            }
            else
            {
                ++failed;
                std::cout << "FAIL\t" << rel << "\t" << r.detail << std::endl;
            }
        }
        std::cout << "\n" << passed << " passed, " << failed << " failed (of " << pinnedList.size() << " listed)\n";
        return failed == 0 ? 0 : 1;
    }
    else if (mode == "discovery")
    {
        // discovery <dataRoot> [--dump <dir>]  (flag may precede or follow the root)
        std::string discDataRoot;
        std::optional<std::string> dumpDir;
        for (int i = 2; i < argc; ++i)
        {
            const std::string a = argv[i];
            if (a == "--dump")
            {
                if (i + 1 >= argc)
                {
                    std::cerr << "--dump requires a directory" << std::endl;
                    return 2;
                }
                dumpDir = argv[++i];
            }
            else if (discDataRoot.empty())
            {
                discDataRoot = a;
            }
            else
            {
                std::cerr << "unexpected argument: " << a << std::endl;
                return 2;
            }
        }
        if (discDataRoot.empty())
        {
            std::cerr << "discovery mode requires <dataRoot>" << std::endl;
            return 2;
        }
        if (dumpDir)
        {
            std::error_code ec;
            std::filesystem::create_directories(*dumpDir, ec);
            if (ec)
            {
                std::cerr << "cannot create dump dir: " << *dumpDir << ": " << ec.message() << std::endl;
                return 2;
            }
        }

        const auto files = discoverFiles(discDataRoot);
        int pass = 0, fail = 0, skip = 0, loadFail = 0, getDataFail = 0, createFail = 0;
        for (const auto &absPath : files)
        {
            namespace fs = std::filesystem;
            const std::string rel = fs::relative(fs::path(absPath), fs::path(discDataRoot)).generic_string();
            const auto r = runRoundtrip(absPath);
            std::cout << statusString(r.status) << "\t" << rel << "\t" << r.detail << "\n";

            // Dump normalized expected/actual for every non-PASS, non-SKIP file.
            if (dumpDir && r.status != RoundtripResult::Status::pass && r.status != RoundtripResult::Status::skip)
            {
                dumpDocuments(absPath, rel, *dumpDir, r.status);
            }
            switch (r.status)
            {
            case RoundtripResult::Status::pass:
                ++pass;
                break;
            case RoundtripResult::Status::fail:
                ++fail;
                break;
            case RoundtripResult::Status::skip:
                ++skip;
                break;
            case RoundtripResult::Status::loadFail:
                ++loadFail;
                break;
            case RoundtripResult::Status::getDataFail:
                ++getDataFail;
                break;
            case RoundtripResult::Status::createFail:
                ++createFail;
                break;
            }
        }
        std::cout << "\ndiscovery: " << pass << " PASS, " << fail << " FAIL, " << skip << " SKIP, " << loadFail
                  << " LOADFAIL, " << getDataFail << " GETDATAFAIL, " << createFail << " CREATEFAIL\n";
        return 0;
    }
    else if (mode == "write")
    {
        if (argc < 4)
        {
            std::cerr << "write mode requires <outDir>" << std::endl;
            return 2;
        }
        const std::filesystem::path outDir{argv[3]};
        const auto files = discoverFiles(dataRoot);
        int failed = 0;
        for (const auto &absPath : files)
        {
            const auto rel = std::filesystem::relative(absPath, dataRoot);
            if (!writeCorpusFileBothWays(absPath, rel, outDir))
            {
                ++failed;
            }
        }
        std::cout << "write: " << files.size() << " files, " << failed << " failed\n";
        return failed == 0 && !files.empty() ? 0 : 1;
    }
    else
    {
        std::cerr << "unknown mode: " << mode << " (expected 'regression', 'discovery' or 'write')" << std::endl;
        return 2;
    }
}
