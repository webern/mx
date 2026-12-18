// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/TechnicalFunctions.h"
#include "mx/core/generated/Arrow.h"
#include "mx/core/generated/ArrowChoice.h"
#include "mx/core/generated/ArrowChoiceGroup.h"
#include "mx/core/generated/ArrowDirection.h"
#include "mx/core/generated/ArrowStyle.h"
#include "mx/core/generated/Bend.h"
#include "mx/core/generated/BendChoice.h"
#include "mx/core/generated/BendShape.h"
#include "mx/core/generated/CircularArrow.h"
#include "mx/core/generated/Divisions.h"
#include "mx/core/generated/Fingering.h"
#include "mx/core/generated/Handbell.h"
#include "mx/core/generated/HandbellValue.h"
#include "mx/core/generated/Harmonic.h"
#include "mx/core/generated/HarmonicChoice.h"
#include "mx/core/generated/HarmonicChoice2.h"
#include "mx/core/generated/Hole.h"
#include "mx/core/generated/HoleClosed.h"
#include "mx/core/generated/HoleClosedValue.h"
#include "mx/core/generated/NonNegativeInteger.h"
#include "mx/core/generated/PlacementText.h"
#include "mx/core/generated/Semitones.h"
#include "mx/core/generated/SmuflGlyphName.h"
#include "mx/core/generated/StringNumber.h"
#include "mx/core/generated/Technical.h"
#include "mx/core/generated/TechnicalChoice.h"
#include "mx/impl/Converter.h"
#include "mx/impl/HammerOnPullOffFunctions.h"
#include "mx/impl/MarkDataFunctions.h"

