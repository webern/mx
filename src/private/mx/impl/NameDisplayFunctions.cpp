// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/NameDisplayFunctions.h"

#include "mx/core/generated/AccidentalText.h"
#include "mx/core/generated/FormattedText.h"
#include "mx/core/generated/GroupName.h"
#include "mx/core/generated/NameDisplay.h"
#include "mx/core/generated/NameDisplayChoice.h"
#include "mx/core/generated/PartName.h"
#include "mx/core/generated/SmuflAccidentalGlyphName.h"
#include "mx/core/generated/Tenths.h"
#include "mx/core/generated/YesNo.h"
#include "mx/impl/Converter.h"
#include "mx/impl/FontFunctions.h"
#include "mx/impl/PositionFunctions.h"
#include "mx/impl/PrintFunctions.h"

namespace mx
{
namespace impl
{
// Reads the formatting that display-text and accidental-text share into a segment.
template <typename RUN> void readNameDisplaySegmentFormatting(const RUN &run, api::NameDisplaySegment &outSegment)
{
    outSegment.fontData = getFontData(run);
    if (run.color().has_value())
    {
        outSegment.color = getColor(run);
    }
    outSegment.positionData = getPositionData(run);
}

// Writes a segment's formatting onto a display-text or accidental-text.
template <typename RUN> void writeNameDisplaySegmentFormatting(const api::NameDisplaySegment &segment, RUN &outRun)
{
    setAttributesFromFontData(segment.fontData, outRun);
    if (segment.color.has_value())
    {
        setAttributesFromColorData(*segment.color, outRun);
    }
    setAttributesFromPositionData(segment.positionData, outRun);
}

api::NameDisplayData readNameDisplayData(const core::NameDisplay &nameDisplay)
{
    api::NameDisplayData out{};
    for (const auto &run : nameDisplay.choice())
    {
        if (run.isDisplayText())
        {
            const auto &ft = run.asDisplayText();
            api::NameDisplaySegment segment{std::string{ft.value()}};
            readNameDisplaySegmentFormatting(ft, segment);
            out.segments.push_back(std::move(segment));
        }
        else if (run.isAccidentalText())
        {
            const auto &at = run.asAccidentalText();
            Converter converter;
            api::AccidentalTextData accidentalText;
            accidentalText.accidental = converter.convert(at.value());
            if (at.smufl().has_value())
            {
                accidentalText.smufl = at.smufl()->toString();
            }
            api::NameDisplaySegment segment{std::move(accidentalText)};
            readNameDisplaySegmentFormatting(at, segment);
            out.segments.push_back(std::move(segment));
        }
    }
    if (nameDisplay.printObject().has_value())
    {
        out.printObject = nameDisplay.printObject()->tag() == core::YesNo::Tag::yes ? api::Bool::yes : api::Bool::no;
    }
    return out;
}

template <typename NAME_ELEMENT>
std::optional<api::NameDisplayData> readDeprecatedNameFormatting(const NAME_ELEMENT &nameElement)
{
    const bool hasFormatting = nameElement.fontFamily().has_value() || nameElement.fontStyle().has_value() ||
                               nameElement.fontSize().has_value() || nameElement.fontWeight().has_value() ||
                               nameElement.color().has_value() || nameElement.defaultX().has_value() ||
                               nameElement.defaultY().has_value() || nameElement.relativeX().has_value() ||
                               nameElement.relativeY().has_value() || nameElement.justify().has_value();
    if (!hasFormatting)
    {
        return std::nullopt;
    }
    // justify has no place on a segment, so it is not kept.
    api::NameDisplaySegment segment{std::string{nameElement.value()}};
    readNameDisplaySegmentFormatting(nameElement, segment);
    api::NameDisplayData out;
    out.segments.push_back(std::move(segment));
    return out;
}

template std::optional<api::NameDisplayData> readDeprecatedNameFormatting(const core::PartName &);
template std::optional<api::NameDisplayData> readDeprecatedNameFormatting(const core::GroupName &);

core::NameDisplay makeNameDisplay(const api::NameDisplayData &nameDisplayData, const DiagnosticsContext &diagnostics,
                                  const api::Location &location, core::PackContext &packContext)
{
    core::NameDisplay nameDisplay{packContext};
    for (const auto &segment : nameDisplayData.segments)
    {
        if (segment.isText())
        {
            core::FormattedText ft{packContext};
            ft.setValue(segment.text());
            writeNameDisplaySegmentFormatting(segment, ft);
            nameDisplay.addChoice(core::NameDisplayChoice::displayText(std::move(ft)));
            continue;
        }

        const auto accidentalText = segment.accidentalText();
        // Accidental::none is no sign at all, so it does not write a run.
        if (accidentalText.accidental == api::Accidental::none)
        {
            continue;
        }
        Converter converter;
        core::AccidentalText at{packContext};
        at.setValue(converter.convert(accidentalText.accidental));
        // An empty glyph name does not name a glyph, so it is treated the same as no smufl.
        if (accidentalText.smufl.has_value() && !accidentalText.smufl->empty())
        {
            // The strict parse: the lenient one would repair a wrong name into some other glyph.
            core::SmuflAccidentalGlyphName glyph;
            if (core::SmuflAccidentalGlyphName::tryParse(*accidentalText.smufl, glyph))
            {
                at.setSmufl(std::move(glyph));
            }
            else
            {
                diagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, location,
                                   "name accidental smufl \"" + *accidentalText.smufl +
                                       "\" is not a SMuFL accidental glyph name and is not written");
            }
        }
        writeNameDisplaySegmentFormatting(segment, at);
        nameDisplay.addChoice(core::NameDisplayChoice::accidentalText(std::move(at)));
    }
    if (nameDisplayData.printObject != api::Bool::unspecified)
    {
        nameDisplay.setPrintObject(nameDisplayData.printObject == api::Bool::yes ? core::YesNo::yes()
                                                                                 : core::YesNo::no());
    }
    return nameDisplay;
}
} // namespace impl
} // namespace mx
