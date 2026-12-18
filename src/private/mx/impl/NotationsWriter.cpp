// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/NotationsWriter.h"
#include "mx/core/Decimal.h"
#include "mx/core/Lexical.h"
#include "mx/core/Token.h"
#include "mx/core/generated/AccidentalMark.h"
#include "mx/core/generated/Arpeggiate.h"
#include "mx/core/generated/Arrow.h"
#include "mx/core/generated/ArrowChoice.h"
#include "mx/core/generated/ArrowChoiceGroup.h"
#include "mx/core/generated/ArrowDirection.h"
#include "mx/core/generated/ArrowStyle.h"
#include "mx/core/generated/Articulations.h"
#include "mx/core/generated/ArticulationsChoice.h"
#include "mx/core/generated/Bend.h"
#include "mx/core/generated/BendChoice.h"
#include "mx/core/generated/BendShape.h"
#include "mx/core/generated/BreathMark.h"
#include "mx/core/generated/Caesura.h"
#include "mx/core/generated/CaesuraValue.h"
#include "mx/core/generated/CircularArrow.h"
#include "mx/core/generated/Divisions.h"
#include "mx/core/generated/Empty.h"
#include "mx/core/generated/EmptyLine.h"
#include "mx/core/generated/EmptyPlacement.h"
#include "mx/core/generated/EmptyPlacementSmufl.h"
#include "mx/core/generated/EmptyTrillSound.h"
#include "mx/core/generated/Fermata.h"
#include "mx/core/generated/FermataShape.h"
#include "mx/core/generated/Fingering.h"
#include "mx/core/generated/Fret.h"
#include "mx/core/generated/Glissando.h"
#include "mx/core/generated/HammerOnPullOff.h"
#include "mx/core/generated/Handbell.h"
#include "mx/core/generated/HandbellValue.h"
#include "mx/core/generated/HarmonMute.h"
#include "mx/core/generated/Harmonic.h"
#include "mx/core/generated/HarmonicChoice.h"
#include "mx/core/generated/HarmonicChoice2.h"
#include "mx/core/generated/HeelToe.h"
#include "mx/core/generated/Hole.h"
#include "mx/core/generated/HoleClosed.h"
#include "mx/core/generated/HoleClosedValue.h"
#include "mx/core/generated/HorizontalTurn.h"
#include "mx/core/generated/Mordent.h"
#include "mx/core/generated/NonArpeggiate.h"
#include "mx/core/generated/NonNegativeInteger.h"
#include "mx/core/generated/Notations.h"
#include "mx/core/generated/NotationsChoice.h"
#include "mx/core/generated/NumberLevel.h"
#include "mx/core/generated/Ornaments.h"
#include "mx/core/generated/OrnamentsGroup.h"
#include "mx/core/generated/OrnamentsGroupChoice.h"
#include "mx/core/generated/OtherNotation.h"
#include "mx/core/generated/OtherPlacementText.h"
#include "mx/core/generated/PlacementText.h"
#include "mx/core/generated/Release.h"
#include "mx/core/generated/Semitones.h"
#include "mx/core/generated/ShowTuplet.h"
#include "mx/core/generated/Slide.h"
#include "mx/core/generated/Slur.h"
#include "mx/core/generated/SmuflAccidentalGlyphName.h"
#include "mx/core/generated/SmuflGlyphName.h"
#include "mx/core/generated/StartStop.h"
#include "mx/core/generated/String.h"
#include "mx/core/generated/StringNumber.h"
#include "mx/core/generated/StrongAccent.h"
#include "mx/core/generated/Technical.h"
#include "mx/core/generated/TechnicalChoice.h"
#include "mx/core/generated/Tied.h"
#include "mx/core/generated/TiedType.h"
#include "mx/core/generated/TopBottom.h"
#include "mx/core/generated/Tremolo.h"
#include "mx/core/generated/TremoloMarks.h"
#include "mx/core/generated/TremoloType.h"
#include "mx/core/generated/Tuplet.h"
#include "mx/core/generated/TupletDot.h"
#include "mx/core/generated/TupletNumber.h"
#include "mx/core/generated/TupletPortion.h"
#include "mx/core/generated/TupletType.h"
#include "mx/core/generated/UpDown.h"
#include "mx/core/generated/UprightInverted.h"
#include "mx/core/generated/WavyLine.h"
#include "mx/impl/Converter.h"
#include "mx/impl/CurveFunctions.h"
#include "mx/impl/DynamicsWriter.h"
#include "mx/impl/GlissandoFunctions.h"
#include "mx/impl/HammerOnPullOffFunctions.h"
#include "mx/impl/IdFunctions.h"
#include "mx/impl/MarkDataFunctions.h"
#include "mx/impl/OrnamentsFunctions.h"
#include "mx/impl/PositionFunctions.h"
#include "mx/impl/ScoreWriter.h"
#include "mx/impl/WavyLineFunctions.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace mx
{
namespace impl
{
void notationsWriterSetMordentSpecificAttributes(const api::MarkData &mark, core::Mordent &mordent)
{
    Converter converter;

    if (mark.hasMordentLong)
    {
        mordent.setLong(converter.convert(mark.mordentLong));
    }

    if (mark.hasMordentApproach && mark.mordentApproach != api::Placement::unspecified)
    {
        mordent.setApproach(converter.convert(mark.mordentApproach));
    }

    if (mark.hasMordentDeparture && mark.mordentDeparture != api::Placement::unspecified)
    {
        mordent.setDeparture(converter.convert(mark.mordentDeparture));
    }
}

core::NotationsChoice notationsWriterMakeTupletStop(const api::TupletStop &inTupletStop,
                                                    const std::optional<int> &inResolvedNumber,
                                                    const Converter &inConverter, const DiagnosticsContext &diagnostics,
                                                    const api::Location &location)
{
    core::Tuplet tuplet;
    tuplet.setType(core::StartStop::stop());
    setAttributesFromPositionData(inTupletStop.positionData, tuplet);
    setId(inTupletStop.id, tuplet, diagnostics, location);

    if (inResolvedNumber.has_value())
    {
        tuplet.setNumber(core::NumberLevel{*inResolvedNumber});
    }

    if (inTupletStop.bracket != api::Bool::unspecified)
    {
        tuplet.setBracket(inConverter.convert(inTupletStop.bracket));
    }

    return core::NotationsChoice::tuplet(std::move(tuplet));
}

// What one portion of a tuplet ratio says: how many notes, of what written value, with how many
// dots. VALUE_UNSPECIFIED and DurationName::unspecified mean the portion leaves that part out.
struct NotationsWriterTupletPortion
{
    int number;
    api::DurationName durationName;
    int dots;
};

// True when nothing in the portion would reach the file.
bool notationsWriterTupletPortionIsEmpty(const NotationsWriterTupletPortion &inPortion)
{
    return inPortion.number == api::VALUE_UNSPECIFIED && inPortion.durationName == api::DurationName::unspecified &&
           inPortion.dots <= 0;
}

// True when every part the portion states matches what the note's time modification already
// says, so writing the portion would only repeat the note. MusicXML reads an absent portion
// from the time modification, which is why the repetition can be left out.
bool notationsWriterTupletPortionIsRedundant(const NotationsWriterTupletPortion &inPortion,
                                             const NotationsWriterTupletPortion &inImplied)
{
    if (inPortion.number != api::VALUE_UNSPECIFIED && inPortion.number != inImplied.number)
    {
        return false;
    }
    if (inPortion.durationName != api::DurationName::unspecified && inPortion.durationName != inImplied.durationName)
    {
        return false;
    }
    if (inPortion.dots != api::VALUE_UNSPECIFIED && inPortion.dots != inImplied.dots)
    {
        return false;
    }
    return true;
}

// NoteWriter reads 1:1 as "this note has no time modification" and leaves the element out, so a
// portion on such a note has nothing to repeat and is always written.
bool notationsWriterNoteHasTimeModification(const api::DurationData &inDuration)
{
    return inDuration.timeModificationActualNotes > 0 && inDuration.timeModificationNormalNotes > 0 &&
           (inDuration.timeModificationActualNotes > 1 || inDuration.timeModificationNormalNotes > 1);
}

// Decides whether one portion reaches the file. The fidelity fields force the answer; left
// unspecified, a portion is written when it says something the note does not already say.
bool notationsWriterWriteTupletPortion(api::Bool inFidelity, const NotationsWriterTupletPortion &inPortion,
                                       const NotationsWriterTupletPortion &inImplied, bool inNoteHasTimeModification)
{
    if (inFidelity == api::Bool::yes)
    {
        return true;
    }
    if (inFidelity == api::Bool::no)
    {
        return false;
    }
    if (notationsWriterTupletPortionIsEmpty(inPortion))
    {
        return false;
    }
    if (!inNoteHasTimeModification)
    {
        return true;
    }
    return !notationsWriterTupletPortionIsRedundant(inPortion, inImplied);
}

core::TupletPortion notationsWriterMakeTupletPortion(const NotationsWriterTupletPortion &inPortion,
                                                     const Converter &inConverter,
                                                     const DiagnosticsContext &diagnostics,
                                                     const api::Location &location, const std::string &name,
                                                     core::PackContext &packContext)
{
    core::TupletPortion outPortion{packContext};

    if (inPortion.number != api::VALUE_UNSPECIFIED)
    {
        core::TupletNumber tupletNumber{packContext};
        tupletNumber.setValue(core::NonNegativeInteger{inPortion.number});
        reportAdjusted(diagnostics, location, name, inPortion.number, tupletNumber.value().value());
        outPortion.setTupletNumber(std::move(tupletNumber));
    }

    if (inPortion.durationName != api::DurationName::unspecified)
    {
        core::TupletType tupletType{packContext};
        tupletType.setValue(inConverter.convert(inPortion.durationName));
        outPortion.setTupletType(std::move(tupletType));
    }

    for (int dot = 0; dot < inPortion.dots; ++dot)
    {
        outPortion.addTupletDot(core::TupletDot{packContext});
    }

    return outPortion;
}

// The two show-* attributes each cover a pair of api fields, one for the actual side of the
// ratio and one for the normal side.
std::optional<core::ShowTuplet> notationsWriterShowTuplet(api::Bool inShowActual, api::Bool inShowNormal)
{
    if (inShowActual == api::Bool::unspecified)
    {
        return std::nullopt;
    }
    if (inShowActual == api::Bool::no)
    {
        return core::ShowTuplet::none();
    }
    if (inShowNormal == api::Bool::yes)
    {
        return core::ShowTuplet::both();
    }
    return core::ShowTuplet::actual();
}

NotationsWriter::NotationsWriter(const api::NoteData &inNoteData, const MeasureCursor &inCursor,
                                 const ScoreWriter &inScoreWriter)
    : myNoteData{inNoteData}, myCursor{inCursor}, myScoreWriter{inScoreWriter},
      myPackContext{inScoreWriter.getPackContext()}, myConverter{}
{
}

std::optional<core::ArrowStyle> notationsWriterArrowStyle(api::ArrowStyle inStyle)
{
    switch (inStyle)
    {
    case api::ArrowStyle::single:
        return core::ArrowStyle::single();
    case api::ArrowStyle::double_:
        return core::ArrowStyle::double_();
    case api::ArrowStyle::filled:
        return core::ArrowStyle::filled();
    case api::ArrowStyle::hollow:
        return core::ArrowStyle::hollow();
    case api::ArrowStyle::paired:
        return core::ArrowStyle::paired();
    case api::ArrowStyle::combined:
        return core::ArrowStyle::combined();
    case api::ArrowStyle::other:
        return core::ArrowStyle::other();
    case api::ArrowStyle::unspecified:
        break;
    }
    return std::nullopt;
}

core::Notations NotationsWriter::getNotations() const
{
    core::Notations outNotations{myPackContext};
    core::Articulations articulations{myPackContext};
    core::Ornaments ornaments{myPackContext};
    core::Technical technicals{myPackContext};

    const auto &spannerResolver = myScoreWriter.getSpannerResolver();

    reportUnwritableCurves();
    addTies(outNotations);

    addGlissandoAndSlide(outNotations);

    // A tuplet contained in a single note -- an inner tuplet covering exactly one note of its
    // outer tuplet, or Finale's export of a one-note tuplet -- has its start and its stop on
    // that one note, and the start must be written first (#429). So starts are written before
    // stops, each start followed directly by the same-note stop that carries the same number
    // when there is one, and the remaining stops (closing tuplets begun on earlier notes)
    // follow. Matching numbers on one note always mean a single-note tuplet: two different
    // tuplets can never share a note, because a note carries only one time-modification.
    const auto &tupletStops = myNoteData.noteAttachmentData.tupletStops;
    std::vector<bool> tupletStopWritten(tupletStops.size(), false);

    const auto &duration = myNoteData.durationData;
    const bool noteHasTimeModification = notationsWriterNoteHasTimeModification(duration);

    // What the note's time modification already says about each side of the ratio. An absent
    // <normal-type> means the normal notes carry the note's own written value (#428). The actual
    // notes are counted in that same unit, so both sides share one figure (#485).
    const bool hasNormalType = duration.timeModificationNormalType != api::DurationName::unspecified;
    const auto impliedDurationName = hasNormalType ? duration.timeModificationNormalType : duration.durationName;
    const auto impliedDots = hasNormalType ? duration.timeModificationNormalTypeDots : duration.durationDots;
    const NotationsWriterTupletPortion impliedActual{duration.timeModificationActualNotes, impliedDurationName,
                                                     impliedDots};
    const NotationsWriterTupletPortion impliedNormal{duration.timeModificationNormalNotes, impliedDurationName,
                                                     impliedDots};

    for (const auto &tupletStart : myNoteData.noteAttachmentData.tupletStarts)
    {
        core::Tuplet tuplet{myPackContext};
        tuplet.setType(core::StartStop::start());
        setAttributesFromPositionData(tupletStart.positionData, tuplet);
        setId(tupletStart.id, tuplet, myScoreWriter.getDiagnostics(), cursorLocation(myCursor));

        const NotationsWriterTupletPortion actual{tupletStart.actualNumber, tupletStart.actualDurationName,
                                                  tupletStart.actualDots};
        if (notationsWriterWriteTupletPortion(tupletStart.writeActual, actual, impliedActual, noteHasTimeModification))
        {
            tuplet.setTupletActual(notationsWriterMakeTupletPortion(actual, myConverter, myScoreWriter.getDiagnostics(),
                                                                    cursorLocation(myCursor), "tuplet-actual number",
                                                                    myPackContext));
        }

        const NotationsWriterTupletPortion normal{tupletStart.normalNumber, tupletStart.normalDurationName,
                                                  tupletStart.normalDots};
        if (notationsWriterWriteTupletPortion(tupletStart.writeNormal, normal, impliedNormal, noteHasTimeModification))
        {
            tuplet.setTupletNormal(notationsWriterMakeTupletPortion(normal, myConverter, myScoreWriter.getDiagnostics(),
                                                                    cursorLocation(myCursor), "tuplet-normal number",
                                                                    myPackContext));
        }

        const auto resolvedNumber = spannerResolver.emittedNumber(tupletStart.number, &tupletStart);
        if (resolvedNumber.has_value())
        {
            tuplet.setNumber(core::NumberLevel{*resolvedNumber});
        }

        if (tupletStart.bracket != api::Bool::unspecified)
        {
            tuplet.setBracket(myConverter.convert(tupletStart.bracket));
        }

        if (tupletStart.lineShape != api::TupletLineShape::unspecified)
        {
            tuplet.setLineShape(myConverter.convert(tupletStart.lineShape));
        }

        tuplet.setShowNumber(notationsWriterShowTuplet(tupletStart.showActualNumber, tupletStart.showNormalNumber));
        tuplet.setShowType(notationsWriterShowTuplet(tupletStart.showActualType, tupletStart.showNormalType));

        outNotations.addChoice(core::NotationsChoice::tuplet(std::move(tuplet)));

        for (std::size_t stopIndex = 0; stopIndex < tupletStops.size(); ++stopIndex)
        {
            if (!tupletStopWritten[stopIndex] && tupletStops[stopIndex].number == tupletStart.number)
            {
                const auto &tupletStop = tupletStops[stopIndex];
                outNotations.addChoice(notationsWriterMakeTupletStop(
                    tupletStop, spannerResolver.emittedNumber(tupletStop.number, &tupletStop), myConverter,
                    myScoreWriter.getDiagnostics(), cursorLocation(myCursor)));
                tupletStopWritten[stopIndex] = true;
                break;
            }
        }
    }

    for (std::size_t stopIndex = 0; stopIndex < tupletStops.size(); ++stopIndex)
    {
        if (!tupletStopWritten[stopIndex])
        {
            const auto &tupletStop = tupletStops[stopIndex];
            outNotations.addChoice(
                notationsWriterMakeTupletStop(tupletStop, spannerResolver.emittedNumber(tupletStop.number, &tupletStop),
                                              myConverter, myScoreWriter.getDiagnostics(), cursorLocation(myCursor)));
        }
    }

    addCurves(api::CurveType::slur, outNotations);

    // Wavy lines live inside <ornaments>, alongside trill-mark/shake/etc. Stops and continues are
    // emitted before the mark-derived ornaments below (stop-before-start, as with glissando/slide
    // above); starts are emitted after, matching the common <trill-mark/><wavy-line type="start"/>
    // shape real files use. A wavy line that starts and stops on the same note is the exception:
    // its stop is held back and written right after its start (#429).
    addWavyLineStopsAndContinues(ornaments);

    // Hammer-ons and pull-offs come first inside <technical>, ahead of marks such as string and
    // fret, which is where real files put them. The api does not record where they sat among
    // the marks, so they are written first whatever order a file read in had them.
    addHammerOnsAndPullOffs(technicals);

    for (const auto &mark : myNoteData.noteAttachmentData.marks)
    {
        if (isMarkArticulation(mark.markType) || isMarkCustom(mark.markType))
        {
            this->addArticulation(mark, articulations);
        }
        if (isMarkOrnament(mark.markType))
        {
            this->addOrnament(mark, ornaments);
        }
        else if (mark.choice.isOrnament())
        {
            myScoreWriter.getDiagnostics().report(
                api::Severity::error, api::DiagnosticCode::droppedData, cursorLocation(myCursor),
                "ornament accidentals on a mark that cannot hold them are not written");
        }
        if (isMarkAccidentalMark(mark.markType))
        {
            this->addAccidentalMark(mark, outNotations);
        }
        if (isMarkTechnical(mark.markType))
        {
            this->addTechnical(mark, technicals);
        }
        else if (isMarkDynamic(mark.markType))
        {
            DynamicsWriter dynamicsWriter{mark, myCursor, myPackContext, myScoreWriter.getDiagnostics()};
            outNotations.addChoice(core::NotationsChoice::dynamics(dynamicsWriter.getDynamics()));
        }
        else if (isMarkFermata(mark.markType))
        {
            core::Fermata fermata{myPackContext};
            impl::setAttributesFromMarkData(mark, fermata);

            if (mark.markType == api::MarkType::fermata)
            {
                fermata.setValue(core::FermataShape::empty());
            }
            else if (mark.markType == api::MarkType::fermataNormal)
            {
                fermata.setValue(core::FermataShape::normal());
            }
            else if (mark.markType == api::MarkType::fermataAngled)
            {
                fermata.setValue(core::FermataShape::angled());
            }
            else if (mark.markType == api::MarkType::fermataSquare)
            {
                fermata.setValue(core::FermataShape::square());
            }
            else if (mark.markType == api::MarkType::fermataDoubleAngled)
            {
                fermata.setValue(core::FermataShape::doubleAngled());
            }
            else if (mark.markType == api::MarkType::fermataDoubleSquare)
            {
                fermata.setValue(core::FermataShape::doubleSquare());
            }
            else if (mark.markType == api::MarkType::fermataDoubleDot)
            {
                fermata.setValue(core::FermataShape::doubleDot());
            }
            else if (mark.markType == api::MarkType::fermataHalfCurve)
            {
                fermata.setValue(core::FermataShape::halfCurve());
            }
            else if (mark.markType == api::MarkType::fermataCurlew)
            {
                fermata.setValue(core::FermataShape::curlew());
            }
            else if (mark.markType == api::MarkType::fermataUpright)
            {
                fermata.setValue(core::FermataShape::empty());
                fermata.setType(core::UprightInverted::upright());
            }
            else if (mark.markType == api::MarkType::fermataNormalUpright)
            {
                fermata.setValue(core::FermataShape::normal());
                fermata.setType(core::UprightInverted::upright());
            }
            else if (mark.markType == api::MarkType::fermataAngledUpright)
            {
                fermata.setValue(core::FermataShape::angled());
                fermata.setType(core::UprightInverted::upright());
            }
            else if (mark.markType == api::MarkType::fermataSquareUpright)
            {
                fermata.setValue(core::FermataShape::square());
                fermata.setType(core::UprightInverted::upright());
            }
            else if (mark.markType == api::MarkType::fermataInverted)
            {
                fermata.setValue(core::FermataShape::empty());
                fermata.setType(core::UprightInverted::inverted());
            }
            else if (mark.markType == api::MarkType::fermataNormalInverted)
            {
                fermata.setValue(core::FermataShape::normal());
                fermata.setType(core::UprightInverted::inverted());
            }
            else if (mark.markType == api::MarkType::fermataAngledInverted)
            {
                fermata.setValue(core::FermataShape::angled());
                fermata.setType(core::UprightInverted::inverted());
            }
            else if (mark.markType == api::MarkType::fermataSquareInverted)
            {
                fermata.setValue(core::FermataShape::square());
                fermata.setType(core::UprightInverted::inverted());
            }

            outNotations.addChoice(core::NotationsChoice::fermata(std::move(fermata)));
        }
        else if (isMarkNonArpeggiate(mark.markType))
        {
            core::NonArpeggiate nonArpeggiate{myPackContext};
            impl::setAttributesFromMarkData(mark, nonArpeggiate);

            const auto nonArpeggiateData = mark.choice.nonArpeggiate();
            nonArpeggiate.setType(nonArpeggiateData.placement == api::NonArpeggiatePlacement::bottom
                                      ? core::TopBottom::bottom()
                                      : core::TopBottom::top());
            if (nonArpeggiateData.number.has_value())
            {
                const core::NumberLevel numberLevel{*nonArpeggiateData.number};
                reportAdjusted(myScoreWriter.getDiagnostics(), cursorLocation(myCursor), "non-arpeggiate number",
                               *nonArpeggiateData.number, numberLevel.value());
                nonArpeggiate.setNumber(numberLevel);
            }
            setId(nonArpeggiateData.id, nonArpeggiate, myScoreWriter.getDiagnostics(), cursorLocation(myCursor));

            outNotations.addChoice(core::NotationsChoice::nonArpeggiate(std::move(nonArpeggiate)));
        }
        else if (isMarkArpeggiate(mark.markType))
        {
            core::Arpeggiate arpeggiate{myPackContext};
            impl::setAttributesFromMarkData(mark, arpeggiate);

            if (mark.markType == api::MarkType::arpeggiate)
            {
                // TODO: fixme - MusicXML 4.0 adds UpDownNone with 'none' value
            }
            else if (mark.markType == api::MarkType::arpeggiateUp)
            {
                arpeggiate.setDirection(core::UpDown::up());
            }
            else if (mark.markType == api::MarkType::arpeggiateDown)
            {
                arpeggiate.setDirection(core::UpDown::down());
            }

            const auto arpeggiateData = mark.choice.arpeggiate();
            if (arpeggiateData.number.has_value())
            {
                const core::NumberLevel numberLevel{*arpeggiateData.number};
                reportAdjusted(myScoreWriter.getDiagnostics(), cursorLocation(myCursor), "arpeggiate number",
                               *arpeggiateData.number, numberLevel.value());
                arpeggiate.setNumber(numberLevel);
            }
            if (arpeggiateData.unbroken != api::Bool::unspecified)
            {
                Converter converter;
                arpeggiate.setUnbroken(converter.convert(arpeggiateData.unbroken));
            }
            setId(arpeggiateData.id, arpeggiate, myScoreWriter.getDiagnostics(), cursorLocation(myCursor));

            outNotations.addChoice(core::NotationsChoice::arpeggiate(std::move(arpeggiate)));
        }
        else if (isMarkOtherNotation(mark.markType))
        {
            core::OtherNotation other{myPackContext};
            impl::setAttributesFromMarkData(mark, other);
            other.setValue(mark.name);

            const auto payload = mark.choice.otherNotation();
            other.setType(myConverter.convert(payload.type));
            if (payload.number.has_value())
            {
                const core::NumberLevel numberLevel{*payload.number};
                reportAdjusted(myScoreWriter.getDiagnostics(), cursorLocation(myCursor), "other-notation number",
                               *payload.number, numberLevel.value());
                other.setNumber(numberLevel);
            }
            if (payload.smufl.has_value())
            {
                other.setSmufl(core::SmuflGlyphName{*payload.smufl});
            }
            setId(payload.id, other, myScoreWriter.getDiagnostics(), cursorLocation(myCursor));

            outNotations.addChoice(core::NotationsChoice::otherNotation(std::move(other)));
        }
        else if (isMarkPedal(mark.markType))
        {
            myScoreWriter.getDiagnostics().report(api::Severity::error, api::DiagnosticCode::droppedData,
                                                  cursorLocation(myCursor),
                                                  "a pedal mark on a note is not written; write it in a direction");
        }
    }

    addWavyLineStarts(ornaments);

    if (!articulations.choice().empty())
    {
        outNotations.addChoice(core::NotationsChoice::articulations(std::move(articulations)));
    }

    if (!ornaments.group().empty())
    {
        outNotations.addChoice(core::NotationsChoice::ornaments(std::move(ornaments)));
    }

    if (!technicals.choice().empty())
    {
        outNotations.addChoice(core::NotationsChoice::technical(std::move(technicals)));
    }

    return outNotations;
}

// Writes every <tied> of the note, in the order the ties appear in the score from left to right:
// ties that end here, an incoming partial tie, tie continues, ties that start here, an outgoing
// partial tie, and last a let-ring tie. The isTieStop and isTieStart flags only add a bare <tied>
// when the curve vectors do not already hold one with its full attributes.
void NotationsWriter::addTies(core::Notations &outNotations) const
{
    addCurveStops(api::CurveType::tie, outNotations);
    if (myNoteData.isTieStop && !hasTieCurve(false))
    {
        core::Tied tied{myPackContext};
        tied.setType(core::TiedType::stop());
        outNotations.addChoice(core::NotationsChoice::tied(std::move(tied)));
    }

    if (myNoteData.incomingPartialTie.has_value())
    {
        addPartialTie(*myNoteData.incomingPartialTie, outNotations);
    }

    addCurveContinues(api::CurveType::tie, outNotations);
    addCurveStarts(api::CurveType::tie, outNotations);
    if (myNoteData.isTieStart && !hasTieCurve(true))
    {
        core::Tied tied{myPackContext};
        tied.setType(core::TiedType::start());
        outNotations.addChoice(core::NotationsChoice::tied(std::move(tied)));
    }

    if (myNoteData.outgoingPartialTie.has_value())
    {
        addPartialTie(*myNoteData.outgoingPartialTie, outNotations);
    }

    // A laissez-vibrer / let-ring tie is a lone <tied type="let-ring"> with no
    // start/stop pairing, so it is emitted from its own field rather than the
    // curve vectors above.
    if (myNoteData.tieLetRing.has_value())
    {
        core::Tied tied{myPackContext};
        writeAttributesFromTieLetRing(*myNoteData.tieLetRing, tied, myScoreWriter.getDiagnostics(),
                                      cursorLocation(myCursor));
        outNotations.addChoice(core::NotationsChoice::tied(std::move(tied)));
    }
}

// True when the note's curve vectors already carry a tie curve in the given direction.
bool NotationsWriter::hasTieCurve(bool isStart) const
{
    const auto &attachments = myNoteData.noteAttachmentData;
    if (isStart)
    {
        return std::any_of(attachments.curveStarts.cbegin(), attachments.curveStarts.cend(),
                           [](const api::CurveStart &curve) { return curve.curveType == api::CurveType::tie; });
    }
    return std::any_of(attachments.curveStops.cbegin(), attachments.curveStops.cend(),
                       [](const api::CurveStop &curve) { return curve.curveType == api::CurveType::tie; });
}

// A partial tie is drawn on one side of the note only. MusicXML writes it as a start followed by a
// stop on the same note; the sound-level <tie> that NoteWriter writes says which side it is on.
void NotationsWriter::addPartialTie(const api::PartialTie &inPartialTie, core::Notations &outNotations) const
{
    for (const auto &type : {core::TiedType::start(), core::TiedType::stop()})
    {
        core::Tied tied{myPackContext};
        writeAttributesFromPartialTie(inPartialTie, type, tied);
        outNotations.addChoice(core::NotationsChoice::tied(std::move(tied)));
    }
}

// A curve is written as <tied> when its type is tie and as <slur> when its type is slur. A curve
// whose type is unspecified could be either one, so there is no element to write for it. Each such
// curve is reported as dropped data, and addCurves skips it.
void NotationsWriter::reportUnwritableCurves() const
{
    const auto &attachments = myNoteData.noteAttachmentData;
    const auto report = [this]() {
        myScoreWriter.getDiagnostics().report(api::Severity::error, api::DiagnosticCode::droppedData,
                                              cursorLocation(myCursor),
                                              "a curve with an unspecified type is not written");
    };
    for (const auto &curve : attachments.curveStops)
    {
        if (curve.curveType != api::CurveType::tie && curve.curveType != api::CurveType::slur)
        {
            report();
        }
    }
    for (const auto &curve : attachments.curveContinuations)
    {
        if (curve.curveType != api::CurveType::tie && curve.curveType != api::CurveType::slur)
        {
            report();
        }
    }
    for (const auto &curve : attachments.curveStarts)
    {
        if (curve.curveType != api::CurveType::tie && curve.curveType != api::CurveType::slur)
        {
            report();
        }
    }
}

// Writes the note's ties or its slurs, whichever inCurveType names.
//
// MusicXML lets the children of <notations> come in any order, but notation programs put ties
// ahead of tuplets and tuplets ahead of slurs, as in
// <tied type="start"/><tuplet type="start"/><slur type="stop"/>. So getNotations calls this twice:
// first for the ties, then again for the slurs once the glissandos, slides and tuplets are written.
//
// Within one kind, stops come before continues and continues before starts, so on a note where
// one slur ends and the next begins, the slur that ends comes first (#139). The exception is a tie
// or slur that starts and stops on this same note, the way a let-ring tie was written before
// MusicXML had a let-ring type. Its start must come first, so its stop is held back and written
// right after its start (#429).
// The SpannerResolver decides which stops those are, because a note that chains two curves and a
// note that holds a one-note curve can carry the same numbers.
void NotationsWriter::addCurves(api::CurveType inCurveType, core::Notations &outNotations) const
{
    addCurveStops(inCurveType, outNotations);
    addCurveContinues(inCurveType, outNotations);
    addCurveStarts(inCurveType, outNotations);
}

void NotationsWriter::addCurveStops(api::CurveType inCurveType, core::Notations &outNotations) const
{
    const auto &spannerResolver = myScoreWriter.getSpannerResolver();
    for (const auto &curve : myNoteData.noteAttachmentData.curveStops)
    {
        if (curve.curveType != inCurveType || spannerResolver.sameNoteSpanPartner(&curve) != nullptr)
        {
            continue;
        }
        addCurveStop(curve, outNotations);
    }
}

void NotationsWriter::addCurveContinues(api::CurveType inCurveType, core::Notations &outNotations) const
{
    const auto &spannerResolver = myScoreWriter.getSpannerResolver();
    for (const auto &curve : myNoteData.noteAttachmentData.curveContinuations)
    {
        if (curve.curveType != inCurveType)
        {
            continue;
        }
        const auto resolvedNumber = spannerResolver.emittedNumber(curve.number, &curve);
        if (inCurveType == api::CurveType::tie)
        {
            core::Tied tied{myPackContext};
            writeAttributesFromCurveContinue(curve, tied, resolvedNumber, myScoreWriter.getDiagnostics(),
                                             cursorLocation(myCursor));
            outNotations.addChoice(core::NotationsChoice::tied(std::move(tied)));
        }
        else
        {
            core::Slur slur{myPackContext};
            writeAttributesFromCurveContinue(curve, slur, resolvedNumber, myScoreWriter.getDiagnostics(),
                                             cursorLocation(myCursor));
            outNotations.addChoice(core::NotationsChoice::slur(std::move(slur)));
        }
    }
}

void NotationsWriter::addCurveStarts(api::CurveType inCurveType, core::Notations &outNotations) const
{
    const auto &spannerResolver = myScoreWriter.getSpannerResolver();
    const auto &attachments = myNoteData.noteAttachmentData;
    for (const auto &curve : attachments.curveStarts)
    {
        if (curve.curveType != inCurveType)
        {
            continue;
        }
        const auto resolvedNumber = spannerResolver.emittedNumber(curve.number, &curve);
        if (inCurveType == api::CurveType::tie)
        {
            core::Tied tied{myPackContext};
            writeAttributesFromCurveStart(curve, tied, resolvedNumber, myScoreWriter.getDiagnostics(),
                                          cursorLocation(myCursor));
            outNotations.addChoice(core::NotationsChoice::tied(std::move(tied)));
        }
        else
        {
            core::Slur slur{myPackContext};
            writeAttributesFromCurveStart(curve, slur, resolvedNumber, myScoreWriter.getDiagnostics(),
                                          cursorLocation(myCursor));
            outNotations.addChoice(core::NotationsChoice::slur(std::move(slur)));
        }

        const void *sameNoteStop = spannerResolver.sameNoteSpanPartner(&curve);
        if (sameNoteStop != nullptr)
        {
            for (const auto &stop : attachments.curveStops)
            {
                if (&stop == sameNoteStop)
                {
                    addCurveStop(stop, outNotations);
                }
            }
        }
    }
}

void NotationsWriter::addCurveStop(const api::CurveStop &inCurveStop, core::Notations &outNotations) const
{
    const auto resolvedNumber = myScoreWriter.getSpannerResolver().emittedNumber(inCurveStop.number, &inCurveStop);
    if (inCurveStop.curveType == api::CurveType::tie)
    {
        core::Tied tied{myPackContext};
        writeAttributesFromCurveStop(inCurveStop, tied, resolvedNumber, myScoreWriter.getDiagnostics(),
                                     cursorLocation(myCursor));
        outNotations.addChoice(core::NotationsChoice::tied(std::move(tied)));
    }
    else
    {
        core::Slur slur{myPackContext};
        writeAttributesFromCurveStop(inCurveStop, slur, resolvedNumber, myScoreWriter.getDiagnostics(),
                                     cursorLocation(myCursor));
        outNotations.addChoice(core::NotationsChoice::slur(std::move(slur)));
    }
}

void NotationsWriter::addGlissandoAndSlide(core::Notations &outNotations) const
{
    const auto &spannerResolver = myScoreWriter.getSpannerResolver();

    // Glissando and slide are top-level <notations> children, like slur/tie. Stops are emitted
    // before starts so a chain of glissandi on one note keeps score order (see #139). The
    // exception is a glissando or slide that starts and stops on this same note, as when a line
    // is drawn from a note toward a rest: its stop is held back and written right after its
    // start (#429). The SpannerResolver decides which stops those are -- a chained note and a
    // single-note span can carry the same number, and only the stream of earlier events can
    // tell them apart.
    for (const auto &glissandoStop : myNoteData.noteAttachmentData.glissandoStops)
    {
        if (spannerResolver.sameNoteSpanPartner(&glissandoStop) != nullptr)
        {
            continue;
        }
        addGlissandoStop(glissandoStop, outNotations);
    }

    for (const auto &glissandoStart : myNoteData.noteAttachmentData.glissandoStarts)
    {
        const auto resolvedNumber = spannerResolver.emittedNumber(glissandoStart.number, &glissandoStart);
        if (glissandoStart.glissandoType == api::GlissandoType::slide)
        {
            core::Slide slide{myPackContext};
            writeAttributesFromGlissandoStart(glissandoStart, slide, resolvedNumber, myScoreWriter.getDiagnostics(),
                                              cursorLocation(myCursor));
            outNotations.addChoice(core::NotationsChoice::slide(std::move(slide)));
        }
        else
        {
            core::Glissando glissando{myPackContext};
            writeAttributesFromGlissandoStart(glissandoStart, glissando, resolvedNumber, myScoreWriter.getDiagnostics(),
                                              cursorLocation(myCursor));
            outNotations.addChoice(core::NotationsChoice::glissando(std::move(glissando)));
        }

        const void *sameNoteStop = spannerResolver.sameNoteSpanPartner(&glissandoStart);
        if (sameNoteStop != nullptr)
        {
            for (const auto &glissandoStop : myNoteData.noteAttachmentData.glissandoStops)
            {
                if (&glissandoStop == sameNoteStop)
                {
                    addGlissandoStop(glissandoStop, outNotations);
                }
            }
        }
    }
}

void NotationsWriter::addGlissandoStop(const api::GlissandoStop &inGlissandoStop, core::Notations &outNotations) const
{
    const auto &spannerResolver = myScoreWriter.getSpannerResolver();
    const auto resolvedNumber = spannerResolver.emittedNumber(inGlissandoStop.number, &inGlissandoStop);

    if (inGlissandoStop.glissandoType == api::GlissandoType::slide)
    {
        core::Slide slide{myPackContext};
        writeAttributesFromGlissandoStop(inGlissandoStop, slide, resolvedNumber, myScoreWriter.getDiagnostics(),
                                         cursorLocation(myCursor));
        outNotations.addChoice(core::NotationsChoice::slide(std::move(slide)));
    }
    else
    {
        core::Glissando glissando{myPackContext};
        writeAttributesFromGlissandoStop(inGlissandoStop, glissando, resolvedNumber, myScoreWriter.getDiagnostics(),
                                         cursorLocation(myCursor));
        outNotations.addChoice(core::NotationsChoice::glissando(std::move(glissando)));
    }
}

void NotationsWriter::addWavyLineStopsAndContinues(core::Ornaments &outOrnaments) const
{
    const auto &spannerResolver = myScoreWriter.getSpannerResolver();

    // A stop whose wavy line starts on this same note is skipped here; addWavyLineStarts writes
    // it right after its start (#429).
    for (const auto &wavyLineStop : myNoteData.noteAttachmentData.wavyLineStops)
    {
        if (spannerResolver.sameNoteSpanPartner(&wavyLineStop) != nullptr)
        {
            continue;
        }
        const auto resolvedNumber = spannerResolver.emittedNumber(wavyLineStop.number, &wavyLineStop);
        core::OrnamentsGroup group{myPackContext};
        group.setChoice(core::OrnamentsGroupChoice::wavyLine(writeWavyLineStop(wavyLineStop, resolvedNumber)));
        outOrnaments.addGroup(std::move(group));
    }

    for (const auto &wavyLineContinue : myNoteData.noteAttachmentData.wavyLineContinuations)
    {
        const auto resolvedNumber = spannerResolver.emittedNumber(wavyLineContinue.number, &wavyLineContinue);
        core::OrnamentsGroup group{myPackContext};
        group.setChoice(core::OrnamentsGroupChoice::wavyLine(writeWavyLineContinue(wavyLineContinue, resolvedNumber)));
        outOrnaments.addGroup(std::move(group));
    }
}

void NotationsWriter::addWavyLineStarts(core::Ornaments &outOrnaments) const
{
    const auto &spannerResolver = myScoreWriter.getSpannerResolver();

    for (const auto &wavyLineStart : myNoteData.noteAttachmentData.wavyLineStarts)
    {
        const auto resolvedNumber = spannerResolver.emittedNumber(wavyLineStart.number, &wavyLineStart);
        core::OrnamentsGroup group{myPackContext};
        group.setChoice(core::OrnamentsGroupChoice::wavyLine(writeWavyLineStart(wavyLineStart, resolvedNumber)));
        outOrnaments.addGroup(std::move(group));

        // A wavy line that starts and stops on this same note gets its stop here, right after
        // the start (#429).
        const void *sameNoteStop = spannerResolver.sameNoteSpanPartner(&wavyLineStart);
        if (sameNoteStop != nullptr)
        {
            for (const auto &wavyLineStop : myNoteData.noteAttachmentData.wavyLineStops)
            {
                if (&wavyLineStop == sameNoteStop)
                {
                    const auto stopNumber = spannerResolver.emittedNumber(wavyLineStop.number, &wavyLineStop);
                    core::OrnamentsGroup stopGroup{myPackContext};
                    stopGroup.setChoice(
                        core::OrnamentsGroupChoice::wavyLine(writeWavyLineStop(wavyLineStop, stopNumber)));
                    outOrnaments.addGroup(std::move(stopGroup));
                }
            }
        }
    }
}

void NotationsWriter::addHammerOnsAndPullOffs(core::Technical &outTechnical) const
{
    const auto &attachments = myNoteData.noteAttachmentData;
    const auto &spannerResolver = myScoreWriter.getSpannerResolver();
    const auto reportUnspecified = [this]() {
        myScoreWriter.getDiagnostics().report(api::Severity::error, api::DiagnosticCode::droppedData,
                                              cursorLocation(myCursor),
                                              "a hammer-on or pull-off with an unspecified type is not written");
    };

    // Stops are written before starts, so a note that ends one hammer-on and begins the next
    // reads in order (#139). A hammer-on or pull-off that starts and stops on this same note is
    // the exception: its stop is held back and written right after its start (#429).
    for (const auto &stop : attachments.hammerOnPullOffStops)
    {
        if (stop.hammerOnPullOffType == api::HammerOnPullOffType::unspecified)
        {
            reportUnspecified();
            continue;
        }
        if (spannerResolver.sameNoteSpanPartner(&stop) != nullptr)
        {
            continue;
        }
        addHammerOnPullOffStop(stop, outTechnical);
    }

    for (const auto &start : attachments.hammerOnPullOffStarts)
    {
        if (start.hammerOnPullOffType == api::HammerOnPullOffType::unspecified)
        {
            reportUnspecified();
            continue;
        }
        auto element = writeHammerOnPullOffStart(start, spannerResolver.emittedNumber(start.number, &start));
        outTechnical.addChoice(start.hammerOnPullOffType == api::HammerOnPullOffType::pullOff
                                   ? core::TechnicalChoice::pullOff(std::move(element))
                                   : core::TechnicalChoice::hammerOn(std::move(element)));

        const void *sameNoteStop = spannerResolver.sameNoteSpanPartner(&start);
        if (sameNoteStop != nullptr)
        {
            for (const auto &stop : attachments.hammerOnPullOffStops)
            {
                if (&stop == sameNoteStop)
                {
                    addHammerOnPullOffStop(stop, outTechnical);
                }
            }
        }
    }
}

void NotationsWriter::addHammerOnPullOffStop(const api::HammerOnPullOffStop &inStop,
                                             core::Technical &outTechnical) const
{
    const auto resolvedNumber = myScoreWriter.getSpannerResolver().emittedNumber(inStop.number, &inStop);
    auto element = writeHammerOnPullOffStop(inStop, resolvedNumber);
    outTechnical.addChoice(inStop.hammerOnPullOffType == api::HammerOnPullOffType::pullOff
                               ? core::TechnicalChoice::pullOff(std::move(element))
                               : core::TechnicalChoice::hammerOn(std::move(element)));
}

core::NotationsChoice NotationsWriter::makeArticulationsNotationsChoice() const
{
    return core::NotationsChoice::articulations(core::Articulations{myPackContext});
}

core::NotationsChoice NotationsWriter::makeOrnamentsNotationsChoice() const
{
    return core::NotationsChoice::ornaments(core::Ornaments{myPackContext});
}

core::NotationsChoice NotationsWriter::makeTechnicalNotationsChoice() const
{
    return core::NotationsChoice::technical(core::Technical{myPackContext});
}

void NotationsWriter::addArticulation(const api::MarkData &mark, core::Articulations &outArticulations) const
{
    if (!api::isMarkArticulation(mark.markType) && !api::isMarkCustom(mark.markType))
    {
        return;
    }

    const auto kind = myConverter.convertArticulation(mark.markType);

    switch (kind)
    {
    case core::ArticulationsChoice::Kind::accent: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outArticulations.addChoice(core::ArticulationsChoice::accent(std::move(ep)));
        break;
    }
    case core::ArticulationsChoice::Kind::strongAccent: {
        core::StrongAccent sa{myPackContext};
        setAttributesFromPositionData(mark.positionData, sa);
        if (mark.markType == api::MarkType::strongAccentUp)
        {
            sa.setType(core::UpDown::up());
        }
        else if (mark.markType == api::MarkType::strongAccentDown)
        {
            sa.setType(core::UpDown::down());
        }
        outArticulations.addChoice(core::ArticulationsChoice::strongAccent(std::move(sa)));
        break;
    }
    case core::ArticulationsChoice::Kind::staccato: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outArticulations.addChoice(core::ArticulationsChoice::staccato(std::move(ep)));
        break;
    }
    case core::ArticulationsChoice::Kind::tenuto: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outArticulations.addChoice(core::ArticulationsChoice::tenuto(std::move(ep)));
        break;
    }
    case core::ArticulationsChoice::Kind::detachedLegato: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outArticulations.addChoice(core::ArticulationsChoice::detachedLegato(std::move(ep)));
        break;
    }
    case core::ArticulationsChoice::Kind::staccatissimo: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outArticulations.addChoice(core::ArticulationsChoice::staccatissimo(std::move(ep)));
        break;
    }
    case core::ArticulationsChoice::Kind::spiccato: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outArticulations.addChoice(core::ArticulationsChoice::spiccato(std::move(ep)));
        break;
    }
    case core::ArticulationsChoice::Kind::scoop: {
        core::EmptyLine el{myPackContext};
        setAttributesFromPositionData(mark.positionData, el);
        outArticulations.addChoice(core::ArticulationsChoice::scoop(std::move(el)));
        break;
    }
    case core::ArticulationsChoice::Kind::plop: {
        core::EmptyLine el{myPackContext};
        setAttributesFromPositionData(mark.positionData, el);
        outArticulations.addChoice(core::ArticulationsChoice::plop(std::move(el)));
        break;
    }
    case core::ArticulationsChoice::Kind::doit: {
        core::EmptyLine el{myPackContext};
        setAttributesFromPositionData(mark.positionData, el);
        outArticulations.addChoice(core::ArticulationsChoice::doit(std::move(el)));
        break;
    }
    case core::ArticulationsChoice::Kind::falloff: {
        core::EmptyLine el{myPackContext};
        setAttributesFromPositionData(mark.positionData, el);
        outArticulations.addChoice(core::ArticulationsChoice::falloff(std::move(el)));
        break;
    }
    case core::ArticulationsChoice::Kind::breathMark: {
        core::BreathMark bm{myPackContext};
        setAttributesFromPositionData(mark.positionData, bm);
        outArticulations.addChoice(core::ArticulationsChoice::breathMark(std::move(bm)));
        break;
    }
    case core::ArticulationsChoice::Kind::caesura: {
        core::Caesura c{myPackContext};
        setAttributesFromPositionData(mark.positionData, c);
        // MarkType::caesura is the common empty form <caesura/>; the variants carry an
        // explicit text value.
        auto caesuraValue = core::CaesuraValue::empty();
        if (mark.markType == api::MarkType::caesuraNormal)
        {
            caesuraValue = core::CaesuraValue::normal();
        }
        else if (mark.markType == api::MarkType::caesuraThick)
        {
            caesuraValue = core::CaesuraValue::thick();
        }
        else if (mark.markType == api::MarkType::caesuraShort)
        {
            caesuraValue = core::CaesuraValue::short_();
        }
        else if (mark.markType == api::MarkType::caesuraCurved)
        {
            caesuraValue = core::CaesuraValue::curved();
        }
        else if (mark.markType == api::MarkType::caesuraSingle)
        {
            caesuraValue = core::CaesuraValue::single();
        }
        c.setValue(caesuraValue);
        outArticulations.addChoice(core::ArticulationsChoice::caesura(std::move(c)));
        break;
    }
    case core::ArticulationsChoice::Kind::stress: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outArticulations.addChoice(core::ArticulationsChoice::stress(std::move(ep)));
        break;
    }
    case core::ArticulationsChoice::Kind::unstress: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outArticulations.addChoice(core::ArticulationsChoice::unstress(std::move(ep)));
        break;
    }
    case core::ArticulationsChoice::Kind::softAccent: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outArticulations.addChoice(core::ArticulationsChoice::softAccent(std::move(ep)));
        break;
    }
    case core::ArticulationsChoice::Kind::otherArticulation: {
        core::OtherPlacementText opt{myPackContext};
        setAttributesFromPositionData(mark.positionData, opt);
        setAttributesFromPrintData(mark.printData, opt);
        if (api::isMarkCustom(mark.markType))
        {
            opt.setValue(api::getCustomMarkName(mark.markType));
        }
        else
        {
            opt.setValue(mark.name);
        }
        if (mark.choice.otherMark().smufl.has_value())
        {
            opt.setSmufl(core::SmuflGlyphName{*mark.choice.otherMark().smufl});
        }
        outArticulations.addChoice(core::ArticulationsChoice::otherArticulation(std::move(opt)));
        break;
    }
    default:
        break;
    }
}

