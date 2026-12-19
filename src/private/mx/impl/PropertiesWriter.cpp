// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/PropertiesWriter.h"
#include "mx/core/Decimal.h"
#include "mx/core/OneOrMore.h"
#include "mx/core/generated/Attributes.h"
#include "mx/core/generated/AttributesChoice.h"
#include "mx/core/generated/Cancel.h"
#include "mx/core/generated/Clef.h"
#include "mx/core/generated/ClefGroup.h"
#include "mx/core/generated/Fifths.h"
#include "mx/core/generated/ForPart.h"
#include "mx/core/generated/Interchangeable.h"
#include "mx/core/generated/Key.h"
#include "mx/core/generated/KeyAccidental.h"
#include "mx/core/generated/KeyChoice.h"
#include "mx/core/generated/LineDetail.h"
#include "mx/core/generated/MeasureStyle.h"
#include "mx/core/generated/MeasureStyleChoice.h"
#include "mx/core/generated/Mode.h"
#include "mx/core/generated/MultipleRest.h"
#include "mx/core/generated/MusicDataChoice.h"
#include "mx/core/generated/NonNegativeDecimal.h"
#include "mx/core/generated/NonNegativeInteger.h"
#include "mx/core/generated/NonTraditionalKeyGroup.h"
#include "mx/core/generated/PartClef.h"
#include "mx/core/generated/PartSymbol.h"
#include "mx/core/generated/PartTranspose.h"
#include "mx/core/generated/PartwiseMeasure.h"
#include "mx/core/generated/PositiveDivisions.h"
#include "mx/core/generated/PositiveInteger.h"
#include "mx/core/generated/Semitones.h"
#include "mx/core/generated/StaffDetails.h"
#include "mx/core/generated/StaffDetailsGroup.h"
#include "mx/core/generated/StaffLine.h"
#include "mx/core/generated/StaffLinePosition.h"
#include "mx/core/generated/StaffNumber.h"
#include "mx/core/generated/StaffSize.h"
#include "mx/core/generated/StaffTuning.h"
#include "mx/core/generated/Tenths.h"
#include "mx/core/generated/Time.h"
#include "mx/core/generated/TimeChoice.h"
#include "mx/core/generated/TimeChoiceGroup.h"
#include "mx/core/generated/TimeRelation.h"
#include "mx/core/generated/TimeSeparator.h"
#include "mx/core/generated/TimeSignatureGroup.h"
#include "mx/core/generated/TimeSymbol.h"
#include "mx/core/generated/TraditionalKeyGroup.h"
#include "mx/core/generated/Transpose.h"
#include "mx/core/generated/YesNo.h"
#include "mx/impl/Converter.h"
#include "mx/impl/IdFunctions.h"
#include "mx/impl/MeasureStyleFunctions.h"
#include "mx/impl/PrintFunctions.h"
#include "mx/impl/TuningFunctions.h"

