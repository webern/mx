// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/Diagnostics.h"
#include "mx/api/Result.h"
#include "mx/api/ScoreData.h"

#include <iosfwd>
#include <memory>
#include <string>

namespace mx
{
namespace core
{
class Document;
} // namespace core

namespace api
{
// A MusicXML document, either parsed or constructed from ScoreData.
//
// Every string in mx::api is UTF-8. Files in UTF-8, UTF-16, UTF-32 and
// ISO-8859-1 (Latin-1) are converted as they are read. mx finds the encoding
// from the byte-order mark or the first bytes of the file. It uses the encoding
// that the XML declaration names only to recognize ISO-8859-1.
//
// A file in any other encoding, such as Windows-1252, is read as if it were
// UTF-8. You do not get an error or a diagnostic, and its accented letters reach
// you as invalid UTF-8.
//
// Files are written as UTF-8. Control characters that XML does not allow are
// removed. Your strings are not checked in any other way, so if one is not valid
// UTF-8, the file will not be well-formed XML.
//
// Reading accepts some XML that is not well-formed, such as a bare & in text.
// For the details, see
// https://github.com/webern/mx/blob/main/docs/xml-handling.md
class MusicXml
{
  public:
    // Parses a MusicXML file. Logical errors and caught exceptions are
    // represented by an error result.
    static Result<MusicXml> fromFile(const std::string &filePath);

    // Parses a MusicXML file and reports values that had to be repaired to
    // be read, such as an unknown note type or an octave above 9. The same
    // Diagnostics can be passed on to getScore to collect both in one place.
    static Result<MusicXml> fromFile(const std::string &filePath, Diagnostics &diagnostics);

    // Parses a MusicXML document from a character stream. Logical errors and
    // caught exceptions are represented by an error result.
    static Result<MusicXml> fromStream(std::istream &stream);

    // Parses a MusicXML document from a character stream and reports values
    // that had to be repaired to be read.
    static Result<MusicXml> fromStream(std::istream &stream, Diagnostics &diagnostics);

    MusicXml(const MusicXml &other) = delete;
    MusicXml &operator=(const MusicXml &other) = delete;
    MusicXml(MusicXml &&other);
    MusicXml &operator=(MusicXml &&other) noexcept;
    ~MusicXml();

    // A deep copy of the document.
    MusicXml clone() const;

    // Writes the document to a file. A file that already exists is emptied
    // first. So when the result is an error, the old content may be lost, and
    // the file may have only a part of the document. Logical errors and caught
    // exceptions are represented by an error result.
    Result<void> writeToFile(const std::string &filePath) const;

    // Writes the document to a file and reports what had to be adjusted to
    // keep the output valid, such as an id claimed by two elements. A file
    // that already exists is emptied first, as described above.
    Result<void> writeToFile(const std::string &filePath, Diagnostics &diagnostics) const;

    // Writes the document to a character stream and flushes it. If the stream
    // fails, the result is an ioError. After any error, some of the document
    // may already have been written.
    //
    // A stream that has been read to its end does not accept writes, so it
    // gives an ioError too. This can happen with a std::stringstream. Call
    // clear() on it first.
    Result<void> writeToStream(std::ostream &stream) const;

    // Writes the document to a character stream and reports what had to be
    // adjusted to keep the output valid. If the stream fails or has been read
    // to its end, the result is an ioError, as described above. After any
    // error, some of the document may already have been written.
    Result<void> writeToStream(std::ostream &stream, Diagnostics &diagnostics) const;

    // This is an escape hatch in case mx::api does not do what you need and
    // you want to edit the core DOM directly. You will need to include the
    // private mx::core headers in your header search paths to do so. Not
    // recommended, try opening an issue first!
    //
    // An id you set here follows the same rules as one that was parsed. The
    // core model can keep an id a legal name, but it cannot keep it unique,
    // so that is checked when the document is written. A duplicate is
    // renamed and reported. A reference that does not name an id, or that
    // names the wrong kind of element, is reported and left as it is.
    //
    // The reference is only good for as long as this MusicXml is alive and
    // you have not moved it away: do not keep it past a std::move of this
    // object into another MusicXml or into intoScore, which destroys the
    // document when it returns.
    core::Document &getCoreDocument();
    const core::Document &getCoreDocument() const;

  private:
    MusicXml();
    MusicXml(core::Document document, bool writeMxVersion);
    class Impl;
    std::unique_ptr<Impl> myImpl;

    friend Result<ScoreData> getScore(const MusicXml &document, Diagnostics &diagnostics);
    friend Result<MusicXml> fromScore(ScoreData score, Diagnostics &diagnostics);
};

// Reads the score out of the document. The document stays alive and can be
// read again or written out.
Result<ScoreData> getScore(const MusicXml &document);

// Reads the score and reports any adjustments made while translating it.
//
// To inspect diagnostics after the translation:
//
//     Diagnostics diagnostics;
//     auto score = getScore(document, diagnostics);
//     for (const auto &diagnostic : diagnostics.all()) {
//         std::cerr << formatDiagnostic(diagnostic) << '\n';
//     }
//
// To handle diagnostics as they are found:
//
//     Diagnostics diagnostics{[](const Diagnostic &diagnostic) {
//         std::cerr << formatDiagnostic(diagnostic) << '\n';
//     }};
//     auto score = getScore(document, diagnostics);
Result<ScoreData> getScore(const MusicXml &document, Diagnostics &diagnostics);

// Reads the score out of the document and consumes it: the memory of the
// document is freed when this function returns rather than when your MusicXml
// binding goes out of scope. Pass the document with std::move, or hand over the
// Result's value directly.
Result<ScoreData> intoScore(MusicXml document);

// Consumes the document and reports any adjustments made while reading it.
Result<ScoreData> intoScore(MusicXml document, Diagnostics &diagnostics);

// Authors a new document from ScoreData. Fails with an error result when the
// ScoreData describes something the core model will not represent (e.g. more
// than 8 beams) rather than silently dropping data.
//
// fromScore works on its own copy of the score. If you no longer need your
// ScoreData, pass it with std::move so that fromScore takes it over instead of
// copying it. For a large score this saves a lot of memory.
Result<MusicXml> fromScore(ScoreData score);

// Authors a document and reports recoverable authoring decisions.
Result<MusicXml> fromScore(ScoreData score, Diagnostics &diagnostics);

} // namespace api
} // namespace mx
