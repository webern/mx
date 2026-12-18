// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/CurveData.h"
#include "mx/api/NoteData.h"
#include "mx/core/Decimal.h"
#include "mx/core/Lexical.h"
#include "mx/core/generated/Divisions.h"
#include "mx/core/generated/NumberLevel.h"
#include "mx/core/generated/OverUnder.h"
#include "mx/core/generated/Slur.h"
#include "mx/core/generated/StartStopContinue.h"
#include "mx/core/generated/Tenths.h"
#include "mx/core/generated/Tied.h"
#include "mx/core/generated/TiedType.h"
#include "mx/impl/DiagnosticsContext.h"
#include "mx/impl/IdFunctions.h"
#include "mx/impl/LineFunctions.h"
#include "mx/impl/MeasureCursor.h"
#include "mx/impl/PositionFunctions.h"
#include "mx/impl/PrintFunctions.h"
#include "mx/impl/SpannerFunctions.h"

#include <cmath>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>

namespace mx
{
namespace impl
{

// In the new core the curve element's type attribute is element-specific
// (Slur: StartStopContinue, Tied: TiedType); deduce it from the element.
// The old code asked getElementName() == "slur"; the element's static type
// answers the same question.
template <typename SLUR_OR_TIE_ELEMENT_TYPE> constexpr api::CurveType curveTypeOf()
{
    return std::is_same_v<std::decay_t<SLUR_OR_TIE_ELEMENT_TYPE>, core::Slur> ? api::CurveType::slur
                                                                              : api::CurveType::tie;
}

// Converts a bezier-offset from the part's divisions to the score's ticks, reporting any rounding.
inline int convertBezierOffset(double divisions, const MeasureCursor &cursor, const DiagnosticsContext &diagnostics)
{
    const double exactTicks = cursor.convertDurationToExactGlobalTicks(divisions);
    const int ticks = cursor.convertDurationToGlobalTickScale(divisions);
    if (std::abs(exactTicks - static_cast<double>(ticks)) > 1e-6)
    {
        auto location = measureLocation(cursor);
        location.staffIndex = cursor.staffIndex;
        diagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted, std::move(location),
                           "bezier-offset " + core::formatDouble(divisions) + " is " + core::formatDouble(exactTicks) +
                               " ticks; using " + std::to_string(ticks));
    }
    return ticks;
}

template <typename ATTRIBUTES_TYPE>
api::CurvePoints parseCurvePoints(const ATTRIBUTES_TYPE &inAttributes, const MeasureCursor &cursor,
                                  const DiagnosticsContext &diagnostics = {})
{
    api::CurvePoints p;
    p.positionData = impl::getPositionData(inAttributes);

    if (inAttributes.bezierX().has_value())
    {
        p.isBezierXSpecified = true;
        p.bezierX = inAttributes.bezierX()->value().value();
    }

    if (inAttributes.bezierY().has_value())
    {
        p.isBezierYSpecified = true;
        p.bezierY = inAttributes.bezierY()->value().value();
    }

    if (inAttributes.bezierOffset().has_value())
    {
        p.isBezierOffsetSpecified = true;
        p.bezierOffset = convertBezierOffset(inAttributes.bezierOffset()->value().value(), cursor, diagnostics);
    }

    return p;
}

template <typename ATTRIBUTES_TYPE>
void writeAttributesFromCurvePoints(const api::CurvePoints &curvePoints, ATTRIBUTES_TYPE &outAttributes)
{
    impl::setAttributesFromPositionData(curvePoints.positionData, outAttributes);

    if (curvePoints.isBezierXSpecified)
    {
        outAttributes.setBezierX(core::Tenths{core::Decimal{static_cast<double>(curvePoints.bezierX)}});
    }

    if (curvePoints.isBezierYSpecified)
    {
        outAttributes.setBezierY(core::Tenths{core::Decimal{static_cast<double>(curvePoints.bezierY)}});
    }

    if (curvePoints.isBezierOffsetSpecified)
    {
        outAttributes.setBezierOffset(core::Divisions{core::Decimal{static_cast<double>(curvePoints.bezierOffset)}});
    }
}

template <typename SLUR_OR_TIE_ELEMENT_TYPE>
api::CurveStart parseCurveStart(const SLUR_OR_TIE_ELEMENT_TYPE &inSlurOrTie, const MeasureCursor &cursor,
                                const DiagnosticsContext &diagnostics = {})
{
    const auto &inAttributes = inSlurOrTie;
    const auto curveType = curveTypeOf<SLUR_OR_TIE_ELEMENT_TYPE>();
    api::CurveStart c{curveType};

    if (inAttributes.number().has_value())
    {
        c.number = api::SpannerNumber(impl::checkNumber(&inAttributes));
    }

    c.curvePoints = parseCurvePoints(inAttributes, cursor, diagnostics);
    c.lineData = impl::getLineData(inAttributes);
    c.isColorSpecified = checkHasColor(&inAttributes);

    if (c.isColorSpecified)
    {
        c.colorData = impl::getColor(inAttributes);
    }

    if (inAttributes.orientation().has_value())
    {
        c.curveOrientation = *inAttributes.orientation() == core::OverUnder::over() ? api::CurveOrientation::overhand
                                                                                    : api::CurveOrientation::underhand;
    }

    c.id = getId(inAttributes);
    return c;
}

template <typename SLUR_OR_TIE_ELEMENT_TYPE>
api::CurveContinue parseCurveContinue(const SLUR_OR_TIE_ELEMENT_TYPE &inSlurOrTie, const MeasureCursor &cursor,
                                      const DiagnosticsContext &diagnostics = {})
{
    const auto &inAttributes = inSlurOrTie;
    const auto curveType = curveTypeOf<SLUR_OR_TIE_ELEMENT_TYPE>();
    api::CurveContinue c{curveType};

    if (inAttributes.number().has_value())
    {
        c.number = api::SpannerNumber(impl::checkNumber(&inAttributes));
    }

    if (inAttributes.bezierX2().has_value())
    {
        c.isBezierX2Specified = true;
        c.bezierX2 = inAttributes.bezierX2()->value().value();
    }

    if (inAttributes.bezierY2().has_value())
    {
        c.isBezierY2Specified = true;
        c.bezierY2 = inAttributes.bezierY2()->value().value();
    }

    if (inAttributes.bezierOffset2().has_value())
    {
        c.isBezierOffset2Specified = true;
        // This field is a double, so unlike bezierOffset it keeps a fraction of a tick.
        c.bezierOffset2 = cursor.convertDurationToExactGlobalTicks(inAttributes.bezierOffset2()->value().value());
    }

    c.curvePoints = parseCurvePoints(inAttributes, cursor, diagnostics);
    c.id = getId(inAttributes);
    return c;
}

template <typename SLUR_OR_TIE_ELEMENT_TYPE>
api::CurveStop parseCurveStop(const SLUR_OR_TIE_ELEMENT_TYPE &inSlurOrTie, const MeasureCursor &cursor,
                              const DiagnosticsContext &diagnostics = {})
{
    const auto &inAttributes = inSlurOrTie;
    const auto curveType = curveTypeOf<SLUR_OR_TIE_ELEMENT_TYPE>();
    api::CurveStop c{curveType};

    if (inAttributes.number().has_value())
    {
        c.number = api::SpannerNumber(impl::checkNumber(&inAttributes));
    }

    c.curvePoints = parseCurvePoints(inAttributes, cursor, diagnostics);
    c.id = getId(inAttributes);
    return c;
}

// The number each writer helper emits is the one the SpannerResolver pass
// resolved for the object (verbatim for an explicit level, assigned from
// serialization order for an identity, absent for unspecified) -- the helpers
// never look at the SpannerNumber directly.
template <typename ATTRIBUTES_TYPE>
void writeAttributesFromCurveStart(const api::CurveStart inCurve, ATTRIBUTES_TYPE &outAttributes,
                                   const std::optional<int> &inResolvedNumber,
                                   const DiagnosticsContext &diagnostics = {}, const api::Location &location = {})
{
    using CurveTypeAttribute = std::decay_t<decltype(outAttributes.type())>;
    outAttributes.setType(CurveTypeAttribute::start());
    impl::setId(inCurve.id, outAttributes, diagnostics, location);
    impl::setAttributesFromPositionData(inCurve.curvePoints.positionData, outAttributes);
    impl::setAttributesFromLineData(inCurve.lineData, outAttributes);

    if (inCurve.isColorSpecified)
    {
        setAttributesFromColorData(inCurve.colorData, outAttributes);
    }

    if (inResolvedNumber.has_value())
    {
        outAttributes.setNumber(core::NumberLevel{*inResolvedNumber});
    }

    if (inCurve.curvePoints.isBezierOffsetSpecified)
    {
        outAttributes.setBezierOffset(
            core::Divisions{core::Decimal{static_cast<double>(inCurve.curvePoints.bezierOffset)}});
    }

    if (inCurve.curvePoints.isBezierXSpecified)
    {
        outAttributes.setBezierX(core::Tenths{core::Decimal{static_cast<double>(inCurve.curvePoints.bezierX)}});
    }

    if (inCurve.curvePoints.isBezierYSpecified)
    {
        outAttributes.setBezierY(core::Tenths{core::Decimal{static_cast<double>(inCurve.curvePoints.bezierY)}});
    }

    if (inCurve.curveOrientation != api::CurveOrientation::unspecified)
    {
        outAttributes.setOrientation(inCurve.curveOrientation == api::CurveOrientation::overhand
                                         ? core::OverUnder::over()
                                         : core::OverUnder::under());
    }
}

template <typename ATTRIBUTES_TYPE>
void writeAttributesFromCurveContinue(const api::CurveContinue inCurve, ATTRIBUTES_TYPE &outAttributes,
                                      const std::optional<int> &inResolvedNumber,
                                      const DiagnosticsContext &diagnostics = {}, const api::Location &location = {})
{
    using CurveTypeAttribute = std::decay_t<decltype(outAttributes.type())>;
    outAttributes.setType(CurveTypeAttribute::continue_());
    impl::setId(inCurve.id, outAttributes, diagnostics, location);
    impl::setAttributesFromPositionData(inCurve.curvePoints.positionData, outAttributes);

    if (inResolvedNumber.has_value())
    {
        outAttributes.setNumber(core::NumberLevel{*inResolvedNumber});
    }

    if (inCurve.curvePoints.isBezierOffsetSpecified)
    {
        outAttributes.setBezierOffset(
            core::Divisions{core::Decimal{static_cast<double>(inCurve.curvePoints.bezierOffset)}});
    }

    if (inCurve.curvePoints.isBezierXSpecified)
    {
        outAttributes.setBezierX(core::Tenths{core::Decimal{static_cast<double>(inCurve.curvePoints.bezierX)}});
    }

    if (inCurve.curvePoints.isBezierYSpecified)
    {
        outAttributes.setBezierY(core::Tenths{core::Decimal{static_cast<double>(inCurve.curvePoints.bezierY)}});
    }

    if (inCurve.isBezierX2Specified)
    {
        outAttributes.setBezierX2(core::Tenths{core::Decimal{static_cast<double>(inCurve.bezierX2)}});
    }

    if (inCurve.isBezierY2Specified)
    {
        outAttributes.setBezierY2(core::Tenths{core::Decimal{static_cast<double>(inCurve.bezierY2)}});
    }

    if (inCurve.isBezierOffset2Specified)
    {
        outAttributes.setBezierOffset2(core::Divisions{core::Decimal{static_cast<double>(inCurve.bezierOffset2)}});
    }
}

template <typename ATTRIBUTES_TYPE>
void writeAttributesFromCurveStop(const api::CurveStop inCurve, ATTRIBUTES_TYPE &outAttributes,
                                  const std::optional<int> &inResolvedNumber,
                                  const DiagnosticsContext &diagnostics = {}, const api::Location &location = {})
{
    using CurveTypeAttribute = std::decay_t<decltype(outAttributes.type())>;
    outAttributes.setType(CurveTypeAttribute::stop());
    impl::setId(inCurve.id, outAttributes, diagnostics, location);
    impl::setAttributesFromPositionData(inCurve.curvePoints.positionData, outAttributes);

    if (inResolvedNumber.has_value())
    {
        outAttributes.setNumber(core::NumberLevel{*inResolvedNumber});
    }

    if (inCurve.curvePoints.isBezierOffsetSpecified)
    {
        outAttributes.setBezierOffset(
            core::Divisions{core::Decimal{static_cast<double>(inCurve.curvePoints.bezierOffset)}});
    }

    if (inCurve.curvePoints.isBezierXSpecified)
    {
        outAttributes.setBezierX(core::Tenths{core::Decimal{static_cast<double>(inCurve.curvePoints.bezierX)}});
    }

    if (inCurve.curvePoints.isBezierYSpecified)
    {
        outAttributes.setBezierY(core::Tenths{core::Decimal{static_cast<double>(inCurve.curvePoints.bezierY)}});
    }
}

// Emits a lone <tied type="let-ring"> from an api::TieLetRing, carrying its
// shared visual attributes (position, orientation, color).
inline void writeAttributesFromTieLetRing(const api::TieLetRing &inTie, core::Tied &outTied,
                                          const DiagnosticsContext &diagnostics = {},
                                          const api::Location &location = {})
{
    outTied.setType(core::TiedType::letRing());
    impl::setAttributesFromPositionData(inTie.positionData, outTied);
    impl::setId(inTie.id, outTied, diagnostics, location);

    if (inTie.isColorSpecified)
    {
        setAttributesFromColorData(inTie.colorData, outTied);
    }

    if (inTie.curveOrientation != api::CurveOrientation::unspecified)
    {
        outTied.setOrientation(inTie.curveOrientation == api::CurveOrientation::overhand ? core::OverUnder::over()
                                                                                         : core::OverUnder::under());
    }
}

// Parses a lone <tied type="let-ring"> into an api::TieLetRing. A let-ring
// tie has no start/stop pairing, so it is captured on its own rather than in
// the curve vectors. The visual attributes it shares with any tied element
// (position, orientation, color) are carried across.
inline api::TieLetRing parseTieLetRing(const core::Tied &inTied)
{
    api::TieLetRing c;
    c.positionData = impl::getPositionData(inTied);
    c.isColorSpecified = checkHasColor(&inTied);

    if (c.isColorSpecified)
    {
        c.colorData = impl::getColor(inTied);
    }

    if (inTied.orientation().has_value())
    {
        c.curveOrientation = *inTied.orientation() == core::OverUnder::over() ? api::CurveOrientation::overhand
                                                                              : api::CurveOrientation::underhand;
    }

    c.id = getId(inTied);
    return c;
}

// Writes one of the two <tied> elements of a partial tie (see api::PartialTie). inType is start
// for the first element and stop for the second. Both carry the same orientation and color.
inline void writeAttributesFromPartialTie(const api::PartialTie &inTie, const core::TiedType &inType,
                                          core::Tied &outTied)
{
    outTied.setType(inType);

    if (inTie.color.has_value())
    {
        setAttributesFromColorData(*inTie.color, outTied);
    }

    if (inTie.curveOrientation != api::CurveOrientation::unspecified)
    {
        outTied.setOrientation(inTie.curveOrientation == api::CurveOrientation::overhand ? core::OverUnder::over()
                                                                                         : core::OverUnder::under());
    }
}

// True when a <tied> carries only what an api::PartialTie can hold: its type, orientation and
// color. A <tied> with a number, a position, a line style, a bezier point or an id is kept in the
// curve vectors so that none of it is lost. Even number="1" is kept there: a partial tie does not
// write a number, so reading one into a PartialTie would drop it on the next write.
inline bool isPartialTieShaped(const core::Tied &inTied)
{
    return !inTied.number().has_value() && !inTied.lineType().has_value() && !inTied.dashLength().has_value() &&
           !inTied.spaceLength().has_value() && !inTied.defaultX().has_value() && !inTied.defaultY().has_value() &&
           !inTied.relativeX().has_value() && !inTied.relativeY().has_value() && !inTied.placement().has_value() &&
           !inTied.bezierX().has_value() && !inTied.bezierY().has_value() && !inTied.bezierX2().has_value() &&
           !inTied.bezierY2().has_value() && !inTied.bezierOffset().has_value() &&
           !inTied.bezierOffset2().has_value() && !inTied.id().has_value();
}

// Reads the orientation and color of one <tied> element of a partial tie.
inline api::PartialTie parsePartialTie(const core::Tied &inTied)
{
    api::PartialTie tie;

    if (checkHasColor(&inTied))
    {
        tie.color = impl::getColor(inTied);
    }

    if (inTied.orientation().has_value())
    {
        tie.curveOrientation = *inTied.orientation() == core::OverUnder::over() ? api::CurveOrientation::overhand
                                                                                : api::CurveOrientation::underhand;
    }

    return tie;
}

// takes either an mx::core::Tied or an mx::core::Slur
// populates the outNoteData.curveStart, cureContinuations
// or curveStop vector with the result
template <typename SLUR_OR_TIE_ELEMENT_TYPE>
void parseCurve(const SLUR_OR_TIE_ELEMENT_TYPE &slurOrTie, api::NoteData &outNoteData, const MeasureCursor &cursor,
                const DiagnosticsContext &diagnostics = {})
{
    // Slur's type is StartStopContinue; Tied's is TiedType, which also has a
    // let-ring alternative. A let-ring value only occurs on <tied>, so the
    // if constexpr below keeps this branch out of the slur instantiation (whose
    // type has no letRing) and routes the lone <tied type="let-ring"> into
    // NoteData::tieLetRing instead of the start/continue/stop curve vectors.
    const auto outputType = slurOrTie.type();
    using CurveTypeAttribute = std::decay_t<decltype(outputType)>;

    if constexpr (std::is_same_v<std::decay_t<SLUR_OR_TIE_ELEMENT_TYPE>, core::Tied>)
    {
        if (core::TiedType::letRing() == outputType)
        {
            outNoteData.tieLetRing = parseTieLetRing(slurOrTie);
            return;
        }
    }

    if (CurveTypeAttribute::start() == outputType)
    {
        outNoteData.noteAttachmentData.curveStarts.emplace_back(parseCurveStart(slurOrTie, cursor, diagnostics));
    }
    else if (CurveTypeAttribute::continue_() == outputType)
    {
        outNoteData.noteAttachmentData.curveContinuations.emplace_back(
            parseCurveContinue(slurOrTie, cursor, diagnostics));
    }
    else if (CurveTypeAttribute::stop() == outputType)
    {
        outNoteData.noteAttachmentData.curveStops.emplace_back(parseCurveStop(slurOrTie, cursor, diagnostics));
    }
}
} // namespace impl
} // namespace mx