namespace mx
{
namespace impl
{

PropertiesWriter::PropertiesWriter(core::PartwiseMeasure &inPartwiseMeasure, core::PackContext &packContext,
                                   DiagnosticsContext diagnostics, api::Location location)
    : myAttributes{packContext}, myHasContent{false}, myPartwiseMeasure{inPartwiseMeasure}, myPackContext{packContext},
      myDiagnostics{std::move(diagnostics)}, myLocation{std::move(location)}
{
}

void PropertiesWriter::clearBuffer()
{
    allocate();
}

void PropertiesWriter::flushBuffer()
{
    if (!isPropertiesEmpty())
    {
        myPartwiseMeasure.addMusicData(core::MusicDataChoice::attributes(std::move(myAttributes)));
    }
    allocate();
}

bool PropertiesWriter::isPropertiesEmpty()
{
    return !myHasContent;
}

void PropertiesWriter::writeDivisions(int value)
{
    myAttributes.setDivisions(core::PositiveDivisions{core::Decimal{static_cast<double>(value)}});
    myHasContent = true;
}

void PropertiesWriter::writeMultipleRest(const api::MultiMeasureRestData &inRest, int staffCount)
{
    core::MultipleRest multipleRest{myPackContext};
    multipleRest.setValue(measureStylePositive(inRest.measures, "multiple rest measures", myDiagnostics, myLocation));
    if (inRest.useSymbols != api::Bool::unspecified)
    {
        multipleRest.setUseSymbols(inRest.useSymbols == api::Bool::yes ? core::YesNo::yes() : core::YesNo::no());
    }

    core::MeasureStyle measureStyle{myPackContext};
    if (inRest.staffIndex.has_value())
    {
        if (*inRest.staffIndex >= 0 && *inRest.staffIndex < staffCount)
        {
            measureStyle.setNumber(core::StaffNumber{*inRest.staffIndex + 1});
        }
        else
        {
            myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted, myLocation,
                                 "multiple rest staff index " + std::to_string(*inRest.staffIndex) +
                                     " is not a staff of the part; applying it to all staves");
        }
    }
    writeMeasureStyleFormatting(inRest.fontData, inRest.color, measureStyle);
    impl::setId(inRest.id, measureStyle, myDiagnostics, myLocation);
    measureStyle.setChoice(core::MeasureStyleChoice::multipleRest(std::move(multipleRest)));
    writeMeasureStyle(std::move(measureStyle));
}

void PropertiesWriter::writeMeasureStyle(core::MeasureStyle measureStyle)
{
    myAttributes.addMeasureStyle(std::move(measureStyle));
    myHasContent = true;
}

void PropertiesWriter::writeKey(int staffIndex, const api::KeyData &inKeyData)
{
    core::Key key{myPackContext};
    impl::setId(inKeyData.id, key, myDiagnostics, myLocation);

    if (staffIndex >= 0)
    {
        key.setNumber(core::StaffNumber{staffIndex + 1});
    }

    if (inKeyData.printObject != api::Bool::unspecified)
    {
        Converter converter;
        key.setPrintObject(converter.convert(inKeyData.printObject));
    }

    if (inKeyData.nonTraditional.empty())
    {
        writeTraditionalKey(inKeyData, key);
    }
    else
    {
        writeNonTraditionalKey(inKeyData, key);
    }

    myAttributes.addKey(std::move(key));
    myHasContent = true;
}

void PropertiesWriter::writeNonTraditionalKey(const api::KeyData &inKeyData, core::Key &ioKey) const
{
    Converter converter;
    std::vector<core::NonTraditionalKeyGroup> groups;
    for (const auto &keyComponent : inKeyData.nonTraditional)
    {
        core::NonTraditionalKeyGroup nt{myPackContext};
        if (keyComponent.accidental == api::Accidental::other)
        {
            myDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, myLocation,
                                 "a key-accidental of other is not supported and is not written");
        }
        else if (keyComponent.accidental != api::Accidental::none)
        {
            core::KeyAccidental ka{myPackContext};
            ka.setValue(converter.convert(keyComponent.accidental));
            nt.setKeyAccidental(std::move(ka));
        }
        const auto isUnknown = keyComponent.step == api::Step::unspecified;
        if (isUnknown)
        {
            myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::missingValueDefaulted, myLocation,
                                 "key-step is unspecified; using C");
        }
        const auto step = isUnknown ? api::Step::c : keyComponent.step;
        nt.setKeyStep(converter.convert(step));
        const auto alter = Converter::convertToAlter(keyComponent.alter, keyComponent.cents);
        nt.setKeyAlter(core::Semitones{core::Decimal{alter}});
        groups.push_back(std::move(nt));
    }
    ioKey.setChoice(core::KeyChoice::nonTraditionalKey(std::move(groups)));
}

void PropertiesWriter::writeTraditionalKey(const api::KeyData &inKeyData, core::Key &ioKey) const
{
    core::TraditionalKeyGroup tkg{myPackContext};
    tkg.setFifths(core::Fifths{inKeyData.fifths});

    if (inKeyData.cancel != 0)
    {
        core::Cancel cancel{myPackContext};
        cancel.setValue(core::Fifths{inKeyData.cancel});
        if (inKeyData.cancelLocation != api::CancelLocation::unspecified)
        {
            Converter converter;
            cancel.setLocation(converter.convert(inKeyData.cancelLocation));
        }
        tkg.setCancel(std::move(cancel));
    }

    // an unspecified or unsupported mode converts to an empty core::Mode, which has no spelling to
    // write; every other KeyMode, including none, writes its <mode> element
    const Converter modeConverter;
    auto mode = modeConverter.convert(inKeyData.mode);
    if (!mode.value().empty())
    {
        tkg.setMode(std::move(mode));
    }

    ioKey.setChoice(core::KeyChoice::traditionalKey(std::move(tkg)));
}

