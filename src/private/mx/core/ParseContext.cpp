// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/core/ParseContext.h"

#include "mx/core/Cursor.h"

#include <utility>

namespace mx::core
{

ParseContext::ParseContext(DiagnosticHandler handler) : m_handler{std::move(handler)}
{
}

void ParseContext::report(Diagnostic diagnostic) const
{
    if (m_handler)
    {
        m_handler(diagnostic);
    }
}

Diagnostic valueRepairDiagnostic(ValueParseOutcome outcome, const Cursor &in, const char *attribute,
                                 std::string_view text, std::string_view replacement)
{
    const bool invalid = outcome == ValueParseOutcome::invalid;
    std::string message = invalid ? "invalid value \"" : "value \"";
    message += text;
    message += "\"";
    if (attribute)
    {
        message += " in attribute \"";
        message += attribute;
        message += "\"";
    }
    message += invalid ? "; using \"" : " adjusted to \"";
    message += replacement;
    message += "\"";
    return Diagnostic{invalid ? DiagnosticCode::invalidValue : DiagnosticCode::valueAdjusted, in.path(),
                      std::move(message)};
}

void reportValueRepair(const ParseContext &context, ValueParseOutcome outcome, const Cursor &in, const char *attribute,
                       std::string_view text, std::string_view replacement)
{
    context.report(valueRepairDiagnostic(outcome, in, attribute, text, replacement));
}

void reportIdRepair(const ParseContext &context, ValueParseOutcome outcome, const Cursor &in, const char *attribute,
                    std::string_view text, std::string_view replacement)
{
    Diagnostic diagnostic = valueRepairDiagnostic(outcome, in, attribute, text, replacement);
    diagnostic.message += "; the repaired ID may duplicate another ID in the document";
    context.report(std::move(diagnostic));
}

void reportAttributeDefaulted(const ParseContext &context, const Cursor &in, const char *attribute,
                              std::string_view value)
{
    std::string message = "missing attribute \"";
    message += attribute;
    message += "\"; using \"";
    message += value;
    message += "\"";
    context.report(Diagnostic{DiagnosticCode::missingValueDefaulted, in.path(), std::move(message)});
}

void reportElementSkipped(const ParseContext &context, const Cursor &in)
{
    std::string message = "element <";
    message += in.name();
    message += "> is not allowed here and was skipped";
    context.report(Diagnostic{DiagnosticCode::droppedData, in.path(), std::move(message)});
}

void skipElements(Cursor &in, const char *tag, const ParseContext &context)
{
    while (in.is(tag))
    {
        reportElementSkipped(context, in);
        in.next();
    }
}

int parseIntegerValue(std::string_view text, const ParseContext &context, const Cursor &in, const char *attribute)
{
    int value = 0;
    if (!tryParseInt(text, value))
    {
        reportValueRepair(context, ValueParseOutcome::invalid, in, attribute, text, formatInt(value));
    }
    return value;
}

Decimal parseDecimalValue(std::string_view text, const ParseContext &context, const Cursor &in, const char *attribute)
{
    Decimal value;
    if (!Decimal::tryParse(text, value))
    {
        reportValueRepair(context, ValueParseOutcome::invalid, in, attribute, text, value.toString());
    }
    return value;
}

} // namespace mx::core