void NotationsWriter::addOrnament(const api::MarkData &mark, core::Ornaments &outOrnaments) const
{
    if (!isMarkOrnament(mark.markType))
    {
        return;
    }

    const auto kind = myConverter.convertOrnament(mark.markType);
    core::OrnamentsGroup group{myPackContext};

    switch (kind)
    {
    case core::OrnamentsGroupChoice::Kind::trillMark: {
        core::EmptyTrillSound ets{myPackContext};
        setAttributesFromPositionData(mark.positionData, ets);
        group.setChoice(core::OrnamentsGroupChoice::trillMark(std::move(ets)));
        break;
    }
    case core::OrnamentsGroupChoice::Kind::turn: {
        core::HorizontalTurn ht{myPackContext};
        setAttributesFromPositionData(mark.positionData, ht);
        group.setChoice(core::OrnamentsGroupChoice::turn(std::move(ht)));
        break;
    }
    case core::OrnamentsGroupChoice::Kind::delayedTurn: {
        core::HorizontalTurn ht{myPackContext};
        setAttributesFromPositionData(mark.positionData, ht);
        group.setChoice(core::OrnamentsGroupChoice::delayedTurn(std::move(ht)));
        break;
    }
    case core::OrnamentsGroupChoice::Kind::invertedTurn: {
        core::HorizontalTurn ht{myPackContext};
        setAttributesFromPositionData(mark.positionData, ht);
        group.setChoice(core::OrnamentsGroupChoice::invertedTurn(std::move(ht)));
        break;
    }
    case core::OrnamentsGroupChoice::Kind::delayedInvertedTurn: {
        core::HorizontalTurn ht{myPackContext};
        setAttributesFromPositionData(mark.positionData, ht);
        group.setChoice(core::OrnamentsGroupChoice::delayedInvertedTurn(std::move(ht)));
        break;
    }
    case core::OrnamentsGroupChoice::Kind::verticalTurn: {
        core::EmptyTrillSound ets{myPackContext};
        setAttributesFromPositionData(mark.positionData, ets);
        group.setChoice(core::OrnamentsGroupChoice::verticalTurn(std::move(ets)));
        break;
    }
    case core::OrnamentsGroupChoice::Kind::invertedVerticalTurn: {
        core::EmptyTrillSound ets{myPackContext};
        setAttributesFromPositionData(mark.positionData, ets);
        group.setChoice(core::OrnamentsGroupChoice::invertedVerticalTurn(std::move(ets)));
        break;
    }
    case core::OrnamentsGroupChoice::Kind::shake: {
        core::EmptyTrillSound ets{myPackContext};
        setAttributesFromPositionData(mark.positionData, ets);
        group.setChoice(core::OrnamentsGroupChoice::shake(std::move(ets)));
        break;
    }
    case core::OrnamentsGroupChoice::Kind::mordent: {
        core::Mordent m{myPackContext};
        setAttributesFromPositionData(mark.positionData, m);
        notationsWriterSetMordentSpecificAttributes(mark, m);
        group.setChoice(core::OrnamentsGroupChoice::mordent(std::move(m)));
        break;
    }
    case core::OrnamentsGroupChoice::Kind::invertedMordent: {
        core::Mordent m{myPackContext};
        setAttributesFromPositionData(mark.positionData, m);
        notationsWriterSetMordentSpecificAttributes(mark, m);
        group.setChoice(core::OrnamentsGroupChoice::invertedMordent(std::move(m)));
        break;
    }
    case core::OrnamentsGroupChoice::Kind::schleifer: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        group.setChoice(core::OrnamentsGroupChoice::schleifer(std::move(ep)));
        break;
    }
    case core::OrnamentsGroupChoice::Kind::tremolo: {
        core::Tremolo tremolo{myPackContext};
        setAttributesFromPositionData(mark.positionData, tremolo);
        const auto tremoloData = mark.choice.isTremolo() ? mark.choice.tremolo() : api::TremoloMarkData{};

        if (mark.markType == api::MarkType::tremoloStart || mark.markType == api::MarkType::tremoloStop)
        {
            tremolo.setType(mark.markType == api::MarkType::tremoloStart ? core::TremoloType::start()
                                                                         : core::TremoloType::stop());
            tremolo.setValue(core::TremoloMarks{tremoloData.tremoloMarks.value_or(3)});
        }
        else if (mark.markType == api::MarkType::tremoloUnmeasured)
        {
            tremolo.setType(core::TremoloType::unmeasured());
            tremolo.setValue(core::TremoloMarks{0});
        }
        else
        {
            tremolo.setType(core::TremoloType::single());
            tremolo.setValue(core::TremoloMarks{api::numTremoloSlashes(mark.markType)});
        }

        if (tremoloData.smufl.has_value() && !tremoloData.smufl->empty())
        {
            tremolo.setSmufl(core::SmuflGlyphName{*tremoloData.smufl});
        }

        group.setChoice(core::OrnamentsGroupChoice::tremolo(std::move(tremolo)));
        break;
    }
    case core::OrnamentsGroupChoice::Kind::haydn: {
        core::EmptyTrillSound ets{myPackContext};
        setAttributesFromPositionData(mark.positionData, ets);
        group.setChoice(core::OrnamentsGroupChoice::haydn(std::move(ets)));
        break;
    }
    case core::OrnamentsGroupChoice::Kind::otherOrnament: {
        core::OtherPlacementText opt{myPackContext};
        setAttributesFromPositionData(mark.positionData, opt);
        setAttributesFromPrintData(mark.printData, opt);
        if (!mark.name.empty())
        {
            opt.setValue(mark.name);
        }
        if (mark.choice.otherMark().smufl.has_value())
        {
            opt.setSmufl(core::SmuflGlyphName{*mark.choice.otherMark().smufl});
        }
        group.setChoice(core::OrnamentsGroupChoice::otherOrnament(std::move(opt)));
        break;
    }
    default:
        return;
    }

    addOrnamentAccidentals(mark, group);
    outOrnaments.addGroup(std::move(group));
}

