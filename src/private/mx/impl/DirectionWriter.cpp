// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/DirectionWriter.h"
#include "mx/api/BarlineData.h"
#include "mx/core/Decimal.h"
#include "mx/core/OneOrMore.h"
#include "mx/core/generated/Accord.h"
#include "mx/core/generated/AccordionMiddle.h"
#include "mx/core/generated/AccordionRegistration.h"
#include "mx/core/generated/Barre.h"
#include "mx/core/generated/Bass.h"
#include "mx/core/generated/BassStep.h"
#include "mx/core/generated/BeamLevel.h"
#include "mx/core/generated/BeatUnitGroup.h"
#include "mx/core/generated/BeatUnitTied.h"
#include "mx/core/generated/Beater.h"
#include "mx/core/generated/Bracket.h"
#include "mx/core/generated/Coda.h"
#include "mx/core/generated/Dashes.h"
#include "mx/core/generated/Degree.h"
#include "mx/core/generated/DegreeAlter.h"
#include "mx/core/generated/DegreeType.h"
#include "mx/core/generated/DegreeTypeValue.h"
#include "mx/core/generated/DegreeValue.h"
#include "mx/core/generated/Direction.h"
#include "mx/core/generated/DirectionType.h"
#include "mx/core/generated/DirectionTypeChoice.h"
#include "mx/core/generated/DirectionTypeChoiceChoice.h"
#include "mx/core/generated/Divisions.h"
#include "mx/core/generated/Dynamics.h"
#include "mx/core/generated/EditorialGroup.h"
#include "mx/core/generated/EditorialVoiceDirectionGroup.h"
#include "mx/core/generated/Effect.h"
#include "mx/core/generated/Empty.h"
#include "mx/core/generated/EmptyPrintStyleAlignID.h"
#include "mx/core/generated/Extend.h"
#include "mx/core/generated/Fifths.h"
#include "mx/core/generated/Figure.h"
#include "mx/core/generated/FiguredBass.h"
#include "mx/core/generated/Fingering.h"
#include "mx/core/generated/FirstFret.h"
#include "mx/core/generated/FormattedSymbolID.h"
#include "mx/core/generated/FormattedTextID.h"
#include "mx/core/generated/Frame.h"
#include "mx/core/generated/FrameNote.h"
#include "mx/core/generated/Fret.h"
#include "mx/core/generated/Glass.h"
#include "mx/core/generated/Harmony.h"
#include "mx/core/generated/HarmonyAlter.h"
#include "mx/core/generated/HarmonyChordGroup.h"
#include "mx/core/generated/HarmonyChordGroupChoice.h"
#include "mx/core/generated/HarpPedals.h"
#include "mx/core/generated/Image.h"
#include "mx/core/generated/Inversion.h"
#include "mx/core/generated/Kind.h"
#include "mx/core/generated/LineEnd.h"
#include "mx/core/generated/Membrane.h"
#include "mx/core/generated/Metal.h"
#include "mx/core/generated/Metronome.h"
#include "mx/core/generated/MetronomeBeam.h"
#include "mx/core/generated/MetronomeChoice.h"
#include "mx/core/generated/MetronomeChoiceGroup.h"
#include "mx/core/generated/MetronomeChoiceGroup2.h"
#include "mx/core/generated/MetronomeChoiceGroup2Group.h"
#include "mx/core/generated/MetronomeChoiceGroupChoice.h"
#include "mx/core/generated/MetronomeChoiceGroupChoiceGroup.h"
#include "mx/core/generated/MetronomeNote.h"
#include "mx/core/generated/MetronomeTied.h"
#include "mx/core/generated/MetronomeTuplet.h"
#include "mx/core/generated/MusicDataChoice.h"
#include "mx/core/generated/NonNegativeInteger.h"
#include "mx/core/generated/NumberLevel.h"
#include "mx/core/generated/Numeral.h"
#include "mx/core/generated/NumeralKey.h"
#include "mx/core/generated/NumeralMode.h"
#include "mx/core/generated/NumeralRoot.h"
#include "mx/core/generated/NumeralValue.h"
#include "mx/core/generated/Octave.h"
#include "mx/core/generated/OctaveShift.h"
#include "mx/core/generated/Offset.h"
#include "mx/core/generated/OnOff.h"
#include "mx/core/generated/OtherDirection.h"
#include "mx/core/generated/OtherText.h"
#include "mx/core/generated/Pedal.h"
#include "mx/core/generated/PedalTuning.h"
#include "mx/core/generated/PedalType.h"
#include "mx/core/generated/PerMinute.h"
#include "mx/core/generated/Percussion.h"
#include "mx/core/generated/PercussionChoice.h"
#include "mx/core/generated/Pitched.h"
#include "mx/core/generated/PositiveDivisions.h"
#include "mx/core/generated/PositiveInteger.h"
#include "mx/core/generated/PrincipalVoice.h"
#include "mx/core/generated/PrincipalVoiceSymbol.h"
#include "mx/core/generated/Root.h"
#include "mx/core/generated/RootStep.h"
#include "mx/core/generated/Scordatura.h"
#include "mx/core/generated/Segno.h"
#include "mx/core/generated/Semitones.h"
#include "mx/core/generated/ShowTuplet.h"
#include "mx/core/generated/SmuflCodaGlyphName.h"
#include "mx/core/generated/SmuflGlyphName.h"
#include "mx/core/generated/SmuflPictogramGlyphName.h"
#include "mx/core/generated/SmuflSegnoGlyphName.h"
#include "mx/core/generated/Sound.h"
#include "mx/core/generated/StaffDivide.h"
#include "mx/core/generated/StaffDivideSymbol.h"
#include "mx/core/generated/StartStop.h"
#include "mx/core/generated/StartStopContinue.h"
#include "mx/core/generated/Stick.h"
#include "mx/core/generated/String.h"
#include "mx/core/generated/StringMute.h"
#include "mx/core/generated/StringNumber.h"
#include "mx/core/generated/StyleText.h"
#include "mx/core/generated/Tenths.h"
#include "mx/core/generated/TimeModificationGroup.h"
#include "mx/core/generated/Timpani.h"
#include "mx/core/generated/TuningGroup.h"
#include "mx/core/generated/UpDownStopContinue.h"
#include "mx/core/generated/Wedge.h"
#include "mx/core/generated/WedgeType.h"
#include "mx/core/generated/Wood.h"
#include "mx/core/generated/YesNo.h"
#include "mx/impl/DynamicsWriter.h"
#include "mx/impl/EditorialFunctions.h"
#include "mx/impl/FontFunctions.h"
#include "mx/impl/IdFunctions.h"
#include "mx/impl/LineFunctions.h"
#include "mx/impl/MarkDataFunctions.h"
#include "mx/impl/OttavaFunctions.h"
#include "mx/impl/PositionFunctions.h"
#include "mx/impl/PrintFunctions.h"
#include "mx/impl/SoundFunctions.h"
#include "mx/impl/SpannerFunctions.h"
#include "mx/impl/TuningFunctions.h"

#include <algorithm>
#include <iterator>

