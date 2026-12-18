// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/EncodingFunctions.h"
#include "mx/core/Attribution.h"
#include "mx/core/NameToken.h"
#include "mx/core/generated/Encoding.h"
#include "mx/core/generated/EncodingChoice.h"
#include "mx/core/generated/Identification.h"
#include "mx/core/generated/Miscellaneous.h"
#include "mx/core/generated/MiscellaneousField.h"
#include "mx/core/generated/ScoreHeaderGroup.h"
#include "mx/core/generated/Supports.h"
#include "mx/core/generated/TypedText.h"
#include "mx/core/generated/YesNo.h"
#include "mx/core/generated/YyyyMmDd.h"

namespace mx
{
namespace impl
{
void createEncoding(const api::EncodingData &inEncoding, core::ScoreHeaderGroup &header,
                    const DiagnosticsContext &diagnostics, core::PackContext &packContext)
{
    // The old code mutated co-allocated identification/encoding through
    // shared pointers; under value semantics we build local copies and
    // install them at the end if anything was set.
    core::Identification identification = header.identification().value_or(core::Identification{packContext});
    core::Encoding encoding = identification.encoding().value_or(core::Encoding{packContext});
    bool hasIdentification = header.identification().has_value();
    bool hasEncoding = identification.encoding().has_value();

    if (!inEncoding.encoder.empty())
    {
        hasIdentification = true;
        hasEncoding = true;
        core::TypedText encoder{packContext};
        encoder.setValue(inEncoding.encoder);
        encoding.addChoice(core::EncodingChoice::encoder(std::move(encoder)));
    }

    // Emit <software> before <encoding-date>: this is the order the common
    // authoring tools (MuseScore, Finale, Sibelius) write, so it minimizes
    // <encoding> child reordering on round-trip. MusicXML's encoding choice has
    // no required order, so any order is schema-valid.
    for (const auto &s : inEncoding.software)
    {
        hasIdentification = true;
        hasEncoding = true;
        encoding.addChoice(core::EncodingChoice::software(s));
    }

    core::YyyyMmDd tryDate{inEncoding.encodingDate.year, inEncoding.encodingDate.month, inEncoding.encodingDate.day};
    const bool isYearValid = inEncoding.encodingDate.year == tryDate.year();
    const bool isMonthValid = inEncoding.encodingDate.month == tryDate.month();
    const bool isDayValid = inEncoding.encodingDate.day == tryDate.day();
    if (isYearValid || isMonthValid || isDayValid)
    {
        if (!isYearValid || !isMonthValid || !isDayValid)
        {
            const auto &date = inEncoding.encodingDate;
            diagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted, api::Location{},
                               "encoding-date " + std::to_string(date.year) + "-" + std::to_string(date.month) + "-" +
                                   std::to_string(date.day) + " is not a valid date; using " +
                                   std::to_string(tryDate.year()) + "-" + std::to_string(tryDate.month()) + "-" +
                                   std::to_string(tryDate.day()));
        }
        hasIdentification = true;
        hasEncoding = true;
        encoding.addChoice(core::EncodingChoice::encodingDate(tryDate));
    }

    if (!inEncoding.encodingDescription.empty())
    {
        hasIdentification = true;
        hasEncoding = true;
        encoding.addChoice(core::EncodingChoice::encodingDescription(inEncoding.encodingDescription));
    }

    for (const auto &s : inEncoding.supportedItems)
    {
        hasIdentification = true;
        hasEncoding = true;
        core::Supports supports{packContext};

        if (!s.elementName.empty())
        {
            supports.setElement(core::NameToken::parse(s.elementName));
        }

        if (!s.attributeName.empty())
        {
            supports.setAttribute(core::NameToken::parse(s.attributeName));
        }

        if (!s.specificValue.empty())
        {
            supports.setValue(s.specificValue);
        }

        supports.setType(s.isSupported ? core::YesNo::yes() : core::YesNo::no());
        encoding.addChoice(core::EncodingChoice::supports(std::move(supports)));
    }

    bool hasMiscellaneous = identification.miscellaneous().has_value();
    core::Miscellaneous miscellaneous = identification.miscellaneous().value_or(core::Miscellaneous{packContext});
    for (const auto &m : inEncoding.miscellaneousFields)
    {
        hasIdentification = true;
        hasEncoding = true;
        hasMiscellaneous = true;
        core::MiscellaneousField item{packContext};
        item.setName(m.key);
        item.setValue(m.value);
        miscellaneous.addMiscellaneousField(std::move(item));
    }

    if (hasMiscellaneous)
    {
        identification.setMiscellaneous(std::move(miscellaneous));
    }
    if (hasEncoding)
    {
        identification.setEncoding(std::move(encoding));
    }
    if (hasIdentification)
    {
        header.setIdentification(std::move(identification));
    }
}

api::EncodingData createEncoding(const core::Encoding &inEncoding)
{
    api::EncodingData outEncoding;
    bool isDateFound = false;
    bool isEncoderFound = false;
    bool isDescriptionFound = false;
    for (const auto &ec : inEncoding.choice())
    {
        switch (ec.kind())
        {
        case core::EncodingChoice::Kind::encodingDate: {
            if (!isDateFound)
            {
                outEncoding.encodingDate.year = ec.asEncodingDate().year();
                outEncoding.encodingDate.month = ec.asEncodingDate().month();
                outEncoding.encodingDate.day = ec.asEncodingDate().day();
                isDateFound = true;
            }
            break;
        }
        case core::EncodingChoice::Kind::encoder: {
            if (!isEncoderFound)
            {
                outEncoding.encoder = ec.asEncoder().value();
                isEncoderFound = true;
            }
            break;
        }
        case core::EncodingChoice::Kind::encodingDescription: {
            if (!isDescriptionFound)
            {
                outEncoding.encodingDescription = ec.asEncodingDescription();
                isDescriptionFound = true;
            }
            break;
        }
        case core::EncodingChoice::Kind::software: {
            // Drop mx's own provenance stamp: it is mx attribution, not user
            // content, and the writer re-adds the current one on every write.
            if (!std::string_view{ec.asSoftware()}.starts_with(core::kMxSoftwareMarker))
            {
                outEncoding.software.emplace_back(ec.asSoftware());
            }
            break;
        }
        case core::EncodingChoice::Kind::supports: {
            const auto &supportsElement = ec.asSupports();
            api::SupportedItem item;
            item.elementName = supportsElement.element().value();
            if (supportsElement.attribute().has_value())
            {
                item.attributeName = supportsElement.attribute()->value();
            }
            item.isSupported = (supportsElement.type() == core::YesNo::yes());
            if (supportsElement.value().has_value())
            {
                item.specificValue = *supportsElement.value();
            }
            outEncoding.supportedItems.push_back(std::move(item));
            break;
        }
        }
    }
    return outEncoding;
}
} // namespace impl
} // namespace mx