// An ornament's accidentals go in its own group, right after it, which is where MusicXML says an
// accidental belongs to the ornament before it. Only the ornaments the reader lets own accidentals
// may write them; anything else would come back as standalone accidental marks.
void NotationsWriter::addOrnamentAccidentals(const api::MarkData &mark, core::OrnamentsGroup &outGroup) const
{
    if (!mark.choice.isOrnament())
    {
        return;
    }

    if (!ornamentsFunctionsCanOwnAccidentals(outGroup.choice().kind()))
    {
        myScoreWriter.getDiagnostics().report(api::Severity::error, api::DiagnosticCode::droppedData,
                                              cursorLocation(myCursor),
                                              "ornament accidentals on a mark that cannot hold them are not written");
        return;
    }

    const auto payload = mark.choice.ornament();
    for (const auto &accidental : payload.accidentals)
    {
        if (accidental.accidental == api::Accidental::none)
        {
            myScoreWriter.getDiagnostics().report(api::Severity::error, api::DiagnosticCode::droppedData,
                                                  cursorLocation(myCursor),
                                                  "an ornament accidental of none is not written");
            continue;
        }

        if (accidental.accidental == api::Accidental::other)
        {
            myScoreWriter.getDiagnostics().report(
                api::Severity::error, api::DiagnosticCode::droppedData, cursorLocation(myCursor),
                "an ornament accidental of other is not supported and is not written");
            continue;
        }

        core::AccidentalMark accidentalMark{myPackContext};
        accidentalMark.setValue(myConverter.convert(accidental.accidental));
        setAccidentalMarkAttributes(accidental, accidental.positionData, accidental.printData, accidentalMark);
        outGroup.addAccidentalMark(std::move(accidentalMark));
    }
}

