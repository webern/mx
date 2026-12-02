// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/NameDisplayFunctions.h"

#include "mx/core/generated/AccidentalText.h"
#include "mx/core/generated/AccidentalValue.h"
#include "mx/core/generated/FormattedText.h"
#include "mx/core/generated/NameDisplay.h"
#include "mx/core/generated/NameDisplayChoice.h"
#include "mx/core/generated/YesNo.h"
#include "mx/impl/Converter.h"
#include "mx/impl/PositionFunctions.h"
#include "mx/impl/PrintFunctions.h"

#include <sstream>

namespace mx
{
namespace impl
{
std::string extractDisplayText(const core::NameDisplay &nameDisplay)
{
    std::stringstream ss;
    for (const auto &c : nameDisplay.choice())
    {
        if (c.isDisplayText())
        {
            ss << c.asDisplayText().value();
        }
        else if (c.isAccidentalText())
        {
            if (c.asAccidentalText().value().tag() == core::AccidentalValue::Tag::flat)
            {
                ss << "b"; // TODO - support accidental text correctly
            }
            else if (c.asAccidentalText().value().tag() == core::AccidentalValue::Tag::sharp)
            {
                ss << "#";
            }
        }
    }
    return ss.str();
}

std::string extractDisplayHeadText(const core::NameDisplay &nameDisplay)
{
    const auto &runs = nameDisplay.choice();
    if (runs.empty() || !runs.front().isDisplayText())
    {
        return std::string{};
    }
    return runs.front().asDisplayText().value();
}

void extractDisplayFormatting(const core::NameDisplay &nameDisplay, api::PrintData &outPrintData,
                              api::PositionData &outPositionData)
{
    const auto &runs = nameDisplay.choice();
    if (runs.empty() || !runs.front().isDisplayText())
    {
        return;
    }
    const auto &ft = runs.front().asDisplayText();
    outPrintData = getPrintData(ft);
    outPositionData = getPositionData(ft);
}

std::vector<api::NameDisplaySegment> extractDisplayContinuations(const core::NameDisplay &nameDisplay)
{
    std::vector<api::NameDisplaySegment> out;
    const auto &runs = nameDisplay.choice();
    const bool hasHead = !runs.empty() && runs.front().isDisplayText();
    for (size_t i = hasHead ? 1 : 0; i < runs.size(); ++i)
    {
        const auto &run = runs[i];
        if (run.isDisplayText())
        {
            const auto &ft = run.asDisplayText();
            api::NameDisplaySegment segment{ft.value()};
            segment.printData = getPrintData(ft);
            segment.positionData = getPositionData(ft);
            out.push_back(std::move(segment));
        }
        else if (run.isAccidentalText())
        {
            const auto &at = run.asAccidentalText();
            Converter converter;
            api::NameDisplaySegment segment{converter.convert(at.value())};
            segment.printData = getPrintData(at);
            segment.positionData = getPositionData(at);
            out.push_back(std::move(segment));
        }
    }
    return out;
}

core::NameDisplay makeNameDisplay(const std::string &text)
{
    return makeNameDisplay(text, api::PrintData{}, api::PositionData{});
}

core::NameDisplay makeNameDisplay(const std::string &text, const api::PrintData &printData,
                                  const api::PositionData &positionData)
{
    core::NameDisplay nameDisplay{};
    core::FormattedText ft{};
    ft.setValue(text);
    // Emit font/color and the print-style position attributes onto the
    // <display-text> run -- the modern, non-deprecated home for this
    // formatting. (print-object is not a <display-text> attribute, so the
    // PrintData::printObject field is intentionally not applied here.)
    setAttributesFromPrintData(printData, ft);
    setAttributesFromPositionData(positionData, ft);
    nameDisplay.addChoice(core::NameDisplayChoice::displayText(ft));
    return nameDisplay;
}

core::NameDisplay makeNameDisplay(const std::string &text, const api::PrintData &printData,
                                  const api::PositionData &positionData,
                                  const std::vector<api::NameDisplaySegment> &continuations)
{
    core::NameDisplay nameDisplay{};
    if (!text.empty() || continuations.empty())
    {
        nameDisplay = makeNameDisplay(text, printData, positionData);
    }

    for (const auto &segment : continuations)
    {
        if (segment.isAccidental())
        {
            // Accidental::none is no sign at all, so it does not write a run.
            if (segment.accidental() == api::Accidental::none)
            {
                continue;
            }
            Converter converter;
            core::AccidentalText at{};
            at.setValue(converter.convert(segment.accidental()));
            setAttributesFromPrintData(segment.printData, at);
            setAttributesFromPositionData(segment.positionData, at);
            nameDisplay.addChoice(core::NameDisplayChoice::accidentalText(at));
        }
        else
        {
            core::FormattedText ft{};
            ft.setValue(segment.text());
            setAttributesFromPrintData(segment.printData, ft);
            setAttributesFromPositionData(segment.positionData, ft);
            nameDisplay.addChoice(core::NameDisplayChoice::displayText(ft));
        }
    }
    return nameDisplay;
}

api::NameDisplayData readNameDisplayData(const core::NameDisplay &nameDisplay)
{
    api::NameDisplayData out{};
    out.text = extractDisplayHeadText(nameDisplay);
    extractDisplayFormatting(nameDisplay, out.printData, out.positionData);
    out.continuations = extractDisplayContinuations(nameDisplay);
    if (nameDisplay.printObject().has_value())
    {
        out.printData.printObject =
            nameDisplay.printObject()->tag() == core::YesNo::Tag::yes ? api::Bool::yes : api::Bool::no;
    }
    return out;
}

core::NameDisplay makeNameDisplay(const api::NameDisplayData &nameDisplayData)
{
    auto nameDisplay = makeNameDisplay(nameDisplayData.text, nameDisplayData.printData, nameDisplayData.positionData,
                                       nameDisplayData.continuations);
    if (nameDisplayData.printData.printObject != api::Bool::unspecified)
    {
        nameDisplay.setPrintObject(nameDisplayData.printData.printObject == api::Bool::yes ? core::YesNo::yes()
                                                                                           : core::YesNo::no());
    }
    return nameDisplay;
}
} // namespace impl
} // namespace mx
