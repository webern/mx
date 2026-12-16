// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

#pragma once

#include <functional>
#include <string>

namespace mx::core
{

/// What a diagnostic is about: the repairs the lenient parsers make on
/// import, and the document-wide ID rules no single value can enforce. The
/// document is usable either way; a diagnostic says what was found.
enum class DiagnosticCode
{
    invalidValue,
    valueAdjusted,
    missingValueDefaulted,
    duplicateId,
    danglingIdReference,
    droppedData,
};

struct Diagnostic
{
    DiagnosticCode code;
    std::string path; // e.g. /score-partwise/part[1]/measure[3]/note[2]
    std::string message;
};

using DiagnosticHandler = std::function<void(const Diagnostic &)>;

} // namespace mx::core