// Writes how an accidental-mark is drawn from either api shape that holds it: a standalone mark's
// AccidentalMarkData, whose position and print data live on the MarkData, or an OrnamentAccidental,
// which has the same fields itself. accidental-mark has no print-object, so printObject is dropped
// by setAttributesFromPrintData.
template <typename ACCIDENTAL_FIELDS>
void NotationsWriter::setAccidentalMarkAttributes(const ACCIDENTAL_FIELDS &inFields,
                                                  const api::PositionData &inPositionData,
                                                  const api::PrintData &inPrintData,
                                                  core::AccidentalMark &outAccidentalMark) const
{
    setAttributesFromPositionData(inPositionData, outAccidentalMark);
    setAttributesFromPrintData(inPrintData, outAccidentalMark);
    if (inFields.parentheses != api::Bool::unspecified)
    {
        outAccidentalMark.setParentheses(myConverter.convert(inFields.parentheses));
    }
    if (inFields.bracket != api::Bool::unspecified)
    {
        outAccidentalMark.setBracket(myConverter.convert(inFields.bracket));
    }
    if (inFields.size != api::SymbolSize::unspecified)
    {
        outAccidentalMark.setSize(myConverter.convert(inFields.size));
    }
    if (inFields.smufl.has_value())
    {
        // The strict parse: the lenient one would repair a wrong name into some other glyph.
        core::SmuflAccidentalGlyphName glyph;
        if (core::SmuflAccidentalGlyphName::tryParse(*inFields.smufl, glyph))
        {
            outAccidentalMark.setSmufl(std::move(glyph));
        }
        else
        {
            myScoreWriter.getDiagnostics().report(api::Severity::error, api::DiagnosticCode::droppedData,
                                                  cursorLocation(myCursor),
                                                  "accidental-mark smufl \"" + *inFields.smufl +
                                                      "\" is not a SMuFL accidental glyph name and is not written");
        }
    }
    setId(inFields.id, outAccidentalMark, myScoreWriter.getDiagnostics(), cursorLocation(myCursor));
}