namespace mx
{
namespace impl
{

std::string technicalFunctionsHoleToSmuflName(const mx::core::Hole &hole)
{
    const auto closedValue = hole.holeClosed().value();
    switch (closedValue.tag())
    {
    case mx::core::HoleClosedValue::Tag::yes:
        return "windClosedHole";
    case mx::core::HoleClosedValue::Tag::half:
        return "windHalfClosedHole3";
    case mx::core::HoleClosedValue::Tag::no:
    default:
        return "windOpenHole";
    }
}

std::string technicalFunctionsArrowToSmuflName(const mx::core::Arrow &arrow)
{
    using Tag = mx::core::ArrowDirection::Tag;
    if (arrow.choice().kind() != mx::core::ArrowChoice::Kind::group)
    {
        return "arrowOpenUp";
    }

    const auto direction = arrow.choice().asGroup().arrowDirection().tag();
    switch (direction)
    {
    case Tag::left:
        return "arrowOpenLeft";
    case Tag::up:
        return "arrowOpenUp";
    case Tag::right:
        return "arrowOpenRight";
    case Tag::down:
        return "arrowOpenDown";
    case Tag::northwest:
        return "arrowOpenUpLeft";
    case Tag::northeast:
        return "arrowOpenUpRight";
    case Tag::southeast:
        return "arrowOpenDownRight";
    case Tag::southwest:
        return "arrowOpenDownLeft";
    default:
        return "arrowOpenUp";
    }
}

std::string technicalFunctionsHandbellToSmuflName(const mx::core::HandbellValue &value)
{
    using Tag = mx::core::HandbellValue::Tag;
    switch (value.tag())
    {
    case Tag::damp:
        return "handbellsDamp3";
    case Tag::echo:
        return "handbellsEcho1";
    case Tag::gyro:
        return "handbellsGyro";
    case Tag::handMartellato:
        return "handbellsHandMartellato";
    case Tag::malletLift:
        return "handbellsMalletLft";
    case Tag::malletTable:
        return "handbellsMalletBellOnTable";
    case Tag::martellato:
        return "handbellsMartellato";
    case Tag::martellatoLift:
        return "handbellsMartellatoLift";
    case Tag::mutedMartellato:
        return "handbellsMutedMartellato";
    case Tag::pluckLift:
        return "handbellsPluckLift";
    case Tag::swing:
        return "handbellsSwing";
    default:
        return "handbellsGyro";
    }
}

api::ArrowStyle technicalFunctionsArrowStyle(const core::ArrowStyle &inStyle)
{
    switch (inStyle.tag())
    {
    case core::ArrowStyle::Tag::single:
        return api::ArrowStyle::single;
    case core::ArrowStyle::Tag::double_:
        return api::ArrowStyle::double_;
    case core::ArrowStyle::Tag::filled:
        return api::ArrowStyle::filled;
    case core::ArrowStyle::Tag::hollow:
        return api::ArrowStyle::hollow;
    case core::ArrowStyle::Tag::paired:
        return api::ArrowStyle::paired;
    case core::ArrowStyle::Tag::combined:
        return api::ArrowStyle::combined;
    case core::ArrowStyle::Tag::other:
        return api::ArrowStyle::other;
    }
    return api::ArrowStyle::unspecified;
}

api::ArrowMarkData technicalFunctionsArrowMarkData(const core::Arrow &inArrow)
{
    api::ArrowMarkData outData{};
    if (inArrow.choice().kind() == core::ArrowChoice::Kind::group)
    {
        const auto &group = inArrow.choice().asGroup();
        if (group.arrowStyle().has_value())
        {
            outData.style = technicalFunctionsArrowStyle(*group.arrowStyle());
        }
        outData.arrowhead = group.arrowhead();
    }
    else
    {
        outData.circular = inArrow.choice().asCircularArrow().tag() == core::CircularArrow::Tag::anticlockwise
                               ? api::CircularArrowDirection::anticlockwise
                               : api::CircularArrowDirection::clockwise;
    }
    if (inArrow.smufl().has_value())
    {
        outData.smufl = inArrow.smufl()->toString();
    }
    return outData;
}

api::HarmonicMarkData harmonicMarkDataFromCore(const core::Harmonic &inHarmonic)
{
    api::HarmonicMarkData outData{};

    if (inHarmonic.choice().has_value())
    {
        switch (inHarmonic.choice()->kind())
        {
        case core::HarmonicChoice::Kind::natural:
            outData.kind = api::HarmonicKind::natural;
            break;
        case core::HarmonicChoice::Kind::artificial:
            outData.kind = api::HarmonicKind::artificial;
            break;
        }
    }

    if (inHarmonic.choice2().has_value())
    {
        switch (inHarmonic.choice2()->kind())
        {
        case core::HarmonicChoice2::Kind::basePitch:
            outData.pitch = api::HarmonicPitch::basePitch;
            break;
        case core::HarmonicChoice2::Kind::touchingPitch:
            outData.pitch = api::HarmonicPitch::touchingPitch;
            break;
        case core::HarmonicChoice2::Kind::soundingPitch:
            outData.pitch = api::HarmonicPitch::soundingPitch;
            break;
        }
    }

    return outData;
}

// A release offset is in the measure's divisions; the cursor scales it to the score's ticks.
api::BendMarkData technicalFunctionsBendMarkData(const core::Bend &inBend, const Cursor &inCursor)
{
    api::BendMarkData outData{};
    outData.alter = inBend.bendAlter().value().value();
    if (inBend.choice().has_value())
    {
        if (inBend.choice()->kind() == core::BendChoice::Kind::preBend)
        {
            outData.kind = api::BendKind::preBend;
        }
        else
        {
            outData.kind = api::BendKind::release;
            const auto &offset = inBend.choice()->asRelease().offset();
            if (offset.has_value())
            {
                outData.releaseOffset = inCursor.convertDurationToGlobalTickScale(offset->value().value());
            }
        }
    }
    if (inBend.withBar().has_value())
    {
        outData.withBar = inBend.withBar()->value();
    }
    if (inBend.shape().has_value())
    {
        outData.shape =
            inBend.shape()->tag() == core::BendShape::Tag::curved ? api::BendShape::curved : api::BendShape::angled;
    }
    return outData;
}

TechnicalFunctions::TechnicalFunctions(std::span<const core::TechnicalChoice> inTechnicalChoiceSet, Cursor inCursor)
    : myTechnicalChoiceSet{inTechnicalChoiceSet}, myCursor{inCursor}
{
}

void TechnicalFunctions::parseTechnical(api::NoteAttachmentData &outAttachments) const
{
    for (const auto &techChoice : myTechnicalChoiceSet)
    {
        if (techChoice.kind() == core::TechnicalChoice::Kind::hammerOn)
        {
            parseHammerOnPullOff(techChoice.asHammerOn(), api::HammerOnPullOffType::hammerOn, outAttachments);
        }
        else if (techChoice.kind() == core::TechnicalChoice::Kind::pullOff)
        {
            parseHammerOnPullOff(techChoice.asPullOff(), api::HammerOnPullOffType::pullOff, outAttachments);
        }
    }
    parseTechnicalMarks(outAttachments.marks);
}

void TechnicalFunctions::parseTechnicalMarks(std::vector<api::MarkData> &outMarks) const
{
    for (const auto &techChoice : myTechnicalChoiceSet)
    {
        const auto choiceKind = techChoice.kind();
        Converter converter;
        const auto markType = converter.convertTechnicalMark(choiceKind);

        if (markType == api::MarkType::unspecified && choiceKind != core::TechnicalChoice::Kind::otherTechnical)
        {
            continue;
        }
        api::MarkData markData;
        markData.markType = markType;
        markData.tickTimePosition = myCursor.tickTimePosition;
        bool isSuccess = parseTechnicalMark(techChoice, markData);

        if (isSuccess)
        {
            outMarks.emplace_back(std::move(markData));
        }
    }
}

bool TechnicalFunctions::parseTechnicalMark(const core::TechnicalChoice &technicalChoice,
                                            api::MarkData &outMarkData) const
{
    switch (technicalChoice.kind())
    {
    case core::TechnicalChoice::Kind::upBow: {
        parseMarkDataAttributes(technicalChoice.asUpBow(), outMarkData);
        outMarkData.name = "up-bow";
        return true;
    }
    case core::TechnicalChoice::Kind::downBow: {
        parseMarkDataAttributes(technicalChoice.asDownBow(), outMarkData);
        outMarkData.name = "down-bow";
        return true;
    }
    case core::TechnicalChoice::Kind::harmonic: {
        const auto &harmonic = technicalChoice.asHarmonic();
        parseMarkDataAttributes(harmonic, outMarkData);
        outMarkData.name = "harmonic";
        const auto harmonicData = harmonicMarkDataFromCore(harmonic);
        if (harmonicData.kind != api::HarmonicKind::unspecified ||
            harmonicData.pitch != api::HarmonicPitch::unspecified)
        {
            outMarkData.choice = api::MarkDataChoice{harmonicData};
        }
        return true;
    }
    case core::TechnicalChoice::Kind::openString: {
        parseMarkDataAttributes(technicalChoice.asOpenString(), outMarkData);
        outMarkData.name = "open-string";
        return true;
    }
    case core::TechnicalChoice::Kind::thumbPosition: {
        parseMarkDataAttributes(technicalChoice.asThumbPosition(), outMarkData);
        outMarkData.name = "thumb-position";
        return true;
    }
    case core::TechnicalChoice::Kind::fingering: {
        const auto &fingering = technicalChoice.asFingering();
        parseMarkDataAttributes(fingering, outMarkData);
        outMarkData.name = fingering.value();
        Converter converter;
        if (fingering.substitution().has_value())
        {
            outMarkData.fingeringSubstitution = converter.convert(fingering.substitution().value());
        }
        if (fingering.alternate().has_value())
        {
            outMarkData.fingeringAlternate = converter.convert(fingering.alternate().value());
        }
        return true;
    }
    case core::TechnicalChoice::Kind::pluck: {
        const auto &pluck = technicalChoice.asPluck();
        parseMarkDataAttributes(pluck, outMarkData);
        outMarkData.name = pluck.value();
        return true;
    }
    case core::TechnicalChoice::Kind::doubleTongue: {
        parseMarkDataAttributes(technicalChoice.asDoubleTongue(), outMarkData);
        outMarkData.name = "double-tongue";
        return true;
    }
    case core::TechnicalChoice::Kind::tripleTongue: {
        parseMarkDataAttributes(technicalChoice.asTripleTongue(), outMarkData);
        outMarkData.name = "triple-tongue";
        return true;
    }
    case core::TechnicalChoice::Kind::stopped: {
        parseMarkDataAttributes(technicalChoice.asStopped(), outMarkData);
        outMarkData.name = "stopped";
        return true;
    }
    case core::TechnicalChoice::Kind::snapPizzicato: {
        parseMarkDataAttributes(technicalChoice.asSnapPizzicato(), outMarkData);
        outMarkData.name = "snap-pizzicato";
        return true;
    }
    case core::TechnicalChoice::Kind::fret: {
        const auto &fret = technicalChoice.asFret();
        parseMarkDataAttributes(fret, outMarkData);
        outMarkData.name = fret.value().toString();
        return true;
    }
    case core::TechnicalChoice::Kind::string: {
        const auto &s = technicalChoice.asString();
        parseMarkDataAttributes(s, outMarkData);
        outMarkData.name = std::to_string(s.value().value());
        return true;
    }
    case core::TechnicalChoice::Kind::hammerOn:
        return false;
    case core::TechnicalChoice::Kind::pullOff:
        return false;
    case core::TechnicalChoice::Kind::bend: {
        const auto &bend = technicalChoice.asBend();
        parseMarkDataAttributes(bend, outMarkData);
        outMarkData.name = "bend";
        outMarkData.choice = api::MarkDataChoice{technicalFunctionsBendMarkData(bend, myCursor)};
        return true;
    }
    case core::TechnicalChoice::Kind::tap:
        return false;
    case core::TechnicalChoice::Kind::heel: {
        parseMarkDataAttributes(technicalChoice.asHeel(), outMarkData);
        outMarkData.name = "heel";
        return true;
    }
    case core::TechnicalChoice::Kind::toe: {
        parseMarkDataAttributes(technicalChoice.asToe(), outMarkData);
        outMarkData.name = "toe";
        return true;
    }
    case core::TechnicalChoice::Kind::fingernails: {
        parseMarkDataAttributes(technicalChoice.asFingernails(), outMarkData);
        outMarkData.name = "fingernails";
        return true;
    }
    case core::TechnicalChoice::Kind::hole: {
        const auto &hole = technicalChoice.asHole();
        parseMarkDataAttributes(hole, outMarkData);
        outMarkData.name = technicalFunctionsHoleToSmuflName(hole);
        return true;
    }
    case core::TechnicalChoice::Kind::arrow: {
        const auto &arrow = technicalChoice.asArrow();
        parseMarkDataAttributes(arrow, outMarkData);
        outMarkData.name = technicalFunctionsArrowToSmuflName(arrow);
        outMarkData.choice = api::MarkDataChoice{technicalFunctionsArrowMarkData(arrow)};
        return true;
    }
    case core::TechnicalChoice::Kind::handbell: {
        const auto &handbell = technicalChoice.asHandbell();
        parseMarkDataAttributes(handbell, outMarkData);
        outMarkData.name = technicalFunctionsHandbellToSmuflName(handbell.value());
        return true;
    }
    case core::TechnicalChoice::Kind::brassBend: {
        parseMarkDataAttributes(technicalChoice.asBrassBend(), outMarkData);
        outMarkData.name = "brass-bend";
        return true;
    }
    case core::TechnicalChoice::Kind::flip: {
        parseMarkDataAttributes(technicalChoice.asFlip(), outMarkData);
        outMarkData.name = "flip";
        return true;
    }
    case core::TechnicalChoice::Kind::smear: {
        parseMarkDataAttributes(technicalChoice.asSmear(), outMarkData);
        outMarkData.name = "smear";
        return true;
    }
    case core::TechnicalChoice::Kind::open: {
        parseMarkDataAttributes(technicalChoice.asOpen(), outMarkData);
        outMarkData.name = "open";
        return true;
    }
    case core::TechnicalChoice::Kind::halfMuted: {
        parseMarkDataAttributes(technicalChoice.asHalfMuted(), outMarkData);
        outMarkData.name = "half-muted";
        return true;
    }
    case core::TechnicalChoice::Kind::harmonMute: {
        parseMarkDataAttributes(technicalChoice.asHarmonMute(), outMarkData);
        outMarkData.name = "harmon-mute";
        return true;
    }
    case core::TechnicalChoice::Kind::golpe: {
        parseMarkDataAttributes(technicalChoice.asGolpe(), outMarkData);
        outMarkData.name = "golpe";
        return true;
    }
    case core::TechnicalChoice::Kind::otherTechnical: {
        const auto &oa = technicalChoice.asOtherTechnical();
        parseMarkDataAttributes(oa, outMarkData);
        outMarkData.name = oa.value();
        api::OtherMarkData payload;
        if (oa.smufl().has_value())
        {
            payload.smufl = oa.smufl()->toString();
        }
        outMarkData.choice = std::move(payload);
        return true;
    }
    default:
        return false;
    }
}
} // namespace impl
} // namespace mx