// converts a list of api fractions (a primary or interchangeable meter) to a core OneOrMore;
// an (invalid) empty meter falls back to a single 4/4 pair
static core::OneOrMore<core::TimeSignatureGroup> propertiesWriterTimeSignatureGroups(
    const std::vector<api::TimeFraction> &inFractions, const DiagnosticsContext &diagnostics,
    const api::Location &location)
{
    std::vector<core::TimeSignatureGroup> groups;
    for (const auto &fraction : inFractions)
    {
        core::TimeSignatureGroup tsg{};
        tsg.setBeats(fraction.beats);
        tsg.setBeatType(fraction.beatType);
        groups.push_back(std::move(tsg));
    }
    if (groups.empty())
    {
        diagnostics.report(api::Severity::warning, api::DiagnosticCode::missingValueDefaulted, location,
                           "time signature has no fractions; using 4/4");
        core::TimeSignatureGroup tsg{};
        tsg.setBeats("4");
        tsg.setBeatType("4");
        groups.push_back(std::move(tsg));
    }
    core::OneOrMore<core::TimeSignatureGroup> result{};
    result.setItems(std::move(groups));
    return result;
}

// builds the metered (group) TimeChoice from an api MeteredTimeSignature, and sets the meter's own
// symbol/separator on the <time> element
static void propertiesWriterSetMetered(core::Time &ioTime, const api::MeteredTimeSignature &inMetered,
                                       const Converter &converter, const DiagnosticsContext &diagnostics,
                                       const api::Location &location, core::PackContext &packContext)
{
    core::TimeChoiceGroup tcg{packContext};
    tcg.setTimeSignature(propertiesWriterTimeSignatureGroups(inMetered.fractions, diagnostics, location));

    if (inMetered.interchangeable.has_value())
    {
        const auto &alternate = *inMetered.interchangeable;
        core::Interchangeable interchangeable{packContext};
        interchangeable.setTimeSignature(
            propertiesWriterTimeSignatureGroups(alternate.fractions, diagnostics, location));
        if (alternate.relation != api::TimeRelation::unspecified)
        {
            interchangeable.setTimeRelation(converter.convert(alternate.relation));
        }
        if (alternate.symbol != api::ComplexTimeSymbol::unspecified)
        {
            interchangeable.setSymbol(converter.convert(alternate.symbol));
        }
        if (alternate.separator != api::TimeSeparator::unspecified)
        {
            interchangeable.setSeparator(converter.convert(alternate.separator));
        }
        tcg.setInterchangeable(std::move(interchangeable));
    }

    ioTime.setChoice(core::TimeChoice::group(std::move(tcg)));

    if (inMetered.symbol != api::ComplexTimeSymbol::unspecified)
    {
        ioTime.setSymbol(converter.convert(inMetered.symbol));
    }
    if (inMetered.separator != api::TimeSeparator::unspecified)
    {
        ioTime.setSeparator(converter.convert(inMetered.separator));
    }
}

void PropertiesWriter::writeTime(const api::TimeChoice &value, int staffIndex)
{
    Converter converter;
    core::Time time{myPackContext};
    impl::setId(value.id, time, myDiagnostics, myLocation);

    if (value.isSimple())
    {
        const auto &simple = value.simple();
        core::TimeChoiceGroup tcg{myPackContext};
        std::vector<api::TimeFraction> fractions{simple.fraction};
        tcg.setTimeSignature(propertiesWriterTimeSignatureGroups(fractions, myDiagnostics, myLocation));
        time.setChoice(core::TimeChoice::group(std::move(tcg)));
        if (simple.symbol != api::TimeSignatureSymbol::unspecified)
        {
            time.setSymbol(converter.convert(simple.symbol));
        }
    }
    else
    {
        const auto &complex = value.complex();
        if (complex.isSenzaMisura())
        {
            // the symbol attribute is not used with senza-misura
            time.setChoice(core::TimeChoice::senzaMisura(complex.senzaMisura()));
        }
        else
        {
            propertiesWriterSetMetered(time, complex.metered(), converter, myDiagnostics, myLocation, myPackContext);
        }
    }

    if (value.display != api::Bool::unspecified)
    {
        time.setPrintObject(converter.convert(value.display));
    }

    if (staffIndex != api::INDEX_UNSPECIFIED)
    {
        time.setNumber(core::StaffNumber{staffIndex + 1});
    }

    myAttributes.addTime(std::move(time));
    myHasContent = true;
}

void PropertiesWriter::writeNumStaves(int value)
{
    myAttributes.setStaves(core::NonNegativeInteger{value});
    myHasContent = true;
}