namespace mx
{
namespace impl
{

static void applyBracketLineData(const api::LineData &lineData, core::Bracket &bracket, const Converter &converter)
{
    bracket.setLineEnd(lineData.lineHook == api::LineHook::unspecified ? core::LineEnd::none()
                                                                       : converter.convert(lineData.lineHook));

    if (lineData.lineType != api::LineType::unspecified)
    {
        bracket.setLineType(converter.convert(lineData.lineType));
    }
    if (lineData.isStopLengthSpecified)
    {
        bracket.setEndLength(core::Tenths{core::Decimal{static_cast<double>(lineData.endLength)}});
    }
    if (lineData.isDashLengthSpecified)
    {
        bracket.setDashLength(core::Tenths{core::Decimal{static_cast<double>(lineData.dashLength)}});
    }
    if (lineData.isSpaceLengthSpecified)
    {
        bracket.setSpaceLength(core::Tenths{core::Decimal{static_cast<double>(lineData.spaceLength)}});
    }
}

DirectionWriter::DirectionWriter(const api::DirectionData &inDirectionData, const MeasureCursor &inCursor,
                                 const SpannerResolver &inSpannerResolver, core::PackContext &packContext,
                                 DiagnosticsContext diagnostics)
    : myDirectionData{inDirectionData}, myCursor{inCursor}, mySpannerResolver{inSpannerResolver},
      myPackContext{packContext}, myConverter{}, myDiagnostics{std::move(diagnostics)}, myPlacements{},
      myIsDirectionTypeAdded{false}
{
}

std::vector<core::MusicDataChoice> DirectionWriter::getDirectionLikeThings()
{
    std::vector<core::MusicDataChoice> output{};
    core::Direction direction{myPackContext};
    myPlacements.clear();
    myIsDirectionTypeAdded = false;

    if (myDirectionData.placement != api::Placement::unspecified)
    {
        direction.setPlacement(myConverter.convert(myDirectionData.placement));
    }

    // nullopt for unspecified, and for the bottom-of-system values that only measure numbering has.
    // <harmony> carries the same attribute; createHarmonyElements writes it there too.
    direction.setSystem(myConverter.convertDirectionSystemRelation(myDirectionData.systemRelation));

    if (myDirectionData.directive != api::Bool::unspecified)
    {
        direction.setDirective(myConverter.convert(myDirectionData.directive));
    }
    setId(myDirectionData.id, direction, myDiagnostics, cursorLocation(myCursor));

    if (myDirectionData.isStaffValueSpecified || myCursor.staffIndex != 0)
    {
        direction.setStaff(core::PositiveInteger{myCursor.staffIndex + 1});
    }

    int offset = 0;
    std::optional<core::YesNo> offsetSound{};

    if (myDirectionData.offset.has_value())
    {
        // An explicit <offset>, measured from the direction's anchor (tickTimePosition), with the
        // sound attribute offsetSound asks for. MeasureWriter moves the cursor to the anchor
        // before this.
        offset = *myDirectionData.offset;
        if (myDirectionData.offsetSound != api::Bool::unspecified)
        {
            offsetSound = myConverter.convert(myDirectionData.offsetSound);
        }
        if (offset != 0)
        {
            core::Offset coreOffset{myPackContext};
            coreOffset.setValue(core::Divisions{core::Decimal{static_cast<double>(offset)}});
            coreOffset.setSound(offsetSound);
            direction.setOffset(std::move(coreOffset));
        }
    }
    else if (myDirectionData.tickTimePosition != myCursor.tickTimePosition)
    {
        // No modeled offset, but the direction is anchored off the cursor tick: synthesize an
        // <offset> so the serialized location matches tickTimePosition, and carry playback with it
        // (sound="yes") since here the offset stands in for the note-stream position itself. A
        // <harmony> written with this direction gets the same offset, so it carries sound="yes" too.
        offset = myDirectionData.tickTimePosition - myCursor.tickTimePosition;
        offsetSound = core::YesNo::yes();
        core::Offset coreOffset{myPackContext};
        coreOffset.setValue(core::Divisions{core::Decimal{static_cast<double>(offset)}});
        coreOffset.setSound(offsetSound);
        direction.setOffset(std::move(coreOffset));
    }

    // The editorial-voice group: the direction's <footnote>, <level> and <voice>. Only emitted when
    // this direction also writes direction-type content (guarded by myIsDirectionTypeAdded below),
    // so a voice carried in from a figured-bass or harmony element never produces an empty
    // <direction>.
    auto editorialVoice = direction.editorialVoiceDirection();
    if (myDirectionData.voice >= 0)
    {
        editorialVoice.setVoice(std::to_string(myDirectionData.voice));
    }
    setEditorial(myDirectionData.level, myDirectionData.footnote, editorialVoice);
    direction.setEditorialVoiceDirection(std::move(editorialVoice));

    emitDirectionTypes(direction);

    if (myIsDirectionTypeAdded)
    {
        // The direction has other content; attach the <sound> as a child of the <direction>.
        if (myDirectionData.isSoundDataSpecified && myDirectionData.soundData.isSpecified())
        {
            core::Sound sound{myPackContext};
            writeSoundData(myDirectionData.soundData, sound, myCursor.instrumentId, myDiagnostics,
                           cursorLocation(myCursor), myPackContext);
            direction.setSound(std::move(sound));
        }

        output.push_back(core::MusicDataChoice::direction(std::move(direction)));
    }
    else if (myDirectionData.isSoundDataSpecified && myDirectionData.soundData.isSpecified())
    {
        // The direction has no other content; emit a standalone <sound> element.
        core::Sound sound{myPackContext};
        writeSoundData(myDirectionData.soundData, sound, myCursor.instrumentId, myDiagnostics, cursorLocation(myCursor),
                       myPackContext);

        if (offset != 0)
        {
            core::Offset coreOffset{myPackContext};
            coreOffset.setValue(core::Divisions{core::Decimal{static_cast<double>(offset)}});
            coreOffset.setSound(core::YesNo::yes());
            sound.setOffset(std::move(coreOffset));
        }

        output.push_back(core::MusicDataChoice::sound(std::move(sound)));
    }

    if (!myIsDirectionTypeAdded && (myDirectionData.level.has_value() || myDirectionData.footnote.has_value()))
    {
        myDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, cursorLocation(myCursor),
                             "a direction level or footnote is not written; the direction does not have any "
                             "direction types");
    }

    auto harmonyMdcs = createHarmonyElements(offset, offsetSound);
    addMusicDataChoices(std::move(harmonyMdcs), output);

    auto figuredBassMdcs = createFiguredBassElements();
    addMusicDataChoices(std::move(figuredBassMdcs), output);

    // clear state
    myPlacements.clear();
    myIsDirectionTypeAdded = false;
    return output;
}

void DirectionWriter::emitMark(api::MarkData mark, core::Direction &direction)
{
    mark.tickTimePosition = myDirectionData.tickTimePosition;

    // TODO - skip marks that aren't of the correct type (i.e. direction marks)
    // if !isDirection( mark ) continue;
    if (isMarkDynamic(mark.markType))
    {
        DynamicsWriter dynamicsWriter{mark, myCursor, myPackContext, myDiagnostics};
        core::OneOrMore<core::Dynamics> dynamicsSet{dynamicsWriter.getDynamics()};
        core::DirectionType dt{myPackContext};
        dt.setChoice(core::DirectionTypeChoice::dynamics(std::move(dynamicsSet)));
        addDirectionType(std::move(dt), direction);
    }

    if (isMarkPedal(mark.markType))
    {
        core::Pedal pedal{myPackContext};

        if (mark.positionData.placement != api::Placement::unspecified)
        {
            Converter c;
            direction.setPlacement(c.convert(mark.positionData.placement));
        }

        if (mark.markType == api::MarkType::pedal)
        {
            pedal.setType(core::PedalType::start());
        }
        else if (mark.markType == api::MarkType::damp)
        {
            pedal.setType(core::PedalType::stop());
        }

        // A pedal mark is the sign form, so it is written with line="no" and, unless the payload
        // turns the sign off, sign="yes".
        const auto pedalMarkData = mark.choice.pedal();
        pedal.setLine(core::YesNo::no());
        pedal.setSign(pedalMarkData.sign == api::Bool::no ? core::YesNo::no() : core::YesNo::yes());
        if (pedalMarkData.number.has_value())
        {
            const core::NumberLevel numberLevel{*pedalMarkData.number};
            reportAdjusted(myDiagnostics, cursorLocation(myCursor), "pedal number", *pedalMarkData.number,
                           numberLevel.value());
            pedal.setNumber(numberLevel);
        }
        if (pedalMarkData.abbreviated != api::Bool::unspecified)
        {
            pedal.setAbbreviated(myConverter.convert(pedalMarkData.abbreviated));
        }
        setAttributesFromPositionData(mark.positionData, pedal);
        core::DirectionType dt{myPackContext};
        dt.setChoice(core::DirectionTypeChoice::pedal(std::move(pedal)));
        addDirectionType(std::move(dt), direction);
    }

    if (!isMarkDynamic(mark.markType) && !isMarkPedal(mark.markType))
    {
        myDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, cursorLocation(myCursor),
                             "a direction mark that is not a dynamic or pedal is not written");
    }
}

core::PedalType corePedalType(api::PedalLineKind kind)
{
    switch (kind)
    {
    case api::PedalLineKind::start:
        return core::PedalType::start();
    case api::PedalLineKind::stop:
        return core::PedalType::stop();
    case api::PedalLineKind::sostenuto:
        return core::PedalType::sostenuto();
    case api::PedalLineKind::change:
        return core::PedalType::change();
    case api::PedalLineKind::continueLine:
        return core::PedalType::continue_();
    case api::PedalLineKind::discontinue:
        return core::PedalType::discontinue();
    case api::PedalLineKind::resume:
        return core::PedalType::resume();
    case api::PedalLineKind::unspecified:
        break;
    }
    return core::PedalType::start();
}