// A standalone accidental mark is written directly in <notations>. An accidental that belongs to an
// ornament is not a mark of its own; addOrnamentAccidentals writes it inside <ornaments>. A choice
// that holds anything but AccidentalMarkData is ignored.
void NotationsWriter::addAccidentalMark(const api::MarkData &mark, core::Notations &outNotations) const
{
    if (!isMarkAccidentalMark(mark.markType))
    {
        return;
    }

    core::AccidentalMark accidentalMark{myPackContext};
    accidentalMark.setValue(myConverter.convertAccidentalMark(mark.markType));
    setAccidentalMarkAttributes(mark.choice.accidentalMark(), mark.positionData, mark.printData, accidentalMark);
    outNotations.addChoice(core::NotationsChoice::accidentalMark(std::move(accidentalMark)));
}

void NotationsWriter::addTechnical(const api::MarkData &mark, core::Technical &outTechnical) const
{
    if (!isMarkTechnical(mark.markType))
    {
        return;
    }

    const auto kind = myConverter.convertTechnicalMark(mark.markType);

    switch (kind)
    {
    case core::TechnicalChoice::Kind::upBow: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outTechnical.addChoice(core::TechnicalChoice::upBow(std::move(ep)));
        break;
    }
    case core::TechnicalChoice::Kind::downBow: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outTechnical.addChoice(core::TechnicalChoice::downBow(std::move(ep)));
        break;
    }
    case core::TechnicalChoice::Kind::harmonic: {
        core::Harmonic h{myPackContext};
        impl::setAttributesFromMarkData(mark, h);
        const auto harmonicData = mark.choice.isHarmonic() ? mark.choice.harmonic() : api::HarmonicMarkData{};

        switch (harmonicData.kind)
        {
        case api::HarmonicKind::natural:
            h.setChoice(core::HarmonicChoice::natural(core::Empty{}));
            break;
        case api::HarmonicKind::artificial:
            h.setChoice(core::HarmonicChoice::artificial(core::Empty{}));
            break;
        case api::HarmonicKind::unspecified:
            break;
        }

        switch (harmonicData.pitch)
        {
        case api::HarmonicPitch::basePitch:
            h.setChoice2(core::HarmonicChoice2::basePitch(core::Empty{}));
            break;
        case api::HarmonicPitch::touchingPitch:
            h.setChoice2(core::HarmonicChoice2::touchingPitch(core::Empty{}));
            break;
        case api::HarmonicPitch::soundingPitch:
            h.setChoice2(core::HarmonicChoice2::soundingPitch(core::Empty{}));
            break;
        case api::HarmonicPitch::unspecified:
            break;
        }

        outTechnical.addChoice(core::TechnicalChoice::harmonic(std::move(h)));
        break;
    }
    case core::TechnicalChoice::Kind::openString: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outTechnical.addChoice(core::TechnicalChoice::openString(std::move(ep)));
        break;
    }
    case core::TechnicalChoice::Kind::thumbPosition: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outTechnical.addChoice(core::TechnicalChoice::thumbPosition(std::move(ep)));
        break;
    }
    case core::TechnicalChoice::Kind::doubleTongue: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outTechnical.addChoice(core::TechnicalChoice::doubleTongue(std::move(ep)));
        break;
    }
    case core::TechnicalChoice::Kind::tripleTongue: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outTechnical.addChoice(core::TechnicalChoice::tripleTongue(std::move(ep)));
        break;
    }
    case core::TechnicalChoice::Kind::stopped: {
        core::EmptyPlacementSmufl eps{myPackContext};
        setAttributesFromPositionData(mark.positionData, eps);
        outTechnical.addChoice(core::TechnicalChoice::stopped(std::move(eps)));
        break;
    }
    case core::TechnicalChoice::Kind::snapPizzicato: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outTechnical.addChoice(core::TechnicalChoice::snapPizzicato(std::move(ep)));
        break;
    }
    case core::TechnicalChoice::Kind::fret: {
        core::Fret f{myPackContext};
        int fretValue = 0;
        std::size_t length = 0;
        if (!mark.name.empty())
        {
            try
            {
                fretValue = std::stoi(mark.name, &length);
            }
            catch (...)
            {
            }
        }
        f.setValue(core::NonNegativeInteger{fretValue});
        // reported outside the try so a throwing diagnostic handler is not swallowed
        if (length != mark.name.size())
        {
            myScoreWriter.getDiagnostics().report(
                api::Severity::warning, api::DiagnosticCode::invalidValue, cursorLocation(myCursor),
                "fret \"" + mark.name + "\" is not a number; using " + f.value().toString());
        }
        else
        {
            reportAdjusted(myScoreWriter.getDiagnostics(), cursorLocation(myCursor), "fret", fretValue,
                           f.value().value());
        }
        outTechnical.addChoice(core::TechnicalChoice::fret(std::move(f)));
        break;
    }
    case core::TechnicalChoice::Kind::string: {
        core::String s{myPackContext};
        core::ValueParseOutcome outcome = core::ValueParseOutcome::valid;
        const auto stringNumber = core::StringNumber::parse(mark.name, outcome);
        if (outcome != core::ValueParseOutcome::valid)
        {
            myScoreWriter.getDiagnostics().report(
                api::Severity::warning, api::DiagnosticCode::invalidValue, cursorLocation(myCursor),
                "string \"" + mark.name + "\" is not a string number; using " + std::to_string(stringNumber.value()));
        }
        s.setValue(stringNumber);
        outTechnical.addChoice(core::TechnicalChoice::string(std::move(s)));
        break;
    }
    case core::TechnicalChoice::Kind::fingering: {
        core::Fingering fingering{myPackContext};
        setAttributesFromPositionData(mark.positionData, fingering);
        fingering.setValue(mark.name);
        if (mark.fingeringSubstitution != api::Bool::unspecified)
        {
            fingering.setSubstitution(myConverter.convert(mark.fingeringSubstitution));
        }
        if (mark.fingeringAlternate != api::Bool::unspecified)
        {
            fingering.setAlternate(myConverter.convert(mark.fingeringAlternate));
        }
        outTechnical.addChoice(core::TechnicalChoice::fingering(std::move(fingering)));
        break;
    }
    case core::TechnicalChoice::Kind::pluck: {
        core::PlacementText pt{myPackContext};
        setAttributesFromPositionData(mark.positionData, pt);
        pt.setValue(mark.name);
        outTechnical.addChoice(core::TechnicalChoice::pluck(std::move(pt)));
        break;
    }
    case core::TechnicalChoice::Kind::heel: {
        core::HeelToe ht{myPackContext};
        setAttributesFromPositionData(mark.positionData, ht);
        outTechnical.addChoice(core::TechnicalChoice::heel(std::move(ht)));
        break;
    }
    case core::TechnicalChoice::Kind::toe: {
        core::HeelToe ht{myPackContext};
        setAttributesFromPositionData(mark.positionData, ht);
        outTechnical.addChoice(core::TechnicalChoice::toe(std::move(ht)));
        break;
    }
    case core::TechnicalChoice::Kind::fingernails: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outTechnical.addChoice(core::TechnicalChoice::fingernails(std::move(ep)));
        break;
    }
    case core::TechnicalChoice::Kind::hole: {
        core::Hole hole{myPackContext};
        setAttributesFromPositionData(mark.positionData, hole);
        core::HoleClosed holeClosed{myPackContext};
        core::HoleClosedValue closedValue = core::HoleClosedValue::no();
        if (mark.name == "windClosedHole")
            closedValue = core::HoleClosedValue::yes();
        else if (mark.name == "windHalfClosedHole3")
            closedValue = core::HoleClosedValue::half();
        holeClosed.setValue(closedValue);
        hole.setHoleClosed(std::move(holeClosed));
        outTechnical.addChoice(core::TechnicalChoice::hole(std::move(hole)));
        break;
    }
    case core::TechnicalChoice::Kind::arrow: {
        core::Arrow arrow{myPackContext};
        setAttributesFromPositionData(mark.positionData, arrow);
        core::ArrowDirection direction = core::ArrowDirection::up();
        if (mark.name == "arrowOpenLeft")
            direction = core::ArrowDirection::left();
        else if (mark.name == "arrowOpenRight")
            direction = core::ArrowDirection::right();
        else if (mark.name == "arrowOpenDown")
            direction = core::ArrowDirection::down();
        else if (mark.name == "arrowOpenUpLeft")
            direction = core::ArrowDirection::northwest();
        else if (mark.name == "arrowOpenUpRight")
            direction = core::ArrowDirection::northeast();
        else if (mark.name == "arrowOpenDownRight")
            direction = core::ArrowDirection::southeast();
        else if (mark.name == "arrowOpenDownLeft")
            direction = core::ArrowDirection::southwest();
        const auto arrowData = mark.choice.arrow();
        if (arrowData.circular != api::CircularArrowDirection::unspecified)
        {
            arrow.setChoice(core::ArrowChoice::circularArrow(
                arrowData.circular == api::CircularArrowDirection::anticlockwise ? core::CircularArrow::anticlockwise()
                                                                                 : core::CircularArrow::clockwise()));
        }
        else
        {
            core::ArrowChoiceGroup acg{myPackContext};
            acg.setArrowDirection(direction);
            acg.setArrowStyle(notationsWriterArrowStyle(arrowData.style));
            acg.setArrowhead(arrowData.arrowhead);
            arrow.setChoice(core::ArrowChoice::group(std::move(acg)));
        }
        if (arrowData.smufl.has_value())
        {
            arrow.setSmufl(core::SmuflGlyphName{*arrowData.smufl});
        }
        outTechnical.addChoice(core::TechnicalChoice::arrow(std::move(arrow)));
        break;
    }
    case core::TechnicalChoice::Kind::bend: {
        // A release offset is written in ticks, because <divisions> is ScoreData::ticksPerQuarter.
        const auto bendData = mark.choice.bend();
        core::Bend bend{myPackContext};
        setAttributesFromMarkData(mark, bend);
        bend.setBendAlter(core::Semitones{core::Decimal{bendData.alter}});
        if (bendData.kind == api::BendKind::preBend)
        {
            bend.setChoice(core::BendChoice::preBend(core::Empty{}));
        }
        else if (bendData.kind == api::BendKind::release)
        {
            core::Release release{myPackContext};
            if (bendData.releaseOffset.has_value())
            {
                release.setOffset(core::Divisions{core::Decimal{static_cast<double>(*bendData.releaseOffset)}});
            }
            bend.setChoice(core::BendChoice::release(std::move(release)));
        }
        if (bendData.withBar.has_value())
        {
            core::PlacementText withBar{myPackContext};
            withBar.setValue(*bendData.withBar);
            bend.setWithBar(std::move(withBar));
        }
        if (bendData.shape != api::BendShape::unspecified)
        {
            bend.setShape(bendData.shape == api::BendShape::curved ? core::BendShape::curved()
                                                                   : core::BendShape::angled());
        }
        outTechnical.addChoice(core::TechnicalChoice::bend(std::move(bend)));
        break;
    }
    case core::TechnicalChoice::Kind::handbell: {
        using HB = core::HandbellValue;
        HB value = HB::gyro();
        if (mark.name == "handbellsDamp3")
            value = HB::damp();
        else if (mark.name == "handbellsEcho1")
            value = HB::echo();
        else if (mark.name == "handbellsHandMartellato")
            value = HB::handMartellato();
        else if (mark.name == "handbellsMalletLft")
            value = HB::malletLift();
        else if (mark.name == "handbellsMalletBellOnTable")
            value = HB::malletTable();
        else if (mark.name == "handbellsMartellato")
            value = HB::martellato();
        else if (mark.name == "handbellsMartellatoLift")
            value = HB::martellatoLift();
        else if (mark.name == "handbellsMutedMartellato")
            value = HB::mutedMartellato();
        else if (mark.name == "handbellsPluckLift")
            value = HB::pluckLift();
        else if (mark.name == "handbellsSwing")
            value = HB::swing();
        core::Handbell handbell{myPackContext};
        handbell.setValue(value);
        outTechnical.addChoice(core::TechnicalChoice::handbell(std::move(handbell)));
        break;
    }
    case core::TechnicalChoice::Kind::brassBend: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outTechnical.addChoice(core::TechnicalChoice::brassBend(std::move(ep)));
        break;
    }
    case core::TechnicalChoice::Kind::flip: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outTechnical.addChoice(core::TechnicalChoice::flip(std::move(ep)));
        break;
    }
    case core::TechnicalChoice::Kind::smear: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outTechnical.addChoice(core::TechnicalChoice::smear(std::move(ep)));
        break;
    }
    case core::TechnicalChoice::Kind::open: {
        core::EmptyPlacementSmufl eps{myPackContext};
        setAttributesFromPositionData(mark.positionData, eps);
        outTechnical.addChoice(core::TechnicalChoice::open(std::move(eps)));
        break;
    }
    case core::TechnicalChoice::Kind::halfMuted: {
        core::EmptyPlacementSmufl eps{myPackContext};
        setAttributesFromPositionData(mark.positionData, eps);
        outTechnical.addChoice(core::TechnicalChoice::halfMuted(std::move(eps)));
        break;
    }
    case core::TechnicalChoice::Kind::harmonMute: {
        core::HarmonMute hm{myPackContext};
        outTechnical.addChoice(core::TechnicalChoice::harmonMute(std::move(hm)));
        break;
    }
    case core::TechnicalChoice::Kind::golpe: {
        core::EmptyPlacement ep{myPackContext};
        setAttributesFromPositionData(mark.positionData, ep);
        outTechnical.addChoice(core::TechnicalChoice::golpe(std::move(ep)));
        break;
    }
    case core::TechnicalChoice::Kind::otherTechnical: {
        core::OtherPlacementText opt{myPackContext};
        setAttributesFromPositionData(mark.positionData, opt);
        setAttributesFromPrintData(mark.printData, opt);
        if (!mark.name.empty())
        {
            opt.setValue(mark.name);
        }
        if (mark.choice.otherMark().smufl.has_value())
        {
            opt.setSmufl(core::SmuflGlyphName{*mark.choice.otherMark().smufl});
        }
        outTechnical.addChoice(core::TechnicalChoice::otherTechnical(std::move(opt)));
        break;
    }
    default:
        break;
    }
}
} // namespace impl
} // namespace mx