void PropertiesWriter::writeStaffDetails(int staffIndex, const api::StaffDetailsData &inDetails)
{
    core::StaffDetails staffDetails{myPackContext};
    Converter converter;

    if (staffIndex >= 0)
    {
        staffDetails.setNumber(core::StaffNumber{staffIndex + 1});
    }

    if (inDetails.showFrets != api::ShowFrets::unspecified)
    {
        staffDetails.setShowFrets(converter.convert(inDetails.showFrets));
    }

    if (inDetails.printObject != api::Bool::unspecified)
    {
        staffDetails.setPrintObject(converter.convert(inDetails.printObject));
    }

    if (inDetails.printSpacing != api::Bool::unspecified)
    {
        staffDetails.setPrintSpacing(converter.convert(inDetails.printSpacing));
    }

    if (inDetails.staffType != api::StaffType::unspecified)
    {
        staffDetails.setStaffType(converter.convert(inDetails.staffType));
    }

    if (inDetails.staffLines.has_value())
    {
        core::StaffDetailsGroup sdg{myPackContext};
        const core::NonNegativeInteger staffLines{*inDetails.staffLines};
        reportAdjusted(myDiagnostics, myLocation, "staff-lines", *inDetails.staffLines, staffLines.value());
        sdg.setStaffLines(staffLines);
        for (const auto &lineDetailData : inDetails.lineDetails)
        {
            core::LineDetail lineDetail{myPackContext};
            const core::StaffLine line{lineDetailData.line};
            reportAdjusted(myDiagnostics, myLocation, "line-detail line", lineDetailData.line, line.value());
            lineDetail.setLine(line);
            if (lineDetailData.width.has_value())
            {
                lineDetail.setWidth(core::Tenths{core::Decimal{*lineDetailData.width}});
            }
            if (lineDetailData.color.has_value())
            {
                lineDetail.setColor(createCoreColor(*lineDetailData.color));
            }
            if (lineDetailData.lineType != api::LineType::unspecified)
            {
                lineDetail.setLineType(converter.convert(lineDetailData.lineType));
            }
            if (lineDetailData.printObject != api::Bool::unspecified)
            {
                lineDetail.setPrintObject(converter.convert(lineDetailData.printObject));
            }
            sdg.addLineDetail(std::move(lineDetail));
        }
        staffDetails.setGroup(std::move(sdg));
    }

    for (const auto &tuning : inDetails.staffTunings)
    {
        core::StaffTuning staffTuning{myPackContext};
        const core::StaffLine line{tuning.line};
        reportAdjusted(myDiagnostics, myLocation, "staff-tuning line", tuning.line, line.value());
        staffTuning.setLine(line);
        staffTuning.setTuning(makeTuningGroup(tuning, converter, myDiagnostics, myLocation, "staff-tuning"));
        staffDetails.addStaffTuning(std::move(staffTuning));
    }

    if (inDetails.capo.has_value())
    {
        const core::NonNegativeInteger capo{*inDetails.capo};
        reportAdjusted(myDiagnostics, myLocation, "capo", *inDetails.capo, capo.value());
        staffDetails.setCapo(capo);
    }

    if (inDetails.staffSize.has_value())
    {
        core::StaffSize size{myPackContext};
        const core::NonNegativeDecimal staffSize{core::Decimal{*inDetails.staffSize}};
        reportAdjusted(myDiagnostics, myLocation, "staff-size", *inDetails.staffSize,
                       static_cast<double>(staffSize.value().value()));
        size.setValue(staffSize);
        if (inDetails.staffScaling.has_value())
        {
            const core::NonNegativeDecimal scaling{core::Decimal{*inDetails.staffScaling}};
            reportAdjusted(myDiagnostics, myLocation, "staff-size scaling", *inDetails.staffScaling,
                           static_cast<double>(scaling.value().value()));
            size.setScaling(scaling);
        }
        staffDetails.setStaffSize(std::move(size));
    }

    myAttributes.addStaffDetails(std::move(staffDetails));
    myHasContent = true;
}