void DirectionWriter::emitPedal(const api::PedalLineData &item, const void *inIdentity, core::Direction &direction)
{
    // An unspecified kind describes no pedal event; emit nothing rather than a guessed default.
    if (item.kind == api::PedalLineKind::unspecified)
    {
        return;
    }

    core::Pedal pedal{myPackContext};
    pedal.setType(corePedalType(item.kind));
    pedal.setLine(core::YesNo::yes());
    if (item.sign != api::Bool::unspecified)
    {
        pedal.setSign(myConverter.convert(item.sign));
    }
    if (item.abbreviated != api::Bool::unspecified)
    {
        pedal.setAbbreviated(myConverter.convert(item.abbreviated));
    }

    const auto number = mySpannerResolver.emittedNumber(item.number, inIdentity);
    if (number.has_value())
    {
        pedal.setNumber(core::NumberLevel{*number});
    }

    setAttributesFromPositionData(item.positionData, pedal);
    setId(item.id, pedal, myDiagnostics, cursorLocation(myCursor));
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::pedal(std::move(pedal)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitWedgeStop(const api::WedgeStop &wedgeStop, const void *inIdentity, core::Direction &direction)
{
    core::Wedge wedge{myPackContext};
    wedge.setType(core::WedgeType::stop());

    const auto number = mySpannerResolver.emittedNumber(wedgeStop.number, inIdentity);
    if (number.has_value())
    {
        wedge.setNumber(core::NumberLevel{*number});
    }

    if (wedgeStop.isSpreadSpecified)
    {
        wedge.setSpread(core::Tenths{core::Decimal{static_cast<double>(wedgeStop.spread)}});
    }
    if (wedgeStop.nienteCircle != api::Bool::unspecified)
    {
        wedge.setNiente(myConverter.convert(wedgeStop.nienteCircle));
    }
    setAttributesFromPositionData(wedgeStop.positionData, wedge);
    setId(wedgeStop.id, wedge, myDiagnostics, cursorLocation(myCursor));
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::wedge(std::move(wedge)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitWedgeStart(const api::WedgeStart &wedgeStart, const void *inIdentity,
                                     core::Direction &direction)
{
    core::Wedge wedge{myPackContext};

    if (wedgeStart.wedgeType != api::WedgeType::unspecified)
    {
        wedge.setType(myConverter.convert(wedgeStart.wedgeType));
    }
    else
    {
        myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::missingValueDefaulted,
                             cursorLocation(myCursor), "wedge type is unspecified; using crescendo");
    }

    const auto number = mySpannerResolver.emittedNumber(wedgeStart.number, inIdentity);
    if (number.has_value())
    {
        wedge.setNumber(core::NumberLevel{*number});
    }

    if (wedgeStart.isSpreadSpecified)
    {
        wedge.setSpread(core::Tenths{core::Decimal{static_cast<double>(wedgeStart.spread)}});
    }

    if (wedgeStart.nienteCircle != api::Bool::unspecified)
    {
        wedge.setNiente(myConverter.convert(wedgeStart.nienteCircle));
    }
    setAttributesFromPositionData(wedgeStart.positionData, wedge);
    setAttributesFromLineData(wedgeStart.lineData, wedge);
    if (wedgeStart.isColorSpecified)
    {
        setAttributesFromColorData(wedgeStart.colorData, wedge);
    }
    setId(wedgeStart.id, wedge, myDiagnostics, cursorLocation(myCursor));
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::wedge(std::move(wedge)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitOttavaStop(const api::OttavaStop &ottavaStop, const void *inIdentity,
                                     core::Direction &direction)
{
    core::OctaveShift os{myPackContext};
    setAttributesFromSpannerStop(ottavaStop.spannerStop, os,
                                 mySpannerResolver.emittedNumber(ottavaStop.spannerStop.number, inIdentity),
                                 myDiagnostics, cursorLocation(myCursor));
    os.setType(core::UpDownStopContinue::stop());

    // The stop has no size of its own; it inherits the size of the start it closes, which the
    // resolver pass paired for it (8 when nothing matched). Bool::no is the only value that
    // suppresses the attribute -- an authored stop leaves writeSize unspecified and still gets the
    // size, because importers such as MuseScore expect it there.
    if (ottavaStop.writeSize != api::Bool::no)
    {
        os.setSize(core::PositiveInteger{mySpannerResolver.ottavaStopSize(inIdentity)});
    }

    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::octaveShift(std::move(os)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitOttavaStart(const api::OttavaStart &ottavaStart, const void *inIdentity,
                                      core::Direction &direction)
{
    core::OctaveShift os{myPackContext};
    impl::setAttributesFromPositionData(ottavaStart.spannerStart.positionData, os);
    impl::setAttributesFromPrintData(ottavaStart.spannerStart.printData, os);
    impl::setAttributesFromLineData(ottavaStart.spannerStart.lineData, os);
    impl::setId(ottavaStart.spannerStart.id, os, myDiagnostics, cursorLocation(myCursor));

    const auto number = mySpannerResolver.emittedNumber(ottavaStart.spannerStart.number, inIdentity);
    if (number.has_value())
    {
        os.setNumber(core::NumberLevel{*number});
    }

    // An "up" ottava (o8va and friends) writes notes below their sounding pitch, which the spec
    // spells type="down"; see the OttavaType comment in api/OttavaData.h.
    switch (ottavaStart.ottavaType)
    {
    case api::OttavaType::o8va:
    case api::OttavaType::o15ma:
    case api::OttavaType::o22ma:
        os.setType(core::UpDownStopContinue::down());
        break;

    case api::OttavaType::o8vb:
    case api::OttavaType::o15mb:
    case api::OttavaType::o22mb:
        os.setType(core::UpDownStopContinue::up());
        break;

    default:
        myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::missingValueDefaulted,
                             cursorLocation(myCursor), "octave-shift type is unspecified; using up");
        break;
    }

    // size follows from ottavaType; non-8va lines need an explicit size to encode their shift, while
    // the redundant default size="8" is emitted only when writeDefaultSize is set (the source spelled
    // it out).
    const int sizeValue = ottavaTypeSize(ottavaStart.ottavaType);
    if (sizeValue != 8 || ottavaStart.writeDefaultSize)
    {
        os.setSize(core::PositiveInteger{sizeValue});
    }

    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::octaveShift(std::move(os)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitBracketStart(const api::SpannerStart &item, const void *inIdentity,
                                       core::Direction &direction)
{
    core::Bracket bracket{myPackContext};
    setAttributesFromSpannerStart(item, bracket, mySpannerResolver.emittedNumber(item.number, inIdentity),
                                  myDiagnostics, cursorLocation(myCursor));
    bracket.setType(core::StartStopContinue::start());
    setAttributesFromPositionData(item.positionData, bracket);
    setAttributesFromPrintData(item.printData, bracket);
    applyBracketLineData(item.lineData, bracket, myConverter);
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::bracket(std::move(bracket)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitBracketStop(const api::SpannerStop &item, const void *inIdentity, core::Direction &direction)
{
    core::Bracket bracket{myPackContext};
    setAttributesFromSpannerStop(item, bracket, mySpannerResolver.emittedNumber(item.number, inIdentity), myDiagnostics,
                                 cursorLocation(myCursor));
    bracket.setType(core::StartStopContinue::stop());
    applyBracketLineData(item.lineData, bracket, myConverter);
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::bracket(std::move(bracket)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitDashesStart(const api::SpannerStart &item, const void *inIdentity, core::Direction &direction)
{
    core::Dashes dashes{myPackContext};
    setAttributesFromSpannerStart(item, dashes, mySpannerResolver.emittedNumber(item.number, inIdentity), myDiagnostics,
                                  cursorLocation(myCursor));
    dashes.setType(core::StartStopContinue::start());
    setAttributesFromPositionData(item.positionData, dashes);
    setAttributesFromPrintData(item.printData, dashes);
    setAttributesFromLineData(item.lineData, dashes);
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::dashes(std::move(dashes)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitDashesStop(const api::SpannerStop &item, const void *inIdentity, core::Direction &direction)
{
    core::Dashes dashes{myPackContext};
    setAttributesFromSpannerStop(item, dashes, mySpannerResolver.emittedNumber(item.number, inIdentity), myDiagnostics,
                                 cursorLocation(myCursor));
    dashes.setType(core::StartStopContinue::stop());
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::dashes(std::move(dashes)));
    addDirectionType(std::move(dt), direction);
}

static core::BeatUnitGroup makeBeatUnitGroup(const Converter &converter, api::DurationName durationName, int dots,
                                             core::PackContext &packContext)
{
    core::BeatUnitGroup beatUnitGroup{packContext};
    beatUnitGroup.setBeatUnit(converter.convert(durationName));
    for (int d = 0; d < dots; ++d)
    {
        beatUnitGroup.addBeatUnitDot(core::Empty{});
    }
    return beatUnitGroup;
}

static core::BeatUnitTied makeBeatUnitTied(const Converter &converter, const api::BeatUnit &beatUnit,
                                           core::PackContext &packContext)
{
    core::BeatUnitTied tied{packContext};
    tied.setBeatUnit(makeBeatUnitGroup(converter, beatUnit.type, beatUnit.dots, packContext));
    return tied;
}

static core::MetronomeNote makeMetronomeNote(const Converter &converter, const api::MetronomeNoteData &note,
                                             const DiagnosticsContext &diagnostics, const api::Location &location,
                                             core::PackContext &packContext)
{
    core::MetronomeNote out{packContext};
    out.setMetronomeType(converter.convert(note.metronomeType));
    for (int d = 0; d < note.dots; ++d)
    {
        out.addMetronomeDot(core::Empty{});
    }
    for (const auto &beam : note.beams)
    {
        core::MetronomeBeam coreBeam{packContext};
        coreBeam.setValue(converter.convert(beam.value));
        if (beam.number.has_value())
        {
            coreBeam.setNumber(core::BeamLevel{*beam.number});
        }
        out.addMetronomeBeam(std::move(coreBeam));
    }
    if (note.tie.has_value())
    {
        core::MetronomeTied tied{packContext};
        tied.setType(*note.tie == api::MetronomeTieType::start ? core::StartStop::start() : core::StartStop::stop());
        out.setMetronomeTied(std::move(tied));
    }
    if (note.tuplet.has_value())
    {
        const auto &tuplet = *note.tuplet;
        core::MetronomeTuplet coreTuplet{packContext};
        coreTuplet.setActualNotes(core::NonNegativeInteger{tuplet.actualNotes});
        coreTuplet.setNormalNotes(core::NonNegativeInteger{tuplet.normalNotes});
        reportAdjusted(diagnostics, location, "metronome tuplet actual-notes", tuplet.actualNotes,
                       coreTuplet.actualNotes().value());
        reportAdjusted(diagnostics, location, "metronome tuplet normal-notes", tuplet.normalNotes,
                       coreTuplet.normalNotes().value());
        if (tuplet.normalType != api::DurationName::unspecified)
        {
            core::TimeModificationGroup group{packContext};
            group.setNormalType(converter.convert(tuplet.normalType));
            for (int d = 0; d < tuplet.normalDots; ++d)
            {
                group.addNormalDot(core::Empty{});
            }
            coreTuplet.setGroup(std::move(group));
        }
        coreTuplet.setType(tuplet.type == api::MetronomeTupletType::start ? core::StartStop::start()
                                                                          : core::StartStop::stop());
        if (tuplet.bracket != api::Bool::unspecified)
        {
            coreTuplet.setBracket(converter.convert(tuplet.bracket));
        }
        switch (tuplet.showNumber)
        {
        case api::MetronomeShowNumber::actual:
            coreTuplet.setShowNumber(core::ShowTuplet::actual());
            break;
        case api::MetronomeShowNumber::both:
            coreTuplet.setShowNumber(core::ShowTuplet::both());
            break;
        case api::MetronomeShowNumber::none:
            coreTuplet.setShowNumber(core::ShowTuplet::none());
            break;
        case api::MetronomeShowNumber::unspecified:
            break;
        }
        out.setMetronomeTuplet(std::move(coreTuplet));
    }
    return out;
}

static core::OneOrMore<core::MetronomeNote> makeMetronomeNotes(const Converter &converter,
                                                               const std::vector<api::MetronomeNoteData> &notes,
                                                               const DiagnosticsContext &diagnostics,
                                                               const api::Location &location,
                                                               core::PackContext &packContext)
{
    core::OneOrMore<core::MetronomeNote> out{};
    for (const auto &note : notes)
    {
        out.add(makeMetronomeNote(converter, note, diagnostics, location, packContext));
    }
    return out;
}

void DirectionWriter::emitTempo(const api::TempoData &tempo, core::Direction &direction)
{
    const auto kind = tempo.choice.kind();
    core::Metronome metronome{myPackContext};

    if (kind == api::TempoChoice::Kind::beatsPerMinute)
    {
        // beat-unit (+dots, +tied continuations) followed by a per-minute string, kept verbatim
        // from the source (per-minute is xs:string: "120", "ca. 76", a range, ...).
        const auto bpm = tempo.choice.beatsPerMinute();
        // Content-guard: a default/empty tempo has no beat-unit; skip rather than emit an empty
        // <metronome>. Nothing throws; the direction simply carries no tempo.
        if (bpm.durationName == api::DurationName::unspecified)
        {
            return;
        }
        core::PerMinute pm{myPackContext};
        pm.setValue(bpm.beatsPerMinute);
        setAttributesFromFontData(bpm.fontData, pm);

        core::MetronomeChoiceGroup mcg{myPackContext};
        mcg.setBeatUnit(makeBeatUnitGroup(myConverter, bpm.durationName, bpm.dots, myPackContext));
        for (const auto &tied : bpm.tiedBeatUnits)
        {
            mcg.addBeatUnitTied(makeBeatUnitTied(myConverter, tied, myPackContext));
        }
        mcg.setChoice(core::MetronomeChoiceGroupChoice::perMinute(std::move(pm)));
        metronome.setChoice(core::MetronomeChoice::group(std::move(mcg)));
    }
    else if (kind == api::TempoChoice::Kind::metricModulation)
    {
        // Metric modulation: two beat-units, e.g. <beat-unit>quarter</beat-unit>
        // = <beat-unit>half</beat-unit>. The second beat-unit is the 'group' alternative.
        const auto mm = tempo.choice.metricModulation();
        if (mm.leftDurationName == api::DurationName::unspecified)
        {
            return;
        }
        core::MetronomeChoiceGroupChoiceGroup rightBeatUnitHolder{myPackContext};
        rightBeatUnitHolder.setBeatUnit(
            makeBeatUnitGroup(myConverter, mm.rightDurationName, mm.rightDots, myPackContext));
        for (const auto &tied : mm.rightTiedBeatUnits)
        {
            rightBeatUnitHolder.addBeatUnitTied(makeBeatUnitTied(myConverter, tied, myPackContext));
        }

        core::MetronomeChoiceGroup mcg{myPackContext};
        mcg.setBeatUnit(makeBeatUnitGroup(myConverter, mm.leftDurationName, mm.leftDots, myPackContext));
        for (const auto &tied : mm.leftTiedBeatUnits)
        {
            mcg.addBeatUnitTied(makeBeatUnitTied(myConverter, tied, myPackContext));
        }
        mcg.setChoice(core::MetronomeChoiceGroupChoice::group(std::move(rightBeatUnitHolder)));
        metronome.setChoice(core::MetronomeChoice::group(std::move(mcg)));
    }
    else
    {
        // Note-relation form: one or more metronome-note figures, optionally followed by a
        // relation symbol and a second group of figures.
        const auto noteRelation = tempo.choice.noteRelation();
        if (noteRelation.notes.empty())
        {
            return;
        }
        core::MetronomeChoiceGroup2 group2{myPackContext};
        group2.setMetronomeArrows(noteRelation.arrows);
        group2.setMetronomeNote(makeMetronomeNotes(myConverter, noteRelation.notes, myDiagnostics,
                                                   cursorLocation(myCursor), myPackContext));
        if (noteRelation.relation.has_value() && !noteRelation.relation->notes.empty())
        {
            core::MetronomeChoiceGroup2Group relationGroup{myPackContext};
            relationGroup.setMetronomeRelation(noteRelation.relation->symbol);
            relationGroup.setMetronomeNote(makeMetronomeNotes(myConverter, noteRelation.relation->notes, myDiagnostics,
                                                              cursorLocation(myCursor), myPackContext));
            group2.setGroup(std::move(relationGroup));
        }
        metronome.setChoice(core::MetronomeChoice::group2(std::move(group2)));
    }

    // print-style-align (default-x/y, relative-x/y, font, color, halign, valign) + justify +
    // print-object + parentheses + id.
    setAttributesFromPositionData(tempo.positionData, metronome);
    setAttributesFromFontData(tempo.fontData, metronome);
    if (tempo.color.has_value())
    {
        setAttributesFromColorData(*tempo.color, metronome);
    }
    setId(tempo.id, metronome, myDiagnostics, cursorLocation(myCursor));
    if (tempo.justify != api::HorizontalAlignment::unspecified)
    {
        metronome.setJustify(myConverter.convert(tempo.justify));
    }
    if (tempo.printObject != api::Bool::unspecified)
    {
        metronome.setPrintObject(myConverter.convert(tempo.printObject));
    }
    if (tempo.isParenthetical != api::Bool::unspecified)
    {
        metronome.setParentheses(myConverter.convert(tempo.isParenthetical));
    }

    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::metronome(std::move(metronome)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitWordsRun(const std::vector<api::WordsChoice> &inRun, core::Direction &direction)
{
    // An empty run cannot be expressed (the schema requires at least one words or symbol) and is
    // not written.
    if (inRun.empty())
    {
        return;
    }

    core::OneOrMore<core::DirectionTypeChoiceChoice> choiceSet{};

    for (const auto &item : inRun)
    {
        core::DirectionTypeChoiceChoice choiceItem{};

        if (item.isSymbol())
        {
            const auto symbolData = item.symbol();
            core::FormattedSymbolID outSymbol{myPackContext};
            outSymbol.setValue(core::SmuflGlyphName{symbolData.smufl});
            setAttributesFromPositionData(symbolData.positionData, outSymbol);
            setAttributesFromFontData(symbolData.fontData, outSymbol);
            if (symbolData.color.has_value())
            {
                setAttributesFromColorData(*symbolData.color, outSymbol);
            }
            if (symbolData.enclosure != api::Enclosure::unspecified)
            {
                outSymbol.setEnclosure(myConverter.convert(symbolData.enclosure));
            }
            if (symbolData.justify != api::HorizontalAlignment::unspecified)
            {
                outSymbol.setJustify(myConverter.convert(symbolData.justify));
            }
            setId(symbolData.id, outSymbol, myDiagnostics, cursorLocation(myCursor));
            choiceItem = core::DirectionTypeChoiceChoice::symbol(std::move(outSymbol));
        }
        else
        {
            const auto wordsData = item.words();
            core::FormattedTextID outWords{myPackContext};
            outWords.setValue(wordsData.text);
            setAttributesFromPositionData(wordsData.positionData, outWords);
            setAttributesFromFontData(wordsData.fontData, outWords);
            if (wordsData.isColorSpecified)
            {
                setAttributesFromColorData(wordsData.colorData, outWords);
            }
            if (wordsData.enclosure != api::Enclosure::unspecified)
            {
                outWords.setEnclosure(myConverter.convert(wordsData.enclosure));
            }
            if (wordsData.justify != api::HorizontalAlignment::unspecified)
            {
                outWords.setJustify(myConverter.convert(wordsData.justify));
            }
            if (wordsData.xmlSpace != api::XmlSpace::unspecified)
            {
                outWords.setXMLSpace(myConverter.convert(wordsData.xmlSpace));
            }
            setId(wordsData.id, outWords, myDiagnostics, cursorLocation(myCursor));
            choiceItem = core::DirectionTypeChoiceChoice::words(std::move(outWords));
        }

        choiceSet.add(std::move(choiceItem));
    }

    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::choice(std::move(choiceSet)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitSegno(const api::SegnoData &item, core::Direction &direction)
{
    core::Segno segno{myPackContext};
    setAttributesFromPositionData(item.positionData, segno);
    setAttributesFromFontData(item.fontData, segno);
    if (item.isColorSpecified)
    {
        setAttributesFromColorData(item.colorData, segno);
    }
    if (item.isSmuflSpecified)
    {
        segno.setSmufl(core::SmuflSegnoGlyphName::parse(item.smufl));
    }
    setId(item.id, segno, myDiagnostics, cursorLocation(myCursor));
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::segno(core::OneOrMore<core::Segno>{std::move(segno)}));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitCoda(const api::CodaData &item, core::Direction &direction)
{
    core::Coda coda{myPackContext};
    setAttributesFromPositionData(item.positionData, coda);
    setAttributesFromFontData(item.fontData, coda);
    if (item.isColorSpecified)
    {
        setAttributesFromColorData(item.colorData, coda);
    }
    if (item.isSmuflSpecified)
    {
        coda.setSmufl(core::SmuflCodaGlyphName::parse(item.smufl));
    }
    setId(item.id, coda, myDiagnostics, cursorLocation(myCursor));
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::coda(core::OneOrMore<core::Coda>{std::move(coda)}));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitRehearsal(const api::RehearsalData &item, core::Direction &direction)
{
    core::FormattedTextID rehearsal{myPackContext};
    rehearsal.setValue(item.text);
    setAttributesFromPositionData(item.positionData, rehearsal);
    setAttributesFromFontData(item.fontData, rehearsal);
    if (item.isColorSpecified)
    {
        setAttributesFromColorData(item.colorData, rehearsal);
    }
    if (item.enclosure != api::Enclosure::unspecified)
    {
        rehearsal.setEnclosure(myConverter.convert(item.enclosure));
    }
    if (item.justify != api::HorizontalAlignment::unspecified)
    {
        rehearsal.setJustify(myConverter.convert(item.justify));
    }
    setId(item.id, rehearsal, myDiagnostics, cursorLocation(myCursor));
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::rehearsal(core::OneOrMore<core::FormattedTextID>{std::move(rehearsal)}));
    addDirectionType(std::move(dt), direction);
}

core::EmptyPrintStyleAlignID DirectionWriter::createEmptyPrintStyleAlign(const api::PositionData &positionData,
                                                                         const api::FontData &fontData,
                                                                         const std::optional<api::ColorData> &color,
                                                                         const std::optional<api::Id> &id)
{
    core::EmptyPrintStyleAlignID element{myPackContext};
    setAttributesFromPositionData(positionData, element);
    setAttributesFromFontData(fontData, element);
    if (color.has_value())
    {
        setAttributesFromColorData(*color, element);
    }
    setId(id, element, myDiagnostics, cursorLocation(myCursor));
    return element;
}

void DirectionWriter::emitDamp(const api::DampData &item, core::Direction &direction)
{
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::damp(
        createEmptyPrintStyleAlign(item.positionData, item.fontData, item.color, item.id)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitDampAll(const api::DampAllData &item, core::Direction &direction)
{
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::dampAll(
        createEmptyPrintStyleAlign(item.positionData, item.fontData, item.color, item.id)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitEyeglasses(const api::EyeglassesData &item, core::Direction &direction)
{
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::eyeglasses(
        createEmptyPrintStyleAlign(item.positionData, item.fontData, item.color, item.id)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitStringMute(const api::StringMuteData &item, core::Direction &direction)
{
    core::StringMute stringMute{myPackContext};
    stringMute.setType(item.type == api::StringMuteType::off ? core::OnOff::off() : core::OnOff::on());
    setAttributesFromPositionData(item.positionData, stringMute);
    setAttributesFromFontData(item.fontData, stringMute);
    if (item.color.has_value())
    {
        setAttributesFromColorData(*item.color, stringMute);
    }
    setId(item.id, stringMute, myDiagnostics, cursorLocation(myCursor));
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::stringMute(std::move(stringMute)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitStaffDivide(const api::StaffDivideData &item, core::Direction &direction)
{
    core::StaffDivide staffDivide{myPackContext};
    switch (item.type)
    {
    case api::StaffDivideType::up:
        staffDivide.setType(core::StaffDivideSymbol::up());
        break;
    case api::StaffDivideType::upDown:
        staffDivide.setType(core::StaffDivideSymbol::upDown());
        break;
    case api::StaffDivideType::down:
        staffDivide.setType(core::StaffDivideSymbol::down());
        break;
    }
    setAttributesFromPositionData(item.positionData, staffDivide);
    setAttributesFromFontData(item.fontData, staffDivide);
    if (item.color.has_value())
    {
        setAttributesFromColorData(*item.color, staffDivide);
    }
    setId(item.id, staffDivide, myDiagnostics, cursorLocation(myCursor));
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::staffDivide(std::move(staffDivide)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitPrincipalVoice(const api::PrincipalVoiceData &item, core::Direction &direction)
{
    core::PrincipalVoice principalVoice{myPackContext};
    principalVoice.setType(item.type == api::PrincipalVoiceType::stop ? core::StartStop::stop()
                                                                      : core::StartStop::start());
    switch (item.symbol)
    {
    case api::PrincipalVoiceSymbol::nebenstimme:
        principalVoice.setSymbol(core::PrincipalVoiceSymbol::nebenstimme());
        break;
    case api::PrincipalVoiceSymbol::plain:
        principalVoice.setSymbol(core::PrincipalVoiceSymbol::plain());
        break;
    case api::PrincipalVoiceSymbol::none:
        principalVoice.setSymbol(core::PrincipalVoiceSymbol::none());
        break;
    case api::PrincipalVoiceSymbol::hauptstimme:
        principalVoice.setSymbol(core::PrincipalVoiceSymbol::hauptstimme());
        break;
    }
    principalVoice.setValue(item.text);
    setAttributesFromPositionData(item.positionData, principalVoice);
    setAttributesFromFontData(item.fontData, principalVoice);
    if (item.color.has_value())
    {
        setAttributesFromColorData(*item.color, principalVoice);
    }
    setId(item.id, principalVoice, myDiagnostics, cursorLocation(myCursor));
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::principalVoice(std::move(principalVoice)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitOtherDirection(const api::OtherDirectionData &item, core::Direction &direction)
{
    core::OtherDirection otherDirection{myPackContext};
    otherDirection.setValue(item.text);
    if (item.printObject != api::Bool::unspecified)
    {
        otherDirection.setPrintObject(myConverter.convert(item.printObject));
    }
    if (item.smufl.has_value())
    {
        otherDirection.setSmufl(core::SmuflGlyphName{*item.smufl});
    }
    setAttributesFromPositionData(item.positionData, otherDirection);
    setAttributesFromFontData(item.fontData, otherDirection);
    if (item.color.has_value())
    {
        setAttributesFromColorData(*item.color, otherDirection);
    }
    setId(item.id, otherDirection, myDiagnostics, cursorLocation(myCursor));
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::otherDirection(std::move(otherDirection)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitImage(const api::ImageData &item, core::Direction &direction)
{
    core::Image image{myPackContext};
    image.setSource(item.source);
    image.setType(item.type);
    if (item.height.has_value())
    {
        image.setHeight(core::Tenths{core::Decimal{*item.height}});
    }
    if (item.width.has_value())
    {
        image.setWidth(core::Tenths{core::Decimal{*item.width}});
    }
    setAttributesFromPositionData(item.positionData, image);
    // <image>'s valign is the valign-image type, not valign; see PositionFunctions.h.
    setImageValignFromVerticalAlignment(item.positionData.verticalAlignment, image);
    if (item.positionData.verticalAlignment == api::VerticalAlignment::baseline)
    {
        myDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, cursorLocation(myCursor),
                             "an image valign of baseline is not written; an image has no baseline alignment");
    }
    setId(item.id, image, myDiagnostics, cursorLocation(myCursor));
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::image(std::move(image)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitAccordionRegistration(const api::AccordionRegistrationData &item, core::Direction &direction)
{
    core::AccordionRegistration accordion{myPackContext};
    accordion.setAccordionHigh(item.high);
    if (item.middle.has_value())
    {
        accordion.setAccordionMiddle(core::AccordionMiddle{*item.middle});
    }
    accordion.setAccordionLow(item.low);
    setAttributesFromPositionData(item.positionData, accordion);
    setAttributesFromFontData(item.fontData, accordion);
    if (item.color.has_value())
    {
        setAttributesFromColorData(*item.color, accordion);
    }
    setId(item.id, accordion, myDiagnostics, cursorLocation(myCursor));
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::accordionRegistration(std::move(accordion)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitHarpPedals(const api::HarpPedalsData &item, core::Direction &direction)
{
    // MusicXML requires at least one pedal-tuning; a diagram with none cannot be expressed
    // and is not written.
    if (item.pedalTunings.empty())
    {
        return;
    }
    core::HarpPedals harpPedals{myPackContext};
    for (const auto &tuning : item.pedalTunings)
    {
        core::PedalTuning pedalTuning{myPackContext};
        if (tuning.step == api::Step::unspecified)
        {
            myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::missingValueDefaulted,
                                 cursorLocation(myCursor), "pedal-step is unspecified; using C");
        }
        pedalTuning.setPedalStep(myConverter.convert(tuning.step));
        pedalTuning.setPedalAlter(
            core::Semitones{core::Decimal{Converter::convertToAlter(tuning.alter, tuning.cents)}});
        harpPedals.addPedalTuning(std::move(pedalTuning));
    }
    setAttributesFromPositionData(item.positionData, harpPedals);
    setAttributesFromFontData(item.fontData, harpPedals);
    if (item.color.has_value())
    {
        setAttributesFromColorData(*item.color, harpPedals);
    }
    setId(item.id, harpPedals, myDiagnostics, cursorLocation(myCursor));
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::harpPedals(std::move(harpPedals)));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitScordatura(const api::ScordaturaData &item, core::Direction &direction)
{
    // MusicXML requires at least one accord; a scordatura with none cannot be expressed and
    // is not written.
    if (item.accords.empty())
    {
        return;
    }
    core::Scordatura scordatura{myPackContext};
    for (const auto &accordData : item.accords)
    {
        core::Accord accord{myPackContext};
        if (accordData.stringNumber.has_value())
        {
            accord.setString(core::StringNumber{*accordData.stringNumber});
        }
        accord.setTuning(makeTuningGroup(accordData, myConverter, myDiagnostics, cursorLocation(myCursor), "accord"));
        scordatura.addAccord(std::move(accord));
    }
    setId(item.id, scordatura, myDiagnostics, cursorLocation(myCursor));
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::scordatura(std::move(scordatura)));
    addDirectionType(std::move(dt), direction);
}

core::PercussionChoice DirectionWriter::createPercussionChoice(const api::PercussionDataChoice &choice)
{
    using Kind = api::PercussionDataChoice::Kind;
    switch (choice.kind())
    {
    case Kind::metal: {
        core::Metal metal{myPackContext};
        metal.setValue(myConverter.convert(choice.metal().value));
        if (choice.metal().smufl.has_value())
        {
            metal.setSmufl(core::SmuflPictogramGlyphName::parse(*choice.metal().smufl));
        }
        return core::PercussionChoice::metal(std::move(metal));
    }
    case Kind::wood: {
        core::Wood wood{myPackContext};
        wood.setValue(myConverter.convert(choice.wood().value));
        if (choice.wood().smufl.has_value())
        {
            wood.setSmufl(core::SmuflPictogramGlyphName::parse(*choice.wood().smufl));
        }
        return core::PercussionChoice::wood(std::move(wood));
    }
    case Kind::pitched: {
        core::Pitched pitched{myPackContext};
        pitched.setValue(myConverter.convert(choice.pitched().value));
        if (choice.pitched().smufl.has_value())
        {
            pitched.setSmufl(core::SmuflPictogramGlyphName::parse(*choice.pitched().smufl));
        }
        return core::PercussionChoice::pitched(std::move(pitched));
    }
    case Kind::membrane: {
        core::Membrane membrane{myPackContext};
        membrane.setValue(myConverter.convert(choice.membrane().value));
        if (choice.membrane().smufl.has_value())
        {
            membrane.setSmufl(core::SmuflPictogramGlyphName::parse(*choice.membrane().smufl));
        }
        return core::PercussionChoice::membrane(std::move(membrane));
    }
    case Kind::effect: {
        core::Effect effect{myPackContext};
        effect.setValue(myConverter.convert(choice.effect().value));
        if (choice.effect().smufl.has_value())
        {
            effect.setSmufl(core::SmuflPictogramGlyphName::parse(*choice.effect().smufl));
        }
        return core::PercussionChoice::effect(std::move(effect));
    }
    case Kind::timpani: {
        core::Timpani timpani{myPackContext};
        if (choice.timpani().smufl.has_value())
        {
            timpani.setSmufl(core::SmuflPictogramGlyphName::parse(*choice.timpani().smufl));
        }
        return core::PercussionChoice::timpani(std::move(timpani));
    }
    case Kind::beater: {
        core::Beater beater{myPackContext};
        beater.setValue(myConverter.convert(choice.beater().value));
        if (choice.beater().tip != api::TipDirection::unspecified)
        {
            beater.setTip(myConverter.convert(choice.beater().tip));
        }
        return core::PercussionChoice::beater(std::move(beater));
    }
    case Kind::stick: {
        core::Stick stick{myPackContext};
        stick.setStickType(myConverter.convert(choice.stick().stickType));
        stick.setStickMaterial(myConverter.convert(choice.stick().stickMaterial));
        if (choice.stick().tip != api::TipDirection::unspecified)
        {
            stick.setTip(myConverter.convert(choice.stick().tip));
        }
        if (choice.stick().parentheses != api::Bool::unspecified)
        {
            stick.setParentheses(myConverter.convert(choice.stick().parentheses));
        }
        if (choice.stick().dashedCircle != api::Bool::unspecified)
        {
            stick.setDashedCircle(myConverter.convert(choice.stick().dashedCircle));
        }
        return core::PercussionChoice::stick(std::move(stick));
    }
    case Kind::stickLocation: {
        return core::PercussionChoice::stickLocation(myConverter.convert(choice.stickLocation()));
    }
    case Kind::otherPercussion: {
        core::OtherText other{myPackContext};
        other.setValue(choice.otherPercussion().text);
        if (choice.otherPercussion().smufl.has_value())
        {
            other.setSmufl(core::SmuflGlyphName{*choice.otherPercussion().smufl});
        }
        return core::PercussionChoice::otherPercussion(std::move(other));
    }
    case Kind::glass:
    default: {
        core::Glass glass{myPackContext};
        glass.setValue(myConverter.convert(choice.glass().value));
        if (choice.glass().smufl.has_value())
        {
            glass.setSmufl(core::SmuflPictogramGlyphName::parse(*choice.glass().smufl));
        }
        return core::PercussionChoice::glass(std::move(glass));
    }
    }
}

void DirectionWriter::emitPercussion(const api::PercussionData &item, core::Direction &direction)
{
    core::Percussion percussion{myPackContext};
    percussion.setChoice(createPercussionChoice(item.choice));
    if (item.enclosure != api::Enclosure::unspecified)
    {
        percussion.setEnclosure(myConverter.convert(item.enclosure));
    }
    setAttributesFromPositionData(item.positionData, percussion);
    setAttributesFromFontData(item.fontData, percussion);
    if (item.color.has_value())
    {
        setAttributesFromColorData(*item.color, percussion);
    }
    setId(item.id, percussion, myDiagnostics, cursorLocation(myCursor));
    core::DirectionType dt{myPackContext};
    dt.setChoice(core::DirectionTypeChoice::percussion(core::OneOrMore<core::Percussion>{std::move(percussion)}));
    addDirectionType(std::move(dt), direction);
}

void DirectionWriter::emitDirectionTypes(core::Direction &direction)
{
    for (const auto &choice : myDirectionData.directionTypes)
    {
        switch (choice.kind())
        {
        case api::DirectionChoice::Kind::tempo:
            emitTempo(choice.tempo(), direction);
            break;

        case api::DirectionChoice::Kind::mark:
            emitMark(choice.mark(), direction);
            break;

        case api::DirectionChoice::Kind::wedgeStart:
            emitWedgeStart(choice.wedgeStart(), &choice, direction);
            break;

        case api::DirectionChoice::Kind::wedgeStop:
            emitWedgeStop(choice.wedgeStop(), &choice, direction);
            break;

        case api::DirectionChoice::Kind::ottavaStart:
            emitOttavaStart(choice.ottavaStart(), &choice, direction);
            break;

        case api::DirectionChoice::Kind::ottavaStop:
            emitOttavaStop(choice.ottavaStop(), &choice, direction);
            break;

        case api::DirectionChoice::Kind::bracketStart:
            emitBracketStart(choice.bracketStart(), &choice, direction);
            break;

        case api::DirectionChoice::Kind::bracketStop:
            emitBracketStop(choice.bracketStop(), &choice, direction);
            break;

        case api::DirectionChoice::Kind::dashesStart:
            emitDashesStart(choice.dashesStart(), &choice, direction);
            break;

        case api::DirectionChoice::Kind::dashesStop:
            emitDashesStop(choice.dashesStop(), &choice, direction);
            break;

        case api::DirectionChoice::Kind::pedal:
            emitPedal(choice.pedal(), &choice, direction);
            break;

        case api::DirectionChoice::Kind::wordsRun:
            emitWordsRun(choice.wordsRun(), direction);
            break;

        case api::DirectionChoice::Kind::segno:
            emitSegno(choice.segno(), direction);
            break;

        case api::DirectionChoice::Kind::coda:
            emitCoda(choice.coda(), direction);
            break;

        case api::DirectionChoice::Kind::rehearsal:
            emitRehearsal(choice.rehearsal(), direction);
            break;

        case api::DirectionChoice::Kind::damp:
            emitDamp(choice.damp(), direction);
            break;

        case api::DirectionChoice::Kind::dampAll:
            emitDampAll(choice.dampAll(), direction);
            break;

        case api::DirectionChoice::Kind::eyeglasses:
            emitEyeglasses(choice.eyeglasses(), direction);
            break;

        case api::DirectionChoice::Kind::stringMute:
            emitStringMute(choice.stringMute(), direction);
            break;

        case api::DirectionChoice::Kind::staffDivide:
            emitStaffDivide(choice.staffDivide(), direction);
            break;

        case api::DirectionChoice::Kind::principalVoice:
            emitPrincipalVoice(choice.principalVoice(), direction);
            break;

        case api::DirectionChoice::Kind::otherDirection:
            emitOtherDirection(choice.otherDirection(), direction);
            break;

        case api::DirectionChoice::Kind::image:
            emitImage(choice.image(), direction);
            break;

        case api::DirectionChoice::Kind::accordionRegistration:
            emitAccordionRegistration(choice.accordionRegistration(), direction);
            break;

        case api::DirectionChoice::Kind::harpPedals:
            emitHarpPedals(choice.harpPedals(), direction);
            break;

        case api::DirectionChoice::Kind::scordatura:
            emitScordatura(choice.scordatura(), direction);
            break;

        case api::DirectionChoice::Kind::percussion:
            emitPercussion(choice.percussion(), direction);
            break;
        }
    }
}

void DirectionWriter::addDirectionType(core::DirectionType directionType, core::Direction &ioDirection)
{
    ioDirection.addDirectionType(std::move(directionType));
    myIsDirectionTypeAdded = true;
}

std::vector<core::MusicDataChoice> DirectionWriter::createHarmonyElements(int inOffset,
                                                                          std::optional<core::YesNo> inOffsetSound)
{
    if (myDirectionData.chords.empty())
    {
        if (myDirectionData.harmonyId.has_value())
        {
            myDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, cursorLocation(myCursor),
                                 "harmony id \"" + myDirectionData.harmonyId->value() +
                                     "\" is not written; the direction does not have any chords");
        }
        return std::vector<core::MusicDataChoice>{};
    }

    std::vector<core::MusicDataChoice> output;
    core::Harmony harmony{myPackContext};
    setId(myDirectionData.harmonyId, harmony, myDiagnostics, cursorLocation(myCursor));

    if (inOffset != 0)
    {
        core::Offset coreOffset{myPackContext};
        coreOffset.setValue(core::Divisions{core::Decimal{static_cast<double>(inOffset)}});
        coreOffset.setSound(inOffsetSound);
        harmony.setOffset(std::move(coreOffset));
    }

    if (myDirectionData.isStaffValueSpecified)
    {
        harmony.setStaff(core::PositiveInteger{myCursor.staffIndex + 1});
    }

    harmony.setSystem(myConverter.convertDirectionSystemRelation(myDirectionData.systemRelation));

    const auto &chords = myDirectionData.chords;

    // print-frame belongs to the whole <harmony>. Take it from the first chord that states it, so a
    // value set only on a later chord is not lost.
    const auto printFrameChord = std::find_if(
        chords.cbegin(), chords.cend(), [](const api::ChordData &c) { return c.printFrame != api::Bool::unspecified; });
    if (printFrameChord != chords.cend())
    {
        harmony.setPrintFrame(myConverter.convert(printFrameChord->printFrame));
    }

    // The font also belongs to the whole <harmony>. Take it from the first chord that states one.
    const auto fontChord = std::find_if(chords.cbegin(), chords.cend(),
                                        [](const api::ChordData &c) { return c.fontData != api::FontData{}; });
    if (fontChord != chords.cend())
    {
        setAttributesFromFontData(fontChord->fontData, harmony);
    }

    // The level and footnote also belong to the whole <harmony>; each comes from the first chord
    // that has one. A later chord with a different one is reported.
    const auto levelChord =
        std::find_if(chords.cbegin(), chords.cend(), [](const api::ChordData &c) { return c.level.has_value(); });
    const auto footnoteChord =
        std::find_if(chords.cbegin(), chords.cend(), [](const api::ChordData &c) { return c.footnote.has_value(); });
    if (levelChord != chords.cend() && std::any_of(levelChord, chords.cend(), [&levelChord](const api::ChordData &c) {
            return c.level.has_value() && *c.level != *levelChord->level;
        }))
    {
        myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted, cursorLocation(myCursor),
                             "the chords of a harmony have different levels; using the level of chord " +
                                 std::to_string(std::distance(chords.cbegin(), levelChord) + 1));
    }
    if (footnoteChord != chords.cend() &&
        std::any_of(footnoteChord, chords.cend(), [&footnoteChord](const api::ChordData &c) {
            return c.footnote.has_value() && *c.footnote != *footnoteChord->footnote;
        }))
    {
        myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted, cursorLocation(myCursor),
                             "the chords of a harmony have different footnotes; using the footnote of chord " +
                                 std::to_string(std::distance(chords.cbegin(), footnoteChord) + 1));
    }
    auto harmonyEditorial = harmony.editorial();
    setEditorial(levelChord != chords.cend() ? levelChord->level : std::nullopt,
                 footnoteChord != chords.cend() ? footnoteChord->footnote : std::nullopt, harmonyEditorial);
    harmony.setEditorial(std::move(harmonyEditorial));

    // A <harmony> has at most one <frame>, and it comes from the last chord that has one. Reading a
    // <harmony> gives every chord a copy of its frame, so equal frames are normal. A frame that is
    // different from the written one is lost, and that is reported.
    auto frameChord = chords.cend();
    for (auto it = chords.cbegin(); it != chords.cend(); ++it)
    {
        if (it->hasFrameData)
        {
            frameChord = it;
        }
    }

    // Reports about the frame give the harmony's own staff and tick. The cursor can stand at an
    // earlier note when the harmony is written with an <offset>, and its voice is only the one that
    // the harmony is written next to.
    auto frameLocation = measureLocation(myCursor);
    frameLocation.staffIndex = myCursor.staffIndex;
    frameLocation.tickTimePosition = myDirectionData.tickTimePosition;
    if (std::any_of(chords.cbegin(), frameChord, [&frameChord](const api::ChordData &c) {
            return c.hasFrameData && c.frameData != frameChord->frameData;
        }))
    {
        myDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, frameLocation,
                             "the chords of a harmony have different frames; only the frame of chord " +
                                 std::to_string(std::distance(chords.cbegin(), frameChord) + 1) + " is written");
    }

    auto chordIter = chords.cbegin();
    const auto chordEnd = chords.cend();

    bool isFirstChord = true;

    for (; chordIter != chordEnd; ++chordIter)
    {
        if (isFirstChord)
        {
            isFirstChord = false;
            setAttributesFromPositionData(chordIter->positionData, harmony);
        }

        core::HarmonyChordGroup grp{myPackContext};

        switch (chordIter->harmonyChordSource)
        {
        case api::HarmonyChordSource::numeral: {
            core::Numeral numeral{myPackContext};
            core::NumeralRoot numeralRoot{myPackContext};
            numeralRoot.setValue(core::NumeralValue{chordIter->numeralRoot});
            setAttributesFromFontData(chordIter->componentFonts.numeralRoot, numeralRoot);

            if (!chordIter->numeralRootText.empty())
            {
                numeralRoot.setText(chordIter->numeralRootText);
            }

            numeral.setNumeralRoot(std::move(numeralRoot));

            if (chordIter->hasNumeralAlter)
            {
                core::HarmonyAlter numeralAlter{myPackContext};
                numeralAlter.setValue(core::Semitones{core::Decimal{static_cast<double>(chordIter->numeralAlter)}});
                setAttributesFromFontData(chordIter->componentFonts.numeralAlter, numeralAlter);
                numeral.setNumeralAlter(std::move(numeralAlter));
            }

            if (chordIter->hasNumeralKey)
            {
                core::NumeralKey numeralKey{myPackContext};
                numeralKey.setNumeralFifths(core::Fifths{chordIter->numeralKeyFifths});

                switch (chordIter->numeralMode)
                {
                case api::NumeralMode::minor:
                    numeralKey.setNumeralMode(core::NumeralMode::minor());
                    break;
                case api::NumeralMode::naturalMinor:
                    numeralKey.setNumeralMode(core::NumeralMode::naturalMinor());
                    break;
                case api::NumeralMode::melodicMinor:
                    numeralKey.setNumeralMode(core::NumeralMode::melodicMinor());
                    break;
                case api::NumeralMode::harmonicMinor:
                    numeralKey.setNumeralMode(core::NumeralMode::harmonicMinor());
                    break;
                case api::NumeralMode::major:
                case api::NumeralMode::unspecified:
                default:
                    // numeral-mode is required inside numeral-key, so it cannot be omitted. An
                    // 'unspecified' mode here means the caller set hasNumeralKey without a concrete
                    // mode (a contradiction); fall back to major rather than drop the numeral-key.
                    numeralKey.setNumeralMode(core::NumeralMode::major());
                    break;
                }

                numeral.setNumeralKey(std::move(numeralKey));
            }

            grp.setChoice(core::HarmonyChordGroupChoice::numeral(std::move(numeral)));
            break;
        }
        case api::HarmonyChordSource::function: {
            core::StyleText function{myPackContext};
            function.setValue(chordIter->functionText);
            setAttributesFromFontData(chordIter->componentFonts.function, function);
            grp.setChoice(core::HarmonyChordGroupChoice::function(std::move(function)));
            break;
        }
        case api::HarmonyChordSource::root:
        default: {
            if (chordIter->root == api::Step::unspecified)
            {
                myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::missingValueDefaulted,
                                     cursorLocation(myCursor), "harmony root-step is unspecified; using C");
            }
            auto step = chordIter->root == api::Step::unspecified ? api::Step::c : chordIter->root;

            core::Root root{myPackContext};
            core::RootStep rootStep{myPackContext};
            rootStep.setValue(myConverter.convert(step));
            rootStep.setText(chordIter->rootText);
            setAttributesFromFontData(chordIter->componentFonts.root, rootStep);
            root.setRootStep(std::move(rootStep));

            if (chordIter->rootAlter != 0)
            {
                core::HarmonyAlter rootAlter{myPackContext};
                rootAlter.setValue(core::Semitones{core::Decimal{static_cast<double>(chordIter->rootAlter)}});
                setAttributesFromFontData(chordIter->componentFonts.rootAlter, rootAlter);
                root.setRootAlter(std::move(rootAlter));
            }

            grp.setChoice(core::HarmonyChordGroupChoice::root(std::move(root)));
            break;
        }
        }

        if (chordIter->bass != api::Step::unspecified)
        {
            core::Bass bass{myPackContext};
            core::BassStep bassStep{myPackContext};
            bassStep.setValue(myConverter.convert(chordIter->bass));
            bassStep.setText(chordIter->bassText);
            setAttributesFromFontData(chordIter->componentFonts.bass, bassStep);
            bass.setBassStep(std::move(bassStep));

            if (chordIter->bassSeparator.has_value())
            {
                core::StyleText bassSeparator{myPackContext};
                bassSeparator.setValue(*chordIter->bassSeparator);
                setAttributesFromFontData(chordIter->componentFonts.bassSeparator, bassSeparator);
                bass.setBassSeparator(std::move(bassSeparator));
            }

            if (chordIter->bassArrangement != api::BassArrangement::unspecified)
            {
                bass.setArrangement(myConverter.convert(chordIter->bassArrangement));
            }

            if (chordIter->bassAlter != 0)
            {
                core::HarmonyAlter bassAlter{myPackContext};
                bassAlter.setValue(core::Semitones{core::Decimal{static_cast<double>(chordIter->bassAlter)}});
                setAttributesFromFontData(chordIter->componentFonts.bassAlter, bassAlter);
                bass.setBassAlter(std::move(bassAlter));
            }

            grp.setBass(std::move(bass));
        }

        if (chordIter->hasInversion)
        {
            core::Inversion inversion{myPackContext};
            inversion.setValue(core::NonNegativeInteger{chordIter->inversion});
            setAttributesFromFontData(chordIter->componentFonts.inversion, inversion);
            reportAdjusted(myDiagnostics, cursorLocation(myCursor), "harmony inversion", chordIter->inversion,
                           inversion.value().value());
            grp.setInversion(std::move(inversion));
        }

        const auto k = myConverter.convert(chordIter->chordKind);
        core::Kind kind{myPackContext};
        kind.setValue(k);
        setAttributesFromFontData(chordIter->componentFonts.kind, kind);

        if (chordIter->text.has_value())
        {
            kind.setText(*chordIter->text);
        }

        if (chordIter->useSymbols != api::Bool::unspecified)
        {
            kind.setUseSymbols(chordIter->useSymbols == api::Bool::yes ? core::YesNo::yes() : core::YesNo::no());
        }

        if (chordIter->stackDegrees != api::Bool::unspecified)
        {
            const bool isYes = chordIter->stackDegrees == api::Bool::yes;
            kind.setStackDegrees(isYes ? core::YesNo::yes() : core::YesNo::no());
        }

        if (chordIter->parenthesesDegrees != api::Bool::unspecified)
        {
            const bool isYes = chordIter->parenthesesDegrees == api::Bool::yes;
            kind.setParenthesesDegrees(isYes ? core::YesNo::yes() : core::YesNo::no());
        }

        grp.setKind(std::move(kind));

        for (const auto &extension : chordIter->extensions)
        {
            core::Degree degree{myPackContext};
            core::DegreeType degreeType{myPackContext};
            core::DegreeValue degreeValue{myPackContext};
            core::DegreeAlter degreeAlter{myPackContext};

            if (extension.extensionType == api::ExtensionType::add)
            {
                degreeType.setValue(core::DegreeTypeValue::add());
            }
            else if (extension.extensionType == api::ExtensionType::remove)
            {
                degreeType.setValue(core::DegreeTypeValue::subtract());
            }
            else if (extension.extensionType == api::ExtensionType::alter)
            {
                degreeType.setValue(core::DegreeTypeValue::alter());
            }

            switch (extension.extensionNumber)
            {
            case api::ExtensionNumber::first:
                degreeValue.setValue(core::PositiveInteger{1});
                break;
            case api::ExtensionNumber::second:
                degreeValue.setValue(core::PositiveInteger{2});
                break;
            case api::ExtensionNumber::third:
                degreeValue.setValue(core::PositiveInteger{3});
                break;
            case api::ExtensionNumber::fourth:
                degreeValue.setValue(core::PositiveInteger{4});
                break;
            case api::ExtensionNumber::fifth:
                degreeValue.setValue(core::PositiveInteger{5});
                break;
            case api::ExtensionNumber::sixth:
                degreeValue.setValue(core::PositiveInteger{6});
                break;
            case api::ExtensionNumber::seventh:
                degreeValue.setValue(core::PositiveInteger{7});
                break;
            case api::ExtensionNumber::ninth:
                degreeValue.setValue(core::PositiveInteger{9});
                break;
            case api::ExtensionNumber::eleventh:
                degreeValue.setValue(core::PositiveInteger{11});
                break;
            case api::ExtensionNumber::thirteenth:
                degreeValue.setValue(core::PositiveInteger{13});
                break;
            default:
                break;
            }

            switch (extension.extensionAlter)
            {
            case api::ExtensionAlter::doubleFlat:
                degreeAlter.setValue(core::Semitones{core::Decimal{-2.0}});
                break;
            case api::ExtensionAlter::doubleSharp:
                degreeAlter.setValue(core::Semitones{core::Decimal{2.0}});
                break;
            case api::ExtensionAlter::flat:
                degreeAlter.setValue(core::Semitones{core::Decimal{-1.0}});
                break;
            case api::ExtensionAlter::sharp:
                degreeAlter.setValue(core::Semitones{core::Decimal{1.0}});
                break;
            case api::ExtensionAlter::none:
                degreeAlter.setValue(core::Semitones{core::Decimal{0.0}});
                break;
            }

            setAttributesFromFontData(extension.componentFonts.type, degreeType);
            setAttributesFromFontData(extension.componentFonts.value, degreeValue);
            setAttributesFromFontData(extension.componentFonts.alter, degreeAlter);
            degree.setDegreeType(std::move(degreeType));
            degree.setDegreeValue(std::move(degreeValue));
            degree.setDegreeAlter(std::move(degreeAlter));

            if (extension.printObject != api::Bool::unspecified)
            {
                const bool isYes = extension.printObject == api::Bool::yes;
                degree.setPrintObject(isYes ? core::YesNo::yes() : core::YesNo::no());
            }

            grp.addDegree(std::move(degree));
        }

        // Note: ProcessingInstruction is not available in the new core; miscData is skipped.
        if (!chordIter->miscData.empty())
        {
            myDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, cursorLocation(myCursor),
                                 "harmony misc data is not written");
        }

        if (chordIter == frameChord)
        {
            core::Frame frame{myPackContext};
            setId(chordIter->frameData.id, frame, myDiagnostics, frameLocation);
            frame.setFrameStrings(core::PositiveInteger{chordIter->frameData.stringCount});
            frame.setFrameFrets(core::PositiveInteger{chordIter->frameData.fretCount});
            reportAdjusted(myDiagnostics, frameLocation, "frame string count", chordIter->frameData.stringCount,
                           frame.frameStrings().value());
            reportAdjusted(myDiagnostics, frameLocation, "frame fret count", chordIter->frameData.fretCount,
                           frame.frameFrets().value());
            if (chordIter->frameData.unplayed.has_value())
            {
                frame.setUnplayed(chordIter->frameData.unplayed);
            }

            if (chordIter->frameData.isFirstFretSpecified)
            {
                core::FirstFret firstFret{myPackContext};
                firstFret.setValue(core::PositiveInteger{chordIter->frameData.firstFret});
                reportAdjusted(myDiagnostics, frameLocation, "frame first fret", chordIter->frameData.firstFret,
                               firstFret.value().value());
                if (chordIter->frameData.firstFretText.has_value())
                {
                    firstFret.setText(chordIter->frameData.firstFretText);
                }
                if (chordIter->frameData.firstFretLocation != api::FirstFretLocation::unspecified)
                {
                    firstFret.setLocation(myConverter.convert(chordIter->frameData.firstFretLocation));
                }
                frame.setFirstFret(std::move(firstFret));
            }

            for (const auto &noteData : chordIter->frameData.notes)
            {
                core::FrameNote frameNote{myPackContext};
                core::String strObj{myPackContext};
                strObj.setValue(core::StringNumber{noteData.stringNumber});
                frameNote.setString(std::move(strObj));

                core::Fret fret{myPackContext};
                fret.setValue(core::NonNegativeInteger{noteData.fretNumber});
                reportAdjusted(myDiagnostics, frameLocation, "frame note fret", noteData.fretNumber,
                               fret.value().value());
                frameNote.setFret(std::move(fret));

                if (noteData.isFingeringSpecified)
                {
                    core::Fingering fingering{myPackContext};
                    fingering.setValue(std::to_string(noteData.fingering));
                    frameNote.setFingering(std::move(fingering));
                }

                if (noteData.barre != api::FrameBarre::none)
                {
                    core::Barre barre{myPackContext};
                    barre.setType(noteData.barre == api::FrameBarre::start ? core::StartStop::start()
                                                                           : core::StartStop::stop());
                    frameNote.setBarre(std::move(barre));
                }

                frame.addFrameNote(std::move(frameNote));
            }

            harmony.setFrame(std::move(frame));
        }

        harmony.addHarmonyChord(std::move(grp));
    }

    if (!chords.empty())
    {
        output.push_back(core::MusicDataChoice::harmony(std::move(harmony)));
    }

    return output;
}

std::vector<core::MusicDataChoice> DirectionWriter::createFiguredBassElements()
{
    std::vector<core::MusicDataChoice> output;

    for (const auto &figuredBassData : myDirectionData.figuredBasses)
    {
        // The core figure list is never-empty (OneOrMore), so a figured-bass with zero figures
        // would still serialize one fabricated empty <figure/>. Skip it: an empty figures list
        // means "no figured-bass", and round-tripping must not invent content.
        if (figuredBassData.figures.empty())
        {
            continue;
        }

        core::FiguredBass figuredBass{myPackContext};

        for (const auto &figureData : figuredBassData.figures)
        {
            core::Figure figure{myPackContext};

            if (!figureData.prefix.empty())
            {
                core::StyleText prefix{myPackContext};
                prefix.setValue(figureData.prefix);
                figure.setPrefix(std::move(prefix));
            }

            if (!figureData.figureNumber.empty())
            {
                core::StyleText figureNumber{myPackContext};
                figureNumber.setValue(figureData.figureNumber);
                figure.setFigureNumber(std::move(figureNumber));
            }

            if (!figureData.suffix.empty())
            {
                core::StyleText suffix{myPackContext};
                suffix.setValue(figureData.suffix);
                figure.setSuffix(std::move(suffix));
            }

            if (figureData.extend.has_value())
            {
                core::Extend extend{myPackContext};
                switch (figureData.extend->type)
                {
                case api::FigureExtendType::unspecified:
                    break;
                case api::FigureExtendType::start:
                    extend.setType(core::StartStopContinue::start());
                    break;
                case api::FigureExtendType::continue_:
                    extend.setType(core::StartStopContinue::continue_());
                    break;
                case api::FigureExtendType::stop:
                    extend.setType(core::StartStopContinue::stop());
                    break;
                }
                figure.setExtend(std::move(extend));
            }

            auto figureEditorial = figure.editorial();
            setEditorial(figureData.level, figureData.footnote, figureEditorial);
            figure.setEditorial(std::move(figureEditorial));
            figuredBass.addFigure(std::move(figure));
        }

        setId(figuredBassData.id, figuredBass, myDiagnostics, cursorLocation(myCursor));
        auto figuredBassEditorial = figuredBass.editorial();
        setEditorial(figuredBassData.level, figuredBassData.footnote, figuredBassEditorial);
        figuredBass.setEditorial(std::move(figuredBassEditorial));
        setAttributesFromPositionData(figuredBassData.positionData, figuredBass);
        setAttributesFromPrintData(figuredBassData.printData, figuredBass);

        if (figuredBassData.parentheses != api::Bool::unspecified)
        {
            figuredBass.setParentheses(figuredBassData.parentheses == api::Bool::yes ? core::YesNo::yes()
                                                                                     : core::YesNo::no());
        }

        if (figuredBassData.durationTimeTicks >= 0)
        {
            const core::PositiveDivisions duration{
                core::Decimal{static_cast<double>(figuredBassData.durationTimeTicks)}};
            reportAdjusted(myDiagnostics, cursorLocation(myCursor), "figured-bass duration",
                           static_cast<double>(figuredBassData.durationTimeTicks), duration.value().value());
            figuredBass.setDuration(duration);
        }

        output.push_back(core::MusicDataChoice::figuredBass(std::move(figuredBass)));
    }

    return output;
}

void DirectionWriter::addMusicDataChoices(std::vector<core::MusicDataChoice> inMdcs,
                                          std::vector<core::MusicDataChoice> &ioOutputSet)
{
    for (auto &mdc : inMdcs)
    {
        ioOutputSet.push_back(std::move(mdc));
    }
}
} // namespace impl
} // namespace mx
