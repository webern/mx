// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

#pragma once

#include "mx/core/Decimal.h"
#include "mx/core/Diagnostic.h"
#include "mx/core/Lexical.h"

#include <string>
#include <string_view>

namespace mx::core
{

class Cursor;

/// Passed down through the generated parsers so they can report repairs. A
/// default-constructed context discards every report.
class ParseContext
{
  public:
    ParseContext() = default;
    explicit ParseContext(DiagnosticHandler handler);

    void report(Diagnostic diagnostic) const;

    /// False when every report is discarded, so there is no need to make one.
    bool hasHandler() const
    {
        return static_cast<bool>(m_handler);
    }

  private:
    DiagnosticHandler m_handler;
};

// The functions below are about the element that `in` is on.

/// Reports that the text of the element, or of its `attribute` when that is not
/// null, was replaced by `replacement`.
void reportValueRepair(const ParseContext &context, ValueParseOutcome outcome, const Cursor &in, const char *attribute,
                       std::string_view text, std::string_view replacement);

/// Reports a repaired xs:ID attribute, warning that the repair may have made
/// it the same as another ID in the document.
void reportIdRepair(const ParseContext &context, ValueParseOutcome outcome, const Cursor &in, const char *attribute,
                    std::string_view text, std::string_view replacement);

void reportAttributeDefaulted(const ParseContext &context, const Cursor &in, const char *attribute,
                              std::string_view value);

/// Reports that the element was left out of the document because the schema
/// does not allow it where it was found.
void reportElementSkipped(const ParseContext &context, const Cursor &in);

/// Moves `in` past every consecutive element named `tag`, reporting each
/// one as skipped. The generated parsers call this only where the schema has
/// no place for `tag` (see [import.skip-elements] in gen/cpp/config.toml).
void skipElements(Cursor &in, const char *tag, const ParseContext &context);

/// The lenient parse of a value type, reporting any repair it made.
template <typename T>
T parseValue(std::string_view text, const ParseContext &context, const Cursor &in, const char *attribute)
{
    ValueParseOutcome outcome = ValueParseOutcome::valid;
    T value = T::parse(text, outcome);
    if (outcome != ValueParseOutcome::valid)
    {
        reportValueRepair(context, outcome, in, attribute, text, std::string{value.toString()});
    }
    return value;
}

/// The lenient parse of an xs:ID attribute, reporting any repair it made.
template <typename T>
T parseIdValue(std::string_view text, const ParseContext &context, const Cursor &in, const char *attribute)
{
    ValueParseOutcome outcome = ValueParseOutcome::valid;
    T value = T::parse(text, outcome);
    if (outcome != ValueParseOutcome::valid)
    {
        reportIdRepair(context, outcome, in, attribute, text, std::string{value.toString()});
    }
    return value;
}

int parseIntegerValue(std::string_view text, const ParseContext &context, const Cursor &in, const char *attribute);

Decimal parseDecimalValue(std::string_view text, const ParseContext &context, const Cursor &in, const char *attribute);

} // namespace mx::core