void PropertiesWriter::writeClef(int staffIndex, const api::ClefData &inClefData)
{
    core::Clef mxClef{myPackContext};
    impl::setId(inClefData.id, mxClef, myDiagnostics, myLocation);

    // staffIndex < 0 means a single-staff part (the caller's clefStaffIndex() collapses it), so the
    // auto rule omits the implied 1; staffIndex >= 0 is a multi-staff part, so the auto rule emits
    // staffIndex + 1. writeStaffNumber forces the decision either way (round-trip fidelity).
    bool includeNumber = staffIndex >= 0;
    if (inClefData.writeStaffNumber == api::Bool::yes)
    {
        includeNumber = true;
    }
    else if (inClefData.writeStaffNumber == api::Bool::no)
    {
        includeNumber = false;
    }
    if (includeNumber)
    {
        mxClef.setNumber(core::StaffNumber{staffIndex >= 0 ? staffIndex + 1 : 1});
    }

    Converter converter;
    core::ClefGroup cg{myPackContext};
    cg.setSign(converter.convert(inClefData.symbol));

    if (inClefData.isLineSpecified)
    {
        cg.setLine(core::StaffLinePosition{inClefData.line});
    }

    if (inClefData.isOctaveChangeSpecified)
    {
        cg.setClefOctaveChange(inClefData.octaveChange);
    }

    if (inClefData.additional != api::Bool::unspecified)
    {
        mxClef.setAdditional(converter.convert(inClefData.additional));
    }

    // after-barline states which side of the barline a start-of-measure clef prints on. MusicXML
    // ignores it on mid-measure clefs, so those emit nothing.
    if (inClefData.location == api::ClefLocation::afterBarline)
    {
        mxClef.setAfterBarline(core::YesNo::yes());
    }
    else if (inClefData.location == api::ClefLocation::beforeBarline)
    {
        mxClef.setAfterBarline(core::YesNo::no());
    }

    if (inClefData.printObject != api::Bool::unspecified)
    {
        mxClef.setPrintObject(converter.convert(inClefData.printObject));
    }

    mxClef.setClef(std::move(cg));
    myAttributes.addClef(std::move(mxClef));
    myHasContent = true;
}

void PropertiesWriter::writePartSymbol(const api::PartSymbolData &inPartSymbolData)
{
    Converter converter;
    core::PartSymbol ps{myPackContext};
    ps.setValue(converter.convert(inPartSymbolData.value));
    if (inPartSymbolData.topStaff >= 1)
    {
        ps.setTopStaff(core::StaffNumber{inPartSymbolData.topStaff});
    }
    if (inPartSymbolData.bottomStaff >= 1)
    {
        ps.setBottomStaff(core::StaffNumber{inPartSymbolData.bottomStaff});
    }
    myAttributes.setPartSymbol(std::move(ps));
    myHasContent = true;
}

void PropertiesWriter::writeTranspose(int staffIndex, const api::TransposeData &inTransposeData)
{
    auto xpose = Converter::convertToTranspose(inTransposeData);
    impl::setId(inTransposeData.id, xpose, myDiagnostics, myLocation);

    if (staffIndex >= 0)
    {
        xpose.setNumber(core::StaffNumber{staffIndex + 1});
    }

    if (myAttributes.choice().isForPart() && !myAttributes.choice().asForPart().empty())
    {
        flushBuffer();
    }

    std::vector<core::Transpose> vec;
    if (myAttributes.choice().isTranspose())
    {
        const auto present = myAttributes.choice().asTranspose();
        vec.assign(present.begin(), present.end());
    }
    vec.push_back(std::move(xpose));
    myAttributes.setChoice(core::AttributesChoice::transpose(std::move(vec)));
    myHasContent = true;
}

void PropertiesWriter::writeForPart(const api::ForPartData &inForPartData)
{
    core::ForPart forPart{myPackContext};
    impl::setId(inForPartData.id, forPart, myDiagnostics, myLocation);

    if (inForPartData.staffIndex >= 0)
    {
        forPart.setNumber(core::StaffNumber{inForPartData.staffIndex + 1});
    }

    if (inForPartData.partClef.has_value())
    {
        const auto &partClefData = *inForPartData.partClef;
        Converter converter;
        core::ClefGroup cg{myPackContext};
        cg.setSign(converter.convert(partClefData.symbol));
        cg.setLine(core::StaffLinePosition{partClefData.line});
        if (partClefData.octaveChange != 0)
        {
            cg.setClefOctaveChange(partClefData.octaveChange);
        }
        core::PartClef partClef{myPackContext};
        partClef.setClef(std::move(cg));
        forPart.setPartClef(std::move(partClef));
    }

    core::PartTranspose partTranspose{myPackContext};
    partTranspose.setTranspose(Converter::convertToTransposeGroup(inForPartData.chromatic, inForPartData.diatonic));
    forPart.setPartTranspose(std::move(partTranspose));

    if (myAttributes.choice().isTranspose() && !myAttributes.choice().asTranspose().empty())
    {
        flushBuffer();
    }

    std::vector<core::ForPart> vec;
    if (myAttributes.choice().isForPart())
    {
        const auto present = myAttributes.choice().asForPart();
        vec.assign(present.begin(), present.end());
    }
    vec.push_back(std::move(forPart));
    myAttributes.setChoice(core::AttributesChoice::forPart(std::move(vec)));
    myHasContent = true;
}

void PropertiesWriter::allocate()
{
    myAttributes = core::Attributes{myPackContext};
    myHasContent = false;
}

} // namespace impl
} // namespace mx
