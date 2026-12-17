// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/Converter.h"
#include "mx/core/Decimal.h"
#include "mx/core/generated/AboveBelow.h"
#include "mx/core/generated/AccidentalValue.h"
#include "mx/core/generated/ArticulationsChoice.h"
#include "mx/core/generated/BackwardForward.h"
#include "mx/core/generated/BarStyle.h"
#include "mx/core/generated/BeamValue.h"
#include "mx/core/generated/BeaterValue.h"
#include "mx/core/generated/CSSFontSize.h"
#include "mx/core/generated/CancelLocation.h"
#include "mx/core/generated/ClefSign.h"
#include "mx/core/generated/DynamicsChoice.h"
#include "mx/core/generated/EffectValue.h"
#include "mx/core/generated/EnclosureShape.h"
#include "mx/core/generated/FermataShape.h"
#include "mx/core/generated/FontStyle.h"
#include "mx/core/generated/FontWeight.h"
#include "mx/core/generated/GlassValue.h"
#include "mx/core/generated/GroupBarlineValue.h"
#include "mx/core/generated/GroupSymbolValue.h"
#include "mx/core/generated/HarmonyArrangement.h"
#include "mx/core/generated/KindValue.h"
#include "mx/core/generated/LeftCenterRight.h"
#include "mx/core/generated/LeftRight.h"
#include "mx/core/generated/LineEnd.h"
#include "mx/core/generated/LineShape.h"
#include "mx/core/generated/LineType.h"
#include "mx/core/generated/MeasureNumberingValue.h"
#include "mx/core/generated/MembraneValue.h"
#include "mx/core/generated/MetalValue.h"
#include "mx/core/generated/Mode.h"
#include "mx/core/generated/NoteTypeValue.h"
#include "mx/core/generated/NoteheadValue.h"
#include "mx/core/generated/OrnamentsGroupChoice.h"
#include "mx/core/generated/PitchedValue.h"
#include "mx/core/generated/RightLeftMiddle.h"
#include "mx/core/generated/Semitones.h"
#include "mx/core/generated/ShowFrets.h"
#include "mx/core/generated/SoundID.h"
#include "mx/core/generated/StaffType.h"
#include "mx/core/generated/StartStopDiscontinue.h"
#include "mx/core/generated/StartStopSingle.h"
#include "mx/core/generated/StemValue.h"
#include "mx/core/generated/Step.h"
#include "mx/core/generated/StickLocation.h"
#include "mx/core/generated/StickMaterial.h"
#include "mx/core/generated/StickType.h"
#include "mx/core/generated/SymbolSize.h"
#include "mx/core/generated/SystemRelation.h"
#include "mx/core/generated/SystemRelationNumber.h"
#include "mx/core/generated/TechnicalChoice.h"
#include "mx/core/generated/TimeRelation.h"
#include "mx/core/generated/TimeSeparator.h"
#include "mx/core/generated/TimeSymbol.h"
#include "mx/core/generated/TipDirection.h"
#include "mx/core/generated/Transpose.h"
#include "mx/core/generated/TransposeGroup.h"
#include "mx/core/generated/Valign.h"
#include "mx/core/generated/WedgeType.h"
#include "mx/core/generated/Winged.h"
#include "mx/core/generated/WoodValue.h"
#include "mx/core/generated/XMLSpace.h"
#include "mx/core/generated/YesNo.h"
#include "mx/impl/IdFunctions.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <optional>

namespace mx
{
namespace impl
{
const Converter::EnumMap<core::Step, api::Step> Converter::stepMap = {
    {core::Step::c(), api::Step::c}, {core::Step::d(), api::Step::d}, {core::Step::e(), api::Step::e},
    {core::Step::f(), api::Step::f}, {core::Step::g(), api::Step::g}, {core::Step::a(), api::Step::a},
    {core::Step::b(), api::Step::b},
};

const Converter::EnumMap<core::NoteTypeValue, api::DurationName> Converter::durationMap = {
    {core::NoteTypeValue::maxima(), api::DurationName::maxima},
    {core::NoteTypeValue::long_(), api::DurationName::longa},
    {core::NoteTypeValue::breve(), api::DurationName::breve},
    {core::NoteTypeValue::whole(), api::DurationName::whole},
    {core::NoteTypeValue::half(), api::DurationName::half},
    {core::NoteTypeValue::quarter(), api::DurationName::quarter},
    {core::NoteTypeValue::eighth(), api::DurationName::eighth},
    {core::NoteTypeValue::_16th(), api::DurationName::dur16th},
    {core::NoteTypeValue::_32nd(), api::DurationName::dur32nd},
    {core::NoteTypeValue::_64th(), api::DurationName::dur64th},
    {core::NoteTypeValue::_128th(), api::DurationName::dur128th},
    {core::NoteTypeValue::_256th(), api::DurationName::dur256th},
    {core::NoteTypeValue::_512th(), api::DurationName::dur512th},
    {core::NoteTypeValue::_1024th(), api::DurationName::dur1024th},
};

const Converter::EnumMap<core::NoteheadValue, api::Notehead> Converter::noteheadMap = {
    {core::NoteheadValue::slash(), api::Notehead::slash},
    {core::NoteheadValue::triangle(), api::Notehead::triangle},
    {core::NoteheadValue::diamond(), api::Notehead::diamond},
    {core::NoteheadValue::square(), api::Notehead::square},
    {core::NoteheadValue::cross(), api::Notehead::cross},
    {core::NoteheadValue::x(), api::Notehead::x},
    {core::NoteheadValue::circleX(), api::Notehead::circleX},
    {core::NoteheadValue::invertedTriangle(), api::Notehead::invertedTriangle},
    {core::NoteheadValue::arrowDown(), api::Notehead::arrowDown},
    {core::NoteheadValue::arrowUp(), api::Notehead::arrowUp},
    {core::NoteheadValue::slashed(), api::Notehead::slashed},
    {core::NoteheadValue::backSlashed(), api::Notehead::backSlashed},
    {core::NoteheadValue::normal(), api::Notehead::normal},
    {core::NoteheadValue::cluster(), api::Notehead::cluster},
    {core::NoteheadValue::circleDot(), api::Notehead::circleDot},
    {core::NoteheadValue::leftTriangle(), api::Notehead::leftTriangle},
    {core::NoteheadValue::rectangle(), api::Notehead::rectangle},
    {core::NoteheadValue::none(), api::Notehead::none},
    {core::NoteheadValue::do_(), api::Notehead::do_},
    {core::NoteheadValue::re(), api::Notehead::re},
    {core::NoteheadValue::mi(), api::Notehead::mi},
    {core::NoteheadValue::fa(), api::Notehead::fa},
    {core::NoteheadValue::faUp(), api::Notehead::faUp},
    {core::NoteheadValue::la(), api::Notehead::la},
    {core::NoteheadValue::so(), api::Notehead::so},
    {core::NoteheadValue::ti(), api::Notehead::ti},
    {core::NoteheadValue::circled(), api::Notehead::circled},
    {core::NoteheadValue::other(), api::Notehead::other},
};

const Converter::EnumMap<core::BeamValue, api::Beam> Converter::beamMap = {
    {core::BeamValue::begin(), api::Beam::begin},
    {core::BeamValue::end(), api::Beam::end},
    {core::BeamValue::continue_(), api::Beam::extend},
    {core::BeamValue::forwardHook(), api::Beam::forwardBroken},
    {core::BeamValue::backwardHook(), api::Beam::backwardBroken},
};

const Converter::EnumMap<core::AccidentalValue, api::Accidental> Converter::accidentalMap = {
    {core::AccidentalValue::sharp(), api::Accidental::sharp},
    {core::AccidentalValue::natural(), api::Accidental::natural},
    {core::AccidentalValue::flat(), api::Accidental::flat},
    {core::AccidentalValue::doubleSharp(), api::Accidental::doubleSharp},
    {core::AccidentalValue::sharpSharp(), api::Accidental::sharpSharp},
    {core::AccidentalValue::flatFlat(), api::Accidental::flatFlat},
    {core::AccidentalValue::naturalSharp(), api::Accidental::naturalSharp},
    {core::AccidentalValue::naturalFlat(), api::Accidental::naturalFlat},
    {core::AccidentalValue::quarterFlat(), api::Accidental::quarterFlat},
    {core::AccidentalValue::quarterSharp(), api::Accidental::quarterSharp},
    {core::AccidentalValue::threeQuartersFlat(), api::Accidental::threeQuartersFlat},
    {core::AccidentalValue::threeQuartersSharp(), api::Accidental::threeQuartersSharp},
    {core::AccidentalValue::sharpDown(), api::Accidental::sharpDown},
    {core::AccidentalValue::sharpUp(), api::Accidental::sharpUp},
    {core::AccidentalValue::naturalDown(), api::Accidental::naturalDown},
    {core::AccidentalValue::naturalUp(), api::Accidental::naturalUp},
    {core::AccidentalValue::flatDown(), api::Accidental::flatDown},
    {core::AccidentalValue::flatUp(), api::Accidental::flatUp},
    {core::AccidentalValue::doubleSharpDown(), api::Accidental::doubleSharpDown},
    {core::AccidentalValue::doubleSharpUp(), api::Accidental::doubleSharpUp},
    {core::AccidentalValue::flatFlatDown(), api::Accidental::flatFlatDown},
    {core::AccidentalValue::flatFlatUp(), api::Accidental::flatFlatUp},
    {core::AccidentalValue::arrowDown(), api::Accidental::arrowDown},
    {core::AccidentalValue::arrowUp(), api::Accidental::arrowUp},
    {core::AccidentalValue::tripleSharp(), api::Accidental::tripleSharp},
    {core::AccidentalValue::tripleFlat(), api::Accidental::tripleFlat},
    {core::AccidentalValue::slashQuarterSharp(), api::Accidental::slashQuarterSharp},
    {core::AccidentalValue::slashSharp(), api::Accidental::slashSharp},
    {core::AccidentalValue::slashFlat(), api::Accidental::slashFlat},
    {core::AccidentalValue::doubleSlashFlat(), api::Accidental::doubleSlashFlat},
    {core::AccidentalValue::sharp1(), api::Accidental::sharp1},
    {core::AccidentalValue::sharp2(), api::Accidental::sharp2},
    {core::AccidentalValue::sharp3(), api::Accidental::sharp3},
    {core::AccidentalValue::sharp5(), api::Accidental::sharp5},
    {core::AccidentalValue::flat1(), api::Accidental::flat1},
    {core::AccidentalValue::flat2(), api::Accidental::flat2},
    {core::AccidentalValue::flat3(), api::Accidental::flat3},
    {core::AccidentalValue::flat4(), api::Accidental::flat4},
    {core::AccidentalValue::sori(), api::Accidental::sori},
    {core::AccidentalValue::koron(), api::Accidental::koron},
    {core::AccidentalValue::other(), api::Accidental::other},
};

const Converter::EnumMap<core::ClefSign, api::ClefSymbol> Converter::clefMap = {
    {core::ClefSign::c(), api::ClefSymbol::c},       {core::ClefSign::f(), api::ClefSymbol::f},
    {core::ClefSign::g(), api::ClefSymbol::g},       {core::ClefSign::jianpu(), api::ClefSymbol::jianpu},
    {core::ClefSign::none(), api::ClefSymbol::none}, {core::ClefSign::percussion(), api::ClefSymbol::percussion},
    {core::ClefSign::tab(), api::ClefSymbol::tab}};

const Converter::EnumMap<core::AboveBelow, api::Placement> Converter::placementMap = {
    {core::AboveBelow::above(), api::Placement::above},
    {core::AboveBelow::below(), api::Placement::below},
};

const Converter::EnumMap<core::YesNo, api::Bool> Converter::boolMap = {
    {core::YesNo::yes(), api::Bool::yes},
    {core::YesNo::no(), api::Bool::no},
};

const Converter::EnumMap<core::Valign, api::VerticalAlignment> Converter::valignMap = {
    {core::Valign::baseline(), api::VerticalAlignment::baseline},
    {core::Valign::bottom(), api::VerticalAlignment::bottom},
    {core::Valign::middle(), api::VerticalAlignment::middle},
    {core::Valign::top(), api::VerticalAlignment::top},
};

const Converter::EnumMap<core::LeftCenterRight, api::HorizontalAlignment> Converter::halignMap = {
    {core::LeftCenterRight::left(), api::HorizontalAlignment::left},
    {core::LeftCenterRight::center(), api::HorizontalAlignment::center},
    {core::LeftCenterRight::right(), api::HorizontalAlignment::right},
};

const Converter::EnumMap<core::CSSFontSize, api::CssSize> Converter::cssMap = {
    {core::CSSFontSize::xxSmall(), api::CssSize::xxSmall}, {core::CSSFontSize::xSmall(), api::CssSize::xSmall},
    {core::CSSFontSize::small_(), api::CssSize::small_},   {core::CSSFontSize::medium(), api::CssSize::medium},
    {core::CSSFontSize::large(), api::CssSize::large},     {core::CSSFontSize::xLarge(), api::CssSize::xLarge},
    {core::CSSFontSize::xxLarge(), api::CssSize::xxLarge},
};

const Converter::EnumMap<core::ArticulationsChoice::Kind, api::MarkType> Converter::articulationsMap = {
    {core::ArticulationsChoice::Kind::accent, api::MarkType::accent},
    {core::ArticulationsChoice::Kind::strongAccent, api::MarkType::strongAccent},
    {core::ArticulationsChoice::Kind::strongAccent, api::MarkType::strongAccentUp},
    {core::ArticulationsChoice::Kind::strongAccent, api::MarkType::strongAccentDown},
    {core::ArticulationsChoice::Kind::staccato, api::MarkType::staccato},
    {core::ArticulationsChoice::Kind::tenuto, api::MarkType::tenuto},
    {core::ArticulationsChoice::Kind::detachedLegato, api::MarkType::detachedLegato},
    {core::ArticulationsChoice::Kind::staccatissimo, api::MarkType::staccatissimo},
    {core::ArticulationsChoice::Kind::spiccato, api::MarkType::spiccato},
    {core::ArticulationsChoice::Kind::scoop, api::MarkType::scoop},
    {core::ArticulationsChoice::Kind::plop, api::MarkType::plop},
    {core::ArticulationsChoice::Kind::doit, api::MarkType::doit},
    {core::ArticulationsChoice::Kind::falloff, api::MarkType::falloff},
    {core::ArticulationsChoice::Kind::breathMark, api::MarkType::breathMark},
    {core::ArticulationsChoice::Kind::caesura, api::MarkType::caesura},
    {core::ArticulationsChoice::Kind::caesura, api::MarkType::caesuraNormal},
    {core::ArticulationsChoice::Kind::caesura, api::MarkType::caesuraThick},
    {core::ArticulationsChoice::Kind::caesura, api::MarkType::caesuraShort},
    {core::ArticulationsChoice::Kind::caesura, api::MarkType::caesuraCurved},
    {core::ArticulationsChoice::Kind::caesura, api::MarkType::caesuraSingle},
    {core::ArticulationsChoice::Kind::stress, api::MarkType::stress},
    {core::ArticulationsChoice::Kind::unstress, api::MarkType::unstress},
    {core::ArticulationsChoice::Kind::softAccent, api::MarkType::softAccent},
    {core::ArticulationsChoice::Kind::otherArticulation, api::MarkType::otherArticulation},
};

const Converter::EnumMap<core::DynamicsChoice::Kind, api::StandardDynamic> Converter::standardDynamicsMap = {
    {core::DynamicsChoice::Kind::p, api::StandardDynamic::p},
    {core::DynamicsChoice::Kind::pp, api::StandardDynamic::pp},
    {core::DynamicsChoice::Kind::ppp, api::StandardDynamic::ppp},
    {core::DynamicsChoice::Kind::pppp, api::StandardDynamic::pppp},
    {core::DynamicsChoice::Kind::ppppp, api::StandardDynamic::ppppp},
    {core::DynamicsChoice::Kind::pppppp, api::StandardDynamic::pppppp},
    {core::DynamicsChoice::Kind::f, api::StandardDynamic::f},
    {core::DynamicsChoice::Kind::ff, api::StandardDynamic::ff},
    {core::DynamicsChoice::Kind::fff, api::StandardDynamic::fff},
    {core::DynamicsChoice::Kind::ffff, api::StandardDynamic::ffff},
    {core::DynamicsChoice::Kind::fffff, api::StandardDynamic::fffff},
    {core::DynamicsChoice::Kind::ffffff, api::StandardDynamic::ffffff},
    {core::DynamicsChoice::Kind::mp, api::StandardDynamic::mp},
    {core::DynamicsChoice::Kind::mf, api::StandardDynamic::mf},
    {core::DynamicsChoice::Kind::sf, api::StandardDynamic::sf},
    {core::DynamicsChoice::Kind::sfp, api::StandardDynamic::sfp},
    {core::DynamicsChoice::Kind::sfpp, api::StandardDynamic::sfpp},
    {core::DynamicsChoice::Kind::fp, api::StandardDynamic::fp},
    {core::DynamicsChoice::Kind::rf, api::StandardDynamic::rf},
    {core::DynamicsChoice::Kind::rfz, api::StandardDynamic::rfz},
    {core::DynamicsChoice::Kind::sfz, api::StandardDynamic::sfz},
    {core::DynamicsChoice::Kind::sffz, api::StandardDynamic::sffz},
    {core::DynamicsChoice::Kind::fz, api::StandardDynamic::fz},
    {core::DynamicsChoice::Kind::n, api::StandardDynamic::n},
    {core::DynamicsChoice::Kind::pf, api::StandardDynamic::pf},
    {core::DynamicsChoice::Kind::sfzp, api::StandardDynamic::sfzp},
};

const Converter::EnumMap<core::StartStopSingle, api::OtherNotationType> Converter::otherNotationTypeMap = {
    {core::StartStopSingle::start(), api::OtherNotationType::start},
    {core::StartStopSingle::stop(), api::OtherNotationType::stop},
    {core::StartStopSingle::single(), api::OtherNotationType::single},
};

const Converter::EnumMap<core::StartStopSingle, api::LevelType> Converter::levelTypeMap = {
    {core::StartStopSingle::start(), api::LevelType::start},
    {core::StartStopSingle::stop(), api::LevelType::stop},
    {core::StartStopSingle::single(), api::LevelType::single},
};

const Converter::EnumMap<core::OrnamentsGroupChoice::Kind, api::MarkType> Converter::ornamentsMap = {
    {core::OrnamentsGroupChoice::Kind::trillMark, api::MarkType::trillMark},
    {core::OrnamentsGroupChoice::Kind::turn, api::MarkType::turn},
    {core::OrnamentsGroupChoice::Kind::delayedTurn, api::MarkType::delayedTurn},
    {core::OrnamentsGroupChoice::Kind::invertedTurn, api::MarkType::invertedTurn},
    {core::OrnamentsGroupChoice::Kind::delayedInvertedTurn, api::MarkType::delayedInvertedTurn},
    {core::OrnamentsGroupChoice::Kind::verticalTurn, api::MarkType::verticalTurn},
    {core::OrnamentsGroupChoice::Kind::invertedVerticalTurn, api::MarkType::invertedVerticalTurn},
    {core::OrnamentsGroupChoice::Kind::haydn, api::MarkType::haydn},
    {core::OrnamentsGroupChoice::Kind::shake, api::MarkType::shake},
    {core::OrnamentsGroupChoice::Kind::mordent, api::MarkType::mordent},
    {core::OrnamentsGroupChoice::Kind::invertedMordent, api::MarkType::invertedMordent},
    {core::OrnamentsGroupChoice::Kind::schleifer, api::MarkType::schleifer},
    {core::OrnamentsGroupChoice::Kind::tremolo, api::MarkType::tremoloSingleThree},
    {core::OrnamentsGroupChoice::Kind::otherOrnament, api::MarkType::otherOrnament},
};

const Converter::EnumMap<core::AccidentalValue, api::MarkType> Converter::accidentalMarkMap = {
    {core::AccidentalValue::sharp(), api::MarkType::accidentalMarkSharp},
    {core::AccidentalValue::natural(), api::MarkType::accidentalMarkNatural},
    {core::AccidentalValue::flat(), api::MarkType::accidentalMarkFlat},
    {core::AccidentalValue::doubleSharp(), api::MarkType::accidentalMarkDoubleSharp},
    {core::AccidentalValue::sharpSharp(), api::MarkType::accidentalMarkSharpSharp},
    {core::AccidentalValue::flatFlat(), api::MarkType::accidentalMarkFlatFlat},
    {core::AccidentalValue::naturalSharp(), api::MarkType::accidentalMarkNaturalSharp},
    {core::AccidentalValue::naturalFlat(), api::MarkType::accidentalMarkNaturalFlat},
    {core::AccidentalValue::quarterFlat(), api::MarkType::accidentalMarkQuarterFlat},
    {core::AccidentalValue::quarterSharp(), api::MarkType::accidentalMarkQuarterSharp},
    {core::AccidentalValue::threeQuartersFlat(), api::MarkType::accidentalMarkThreeQuartersFlat},
    {core::AccidentalValue::threeQuartersSharp(), api::MarkType::accidentalMarkThreeQuartersSharp},
    {core::AccidentalValue::sharpDown(), api::MarkType::accidentalMarkSharpDown},
    {core::AccidentalValue::sharpUp(), api::MarkType::accidentalMarkSharpUp},
    {core::AccidentalValue::naturalDown(), api::MarkType::accidentalMarkNaturalDown},
    {core::AccidentalValue::naturalUp(), api::MarkType::accidentalMarkNaturalUp},
    {core::AccidentalValue::flatDown(), api::MarkType::accidentalMarkFlatDown},
    {core::AccidentalValue::flatUp(), api::MarkType::accidentalMarkFlatUp},
    {core::AccidentalValue::doubleSharpDown(), api::MarkType::accidentalMarkDoubleSharpDown},
    {core::AccidentalValue::doubleSharpUp(), api::MarkType::accidentalMarkDoubleSharpUp},
    {core::AccidentalValue::flatFlatDown(), api::MarkType::accidentalMarkFlatFlatDown},
    {core::AccidentalValue::flatFlatUp(), api::MarkType::accidentalMarkFlatFlatUp},
    {core::AccidentalValue::arrowDown(), api::MarkType::accidentalMarkArrowDown},
    {core::AccidentalValue::arrowUp(), api::MarkType::accidentalMarkArrowUp},
    {core::AccidentalValue::tripleSharp(), api::MarkType::accidentalMarkTripleSharp},
    {core::AccidentalValue::tripleFlat(), api::MarkType::accidentalMarkTripleFlat},
    {core::AccidentalValue::slashQuarterSharp(), api::MarkType::accidentalMarkSlashQuarterSharp},
    {core::AccidentalValue::slashSharp(), api::MarkType::accidentalMarkSlashSharp},
    {core::AccidentalValue::slashFlat(), api::MarkType::accidentalMarkSlashFlat},
    {core::AccidentalValue::doubleSlashFlat(), api::MarkType::accidentalMarkDoubleSlashFlat},
    {core::AccidentalValue::sharp1(), api::MarkType::accidentalMarkSharp1},
    {core::AccidentalValue::sharp2(), api::MarkType::accidentalMarkSharp2},
    {core::AccidentalValue::sharp3(), api::MarkType::accidentalMarkSharp3},
    {core::AccidentalValue::sharp5(), api::MarkType::accidentalMarkSharp5},
    {core::AccidentalValue::flat1(), api::MarkType::accidentalMarkFlat1},
    {core::AccidentalValue::flat2(), api::MarkType::accidentalMarkFlat2},
    {core::AccidentalValue::flat3(), api::MarkType::accidentalMarkFlat3},
    {core::AccidentalValue::flat4(), api::MarkType::accidentalMarkFlat4},
    {core::AccidentalValue::sori(), api::MarkType::accidentalMarkSori},
    {core::AccidentalValue::koron(), api::MarkType::accidentalMarkKoron},
};

const Converter::EnumMap<core::FontStyle, api::FontStyle> Converter::fontStyleMap = {
    {core::FontStyle::normal(), api::FontStyle::normal},
    {core::FontStyle::italic(), api::FontStyle::italic},
};

const Converter::EnumMap<core::FontWeight, api::FontWeight> Converter::fontWeightMap = {
    {core::FontWeight::normal(), api::FontWeight::normal},
    {core::FontWeight::bold(), api::FontWeight::bold},
};

const Converter::EnumMap<core::MeasureNumberingValue, api::MeasureNumbering> Converter::measureNumberingMap = {
    {core::MeasureNumberingValue::measure(), api::MeasureNumbering::measure},
    {core::MeasureNumberingValue::none(), api::MeasureNumbering::none},
    {core::MeasureNumberingValue::system(), api::MeasureNumbering::system},
};

const Converter::EnumMap<core::SystemRelationNumber, api::SystemRelation> Converter::systemRelationMap = {
    {core::SystemRelationNumber::none(), api::SystemRelation::none},
    {core::SystemRelationNumber::onlyTop(), api::SystemRelation::onlyTop},
    {core::SystemRelationNumber::onlyBottom(), api::SystemRelation::onlyBottom},
    {core::SystemRelationNumber::alsoTop(), api::SystemRelation::alsoTop},
    {core::SystemRelationNumber::alsoBottom(), api::SystemRelation::alsoBottom},
};

const Converter::EnumMap<core::SystemRelation, api::SystemRelation> Converter::directionSystemRelationMap = {
    {core::SystemRelation::none(), api::SystemRelation::none},
    {core::SystemRelation::onlyTop(), api::SystemRelation::onlyTop},
    {core::SystemRelation::alsoTop(), api::SystemRelation::alsoTop},
};

const Converter::EnumMap<core::TechnicalChoice::Kind, api::MarkType> Converter::technicalMarkMap = {
    // { core::TechnicalChoice::Kind::technical,
    // api::MarkType::unspecified },
    {core::TechnicalChoice::Kind::upBow, api::MarkType::upBow},
    {core::TechnicalChoice::Kind::downBow, api::MarkType::downBow},
    {core::TechnicalChoice::Kind::harmonic, api::MarkType::harmonic},
    {core::TechnicalChoice::Kind::openString, api::MarkType::openString},
    {core::TechnicalChoice::Kind::thumbPosition, api::MarkType::thumbPosition},
    {core::TechnicalChoice::Kind::fingering, api::MarkType::fingering},
    {core::TechnicalChoice::Kind::pluck, api::MarkType::pluck},
    {core::TechnicalChoice::Kind::doubleTongue, api::MarkType::doubleTongue},
    {core::TechnicalChoice::Kind::tripleTongue, api::MarkType::tripleTongue},
    {core::TechnicalChoice::Kind::stopped, api::MarkType::stopped},
    {core::TechnicalChoice::Kind::snapPizzicato, api::MarkType::snapPizzicato},
    {core::TechnicalChoice::Kind::fret, api::MarkType::fret},
    {core::TechnicalChoice::Kind::string, api::MarkType::string_},
    {core::TechnicalChoice::Kind::bend, api::MarkType::bend},
    // { core::TechnicalChoice::Kind::tap,
    // api::MarkType::unspecified },
    {core::TechnicalChoice::Kind::heel, api::MarkType::heel},
    {core::TechnicalChoice::Kind::toe, api::MarkType::toe},
    {core::TechnicalChoice::Kind::fingernails, api::MarkType::fingernails},
    {core::TechnicalChoice::Kind::hole, api::MarkType::hole},
    {core::TechnicalChoice::Kind::arrow, api::MarkType::arrow},
    {core::TechnicalChoice::Kind::handbell, api::MarkType::handbell},
    {core::TechnicalChoice::Kind::brassBend, api::MarkType::brassBend},
    {core::TechnicalChoice::Kind::flip, api::MarkType::flip},
    {core::TechnicalChoice::Kind::smear, api::MarkType::smear},
    {core::TechnicalChoice::Kind::open, api::MarkType::open},
    {core::TechnicalChoice::Kind::halfMuted, api::MarkType::halfMuted},
    {core::TechnicalChoice::Kind::harmonMute, api::MarkType::harmonMute},
    {core::TechnicalChoice::Kind::golpe, api::MarkType::golpe},
    {core::TechnicalChoice::Kind::otherTechnical, api::MarkType::otherTechnical},
};

const Converter::EnumMap<core::StemValue, api::Stem> Converter::stemMap = {
    {core::StemValue::up(), api::Stem::up},
    {core::StemValue::down(), api::Stem::down},
    {core::StemValue::none(), api::Stem::none},
    {core::StemValue::double_(), api::Stem::both},
};

const Converter::EnumMap<core::LineType, api::LineType> Converter::lineType = {
    {core::LineType::dashed(), api::LineType::dashed},
    {core::LineType::dotted(), api::LineType::dotted},
    {core::LineType::solid(), api::LineType::solid},
    {core::LineType::wavy(), api::LineType::wavy},
};

const Converter::EnumMap<core::ShowFrets, api::ShowFrets> Converter::showFretsMap = {
    {core::ShowFrets::numbers(), api::ShowFrets::numbers},
    {core::ShowFrets::letters(), api::ShowFrets::letters},
};

const Converter::EnumMap<core::StaffType, api::StaffType> Converter::staffTypeMap = {
    {core::StaffType::ossia(), api::StaffType::ossia},     {core::StaffType::editorial(), api::StaffType::editorial},
    {core::StaffType::cue(), api::StaffType::cue},         {core::StaffType::alternate(), api::StaffType::alternate},
    {core::StaffType::regular(), api::StaffType::regular},
};

const Converter::EnumMap<core::LineShape, api::TupletLineShape> Converter::lineShape = {
    {core::LineShape::straight(), api::TupletLineShape::straight},
    {core::LineShape::curved(), api::TupletLineShape::curved},
};

const Converter::EnumMap<core::WedgeType, api::WedgeType> Converter::wedgeMap = {
    {core::WedgeType::crescendo(), api::WedgeType::crescendo},
    {core::WedgeType::diminuendo(), api::WedgeType::diminuendo},
};

const Converter::EnumMap<core::BarStyle, api::BarlineType> Converter::barlineMap = {
    {core::BarStyle::regular(), api::BarlineType::normal},
    {core::BarStyle::dotted(), api::BarlineType::dotted},
    {core::BarStyle::dashed(), api::BarlineType::dashed},
    {core::BarStyle::heavy(), api::BarlineType::heavy},
    {core::BarStyle::lightLight(), api::BarlineType::lightLight},
    {core::BarStyle::lightHeavy(), api::BarlineType::lightHeavy},
    {core::BarStyle::heavyLight(), api::BarlineType::heavyLight},
    {core::BarStyle::heavyHeavy(), api::BarlineType::heavyHeavy},
    {core::BarStyle::tick(), api::BarlineType::tick},
    {core::BarStyle::short_(), api::BarlineType::short_},
    {core::BarStyle::none(), api::BarlineType::none},
};

const Converter::EnumMap<core::LineEnd, api::LineHook> Converter::lineStopMap = {
    {core::LineEnd::arrow(), api::LineHook::arrow}, {core::LineEnd::both(), api::LineHook::both},
    {core::LineEnd::down(), api::LineHook::down},   {core::LineEnd::up(), api::LineHook::up},
    {core::LineEnd::none(), api::LineHook::none},
};

const Converter::EnumMap<core::GroupSymbolValue, api::BracketType> Converter::bracketMap = {
    {core::GroupSymbolValue::brace(), api::BracketType::brace},
    {core::GroupSymbolValue::bracket(), api::BracketType::bracket},
    {core::GroupSymbolValue::line(), api::BracketType::line},
    {core::GroupSymbolValue::none(), api::BracketType::none},
    {core::GroupSymbolValue::square(), api::BracketType::square},
};

const Converter::EnumMap<core::GroupBarlineValue, api::GroupBarline> Converter::groupBarlineMap = {
    {core::GroupBarlineValue::yes(), api::GroupBarline::yes},
    {core::GroupBarlineValue::no(), api::GroupBarline::no},
    {core::GroupBarlineValue::mensurstrich(), api::GroupBarline::mensurstrich},
};

const Converter::EnumMap<core::RightLeftMiddle, api::HorizontalAlignment> Converter::barlinePlacementMap = {
    {core::RightLeftMiddle::right(), api::HorizontalAlignment::right},
    {core::RightLeftMiddle::left(), api::HorizontalAlignment::left},
    {core::RightLeftMiddle::middle(), api::HorizontalAlignment::center},
};

const Converter::EnumMap<core::StartStopDiscontinue, api::EndingType> Converter::endingMap = {
    {core::StartStopDiscontinue::start(), api::EndingType::start},
    {core::StartStopDiscontinue::stop(), api::EndingType::stop},
    {core::StartStopDiscontinue::discontinue(), api::EndingType::discontinue}};

const Converter::EnumMap<core::BackwardForward, api::RepeatDirection> Converter::repeatDirectionMap = {
    {core::BackwardForward::forward(), api::RepeatDirection::forward},
    {core::BackwardForward::backward(), api::RepeatDirection::backward},
};

const Converter::EnumMap<core::Winged, api::RepeatWinged> Converter::wingedMap = {
    {core::Winged::none(), api::RepeatWinged::none},
    {core::Winged::straight(), api::RepeatWinged::straight},
    {core::Winged::curved(), api::RepeatWinged::curved},
    {core::Winged::doubleStraight(), api::RepeatWinged::doubleStraight},
    {core::Winged::doubleCurved(), api::RepeatWinged::doubleCurved},
};

const Converter::EnumMap<core::FermataShape, api::MarkType> Converter::fermataMap = {
    {core::FermataShape::normal(), api::MarkType::fermataNormal},
    {core::FermataShape::angled(), api::MarkType::fermataAngled},
    {core::FermataShape::square(), api::MarkType::fermataSquare},
    {core::FermataShape::doubleAngled(), api::MarkType::fermataDoubleAngled},
    {core::FermataShape::doubleSquare(), api::MarkType::fermataDoubleSquare},
    {core::FermataShape::doubleDot(), api::MarkType::fermataDoubleDot},
    {core::FermataShape::halfCurve(), api::MarkType::fermataHalfCurve},
    {core::FermataShape::curlew(), api::MarkType::fermataCurlew},
    {core::FermataShape::empty(), api::MarkType::fermata},
};

const Converter::EnumMap<core::SoundID, api::SoundID> Converter::instrumentMap = {
    {core::SoundID::brassAlphorn(), api::SoundID::brassAlphorn},
    {core::SoundID::brassAltoHorn(), api::SoundID::brassAltoHorn},
    {core::SoundID::brassBaritoneHorn(), api::SoundID::brassBaritoneHorn},
    {core::SoundID::brassBugle(), api::SoundID::brassBugle},
    {core::SoundID::brassBugleAlto(), api::SoundID::brassBugleAlto},
    {core::SoundID::brassBugleBaritone(), api::SoundID::brassBugleBaritone},
    {core::SoundID::brassBugleContrabass(), api::SoundID::brassBugleContrabass},
    {core::SoundID::brassBugleEuphoniumBugle(), api::SoundID::brassBugleEuphoniumBugle},
    {core::SoundID::brassBugleMellophoneBugle(), api::SoundID::brassBugleMellophoneBugle},
    {core::SoundID::brassBugleSoprano(), api::SoundID::brassBugleSoprano},
    {core::SoundID::brassCimbasso(), api::SoundID::brassCimbasso},
    {core::SoundID::brassConchShell(), api::SoundID::brassConchShell},
    {core::SoundID::brassCornet(), api::SoundID::brassCornet},
    {core::SoundID::brassCornetSoprano(), api::SoundID::brassCornetSoprano},
    {core::SoundID::brassCornett(), api::SoundID::brassCornett},
    {core::SoundID::brassCornettTenor(), api::SoundID::brassCornettTenor},
    {core::SoundID::brassCornettino(), api::SoundID::brassCornettino},
    {core::SoundID::brassDidgeridoo(), api::SoundID::brassDidgeridoo},
    {core::SoundID::brassEuphonium(), api::SoundID::brassEuphonium},
    {core::SoundID::brassFiscorn(), api::SoundID::brassFiscorn},
    {core::SoundID::brassFlugelhorn(), api::SoundID::brassFlugelhorn},
    {core::SoundID::brassFrenchHorn(), api::SoundID::brassFrenchHorn},
    {core::SoundID::brassGroup(), api::SoundID::brassGroup},
    {core::SoundID::brassGroupSynth(), api::SoundID::brassGroupSynth},
    {core::SoundID::brassHelicon(), api::SoundID::brassHelicon},
    {core::SoundID::brassHoragai(), api::SoundID::brassHoragai},
    {core::SoundID::brassKuhlohorn(), api::SoundID::brassKuhlohorn},
    {core::SoundID::brassMellophone(), api::SoundID::brassMellophone},
    {core::SoundID::brassNaturalHorn(), api::SoundID::brassNaturalHorn},
    {core::SoundID::brassOphicleide(), api::SoundID::brassOphicleide},
    {core::SoundID::brassPosthorn(), api::SoundID::brassPosthorn},
    {core::SoundID::brassRagDung(), api::SoundID::brassRagDung},
    {core::SoundID::brassSackbutt(), api::SoundID::brassSackbutt},
    {core::SoundID::brassSackbuttAlto(), api::SoundID::brassSackbuttAlto},
    {core::SoundID::brassSackbuttBass(), api::SoundID::brassSackbuttBass},
    {core::SoundID::brassSackbuttTenor(), api::SoundID::brassSackbuttTenor},
    {core::SoundID::brassSaxhorn(), api::SoundID::brassSaxhorn},
    {core::SoundID::brassSerpent(), api::SoundID::brassSerpent},
    {core::SoundID::brassShofar(), api::SoundID::brassShofar},
    {core::SoundID::brassSousaphone(), api::SoundID::brassSousaphone},
    {core::SoundID::brassTrombone(), api::SoundID::brassTrombone},
    {core::SoundID::brassTromboneAlto(), api::SoundID::brassTromboneAlto},
    {core::SoundID::brassTromboneBass(), api::SoundID::brassTromboneBass},
    {core::SoundID::brassTromboneContrabass(), api::SoundID::brassTromboneContrabass},
    {core::SoundID::brassTromboneTenor(), api::SoundID::brassTromboneTenor},
    {core::SoundID::brassTrumpet(), api::SoundID::brassTrumpet},
    {core::SoundID::brassTrumpetBaroque(), api::SoundID::brassTrumpetBaroque},
    {core::SoundID::brassTrumpetBass(), api::SoundID::brassTrumpetBass},
    {core::SoundID::brassTrumpetBflat(), api::SoundID::brassTrumpetBflat},
    {core::SoundID::brassTrumpetC(), api::SoundID::brassTrumpetC},
    {core::SoundID::brassTrumpetD(), api::SoundID::brassTrumpetD},
    {core::SoundID::brassTrumpetPiccolo(), api::SoundID::brassTrumpetPiccolo},
    {core::SoundID::brassTrumpetPocket(), api::SoundID::brassTrumpetPocket},
    {core::SoundID::brassTrumpetSlide(), api::SoundID::brassTrumpetSlide},
    {core::SoundID::brassTrumpetTenor(), api::SoundID::brassTrumpetTenor},
    {core::SoundID::brassTuba(), api::SoundID::brassTuba},
    {core::SoundID::brassTubaBass(), api::SoundID::brassTubaBass},
    {core::SoundID::brassTubaSubcontrabass(), api::SoundID::brassTubaSubcontrabass},
    {core::SoundID::brassViennaHorn(), api::SoundID::brassViennaHorn},
    {core::SoundID::brassVuvuzela(), api::SoundID::brassVuvuzela},
    {core::SoundID::brassWagnerTuba(), api::SoundID::brassWagnerTuba},
    {core::SoundID::drumApentemma(), api::SoundID::drumApentemma},
    {core::SoundID::drumAshiko(), api::SoundID::drumAshiko},
    {core::SoundID::drumAtabaque(), api::SoundID::drumAtabaque},
    {core::SoundID::drumAtoke(), api::SoundID::drumAtoke},
    {core::SoundID::drumAtsimevu(), api::SoundID::drumAtsimevu},
    {core::SoundID::drumAxatse(), api::SoundID::drumAxatse},
    {core::SoundID::drumBassDrum(), api::SoundID::drumBassDrum},
    {core::SoundID::drumBata(), api::SoundID::drumBata},
    {core::SoundID::drumBataItotele(), api::SoundID::drumBataItotele},
    {core::SoundID::drumBataIya(), api::SoundID::drumBataIya},
    {core::SoundID::drumBataOkonkolo(), api::SoundID::drumBataOkonkolo},
    {core::SoundID::drumBendir(), api::SoundID::drumBendir},
    {core::SoundID::drumBodhran(), api::SoundID::drumBodhran},
    {core::SoundID::drumBombo(), api::SoundID::drumBombo},
    {core::SoundID::drumBongo(), api::SoundID::drumBongo},
    {core::SoundID::drumBougarabou(), api::SoundID::drumBougarabou},
    {core::SoundID::drumBuffaloDrum(), api::SoundID::drumBuffaloDrum},
    {core::SoundID::drumCajon(), api::SoundID::drumCajon},
    {core::SoundID::drumChenda(), api::SoundID::drumChenda},
    {core::SoundID::drumChuDaiko(), api::SoundID::drumChuDaiko},
    {core::SoundID::drumConga(), api::SoundID::drumConga},
    {core::SoundID::drumCuica(), api::SoundID::drumCuica},
    {core::SoundID::drumDabakan(), api::SoundID::drumDabakan},
    {core::SoundID::drumDaff(), api::SoundID::drumDaff},
    {core::SoundID::drumDafli(), api::SoundID::drumDafli},
    {core::SoundID::drumDaibyosi(), api::SoundID::drumDaibyosi},
    {core::SoundID::drumDamroo(), api::SoundID::drumDamroo},
    {core::SoundID::drumDarabuka(), api::SoundID::drumDarabuka},
    {core::SoundID::drumDef(), api::SoundID::drumDef},
    {core::SoundID::drumDhol(), api::SoundID::drumDhol},
    {core::SoundID::drumDholak(), api::SoundID::drumDholak},
    {core::SoundID::drumDjembe(), api::SoundID::drumDjembe},
    {core::SoundID::drumDoira(), api::SoundID::drumDoira},
    {core::SoundID::drumDondo(), api::SoundID::drumDondo},
    {core::SoundID::drumDounDounBa(), api::SoundID::drumDounDounBa},
    {core::SoundID::drumDuff(), api::SoundID::drumDuff},
    {core::SoundID::drumDumbek(), api::SoundID::drumDumbek},
    {core::SoundID::drumFontomfrom(), api::SoundID::drumFontomfrom},
    {core::SoundID::drumFrameDrum(), api::SoundID::drumFrameDrum},
    {core::SoundID::drumFrameDrumArabian(), api::SoundID::drumFrameDrumArabian},
    {core::SoundID::drumGeduk(), api::SoundID::drumGeduk},
    {core::SoundID::drumGhatam(), api::SoundID::drumGhatam},
    {core::SoundID::drumGome(), api::SoundID::drumGome},
    {core::SoundID::drumGroup(), api::SoundID::drumGroup},
    {core::SoundID::drumGroupChinese(), api::SoundID::drumGroupChinese},
    {core::SoundID::drumGroupEwe(), api::SoundID::drumGroupEwe},
    {core::SoundID::drumGroupIndian(), api::SoundID::drumGroupIndian},
    {core::SoundID::drumGroupSet(), api::SoundID::drumGroupSet},
    {core::SoundID::drumHandDrum(), api::SoundID::drumHandDrum},
    {core::SoundID::drumHiraDaiko(), api::SoundID::drumHiraDaiko},
    {core::SoundID::drumIbo(), api::SoundID::drumIbo},
    {core::SoundID::drumIgihumurizo(), api::SoundID::drumIgihumurizo},
    {core::SoundID::drumInyahura(), api::SoundID::drumInyahura},
    {core::SoundID::drumIshakwe(), api::SoundID::drumIshakwe},
    {core::SoundID::drumJangGu(), api::SoundID::drumJangGu},
    {core::SoundID::drumKagan(), api::SoundID::drumKagan},
    {core::SoundID::drumKakko(), api::SoundID::drumKakko},
    {core::SoundID::drumKanjira(), api::SoundID::drumKanjira},
    {core::SoundID::drumKendhang(), api::SoundID::drumKendhang},
    {core::SoundID::drumKendhangAgeng(), api::SoundID::drumKendhangAgeng},
    {core::SoundID::drumKendhangCiblon(), api::SoundID::drumKendhangCiblon},
    {core::SoundID::drumKenkeni(), api::SoundID::drumKenkeni},
    {core::SoundID::drumKhol(), api::SoundID::drumKhol},
    {core::SoundID::drumKickDrum(), api::SoundID::drumKickDrum},
    {core::SoundID::drumKidi(), api::SoundID::drumKidi},
    {core::SoundID::drumKoDaiko(), api::SoundID::drumKoDaiko},
    {core::SoundID::drumKpanlogo(), api::SoundID::drumKpanlogo},
    {core::SoundID::drumKudum(), api::SoundID::drumKudum},
    {core::SoundID::drumLambeg(), api::SoundID::drumLambeg},
    {core::SoundID::drumLionDrum(), api::SoundID::drumLionDrum},
    {core::SoundID::drumLogDrum(), api::SoundID::drumLogDrum},
    {core::SoundID::drumLogDrumAfrican(), api::SoundID::drumLogDrumAfrican},
    {core::SoundID::drumLogDrumNative(), api::SoundID::drumLogDrumNative},
    {core::SoundID::drumLogDrumNigerian(), api::SoundID::drumLogDrumNigerian},
    {core::SoundID::drumMadal(), api::SoundID::drumMadal},
    {core::SoundID::drumMaddale(), api::SoundID::drumMaddale},
    {core::SoundID::drumMridangam(), api::SoundID::drumMridangam},
    {core::SoundID::drumNaal(), api::SoundID::drumNaal},
    {core::SoundID::drumNagadoDaiko(), api::SoundID::drumNagadoDaiko},
    {core::SoundID::drumNagara(), api::SoundID::drumNagara},
    {core::SoundID::drumNaqara(), api::SoundID::drumNaqara},
    {core::SoundID::drumODaiko(), api::SoundID::drumODaiko},
    {core::SoundID::drumOkawa(), api::SoundID::drumOkawa},
    {core::SoundID::drumOkedoDaiko(), api::SoundID::drumOkedoDaiko},
    {core::SoundID::drumPahuHula(), api::SoundID::drumPahuHula},
    {core::SoundID::drumPakhawaj(), api::SoundID::drumPakhawaj},
    {core::SoundID::drumPandeiro(), api::SoundID::drumPandeiro},
    {core::SoundID::drumPandero(), api::SoundID::drumPandero},
    {core::SoundID::drumPowwow(), api::SoundID::drumPowwow},
    {core::SoundID::drumPueblo(), api::SoundID::drumPueblo},
    {core::SoundID::drumRepinique(), api::SoundID::drumRepinique},
    {core::SoundID::drumRiq(), api::SoundID::drumRiq},
    {core::SoundID::drumRototom(), api::SoundID::drumRototom},
    {core::SoundID::drumSabar(), api::SoundID::drumSabar},
    {core::SoundID::drumSakara(), api::SoundID::drumSakara},
    {core::SoundID::drumSampho(), api::SoundID::drumSampho},
    {core::SoundID::drumSangban(), api::SoundID::drumSangban},
    {core::SoundID::drumShimeDaiko(), api::SoundID::drumShimeDaiko},
    {core::SoundID::drumSlitDrum(), api::SoundID::drumSlitDrum},
    {core::SoundID::drumSlitDrumKrin(), api::SoundID::drumSlitDrumKrin},
    {core::SoundID::drumSnareDrum(), api::SoundID::drumSnareDrum},
    {core::SoundID::drumSnareDrumElectric(), api::SoundID::drumSnareDrumElectric},
    {core::SoundID::drumSogo(), api::SoundID::drumSogo},
    {core::SoundID::drumSurdo(), api::SoundID::drumSurdo},
    {core::SoundID::drumTabla(), api::SoundID::drumTabla},
    {core::SoundID::drumTablaBayan(), api::SoundID::drumTablaBayan},
    {core::SoundID::drumTablaDayan(), api::SoundID::drumTablaDayan},
    {core::SoundID::drumTaiko(), api::SoundID::drumTaiko},
    {core::SoundID::drumTalking(), api::SoundID::drumTalking},
    {core::SoundID::drumTama(), api::SoundID::drumTama},
    {core::SoundID::drumTabor(), api::SoundID::drumTabor},
    {core::SoundID::drumTamborim(), api::SoundID::drumTamborim},
    {core::SoundID::drumTamborita(), api::SoundID::drumTamborita},
    {core::SoundID::drumTambourine(), api::SoundID::drumTambourine},
    {core::SoundID::drumTamte(), api::SoundID::drumTamte},
    {core::SoundID::drumTangku(), api::SoundID::drumTangku},
    {core::SoundID::drumTanTan(), api::SoundID::drumTanTan},
    {core::SoundID::drumTaphon(), api::SoundID::drumTaphon},
    {core::SoundID::drumTar(), api::SoundID::drumTar},
    {core::SoundID::drumTasha(), api::SoundID::drumTasha},
    {core::SoundID::drumTenorDrum(), api::SoundID::drumTenorDrum},
    {core::SoundID::drumTeponaxtli(), api::SoundID::drumTeponaxtli},
    {core::SoundID::drumThavil(), api::SoundID::drumThavil},
    {core::SoundID::drumTheBox(), api::SoundID::drumTheBox},
    {core::SoundID::drumTimbale(), api::SoundID::drumTimbale},
    {core::SoundID::drumTimpani(), api::SoundID::drumTimpani},
    {core::SoundID::drumTinaja(), api::SoundID::drumTinaja},
    {core::SoundID::drumToere(), api::SoundID::drumToere},
    {core::SoundID::drumTombak(), api::SoundID::drumTombak},
    {core::SoundID::drumTomTom(), api::SoundID::drumTomTom},
    {core::SoundID::drumTomTomSynth(), api::SoundID::drumTomTomSynth},
    {core::SoundID::drumTsuzumi(), api::SoundID::drumTsuzumi},
    {core::SoundID::drumTumbak(), api::SoundID::drumTumbak},
    {core::SoundID::drumUchiwaDaiko(), api::SoundID::drumUchiwaDaiko},
    {core::SoundID::drumUdaku(), api::SoundID::drumUdaku},
    {core::SoundID::drumUdu(), api::SoundID::drumUdu},
    {core::SoundID::drumZarb(), api::SoundID::drumZarb},
    {core::SoundID::effectAeolianHarp(), api::SoundID::effectAeolianHarp},
    {core::SoundID::effectAirHorn(), api::SoundID::effectAirHorn},
    {core::SoundID::effectApplause(), api::SoundID::effectApplause},
    {core::SoundID::effectBassStringSlap(), api::SoundID::effectBassStringSlap},
    {core::SoundID::effectBird(), api::SoundID::effectBird},
    {core::SoundID::effectBirdNightingale(), api::SoundID::effectBirdNightingale},
    {core::SoundID::effectBirdTweet(), api::SoundID::effectBirdTweet},
    {core::SoundID::effectBreath(), api::SoundID::effectBreath},
    {core::SoundID::effectBubble(), api::SoundID::effectBubble},
    {core::SoundID::effectBullroarer(), api::SoundID::effectBullroarer},
    {core::SoundID::effectBurst(), api::SoundID::effectBurst},
    {core::SoundID::effectCar(), api::SoundID::effectCar},
    {core::SoundID::effectCarCrash(), api::SoundID::effectCarCrash},
    {core::SoundID::effectCarEngine(), api::SoundID::effectCarEngine},
    {core::SoundID::effectCarPass(), api::SoundID::effectCarPass},
    {core::SoundID::effectCarStop(), api::SoundID::effectCarStop},
    {core::SoundID::effectCrickets(), api::SoundID::effectCrickets},
    {core::SoundID::effectDog(), api::SoundID::effectDog},
    {core::SoundID::effectDoorCreak(), api::SoundID::effectDoorCreak},
    {core::SoundID::effectDoorSlam(), api::SoundID::effectDoorSlam},
    {core::SoundID::effectExplosion(), api::SoundID::effectExplosion},
    {core::SoundID::effectFluteKeyClick(), api::SoundID::effectFluteKeyClick},
    {core::SoundID::effectFootsteps(), api::SoundID::effectFootsteps},
    {core::SoundID::effectFrogs(), api::SoundID::effectFrogs},
    {core::SoundID::effectGuitarCutting(), api::SoundID::effectGuitarCutting},
    {core::SoundID::effectGuitarFret(), api::SoundID::effectGuitarFret},
    {core::SoundID::effectGunshot(), api::SoundID::effectGunshot},
    {core::SoundID::effectHandClap(), api::SoundID::effectHandClap},
    {core::SoundID::effectHeartbeat(), api::SoundID::effectHeartbeat},
    {core::SoundID::effectHelicopter(), api::SoundID::effectHelicopter},
    {core::SoundID::effectHighQ(), api::SoundID::effectHighQ},
    {core::SoundID::effectHorseGallop(), api::SoundID::effectHorseGallop},
    {core::SoundID::effectJetPlane(), api::SoundID::effectJetPlane},
    {core::SoundID::effectLaserGun(), api::SoundID::effectLaserGun},
    {core::SoundID::effectLaugh(), api::SoundID::effectLaugh},
    {core::SoundID::effectLionsRoar(), api::SoundID::effectLionsRoar},
    {core::SoundID::effectMachineGun(), api::SoundID::effectMachineGun},
    {core::SoundID::effectMarchingMachine(), api::SoundID::effectMarchingMachine},
    {core::SoundID::effectMetronomeBell(), api::SoundID::effectMetronomeBell},
    {core::SoundID::effectMetronomeClick(), api::SoundID::effectMetronomeClick},
    {core::SoundID::effectPat(), api::SoundID::effectPat},
    {core::SoundID::effectPunch(), api::SoundID::effectPunch},
    {core::SoundID::effectRain(), api::SoundID::effectRain},
    {core::SoundID::effectScratch(), api::SoundID::effectScratch},
    {core::SoundID::effectScream(), api::SoundID::effectScream},
    {core::SoundID::effectSeashore(), api::SoundID::effectSeashore},
    {core::SoundID::effectSiren(), api::SoundID::effectSiren},
    {core::SoundID::effectSlap(), api::SoundID::effectSlap},
    {core::SoundID::effectSnap(), api::SoundID::effectSnap},
    {core::SoundID::effectStamp(), api::SoundID::effectStamp},
    {core::SoundID::effectStarship(), api::SoundID::effectStarship},
    {core::SoundID::effectStream(), api::SoundID::effectStream},
    {core::SoundID::effectTelephoneRing(), api::SoundID::effectTelephoneRing},
    {core::SoundID::effectThunder(), api::SoundID::effectThunder},
    {core::SoundID::effectTrain(), api::SoundID::effectTrain},
    {core::SoundID::effectTrashCan(), api::SoundID::effectTrashCan},
    {core::SoundID::effectWhip(), api::SoundID::effectWhip},
    {core::SoundID::effectWhistle(), api::SoundID::effectWhistle},
    {core::SoundID::effectWhistleMouthSiren(), api::SoundID::effectWhistleMouthSiren},
    {core::SoundID::effectWhistlePolice(), api::SoundID::effectWhistlePolice},
    {core::SoundID::effectWhistleSlide(), api::SoundID::effectWhistleSlide},
    {core::SoundID::effectWhistleTrain(), api::SoundID::effectWhistleTrain},
    {core::SoundID::effectWind(), api::SoundID::effectWind},
    {core::SoundID::keyboardAccordion(), api::SoundID::keyboardAccordion},
    {core::SoundID::keyboardBandoneon(), api::SoundID::keyboardBandoneon},
    {core::SoundID::keyboardCelesta(), api::SoundID::keyboardCelesta},
    {core::SoundID::keyboardClavichord(), api::SoundID::keyboardClavichord},
    {core::SoundID::keyboardClavichordSynth(), api::SoundID::keyboardClavichordSynth},
    {core::SoundID::keyboardConcertina(), api::SoundID::keyboardConcertina},
    {core::SoundID::keyboardFortepiano(), api::SoundID::keyboardFortepiano},
    {core::SoundID::keyboardHarmonium(), api::SoundID::keyboardHarmonium},
    {core::SoundID::keyboardHarpsichord(), api::SoundID::keyboardHarpsichord},
    {core::SoundID::keyboardOndesMartenot(), api::SoundID::keyboardOndesMartenot},
    {core::SoundID::keyboardOrgan(), api::SoundID::keyboardOrgan},
    {core::SoundID::keyboardOrganDrawbar(), api::SoundID::keyboardOrganDrawbar},
    {core::SoundID::keyboardOrganPercussive(), api::SoundID::keyboardOrganPercussive},
    {core::SoundID::keyboardOrganPipe(), api::SoundID::keyboardOrganPipe},
    {core::SoundID::keyboardOrganReed(), api::SoundID::keyboardOrganReed},
    {core::SoundID::keyboardOrganRotary(), api::SoundID::keyboardOrganRotary},
    {core::SoundID::keyboardPiano(), api::SoundID::keyboardPiano},
    {core::SoundID::keyboardPianoElectric(), api::SoundID::keyboardPianoElectric},
    {core::SoundID::keyboardPianoGrand(), api::SoundID::keyboardPianoGrand},
    {core::SoundID::keyboardPianoHonkyTonk(), api::SoundID::keyboardPianoHonkyTonk},
    {core::SoundID::keyboardPianoPrepared(), api::SoundID::keyboardPianoPrepared},
    {core::SoundID::keyboardPianoToy(), api::SoundID::keyboardPianoToy},
    {core::SoundID::keyboardPianoUpright(), api::SoundID::keyboardPianoUpright},
    {core::SoundID::keyboardVirginal(), api::SoundID::keyboardVirginal},
    {core::SoundID::metalAdodo(), api::SoundID::metalAdodo},
    {core::SoundID::metalAnvil(), api::SoundID::metalAnvil},
    {core::SoundID::metalBabendil(), api::SoundID::metalBabendil},
    {core::SoundID::metalBellsAgogo(), api::SoundID::metalBellsAgogo},
    {core::SoundID::metalBellsAlmglocken(), api::SoundID::metalBellsAlmglocken},
    {core::SoundID::metalBellsBellPlate(), api::SoundID::metalBellsBellPlate},
    {core::SoundID::metalBellsBellTree(), api::SoundID::metalBellsBellTree},
    {core::SoundID::metalBellsCarillon(), api::SoundID::metalBellsCarillon},
    {core::SoundID::metalBellsChimes(), api::SoundID::metalBellsChimes},
    {core::SoundID::metalBellsChimta(), api::SoundID::metalBellsChimta},
    {core::SoundID::metalBellsChippli(), api::SoundID::metalBellsChippli},
    {core::SoundID::metalBellsChurch(), api::SoundID::metalBellsChurch},
    {core::SoundID::metalBellsCowbell(), api::SoundID::metalBellsCowbell},
    {core::SoundID::metalBellsDawuro(), api::SoundID::metalBellsDawuro},
    {core::SoundID::metalBellsGankokwe(), api::SoundID::metalBellsGankokwe},
    {core::SoundID::metalBellsGhungroo(), api::SoundID::metalBellsGhungroo},
    {core::SoundID::metalBellsHatheli(), api::SoundID::metalBellsHatheli},
    {core::SoundID::metalBellsJingleBell(), api::SoundID::metalBellsJingleBell},
    {core::SoundID::metalBellsKhartal(), api::SoundID::metalBellsKhartal},
    {core::SoundID::metalBellsMarkTree(), api::SoundID::metalBellsMarkTree},
    {core::SoundID::metalBellsSistrum(), api::SoundID::metalBellsSistrum},
    {core::SoundID::metalBellsSleighBells(), api::SoundID::metalBellsSleighBells},
    {core::SoundID::metalBellsTemple(), api::SoundID::metalBellsTemple},
    {core::SoundID::metalBellsTibetan(), api::SoundID::metalBellsTibetan},
    {core::SoundID::metalBellsTinklebell(), api::SoundID::metalBellsTinklebell},
    {core::SoundID::metalBellsTrychel(), api::SoundID::metalBellsTrychel},
    {core::SoundID::metalBellsWindChimes(), api::SoundID::metalBellsWindChimes},
    {core::SoundID::metalBellsZills(), api::SoundID::metalBellsZills},
    {core::SoundID::metalBerimbau(), api::SoundID::metalBerimbau},
    {core::SoundID::metalBrakeDrums(), api::SoundID::metalBrakeDrums},
    {core::SoundID::metalCrotales(), api::SoundID::metalCrotales},
    {core::SoundID::metalCymbalBo(), api::SoundID::metalCymbalBo},
    {core::SoundID::metalCymbalCengCeng(), api::SoundID::metalCymbalCengCeng},
    {core::SoundID::metalCymbalChabara(), api::SoundID::metalCymbalChabara},
    {core::SoundID::metalCymbalChinese(), api::SoundID::metalCymbalChinese},
    {core::SoundID::metalCymbalChing(), api::SoundID::metalCymbalChing},
    {core::SoundID::metalCymbalClash(), api::SoundID::metalCymbalClash},
    {core::SoundID::metalCymbalCrash(), api::SoundID::metalCymbalCrash},
    {core::SoundID::metalCymbalFinger(), api::SoundID::metalCymbalFinger},
    {core::SoundID::metalCymbalHand(), api::SoundID::metalCymbalHand},
    {core::SoundID::metalCymbalKesi(), api::SoundID::metalCymbalKesi},
    {core::SoundID::metalCymbalManjeera(), api::SoundID::metalCymbalManjeera},
    {core::SoundID::metalCymbalReverse(), api::SoundID::metalCymbalReverse},
    {core::SoundID::metalCymbalRide(), api::SoundID::metalCymbalRide},
    {core::SoundID::metalCymbalSizzle(), api::SoundID::metalCymbalSizzle},
    {core::SoundID::metalCymbalSplash(), api::SoundID::metalCymbalSplash},
    {core::SoundID::metalCymbalSuspended(), api::SoundID::metalCymbalSuspended},
    {core::SoundID::metalCymbalTebyoshi(), api::SoundID::metalCymbalTebyoshi},
    {core::SoundID::metalCymbalTibetan(), api::SoundID::metalCymbalTibetan},
    {core::SoundID::metalCymbalTingsha(), api::SoundID::metalCymbalTingsha},
    {core::SoundID::metalFlexatone(), api::SoundID::metalFlexatone},
    {core::SoundID::metalGong(), api::SoundID::metalGong},
    {core::SoundID::metalGongAgeng(), api::SoundID::metalGongAgeng},
    {core::SoundID::metalGongAgung(), api::SoundID::metalGongAgung},
    {core::SoundID::metalGongChanchiki(), api::SoundID::metalGongChanchiki},
    {core::SoundID::metalGongChinese(), api::SoundID::metalGongChinese},
    {core::SoundID::metalGongGandingan(), api::SoundID::metalGongGandingan},
    {core::SoundID::metalGongKempul(), api::SoundID::metalGongKempul},
    {core::SoundID::metalGongKempyang(), api::SoundID::metalGongKempyang},
    {core::SoundID::metalGongKetuk(), api::SoundID::metalGongKetuk},
    {core::SoundID::metalGongKkwenggwari(), api::SoundID::metalGongKkwenggwari},
    {core::SoundID::metalGongLuo(), api::SoundID::metalGongLuo},
    {core::SoundID::metalGongSinging(), api::SoundID::metalGongSinging},
    {core::SoundID::metalGongThai(), api::SoundID::metalGongThai},
    {core::SoundID::metalGuira(), api::SoundID::metalGuira},
    {core::SoundID::metalHang(), api::SoundID::metalHang},
    {core::SoundID::metalHiHat(), api::SoundID::metalHiHat},
    {core::SoundID::metalJawHarp(), api::SoundID::metalJawHarp},
    {core::SoundID::metalKengong(), api::SoundID::metalKengong},
    {core::SoundID::metalMurchang(), api::SoundID::metalMurchang},
    {core::SoundID::metalMusicalSaw(), api::SoundID::metalMusicalSaw},
    {core::SoundID::metalSingingBowl(), api::SoundID::metalSingingBowl},
    {core::SoundID::metalSpoons(), api::SoundID::metalSpoons},
    {core::SoundID::metalSteelDrums(), api::SoundID::metalSteelDrums},
    {core::SoundID::metalTamtam(), api::SoundID::metalTamtam},
    {core::SoundID::metalThundersheet(), api::SoundID::metalThundersheet},
    {core::SoundID::metalTriangle(), api::SoundID::metalTriangle},
    {core::SoundID::metalWashboard(), api::SoundID::metalWashboard},
    {core::SoundID::pitchedPercussionAngklung(), api::SoundID::pitchedPercussionAngklung},
    {core::SoundID::pitchedPercussionBalafon(), api::SoundID::pitchedPercussionBalafon},
    {core::SoundID::pitchedPercussionBellLyre(), api::SoundID::pitchedPercussionBellLyre},
    {core::SoundID::pitchedPercussionBells(), api::SoundID::pitchedPercussionBells},
    {core::SoundID::pitchedPercussionBianqing(), api::SoundID::pitchedPercussionBianqing},
    {core::SoundID::pitchedPercussionBianzhong(), api::SoundID::pitchedPercussionBianzhong},
    {core::SoundID::pitchedPercussionBonang(), api::SoundID::pitchedPercussionBonang},
    {core::SoundID::pitchedPercussionCimbalom(), api::SoundID::pitchedPercussionCimbalom},
    {core::SoundID::pitchedPercussionCrystalGlasses(), api::SoundID::pitchedPercussionCrystalGlasses},
    {core::SoundID::pitchedPercussionDanTamThapLuc(), api::SoundID::pitchedPercussionDanTamThapLuc},
    {core::SoundID::pitchedPercussionFangxiang(), api::SoundID::pitchedPercussionFangxiang},
    {core::SoundID::pitchedPercussionGandinganAKayo(), api::SoundID::pitchedPercussionGandinganAKayo},
    {core::SoundID::pitchedPercussionGangsa(), api::SoundID::pitchedPercussionGangsa},
    {core::SoundID::pitchedPercussionGender(), api::SoundID::pitchedPercussionGender},
    {core::SoundID::pitchedPercussionGiying(), api::SoundID::pitchedPercussionGiying},
    {core::SoundID::pitchedPercussionGlassHarmonica(), api::SoundID::pitchedPercussionGlassHarmonica},
    {core::SoundID::pitchedPercussionGlockenspiel(), api::SoundID::pitchedPercussionGlockenspiel},
    {core::SoundID::pitchedPercussionGlockenspielAlto(), api::SoundID::pitchedPercussionGlockenspielAlto},
    {core::SoundID::pitchedPercussionGlockenspielSoprano(), api::SoundID::pitchedPercussionGlockenspielSoprano},
    {core::SoundID::pitchedPercussionGyil(), api::SoundID::pitchedPercussionGyil},
    {core::SoundID::pitchedPercussionHammerDulcimer(), api::SoundID::pitchedPercussionHammerDulcimer},
    {core::SoundID::pitchedPercussionHandbells(), api::SoundID::pitchedPercussionHandbells},
    {core::SoundID::pitchedPercussionHandchimes(), api::SoundID::pitchedPercussionHandchimes},
    {core::SoundID::pitchedPercussionKalimba(), api::SoundID::pitchedPercussionKalimba},
    {core::SoundID::pitchedPercussionKantil(), api::SoundID::pitchedPercussionKantil},
    {core::SoundID::pitchedPercussionKhim(), api::SoundID::pitchedPercussionKhim},
    {core::SoundID::pitchedPercussionKulintang(), api::SoundID::pitchedPercussionKulintang},
    {core::SoundID::pitchedPercussionKulintangAKayo(), api::SoundID::pitchedPercussionKulintangAKayo},
    {core::SoundID::pitchedPercussionKulintangATiniok(), api::SoundID::pitchedPercussionKulintangATiniok},
    {core::SoundID::pitchedPercussionLikembe(), api::SoundID::pitchedPercussionLikembe},
    {core::SoundID::pitchedPercussionLuntang(), api::SoundID::pitchedPercussionLuntang},
    {core::SoundID::pitchedPercussionMarimba(), api::SoundID::pitchedPercussionMarimba},
    {core::SoundID::pitchedPercussionMarimbaBass(), api::SoundID::pitchedPercussionMarimbaBass},
    {core::SoundID::pitchedPercussionMbira(), api::SoundID::pitchedPercussionMbira},
    {core::SoundID::pitchedPercussionMbiraArray(), api::SoundID::pitchedPercussionMbiraArray},
    {core::SoundID::pitchedPercussionMetallophone(), api::SoundID::pitchedPercussionMetallophone},
    {core::SoundID::pitchedPercussionMetallophoneAlto(), api::SoundID::pitchedPercussionMetallophoneAlto},
    {core::SoundID::pitchedPercussionMetallophoneBass(), api::SoundID::pitchedPercussionMetallophoneBass},
    {core::SoundID::pitchedPercussionMetallophoneSoprano(), api::SoundID::pitchedPercussionMetallophoneSoprano},
    {core::SoundID::pitchedPercussionMusicBox(), api::SoundID::pitchedPercussionMusicBox},
    {core::SoundID::pitchedPercussionPelogPanerus(), api::SoundID::pitchedPercussionPelogPanerus},
    {core::SoundID::pitchedPercussionPemade(), api::SoundID::pitchedPercussionPemade},
    {core::SoundID::pitchedPercussionPenyacah(), api::SoundID::pitchedPercussionPenyacah},
    {core::SoundID::pitchedPercussionRanatEk(), api::SoundID::pitchedPercussionRanatEk},
    {core::SoundID::pitchedPercussionRanatEkLek(), api::SoundID::pitchedPercussionRanatEkLek},
    {core::SoundID::pitchedPercussionRanatThum(), api::SoundID::pitchedPercussionRanatThum},
    {core::SoundID::pitchedPercussionRanatThumLek(), api::SoundID::pitchedPercussionRanatThumLek},
    {core::SoundID::pitchedPercussionReyong(), api::SoundID::pitchedPercussionReyong},
    {core::SoundID::pitchedPercussionSanza(), api::SoundID::pitchedPercussionSanza},
    {core::SoundID::pitchedPercussionSaronBarung(), api::SoundID::pitchedPercussionSaronBarung},
    {core::SoundID::pitchedPercussionSaronDemong(), api::SoundID::pitchedPercussionSaronDemong},
    {core::SoundID::pitchedPercussionSaronPanerus(), api::SoundID::pitchedPercussionSaronPanerus},
    {core::SoundID::pitchedPercussionSlendroPanerus(), api::SoundID::pitchedPercussionSlendroPanerus},
    {core::SoundID::pitchedPercussionSlentem(), api::SoundID::pitchedPercussionSlentem},
    {core::SoundID::pitchedPercussionTsymbaly(), api::SoundID::pitchedPercussionTsymbaly},
    {core::SoundID::pitchedPercussionTubes(), api::SoundID::pitchedPercussionTubes},
    {core::SoundID::pitchedPercussionTubularBells(), api::SoundID::pitchedPercussionTubularBells},
    {core::SoundID::pitchedPercussionVibraphone(), api::SoundID::pitchedPercussionVibraphone},
    {core::SoundID::pitchedPercussionXylophone(), api::SoundID::pitchedPercussionXylophone},
    {core::SoundID::pitchedPercussionXylophoneAlto(), api::SoundID::pitchedPercussionXylophoneAlto},
    {core::SoundID::pitchedPercussionXylophoneBass(), api::SoundID::pitchedPercussionXylophoneBass},
    {core::SoundID::pitchedPercussionXylophoneSoprano(), api::SoundID::pitchedPercussionXylophoneSoprano},
    {core::SoundID::pitchedPercussionXylorimba(), api::SoundID::pitchedPercussionXylorimba},
    {core::SoundID::pitchedPercussionYangqin(), api::SoundID::pitchedPercussionYangqin},
    {core::SoundID::pluckArchlute(), api::SoundID::pluckArchlute},
    {core::SoundID::pluckAutoharp(), api::SoundID::pluckAutoharp},
    {core::SoundID::pluckBaglama(), api::SoundID::pluckBaglama},
    {core::SoundID::pluckBajo(), api::SoundID::pluckBajo},
    {core::SoundID::pluckBalalaika(), api::SoundID::pluckBalalaika},
    {core::SoundID::pluckBalalaikaAlto(), api::SoundID::pluckBalalaikaAlto},
    {core::SoundID::pluckBalalaikaBass(), api::SoundID::pluckBalalaikaBass},
    {core::SoundID::pluckBalalaikaContrabass(), api::SoundID::pluckBalalaikaContrabass},
    {core::SoundID::pluckBalalaikaPiccolo(), api::SoundID::pluckBalalaikaPiccolo},
    {core::SoundID::pluckBalalaikaPrima(), api::SoundID::pluckBalalaikaPrima},
    {core::SoundID::pluckBalalaikaSecunda(), api::SoundID::pluckBalalaikaSecunda},
    {core::SoundID::pluckBandola(), api::SoundID::pluckBandola},
    {core::SoundID::pluckBandura(), api::SoundID::pluckBandura},
    {core::SoundID::pluckBandurria(), api::SoundID::pluckBandurria},
    {core::SoundID::pluckBanjo(), api::SoundID::pluckBanjo},
    {core::SoundID::pluckBanjoTenor(), api::SoundID::pluckBanjoTenor},
    {core::SoundID::pluckBanjolele(), api::SoundID::pluckBanjolele},
    {core::SoundID::pluckBarbat(), api::SoundID::pluckBarbat},
    {core::SoundID::pluckBass(), api::SoundID::pluckBass},
    {core::SoundID::pluckBassAcoustic(), api::SoundID::pluckBassAcoustic},
    {core::SoundID::pluckBassBolon(), api::SoundID::pluckBassBolon},
    {core::SoundID::pluckBassElectric(), api::SoundID::pluckBassElectric},
    {core::SoundID::pluckBassFretless(), api::SoundID::pluckBassFretless},
    {core::SoundID::pluckBassGuitarron(), api::SoundID::pluckBassGuitarron},
    {core::SoundID::pluckBassSynth(), api::SoundID::pluckBassSynth},
    {core::SoundID::pluckBassSynthLead(), api::SoundID::pluckBassSynthLead},
    {core::SoundID::pluckBassWashtub(), api::SoundID::pluckBassWashtub},
    {core::SoundID::pluckBassWhamola(), api::SoundID::pluckBassWhamola},
    {core::SoundID::pluckBegena(), api::SoundID::pluckBegena},
    {core::SoundID::pluckBiwa(), api::SoundID::pluckBiwa},
    {core::SoundID::pluckBordonua(), api::SoundID::pluckBordonua},
    {core::SoundID::pluckBouzouki(), api::SoundID::pluckBouzouki},
    {core::SoundID::pluckBouzoukiIrish(), api::SoundID::pluckBouzoukiIrish},
    {core::SoundID::pluckCavaquinho(), api::SoundID::pluckCavaquinho},
    {core::SoundID::pluckCelticHarp(), api::SoundID::pluckCelticHarp},
    {core::SoundID::pluckCharango(), api::SoundID::pluckCharango},
    {core::SoundID::pluckChitarraBattente(), api::SoundID::pluckChitarraBattente},
    {core::SoundID::pluckCithara(), api::SoundID::pluckCithara},
    {core::SoundID::pluckCittern(), api::SoundID::pluckCittern},
    {core::SoundID::pluckCuatro(), api::SoundID::pluckCuatro},
    {core::SoundID::pluckDanBau(), api::SoundID::pluckDanBau},
    {core::SoundID::pluckDanNguyet(), api::SoundID::pluckDanNguyet},
    {core::SoundID::pluckDanTranh(), api::SoundID::pluckDanTranh},
    {core::SoundID::pluckDanTyBa(), api::SoundID::pluckDanTyBa},
    {core::SoundID::pluckDiddleyBow(), api::SoundID::pluckDiddleyBow},
    {core::SoundID::pluckDomra(), api::SoundID::pluckDomra},
    {core::SoundID::pluckDomu(), api::SoundID::pluckDomu},
    {core::SoundID::pluckDulcimer(), api::SoundID::pluckDulcimer},
    {core::SoundID::pluckDutar(), api::SoundID::pluckDutar},
    {core::SoundID::pluckDuxianqin(), api::SoundID::pluckDuxianqin},
    {core::SoundID::pluckEktara(), api::SoundID::pluckEktara},
    {core::SoundID::pluckGeomungo(), api::SoundID::pluckGeomungo},
    {core::SoundID::pluckGottuvadhyam(), api::SoundID::pluckGottuvadhyam},
    {core::SoundID::pluckGuitar(), api::SoundID::pluckGuitar},
    {core::SoundID::pluckGuitarAcoustic(), api::SoundID::pluckGuitarAcoustic},
    {core::SoundID::pluckGuitarElectric(), api::SoundID::pluckGuitarElectric},
    {core::SoundID::pluckGuitarNylonString(), api::SoundID::pluckGuitarNylonString},
    {core::SoundID::pluckGuitarPedalSteel(), api::SoundID::pluckGuitarPedalSteel},
    {core::SoundID::pluckGuitarPortuguese(), api::SoundID::pluckGuitarPortuguese},
    {core::SoundID::pluckGuitarRequinto(), api::SoundID::pluckGuitarRequinto},
    {core::SoundID::pluckGuitarResonator(), api::SoundID::pluckGuitarResonator},
    {core::SoundID::pluckGuitarSteelString(), api::SoundID::pluckGuitarSteelString},
    {core::SoundID::pluckGuitjo(), api::SoundID::pluckGuitjo},
    {core::SoundID::pluckGuitjoDoubleNeck(), api::SoundID::pluckGuitjoDoubleNeck},
    {core::SoundID::pluckGuqin(), api::SoundID::pluckGuqin},
    {core::SoundID::pluckGuzheng(), api::SoundID::pluckGuzheng},
    {core::SoundID::pluckGuzhengChoazhou(), api::SoundID::pluckGuzhengChoazhou},
    {core::SoundID::pluckHarp(), api::SoundID::pluckHarp},
    {core::SoundID::pluckHarpGuitar(), api::SoundID::pluckHarpGuitar},
    {core::SoundID::pluckHuapanguera(), api::SoundID::pluckHuapanguera},
    {core::SoundID::pluckJaranaHuasteca(), api::SoundID::pluckJaranaHuasteca},
    {core::SoundID::pluckJaranaJarocha(), api::SoundID::pluckJaranaJarocha},
    {core::SoundID::pluckJaranaJarochaMosquito(), api::SoundID::pluckJaranaJarochaMosquito},
    {core::SoundID::pluckJaranaJarochaPrimera(), api::SoundID::pluckJaranaJarochaPrimera},
    {core::SoundID::pluckJaranaJarochaSegunda(), api::SoundID::pluckJaranaJarochaSegunda},
    {core::SoundID::pluckJaranaJarochaTercera(), api::SoundID::pluckJaranaJarochaTercera},
    {core::SoundID::pluckKabosy(), api::SoundID::pluckKabosy},
    {core::SoundID::pluckKantele(), api::SoundID::pluckKantele},
    {core::SoundID::pluckKanun(), api::SoundID::pluckKanun},
    {core::SoundID::pluckKayagum(), api::SoundID::pluckKayagum},
    {core::SoundID::pluckKobza(), api::SoundID::pluckKobza},
    {core::SoundID::pluckKomuz(), api::SoundID::pluckKomuz},
    {core::SoundID::pluckKora(), api::SoundID::pluckKora},
    {core::SoundID::pluckKoto(), api::SoundID::pluckKoto},
    {core::SoundID::pluckKutiyapi(), api::SoundID::pluckKutiyapi},
    {core::SoundID::pluckLangeleik(), api::SoundID::pluckLangeleik},
    {core::SoundID::pluckLaud(), api::SoundID::pluckLaud},
    {core::SoundID::pluckLute(), api::SoundID::pluckLute},
    {core::SoundID::pluckLyre(), api::SoundID::pluckLyre},
    {core::SoundID::pluckMandobass(), api::SoundID::pluckMandobass},
    {core::SoundID::pluckMandocello(), api::SoundID::pluckMandocello},
    {core::SoundID::pluckMandola(), api::SoundID::pluckMandola},
    {core::SoundID::pluckMandolin(), api::SoundID::pluckMandolin},
    {core::SoundID::pluckMandolinOctave(), api::SoundID::pluckMandolinOctave},
    {core::SoundID::pluckMandora(), api::SoundID::pluckMandora},
    {core::SoundID::pluckMandore(), api::SoundID::pluckMandore},
    {core::SoundID::pluckMarovany(), api::SoundID::pluckMarovany},
    {core::SoundID::pluckMusicalBow(), api::SoundID::pluckMusicalBow},
    {core::SoundID::pluckNgoni(), api::SoundID::pluckNgoni},
    {core::SoundID::pluckOud(), api::SoundID::pluckOud},
    {core::SoundID::pluckPipa(), api::SoundID::pluckPipa},
    {core::SoundID::pluckPsaltery(), api::SoundID::pluckPsaltery},
    {core::SoundID::pluckRuan(), api::SoundID::pluckRuan},
    {core::SoundID::pluckSallaneh(), api::SoundID::pluckSallaneh},
    {core::SoundID::pluckSanshin(), api::SoundID::pluckSanshin},
    {core::SoundID::pluckSantoor(), api::SoundID::pluckSantoor},
    {core::SoundID::pluckSanxian(), api::SoundID::pluckSanxian},
    {core::SoundID::pluckSarod(), api::SoundID::pluckSarod},
    {core::SoundID::pluckSaung(), api::SoundID::pluckSaung},
    {core::SoundID::pluckSaz(), api::SoundID::pluckSaz},
    {core::SoundID::pluckSe(), api::SoundID::pluckSe},
    {core::SoundID::pluckSetar(), api::SoundID::pluckSetar},
    {core::SoundID::pluckShamisen(), api::SoundID::pluckShamisen},
    {core::SoundID::pluckSitar(), api::SoundID::pluckSitar},
    {core::SoundID::pluckSynth(), api::SoundID::pluckSynth},
    {core::SoundID::pluckSynthCharang(), api::SoundID::pluckSynthCharang},
    {core::SoundID::pluckSynthChiff(), api::SoundID::pluckSynthChiff},
    {core::SoundID::pluckSynthStick(), api::SoundID::pluckSynthStick},
    {core::SoundID::pluckTambura(), api::SoundID::pluckTambura},
    {core::SoundID::pluckTamburaBulgarian(), api::SoundID::pluckTamburaBulgarian},
    {core::SoundID::pluckTamburaFemale(), api::SoundID::pluckTamburaFemale},
    {core::SoundID::pluckTamburaMale(), api::SoundID::pluckTamburaMale},
    {core::SoundID::pluckTar(), api::SoundID::pluckTar},
    {core::SoundID::pluckTheorbo(), api::SoundID::pluckTheorbo},
    {core::SoundID::pluckTimple(), api::SoundID::pluckTimple},
    {core::SoundID::pluckTiple(), api::SoundID::pluckTiple},
    {core::SoundID::pluckTres(), api::SoundID::pluckTres},
    {core::SoundID::pluckUkulele(), api::SoundID::pluckUkulele},
    {core::SoundID::pluckUkuleleTenor(), api::SoundID::pluckUkuleleTenor},
    {core::SoundID::pluckValiha(), api::SoundID::pluckValiha},
    {core::SoundID::pluckVeena(), api::SoundID::pluckVeena},
    {core::SoundID::pluckVeenaMohan(), api::SoundID::pluckVeenaMohan},
    {core::SoundID::pluckVeenaRudra(), api::SoundID::pluckVeenaRudra},
    {core::SoundID::pluckVeenaVichitra(), api::SoundID::pluckVeenaVichitra},
    {core::SoundID::pluckVihuela(), api::SoundID::pluckVihuela},
    {core::SoundID::pluckVihuelaMexican(), api::SoundID::pluckVihuelaMexican},
    {core::SoundID::pluckXalam(), api::SoundID::pluckXalam},
    {core::SoundID::pluckYueqin(), api::SoundID::pluckYueqin},
    {core::SoundID::pluckZither(), api::SoundID::pluckZither},
    {core::SoundID::pluckZitherOvertone(), api::SoundID::pluckZitherOvertone},
    {core::SoundID::rattleAfoxe(), api::SoundID::rattleAfoxe},
    {core::SoundID::rattleBirds(), api::SoundID::rattleBirds},
    {core::SoundID::rattleCabasa(), api::SoundID::rattleCabasa},
    {core::SoundID::rattleCaxixi(), api::SoundID::rattleCaxixi},
    {core::SoundID::rattleCog(), api::SoundID::rattleCog},
    {core::SoundID::rattleGanza(), api::SoundID::rattleGanza},
    {core::SoundID::rattleHosho(), api::SoundID::rattleHosho},
    {core::SoundID::rattleJawbone(), api::SoundID::rattleJawbone},
    {core::SoundID::rattleKayamba(), api::SoundID::rattleKayamba},
    {core::SoundID::rattleKpokoKpoko(), api::SoundID::rattleKpokoKpoko},
    {core::SoundID::rattleLavaStones(), api::SoundID::rattleLavaStones},
    {core::SoundID::rattleMaraca(), api::SoundID::rattleMaraca},
    {core::SoundID::rattleRainStick(), api::SoundID::rattleRainStick},
    {core::SoundID::rattleRatchet(), api::SoundID::rattleRatchet},
    {core::SoundID::rattleRattle(), api::SoundID::rattleRattle},
    {core::SoundID::rattleShaker(), api::SoundID::rattleShaker},
    {core::SoundID::rattleShakerEgg(), api::SoundID::rattleShakerEgg},
    {core::SoundID::rattleShekere(), api::SoundID::rattleShekere},
    {core::SoundID::rattleSistre(), api::SoundID::rattleSistre},
    {core::SoundID::rattleTelevi(), api::SoundID::rattleTelevi},
    {core::SoundID::rattleVibraslap(), api::SoundID::rattleVibraslap},
    {core::SoundID::rattleWasembe(), api::SoundID::rattleWasembe},
    {core::SoundID::stringsAjaeng(), api::SoundID::stringsAjaeng},
    {core::SoundID::stringsArpeggione(), api::SoundID::stringsArpeggione},
    {core::SoundID::stringsBaryton(), api::SoundID::stringsBaryton},
    {core::SoundID::stringsCello(), api::SoundID::stringsCello},
    {core::SoundID::stringsCelloPiccolo(), api::SoundID::stringsCelloPiccolo},
    {core::SoundID::stringsContrabass(), api::SoundID::stringsContrabass},
    {core::SoundID::stringsCrwth(), api::SoundID::stringsCrwth},
    {core::SoundID::stringsDanGao(), api::SoundID::stringsDanGao},
    {core::SoundID::stringsDihu(), api::SoundID::stringsDihu},
    {core::SoundID::stringsErhu(), api::SoundID::stringsErhu},
    {core::SoundID::stringsErxian(), api::SoundID::stringsErxian},
    {core::SoundID::stringsEsraj(), api::SoundID::stringsEsraj},
    {core::SoundID::stringsFiddle(), api::SoundID::stringsFiddle},
    {core::SoundID::stringsFiddleHardanger(), api::SoundID::stringsFiddleHardanger},
    {core::SoundID::stringsGadulka(), api::SoundID::stringsGadulka},
    {core::SoundID::stringsGaohu(), api::SoundID::stringsGaohu},
    {core::SoundID::stringsGehu(), api::SoundID::stringsGehu},
    {core::SoundID::stringsGroup(), api::SoundID::stringsGroup},
    {core::SoundID::stringsGroupSynth(), api::SoundID::stringsGroupSynth},
    {core::SoundID::stringsHaegeum(), api::SoundID::stringsHaegeum},
    {core::SoundID::stringsHurdyGurdy(), api::SoundID::stringsHurdyGurdy},
    {core::SoundID::stringsIgil(), api::SoundID::stringsIgil},
    {core::SoundID::stringsKamancha(), api::SoundID::stringsKamancha},
    {core::SoundID::stringsKokyu(), api::SoundID::stringsKokyu},
    {core::SoundID::stringsLaruan(), api::SoundID::stringsLaruan},
    {core::SoundID::stringsLeiqin(), api::SoundID::stringsLeiqin},
    {core::SoundID::stringsLirone(), api::SoundID::stringsLirone},
    {core::SoundID::stringsLyraByzantine(), api::SoundID::stringsLyraByzantine},
    {core::SoundID::stringsLyraCretan(), api::SoundID::stringsLyraCretan},
    {core::SoundID::stringsMorinKhuur(), api::SoundID::stringsMorinKhuur},
    {core::SoundID::stringsNyckelharpa(), api::SoundID::stringsNyckelharpa},
    {core::SoundID::stringsOctobass(), api::SoundID::stringsOctobass},
    {core::SoundID::stringsRebab(), api::SoundID::stringsRebab},
    {core::SoundID::stringsRebec(), api::SoundID::stringsRebec},
    {core::SoundID::stringsSarangi(), api::SoundID::stringsSarangi},
    {core::SoundID::stringsStrohViolin(), api::SoundID::stringsStrohViolin},
    {core::SoundID::stringsTrombaMarina(), api::SoundID::stringsTrombaMarina},
    {core::SoundID::stringsVielle(), api::SoundID::stringsVielle},
    {core::SoundID::stringsViol(), api::SoundID::stringsViol},
    {core::SoundID::stringsViolAlto(), api::SoundID::stringsViolAlto},
    {core::SoundID::stringsViolBass(), api::SoundID::stringsViolBass},
    {core::SoundID::stringsViolTenor(), api::SoundID::stringsViolTenor},
    {core::SoundID::stringsViolTreble(), api::SoundID::stringsViolTreble},
    {core::SoundID::stringsViolViolone(), api::SoundID::stringsViolViolone},
    {core::SoundID::stringsViola(), api::SoundID::stringsViola},
    {core::SoundID::stringsViolaDamore(), api::SoundID::stringsViolaDamore},
    {core::SoundID::stringsViolin(), api::SoundID::stringsViolin},
    {core::SoundID::stringsViolonoPiccolo(), api::SoundID::stringsViolonoPiccolo},
    {core::SoundID::stringsViolotta(), api::SoundID::stringsViolotta},
    {core::SoundID::stringsYayliTanbur(), api::SoundID::stringsYayliTanbur},
    {core::SoundID::stringsYazheng(), api::SoundID::stringsYazheng},
    {core::SoundID::stringsZhonghu(), api::SoundID::stringsZhonghu},
    {core::SoundID::synthEffects(), api::SoundID::synthEffects},
    {core::SoundID::synthEffectsAtmosphere(), api::SoundID::synthEffectsAtmosphere},
    {core::SoundID::synthEffectsBrightness(), api::SoundID::synthEffectsBrightness},
    {core::SoundID::synthEffectsCrystal(), api::SoundID::synthEffectsCrystal},
    {core::SoundID::synthEffectsEchoes(), api::SoundID::synthEffectsEchoes},
    {core::SoundID::synthEffectsGoblins(), api::SoundID::synthEffectsGoblins},
    {core::SoundID::synthEffectsRain(), api::SoundID::synthEffectsRain},
    {core::SoundID::synthEffectsSciFi(), api::SoundID::synthEffectsSciFi},
    {core::SoundID::synthEffectsSoundtrack(), api::SoundID::synthEffectsSoundtrack},
    {core::SoundID::synthGroup(), api::SoundID::synthGroup},
    {core::SoundID::synthGroupFifths(), api::SoundID::synthGroupFifths},
    {core::SoundID::synthGroupOrchestra(), api::SoundID::synthGroupOrchestra},
    {core::SoundID::synthPad(), api::SoundID::synthPad},
    {core::SoundID::synthPadBowed(), api::SoundID::synthPadBowed},
    {core::SoundID::synthPadChoir(), api::SoundID::synthPadChoir},
    {core::SoundID::synthPadHalo(), api::SoundID::synthPadHalo},
    {core::SoundID::synthPadMetallic(), api::SoundID::synthPadMetallic},
    {core::SoundID::synthPadPolysynth(), api::SoundID::synthPadPolysynth},
    {core::SoundID::synthPadSweep(), api::SoundID::synthPadSweep},
    {core::SoundID::synthPadWarm(), api::SoundID::synthPadWarm},
    {core::SoundID::synthTheremin(), api::SoundID::synthTheremin},
    {core::SoundID::synthToneSawtooth(), api::SoundID::synthToneSawtooth},
    {core::SoundID::synthToneSine(), api::SoundID::synthToneSine},
    {core::SoundID::synthToneSquare(), api::SoundID::synthToneSquare},
    {core::SoundID::voiceAa(), api::SoundID::voiceAa},
    {core::SoundID::voiceAlto(), api::SoundID::voiceAlto},
    {core::SoundID::voiceAw(), api::SoundID::voiceAw},
    {core::SoundID::voiceBaritone(), api::SoundID::voiceBaritone},
    {core::SoundID::voiceBass(), api::SoundID::voiceBass},
    {core::SoundID::voiceChild(), api::SoundID::voiceChild},
    {core::SoundID::voiceCountertenor(), api::SoundID::voiceCountertenor},
    {core::SoundID::voiceDoo(), api::SoundID::voiceDoo},
    {core::SoundID::voiceEe(), api::SoundID::voiceEe},
    {core::SoundID::voiceFemale(), api::SoundID::voiceFemale},
    {core::SoundID::voiceKazoo(), api::SoundID::voiceKazoo},
    {core::SoundID::voiceMale(), api::SoundID::voiceMale},
    {core::SoundID::voiceMezzoSoprano(), api::SoundID::voiceMezzoSoprano},
    {core::SoundID::voiceMm(), api::SoundID::voiceMm},
    {core::SoundID::voiceOo(), api::SoundID::voiceOo},
    {core::SoundID::voicePercussion(), api::SoundID::voicePercussion},
    {core::SoundID::voicePercussionBeatbox(), api::SoundID::voicePercussionBeatbox},
    {core::SoundID::voiceSoprano(), api::SoundID::voiceSoprano},
    {core::SoundID::voiceSynth(), api::SoundID::voiceSynth},
    {core::SoundID::voiceTalkBox(), api::SoundID::voiceTalkBox},
    {core::SoundID::voiceTenor(), api::SoundID::voiceTenor},
    {core::SoundID::voiceVocals(), api::SoundID::voiceVocals},
    {core::SoundID::windFlutesBansuri(), api::SoundID::windFlutesBansuri},
    {core::SoundID::windFlutesBlownBottle(), api::SoundID::windFlutesBlownBottle},
    {core::SoundID::windFlutesCalliope(), api::SoundID::windFlutesCalliope},
    {core::SoundID::windFlutesDanso(), api::SoundID::windFlutesDanso},
    {core::SoundID::windFlutesDiZi(), api::SoundID::windFlutesDiZi},
    {core::SoundID::windFlutesDvojnice(), api::SoundID::windFlutesDvojnice},
    {core::SoundID::windFlutesFife(), api::SoundID::windFlutesFife},
    {core::SoundID::windFlutesFlageolet(), api::SoundID::windFlutesFlageolet},
    {core::SoundID::windFlutesFlute(), api::SoundID::windFlutesFlute},
    {core::SoundID::windFlutesFluteAlto(), api::SoundID::windFlutesFluteAlto},
    {core::SoundID::windFlutesFluteBass(), api::SoundID::windFlutesFluteBass},
    {core::SoundID::windFlutesFluteContraAlto(), api::SoundID::windFlutesFluteContraAlto},
    {core::SoundID::windFlutesFluteContrabass(), api::SoundID::windFlutesFluteContrabass},
    {core::SoundID::windFlutesFluteDoubleContrabass(), api::SoundID::windFlutesFluteDoubleContrabass},
    {core::SoundID::windFlutesFluteIrish(), api::SoundID::windFlutesFluteIrish},
    {core::SoundID::windFlutesFlutePiccolo(), api::SoundID::windFlutesFlutePiccolo},
    {core::SoundID::windFlutesFluteSubcontrabass(), api::SoundID::windFlutesFluteSubcontrabass},
    {core::SoundID::windFlutesFujara(), api::SoundID::windFlutesFujara},
    {core::SoundID::windFlutesGemshorn(), api::SoundID::windFlutesGemshorn},
    {core::SoundID::windFlutesHocchiku(), api::SoundID::windFlutesHocchiku},
    {core::SoundID::windFlutesHun(), api::SoundID::windFlutesHun},
    {core::SoundID::windFlutesKaval(), api::SoundID::windFlutesKaval},
    {core::SoundID::windFlutesKawala(), api::SoundID::windFlutesKawala},
    {core::SoundID::windFlutesKhlui(), api::SoundID::windFlutesKhlui},
    {core::SoundID::windFlutesKnotweed(), api::SoundID::windFlutesKnotweed},
    {core::SoundID::windFlutesKoncovkaAlto(), api::SoundID::windFlutesKoncovkaAlto},
    {core::SoundID::windFlutesKoudi(), api::SoundID::windFlutesKoudi},
    {core::SoundID::windFlutesNey(), api::SoundID::windFlutesNey},
    {core::SoundID::windFlutesNohkan(), api::SoundID::windFlutesNohkan},
    {core::SoundID::windFlutesNose(), api::SoundID::windFlutesNose},
    {core::SoundID::windFlutesOcarina(), api::SoundID::windFlutesOcarina},
    {core::SoundID::windFlutesOvertoneTenor(), api::SoundID::windFlutesOvertoneTenor},
    {core::SoundID::windFlutesPalendag(), api::SoundID::windFlutesPalendag},
    {core::SoundID::windFlutesPanpipes(), api::SoundID::windFlutesPanpipes},
    {core::SoundID::windFlutesQuena(), api::SoundID::windFlutesQuena},
    {core::SoundID::windFlutesRecorder(), api::SoundID::windFlutesRecorder},
    {core::SoundID::windFlutesRecorderAlto(), api::SoundID::windFlutesRecorderAlto},
    {core::SoundID::windFlutesRecorderBass(), api::SoundID::windFlutesRecorderBass},
    {core::SoundID::windFlutesRecorderContrabass(), api::SoundID::windFlutesRecorderContrabass},
    {core::SoundID::windFlutesRecorderDescant(), api::SoundID::windFlutesRecorderDescant},
    {core::SoundID::windFlutesRecorderGarklein(), api::SoundID::windFlutesRecorderGarklein},
    {core::SoundID::windFlutesRecorderGreatBass(), api::SoundID::windFlutesRecorderGreatBass},
    {core::SoundID::windFlutesRecorderSopranino(), api::SoundID::windFlutesRecorderSopranino},
    {core::SoundID::windFlutesRecorderSoprano(), api::SoundID::windFlutesRecorderSoprano},
    {core::SoundID::windFlutesRecorderTenor(), api::SoundID::windFlutesRecorderTenor},
    {core::SoundID::windFlutesRyuteki(), api::SoundID::windFlutesRyuteki},
    {core::SoundID::windFlutesShakuhachi(), api::SoundID::windFlutesShakuhachi},
    {core::SoundID::windFlutesShepherdsPipe(), api::SoundID::windFlutesShepherdsPipe},
    {core::SoundID::windFlutesShinobue(), api::SoundID::windFlutesShinobue},
    {core::SoundID::windFlutesShvi(), api::SoundID::windFlutesShvi},
    {core::SoundID::windFlutesSuling(), api::SoundID::windFlutesSuling},
    {core::SoundID::windFlutesTarka(), api::SoundID::windFlutesTarka},
    {core::SoundID::windFlutesTumpong(), api::SoundID::windFlutesTumpong},
    {core::SoundID::windFlutesVenu(), api::SoundID::windFlutesVenu},
    {core::SoundID::windFlutesWhistle(), api::SoundID::windFlutesWhistle},
    {core::SoundID::windFlutesWhistleAlto(), api::SoundID::windFlutesWhistleAlto},
    {core::SoundID::windFlutesWhistleLowIrish(), api::SoundID::windFlutesWhistleLowIrish},
    {core::SoundID::windFlutesWhistleShiva(), api::SoundID::windFlutesWhistleShiva},
    {core::SoundID::windFlutesWhistleSlide(), api::SoundID::windFlutesWhistleSlide},
    {core::SoundID::windFlutesWhistleTin(), api::SoundID::windFlutesWhistleTin},
    {core::SoundID::windFlutesWhistleTinBflat(), api::SoundID::windFlutesWhistleTinBflat},
    {core::SoundID::windFlutesWhistleTinC(), api::SoundID::windFlutesWhistleTinC},
    {core::SoundID::windFlutesWhistleTinD(), api::SoundID::windFlutesWhistleTinD},
    {core::SoundID::windFlutesXiao(), api::SoundID::windFlutesXiao},
    {core::SoundID::windFlutesXun(), api::SoundID::windFlutesXun},
    {core::SoundID::windGroup(), api::SoundID::windGroup},
    {core::SoundID::windJug(), api::SoundID::windJug},
    {core::SoundID::windPipesBagpipes(), api::SoundID::windPipesBagpipes},
    {core::SoundID::windPipesGaida(), api::SoundID::windPipesGaida},
    {core::SoundID::windPipesHighland(), api::SoundID::windPipesHighland},
    {core::SoundID::windPipesUilleann(), api::SoundID::windPipesUilleann},
    {core::SoundID::windPungi(), api::SoundID::windPungi},
    {core::SoundID::windReedAlbogue(), api::SoundID::windReedAlbogue},
    {core::SoundID::windReedAlboka(), api::SoundID::windReedAlboka},
    {core::SoundID::windReedAlgaita(), api::SoundID::windReedAlgaita},
    {core::SoundID::windReedArghul(), api::SoundID::windReedArghul},
    {core::SoundID::windReedBassetHorn(), api::SoundID::windReedBassetHorn},
    {core::SoundID::windReedBassoon(), api::SoundID::windReedBassoon},
    {core::SoundID::windReedBawu(), api::SoundID::windReedBawu},
    {core::SoundID::windReedBifora(), api::SoundID::windReedBifora},
    {core::SoundID::windReedBombarde(), api::SoundID::windReedBombarde},
    {core::SoundID::windReedChalumeau(), api::SoundID::windReedChalumeau},
    {core::SoundID::windReedClarinet(), api::SoundID::windReedClarinet},
    {core::SoundID::windReedClarinetA(), api::SoundID::windReedClarinetA},
    {core::SoundID::windReedClarinetAlto(), api::SoundID::windReedClarinetAlto},
    {core::SoundID::windReedClarinetBass(), api::SoundID::windReedClarinetBass},
    {core::SoundID::windReedClarinetBasset(), api::SoundID::windReedClarinetBasset},
    {core::SoundID::windReedClarinetBflat(), api::SoundID::windReedClarinetBflat},
    {core::SoundID::windReedClarinetContraAlto(), api::SoundID::windReedClarinetContraAlto},
    {core::SoundID::windReedClarinetContrabass(), api::SoundID::windReedClarinetContrabass},
    {core::SoundID::windReedClarinetD(), api::SoundID::windReedClarinetD},
    {core::SoundID::windReedClarinetEflat(), api::SoundID::windReedClarinetEflat},
    {core::SoundID::windReedClarinetG(), api::SoundID::windReedClarinetG},
    {core::SoundID::windReedClarinetPiccolo(), api::SoundID::windReedClarinetPiccolo},
    {core::SoundID::windReedClarinetPiccoloAflat(), api::SoundID::windReedClarinetPiccoloAflat},
    {core::SoundID::windReedClarinetteDamour(), api::SoundID::windReedClarinetteDamour},
    {core::SoundID::windReedContrabass(), api::SoundID::windReedContrabass},
    {core::SoundID::windReedContrabassoon(), api::SoundID::windReedContrabassoon},
    {core::SoundID::windReedCornamuse(), api::SoundID::windReedCornamuse},
    {core::SoundID::windReedCromorne(), api::SoundID::windReedCromorne},
    {core::SoundID::windReedCrumhorn(), api::SoundID::windReedCrumhorn},
    {core::SoundID::windReedCrumhornAlto(), api::SoundID::windReedCrumhornAlto},
    {core::SoundID::windReedCrumhornBass(), api::SoundID::windReedCrumhornBass},
    {core::SoundID::windReedCrumhornGreatBass(), api::SoundID::windReedCrumhornGreatBass},
    {core::SoundID::windReedCrumhornSoprano(), api::SoundID::windReedCrumhornSoprano},
    {core::SoundID::windReedCrumhornTenor(), api::SoundID::windReedCrumhornTenor},
    {core::SoundID::windReedDiple(), api::SoundID::windReedDiple},
    {core::SoundID::windReedDiplica(), api::SoundID::windReedDiplica},
    {core::SoundID::windReedDuduk(), api::SoundID::windReedDuduk},
    {core::SoundID::windReedDulcian(), api::SoundID::windReedDulcian},
    {core::SoundID::windReedDulzaina(), api::SoundID::windReedDulzaina},
    {core::SoundID::windReedEnglishHorn(), api::SoundID::windReedEnglishHorn},
    {core::SoundID::windReedGuanzi(), api::SoundID::windReedGuanzi},
    {core::SoundID::windReedHarmonica(), api::SoundID::windReedHarmonica},
    {core::SoundID::windReedHarmonicaBass(), api::SoundID::windReedHarmonicaBass},
    {core::SoundID::windReedHeckelClarina(), api::SoundID::windReedHeckelClarina},
    {core::SoundID::windReedHeckelphone(), api::SoundID::windReedHeckelphone},
    {core::SoundID::windReedHeckelphonePiccolo(), api::SoundID::windReedHeckelphonePiccolo},
    {core::SoundID::windReedHeckelphoneClarinet(), api::SoundID::windReedHeckelphoneClarinet},
    {core::SoundID::windReedHichiriki(), api::SoundID::windReedHichiriki},
    {core::SoundID::windReedHirtenschalmei(), api::SoundID::windReedHirtenschalmei},
    {core::SoundID::windReedHne(), api::SoundID::windReedHne},
    {core::SoundID::windReedHornpipe(), api::SoundID::windReedHornpipe},
    {core::SoundID::windReedHouguan(), api::SoundID::windReedHouguan},
    {core::SoundID::windReedHulusi(), api::SoundID::windReedHulusi},
    {core::SoundID::windReedJogiBaja(), api::SoundID::windReedJogiBaja},
    {core::SoundID::windReedKenBau(), api::SoundID::windReedKenBau},
    {core::SoundID::windReedKhaenMouthOrgan(), api::SoundID::windReedKhaenMouthOrgan},
    {core::SoundID::windReedLauneddas(), api::SoundID::windReedLauneddas},
    {core::SoundID::windReedMaqrunah(), api::SoundID::windReedMaqrunah},
    {core::SoundID::windReedMelodica(), api::SoundID::windReedMelodica},
    {core::SoundID::windReedMijwiz(), api::SoundID::windReedMijwiz},
    {core::SoundID::windReedMizmar(), api::SoundID::windReedMizmar},
    {core::SoundID::windReedNadaswaram(), api::SoundID::windReedNadaswaram},
    {core::SoundID::windReedOboe(), api::SoundID::windReedOboe},
    {core::SoundID::windReedOboeBass(), api::SoundID::windReedOboeBass},
    {core::SoundID::windReedOboePiccolo(), api::SoundID::windReedOboePiccolo},
    {core::SoundID::windReedOboeDaCaccia(), api::SoundID::windReedOboeDaCaccia},
    {core::SoundID::windReedOboeDamore(), api::SoundID::windReedOboeDamore},
    {core::SoundID::windReedOctavin(), api::SoundID::windReedOctavin},
    {core::SoundID::windReedPi(), api::SoundID::windReedPi},
    {core::SoundID::windReedPibgorn(), api::SoundID::windReedPibgorn},
    {core::SoundID::windReedPiri(), api::SoundID::windReedPiri},
    {core::SoundID::windReedRackett(), api::SoundID::windReedRackett},
    {core::SoundID::windReedRauschpfeife(), api::SoundID::windReedRauschpfeife},
    {core::SoundID::windReedRhaita(), api::SoundID::windReedRhaita},
    {core::SoundID::windReedRothphone(), api::SoundID::windReedRothphone},
    {core::SoundID::windReedSarrusaphone(), api::SoundID::windReedSarrusaphone},
    {core::SoundID::windReedSaxonette(), api::SoundID::windReedSaxonette},
    {core::SoundID::windReedSaxophone(), api::SoundID::windReedSaxophone},
    {core::SoundID::windReedSaxophoneAlto(), api::SoundID::windReedSaxophoneAlto},
    {core::SoundID::windReedSaxophoneAulochrome(), api::SoundID::windReedSaxophoneAulochrome},
    {core::SoundID::windReedSaxophoneBaritone(), api::SoundID::windReedSaxophoneBaritone},
    {core::SoundID::windReedSaxophoneBass(), api::SoundID::windReedSaxophoneBass},
    {core::SoundID::windReedSaxophoneContrabass(), api::SoundID::windReedSaxophoneContrabass},
    {core::SoundID::windReedSaxophoneMelody(), api::SoundID::windReedSaxophoneMelody},
    {core::SoundID::windReedSaxophoneMezzoSoprano(), api::SoundID::windReedSaxophoneMezzoSoprano},
    {core::SoundID::windReedSaxophoneSopranino(), api::SoundID::windReedSaxophoneSopranino},
    {core::SoundID::windReedSaxophoneSopranissimo(), api::SoundID::windReedSaxophoneSopranissimo},
    {core::SoundID::windReedSaxophoneSoprano(), api::SoundID::windReedSaxophoneSoprano},
    {core::SoundID::windReedSaxophoneSubcontrabass(), api::SoundID::windReedSaxophoneSubcontrabass},
    {core::SoundID::windReedSaxophoneTenor(), api::SoundID::windReedSaxophoneTenor},
    {core::SoundID::windReedShawm(), api::SoundID::windReedShawm},
    {core::SoundID::windReedShenai(), api::SoundID::windReedShenai},
    {core::SoundID::windReedSheng(), api::SoundID::windReedSheng},
    {core::SoundID::windReedSipsi(), api::SoundID::windReedSipsi},
    {core::SoundID::windReedSopila(), api::SoundID::windReedSopila},
    {core::SoundID::windReedSorna(), api::SoundID::windReedSorna},
    {core::SoundID::windReedSralai(), api::SoundID::windReedSralai},
    {core::SoundID::windReedSuona(), api::SoundID::windReedSuona},
    {core::SoundID::windReedSurnai(), api::SoundID::windReedSurnai},
    {core::SoundID::windReedTaepyeongso(), api::SoundID::windReedTaepyeongso},
    {core::SoundID::windReedTarogato(), api::SoundID::windReedTarogato},
    {core::SoundID::windReedTarogatoAncient(), api::SoundID::windReedTarogatoAncient},
    {core::SoundID::windReedTrompetaChina(), api::SoundID::windReedTrompetaChina},
    {core::SoundID::windReedTubax(), api::SoundID::windReedTubax},
    {core::SoundID::windReedXaphoon(), api::SoundID::windReedXaphoon},
    {core::SoundID::windReedZhaleika(), api::SoundID::windReedZhaleika},
    {core::SoundID::windReedZurla(), api::SoundID::windReedZurla},
    {core::SoundID::windReedZurna(), api::SoundID::windReedZurna},
    {core::SoundID::woodAgogoBlock(), api::SoundID::woodAgogoBlock},
    {core::SoundID::woodAgungATamlang(), api::SoundID::woodAgungATamlang},
    {core::SoundID::woodAhoko(), api::SoundID::woodAhoko},
    {core::SoundID::woodBones(), api::SoundID::woodBones},
    {core::SoundID::woodCastanets(), api::SoundID::woodCastanets},
    {core::SoundID::woodClaves(), api::SoundID::woodClaves},
    {core::SoundID::woodDrumSticks(), api::SoundID::woodDrumSticks},
    {core::SoundID::woodGourd(), api::SoundID::woodGourd},
    {core::SoundID::woodGraniteBlock(), api::SoundID::woodGraniteBlock},
    {core::SoundID::woodGuban(), api::SoundID::woodGuban},
    {core::SoundID::woodGuiro(), api::SoundID::woodGuiro},
    {core::SoundID::woodHyoushigi(), api::SoundID::woodHyoushigi},
    {core::SoundID::woodIpu(), api::SoundID::woodIpu},
    {core::SoundID::woodJamBlock(), api::SoundID::woodJamBlock},
    {core::SoundID::woodKaekeeke(), api::SoundID::woodKaekeeke},
    {core::SoundID::woodKagul(), api::SoundID::woodKagul},
    {core::SoundID::woodKalaau(), api::SoundID::woodKalaau},
    {core::SoundID::woodKashiklar(), api::SoundID::woodKashiklar},
    {core::SoundID::woodKubing(), api::SoundID::woodKubing},
    {core::SoundID::woodPanClappers(), api::SoundID::woodPanClappers},
    {core::SoundID::woodSandBlock(), api::SoundID::woodSandBlock},
    {core::SoundID::woodSlapstick(), api::SoundID::woodSlapstick},
    {core::SoundID::woodStirDrum(), api::SoundID::woodStirDrum},
    {core::SoundID::woodTempleBlock(), api::SoundID::woodTempleBlock},
    {core::SoundID::woodTicTocBlock(), api::SoundID::woodTicTocBlock},
    {core::SoundID::woodTonetang(), api::SoundID::woodTonetang},
    {core::SoundID::woodWoodBlock(), api::SoundID::woodWoodBlock},
};

const Converter::EnumMap<core::KindValue, api::ChordKind> Converter::kindMap = {
    {core::KindValue::major(), api::ChordKind::major},
    {core::KindValue::minor(), api::ChordKind::minor},
    {core::KindValue::augmented(), api::ChordKind::augmented},
    {core::KindValue::diminished(), api::ChordKind::diminished},
    {core::KindValue::dominant(), api::ChordKind::dominant},
    {core::KindValue::majorSeventh(), api::ChordKind::majorSeventh},
    {core::KindValue::minorSeventh(), api::ChordKind::minorSeventh},
    {core::KindValue::diminishedSeventh(), api::ChordKind::diminishedSeventh},
    {core::KindValue::augmentedSeventh(), api::ChordKind::augmentedSeventh},
    {core::KindValue::halfDiminished(), api::ChordKind::halfDiminished},
    {core::KindValue::majorMinor(), api::ChordKind::majorMinor},
    {core::KindValue::majorSixth(), api::ChordKind::majorSixth},
    {core::KindValue::minorSixth(), api::ChordKind::minorSixth},
    {core::KindValue::dominantNinth(), api::ChordKind::dominantNinth},
    {core::KindValue::majorNinth(), api::ChordKind::majorNinth},
    {core::KindValue::minorNinth(), api::ChordKind::minorNinth},
    {core::KindValue::dominant11th(), api::ChordKind::dominant11Th},
    {core::KindValue::major11th(), api::ChordKind::major11Th},
    {core::KindValue::minor11th(), api::ChordKind::minor11Th},
    {core::KindValue::dominant13th(), api::ChordKind::dominant13Th},
    {core::KindValue::major13th(), api::ChordKind::major13Th},
    {core::KindValue::minor13th(), api::ChordKind::minor13Th},
    {core::KindValue::suspendedSecond(), api::ChordKind::suspendedSecond},
    {core::KindValue::suspendedFourth(), api::ChordKind::suspendedFourth},
    {core::KindValue::neapolitan(), api::ChordKind::neapolitan},
    {core::KindValue::italian(), api::ChordKind::italian},
    {core::KindValue::french(), api::ChordKind::french},
    {core::KindValue::german(), api::ChordKind::german},
    {core::KindValue::pedal(), api::ChordKind::pedal},
    {core::KindValue::power(), api::ChordKind::power},
    {core::KindValue::tristan(), api::ChordKind::tristan},
    {core::KindValue::other(), api::ChordKind::other},
    {core::KindValue::none(), api::ChordKind::none},
};

const Converter::EnumMap<core::CancelLocation, api::CancelLocation> Converter::cancelLocationMap = {
    {core::CancelLocation::left(), api::CancelLocation::left},
    {core::CancelLocation::right(), api::CancelLocation::right},
    {core::CancelLocation::beforeBarline(), api::CancelLocation::beforeBarline},
};

const Converter::EnumMap<core::LeftRight, api::FirstFretLocation> Converter::firstFretLocationMap = {
    {core::LeftRight::left(), api::FirstFretLocation::left},
    {core::LeftRight::right(), api::FirstFretLocation::right},
};

const Converter::EnumMap<core::HarmonyArrangement, api::BassArrangement> Converter::bassArrangementMap = {
    {core::HarmonyArrangement::vertical(), api::BassArrangement::vertical},
    {core::HarmonyArrangement::horizontal(), api::BassArrangement::horizontal},
    {core::HarmonyArrangement::diagonal(), api::BassArrangement::diagonal},
};

// The standard <mode> vocabulary. api::KeyMode::unspecified and api::KeyMode::unsupported are absent
// because they have no wire spelling.
const Converter::EnumMap<core::Mode, api::KeyMode> Converter::keyModeMap = {
    {core::Mode{"major"}, api::KeyMode::major},     {core::Mode{"minor"}, api::KeyMode::minor},
    {core::Mode{"dorian"}, api::KeyMode::dorian},   {core::Mode{"phrygian"}, api::KeyMode::phrygian},
    {core::Mode{"lydian"}, api::KeyMode::lydian},   {core::Mode{"mixolydian"}, api::KeyMode::mixolydian},
    {core::Mode{"aeolian"}, api::KeyMode::aeolian}, {core::Mode{"ionian"}, api::KeyMode::ionian},
    {core::Mode{"locrian"}, api::KeyMode::locrian}, {core::Mode{"none"}, api::KeyMode::none},
};

// core normal() folds into api unspecified: absent and "normal" are the same display.
// The simple (narrow) symbol vocabulary: common/cut only. core normal() folds into api unspecified.
const Converter::EnumMap<core::TimeSymbol, api::TimeSignatureSymbol> Converter::simpleTimeSymbolMap = {
    {core::TimeSymbol::common(), api::TimeSignatureSymbol::common},
    {core::TimeSymbol::cut(), api::TimeSignatureSymbol::cut},
    {core::TimeSymbol::normal(), api::TimeSignatureSymbol::unspecified},
};

// The complex (full) symbol vocabulary. core normal() folds into api unspecified.
const Converter::EnumMap<core::TimeSymbol, api::ComplexTimeSymbol> Converter::complexTimeSymbolMap = {
    {core::TimeSymbol::common(), api::ComplexTimeSymbol::common},
    {core::TimeSymbol::cut(), api::ComplexTimeSymbol::cut},
    {core::TimeSymbol::singleNumber(), api::ComplexTimeSymbol::singleNumber},
    {core::TimeSymbol::note(), api::ComplexTimeSymbol::note},
    {core::TimeSymbol::dottedNote(), api::ComplexTimeSymbol::dottedNote},
    {core::TimeSymbol::normal(), api::ComplexTimeSymbol::unspecified},
};

const Converter::EnumMap<core::TimeSeparator, api::TimeSeparator> Converter::timeSeparatorMap = {
    {core::TimeSeparator::none(), api::TimeSeparator::none},
    {core::TimeSeparator::horizontal(), api::TimeSeparator::horizontal},
    {core::TimeSeparator::diagonal(), api::TimeSeparator::diagonal},
    {core::TimeSeparator::vertical(), api::TimeSeparator::vertical},
    {core::TimeSeparator::adjacent(), api::TimeSeparator::adjacent},
};

const Converter::EnumMap<core::TimeRelation, api::TimeRelation> Converter::timeRelationMap = {
    {core::TimeRelation::parentheses(), api::TimeRelation::parentheses},
    {core::TimeRelation::bracket(), api::TimeRelation::bracket},
    {core::TimeRelation::equals(), api::TimeRelation::equals},
    {core::TimeRelation::slash(), api::TimeRelation::slash},
    {core::TimeRelation::space(), api::TimeRelation::space},
    {core::TimeRelation::hyphen(), api::TimeRelation::hyphen},
};

const Converter::EnumMap<core::GlassValue, api::GlassInstrument> Converter::glassMap = {
    {core::GlassValue::glassHarmonica(), api::GlassInstrument::glassHarmonica},
    {core::GlassValue::glassHarp(), api::GlassInstrument::glassHarp},
    {core::GlassValue::windChimes(), api::GlassInstrument::windChimes},
};

const Converter::EnumMap<core::MetalValue, api::MetalInstrument> Converter::metalMap = {
    {core::MetalValue::agogo(), api::MetalInstrument::agogo},
    {core::MetalValue::almglocken(), api::MetalInstrument::almglocken},
    {core::MetalValue::bell(), api::MetalInstrument::bell},
    {core::MetalValue::bellPlate(), api::MetalInstrument::bellPlate},
    {core::MetalValue::bellTree(), api::MetalInstrument::bellTree},
    {core::MetalValue::brakeDrum(), api::MetalInstrument::brakeDrum},
    {core::MetalValue::cencerro(), api::MetalInstrument::cencerro},
    {core::MetalValue::chainRattle(), api::MetalInstrument::chainRattle},
    {core::MetalValue::chineseCymbal(), api::MetalInstrument::chineseCymbal},
    {core::MetalValue::cowbell(), api::MetalInstrument::cowbell},
    {core::MetalValue::crashCymbals(), api::MetalInstrument::crashCymbals},
    {core::MetalValue::crotale(), api::MetalInstrument::crotale},
    {core::MetalValue::cymbalTongs(), api::MetalInstrument::cymbalTongs},
    {core::MetalValue::domedGong(), api::MetalInstrument::domedGong},
    {core::MetalValue::fingerCymbals(), api::MetalInstrument::fingerCymbals},
    {core::MetalValue::flexatone(), api::MetalInstrument::flexatone},
    {core::MetalValue::gong(), api::MetalInstrument::gong},
    {core::MetalValue::hiHat(), api::MetalInstrument::hiHat},
    {core::MetalValue::highHatCymbals(), api::MetalInstrument::highHatCymbals},
    {core::MetalValue::handbell(), api::MetalInstrument::handbell},
    {core::MetalValue::jawHarp(), api::MetalInstrument::jawHarp},
    {core::MetalValue::jingleBells(), api::MetalInstrument::jingleBells},
    {core::MetalValue::musicalSaw(), api::MetalInstrument::musicalSaw},
    {core::MetalValue::shellBells(), api::MetalInstrument::shellBells},
    {core::MetalValue::sistrum(), api::MetalInstrument::sistrum},
    {core::MetalValue::sizzleCymbal(), api::MetalInstrument::sizzleCymbal},
    {core::MetalValue::sleighBells(), api::MetalInstrument::sleighBells},
    {core::MetalValue::suspendedCymbal(), api::MetalInstrument::suspendedCymbal},
    {core::MetalValue::tamTam(), api::MetalInstrument::tamTam},
    {core::MetalValue::tamTamWithBeater(), api::MetalInstrument::tamTamWithBeater},
    {core::MetalValue::triangle(), api::MetalInstrument::triangle},
    {core::MetalValue::vietnameseHat(), api::MetalInstrument::vietnameseHat},
};

const Converter::EnumMap<core::WoodValue, api::WoodInstrument> Converter::woodMap = {
    {core::WoodValue::bambooScraper(), api::WoodInstrument::bambooScraper},
    {core::WoodValue::boardClapper(), api::WoodInstrument::boardClapper},
    {core::WoodValue::cabasa(), api::WoodInstrument::cabasa},
    {core::WoodValue::castanets(), api::WoodInstrument::castanets},
    {core::WoodValue::castanetsWithHandle(), api::WoodInstrument::castanetsWithHandle},
    {core::WoodValue::claves(), api::WoodInstrument::claves},
    {core::WoodValue::footballRattle(), api::WoodInstrument::footballRattle},
    {core::WoodValue::guiro(), api::WoodInstrument::guiro},
    {core::WoodValue::logDrum(), api::WoodInstrument::logDrum},
    {core::WoodValue::maraca(), api::WoodInstrument::maraca},
    {core::WoodValue::maracas(), api::WoodInstrument::maracas},
    {core::WoodValue::quijada(), api::WoodInstrument::quijada},
    {core::WoodValue::rainstick(), api::WoodInstrument::rainstick},
    {core::WoodValue::ratchet(), api::WoodInstrument::ratchet},
    {core::WoodValue::recoReco(), api::WoodInstrument::recoReco},
    {core::WoodValue::sandpaperBlocks(), api::WoodInstrument::sandpaperBlocks},
    {core::WoodValue::slitDrum(), api::WoodInstrument::slitDrum},
    {core::WoodValue::templeBlock(), api::WoodInstrument::templeBlock},
    {core::WoodValue::vibraslap(), api::WoodInstrument::vibraslap},
    {core::WoodValue::whip(), api::WoodInstrument::whip},
    {core::WoodValue::woodBlock(), api::WoodInstrument::woodBlock},
};

const Converter::EnumMap<core::PitchedValue, api::PitchedInstrument> Converter::pitchedMap = {
    {core::PitchedValue::celesta(), api::PitchedInstrument::celesta},
    {core::PitchedValue::chimes(), api::PitchedInstrument::chimes},
    {core::PitchedValue::glockenspiel(), api::PitchedInstrument::glockenspiel},
    {core::PitchedValue::lithophone(), api::PitchedInstrument::lithophone},
    {core::PitchedValue::mallet(), api::PitchedInstrument::mallet},
    {core::PitchedValue::marimba(), api::PitchedInstrument::marimba},
    {core::PitchedValue::steelDrums(), api::PitchedInstrument::steelDrums},
    {core::PitchedValue::tubaphone(), api::PitchedInstrument::tubaphone},
    {core::PitchedValue::tubularChimes(), api::PitchedInstrument::tubularChimes},
    {core::PitchedValue::vibraphone(), api::PitchedInstrument::vibraphone},
    {core::PitchedValue::xylophone(), api::PitchedInstrument::xylophone},
};

const Converter::EnumMap<core::MembraneValue, api::MembraneInstrument> Converter::membraneMap = {
    {core::MembraneValue::bassDrum(), api::MembraneInstrument::bassDrum},
    {core::MembraneValue::bassDrumOnSide(), api::MembraneInstrument::bassDrumOnSide},
    {core::MembraneValue::bongos(), api::MembraneInstrument::bongos},
    {core::MembraneValue::chineseTomtom(), api::MembraneInstrument::chineseTomtom},
    {core::MembraneValue::congaDrum(), api::MembraneInstrument::congaDrum},
    {core::MembraneValue::cuica(), api::MembraneInstrument::cuica},
    {core::MembraneValue::gobletDrum(), api::MembraneInstrument::gobletDrum},
    {core::MembraneValue::indoAmericanTomtom(), api::MembraneInstrument::indoAmericanTomtom},
    {core::MembraneValue::japaneseTomtom(), api::MembraneInstrument::japaneseTomtom},
    {core::MembraneValue::militaryDrum(), api::MembraneInstrument::militaryDrum},
    {core::MembraneValue::snareDrum(), api::MembraneInstrument::snareDrum},
    {core::MembraneValue::snareDrumSnaresOff(), api::MembraneInstrument::snareDrumSnaresOff},
    {core::MembraneValue::tabla(), api::MembraneInstrument::tabla},
    {core::MembraneValue::tambourine(), api::MembraneInstrument::tambourine},
    {core::MembraneValue::tenorDrum(), api::MembraneInstrument::tenorDrum},
    {core::MembraneValue::timbales(), api::MembraneInstrument::timbales},
    {core::MembraneValue::tomtom(), api::MembraneInstrument::tomtom},
};

const Converter::EnumMap<core::EffectValue, api::EffectInstrument> Converter::effectMap = {
    {core::EffectValue::anvil(), api::EffectInstrument::anvil},
    {core::EffectValue::autoHorn(), api::EffectInstrument::autoHorn},
    {core::EffectValue::birdWhistle(), api::EffectInstrument::birdWhistle},
    {core::EffectValue::cannon(), api::EffectInstrument::cannon},
    {core::EffectValue::duckCall(), api::EffectInstrument::duckCall},
    {core::EffectValue::gunShot(), api::EffectInstrument::gunShot},
    {core::EffectValue::klaxonHorn(), api::EffectInstrument::klaxonHorn},
    {core::EffectValue::lionsRoar(), api::EffectInstrument::lionsRoar},
    {core::EffectValue::lotusFlute(), api::EffectInstrument::lotusFlute},
    {core::EffectValue::megaphone(), api::EffectInstrument::megaphone},
    {core::EffectValue::policeWhistle(), api::EffectInstrument::policeWhistle},
    {core::EffectValue::siren(), api::EffectInstrument::siren},
    {core::EffectValue::slideWhistle(), api::EffectInstrument::slideWhistle},
    {core::EffectValue::thunderSheet(), api::EffectInstrument::thunderSheet},
    {core::EffectValue::windMachine(), api::EffectInstrument::windMachine},
    {core::EffectValue::windWhistle(), api::EffectInstrument::windWhistle},
};

const Converter::EnumMap<core::BeaterValue, api::BeaterValue> Converter::beaterMap = {
    {core::BeaterValue::bow(), api::BeaterValue::bow},
    {core::BeaterValue::chimeHammer(), api::BeaterValue::chimeHammer},
    {core::BeaterValue::coin(), api::BeaterValue::coin},
    {core::BeaterValue::drumStick(), api::BeaterValue::drumStick},
    {core::BeaterValue::finger(), api::BeaterValue::finger},
    {core::BeaterValue::fingernail(), api::BeaterValue::fingernail},
    {core::BeaterValue::fist(), api::BeaterValue::fist},
    {core::BeaterValue::guiroScraper(), api::BeaterValue::guiroScraper},
    {core::BeaterValue::hammer(), api::BeaterValue::hammer},
    {core::BeaterValue::hand(), api::BeaterValue::hand},
    {core::BeaterValue::jazzStick(), api::BeaterValue::jazzStick},
    {core::BeaterValue::knittingNeedle(), api::BeaterValue::knittingNeedle},
    {core::BeaterValue::metalHammer(), api::BeaterValue::metalHammer},
    {core::BeaterValue::slideBrushOnGong(), api::BeaterValue::slideBrushOnGong},
    {core::BeaterValue::snareStick(), api::BeaterValue::snareStick},
    {core::BeaterValue::spoonMallet(), api::BeaterValue::spoonMallet},
    {core::BeaterValue::superball(), api::BeaterValue::superball},
    {core::BeaterValue::triangleBeater(), api::BeaterValue::triangleBeater},
    {core::BeaterValue::triangleBeaterPlain(), api::BeaterValue::triangleBeaterPlain},
    {core::BeaterValue::wireBrush(), api::BeaterValue::wireBrush},
};

const Converter::EnumMap<core::StickType, api::StickType> Converter::stickTypeMap = {
    {core::StickType::bassDrum(), api::StickType::bassDrum},
    {core::StickType::doubleBassDrum(), api::StickType::doubleBassDrum},
    {core::StickType::glockenspiel(), api::StickType::glockenspiel},
    {core::StickType::gum(), api::StickType::gum},
    {core::StickType::hammer(), api::StickType::hammer},
    {core::StickType::superball(), api::StickType::superball},
    {core::StickType::timpani(), api::StickType::timpani},
    {core::StickType::wound(), api::StickType::wound},
    {core::StickType::xylophone(), api::StickType::xylophone},
    {core::StickType::yarn(), api::StickType::yarn},
};

const Converter::EnumMap<core::StickMaterial, api::StickMaterial> Converter::stickMaterialMap = {
    {core::StickMaterial::soft(), api::StickMaterial::soft},
    {core::StickMaterial::medium(), api::StickMaterial::medium},
    {core::StickMaterial::hard(), api::StickMaterial::hard},
    {core::StickMaterial::shaded(), api::StickMaterial::shaded},
    {core::StickMaterial::x(), api::StickMaterial::x},
};

const Converter::EnumMap<core::StickLocation, api::StickLocation> Converter::stickLocationMap = {
    {core::StickLocation::center(), api::StickLocation::center},
    {core::StickLocation::rim(), api::StickLocation::rim},
    {core::StickLocation::cymbalBell(), api::StickLocation::cymbalBell},
    {core::StickLocation::cymbalEdge(), api::StickLocation::cymbalEdge},
};

const Converter::EnumMap<core::TipDirection, api::TipDirection> Converter::tipDirectionMap = {
    {core::TipDirection::up(), api::TipDirection::up},
    {core::TipDirection::down(), api::TipDirection::down},
    {core::TipDirection::left(), api::TipDirection::left},
    {core::TipDirection::right(), api::TipDirection::right},
    {core::TipDirection::northwest(), api::TipDirection::northwest},
    {core::TipDirection::northeast(), api::TipDirection::northeast},
    {core::TipDirection::southeast(), api::TipDirection::southeast},
    {core::TipDirection::southwest(), api::TipDirection::southwest},
};

const Converter::EnumMap<core::EnclosureShape, api::Enclosure> Converter::enclosureMap = {
    {core::EnclosureShape::rectangle(), api::Enclosure::rectangle},
    {core::EnclosureShape::square(), api::Enclosure::square},
    {core::EnclosureShape::oval(), api::Enclosure::oval},
    {core::EnclosureShape::circle(), api::Enclosure::circle},
    {core::EnclosureShape::bracket(), api::Enclosure::bracket},
    {core::EnclosureShape::invertedBracket(), api::Enclosure::invertedBracket},
    {core::EnclosureShape::triangle(), api::Enclosure::triangle},
    {core::EnclosureShape::diamond(), api::Enclosure::diamond},
    {core::EnclosureShape::pentagon(), api::Enclosure::pentagon},
    {core::EnclosureShape::hexagon(), api::Enclosure::hexagon},
    {core::EnclosureShape::heptagon(), api::Enclosure::heptagon},
    {core::EnclosureShape::octagon(), api::Enclosure::octagon},
    {core::EnclosureShape::nonagon(), api::Enclosure::nonagon},
    {core::EnclosureShape::decagon(), api::Enclosure::decagon},
    {core::EnclosureShape::none(), api::Enclosure::none},
};

const Converter::EnumMap<core::SymbolSize, api::SymbolSize> Converter::symbolSizeMap = {
    {core::SymbolSize::full(), api::SymbolSize::full},
    {core::SymbolSize::cue(), api::SymbolSize::cue},
    {core::SymbolSize::graceCue(), api::SymbolSize::graceCue},
    {core::SymbolSize::large(), api::SymbolSize::large},
};

const Converter::EnumMap<core::XMLSpace, api::XmlSpace> Converter::xmlSpaceMap = {
    {core::XMLSpace::default_(), api::XmlSpace::default_},
    {core::XMLSpace::preserve(), api::XmlSpace::preserve},
};

api::Step Converter::convert(core::Step inStep) const
{
    return findApiItem(stepMap, api::Step::c, inStep);
}

core::Step Converter::convert(api::Step inStep) const
{
    return findCoreItem(stepMap, core::Step::c(), inStep);
}

api::DurationName Converter::convert(core::NoteTypeValue inDur) const
{
    return findApiItem(durationMap, api::DurationName::unspecified, inDur);
}

core::NoteTypeValue Converter::convert(api::DurationName inDur) const
{
    return findCoreItem(durationMap, core::NoteTypeValue::maxima(), inDur);
}

api::Notehead Converter::convert(core::NoteheadValue inValue) const
{
    return findApiItem(noteheadMap, api::Notehead::none, inValue);
}

core::NoteheadValue Converter::convert(api::Notehead inValue) const
{
    return findCoreItem(noteheadMap, core::NoteheadValue::none(), inValue);
}

core::BeamValue Converter::convert(api::Beam value) const
{
    return findCoreItem(beamMap, core::BeamValue::begin(), value);
}

api::Beam Converter::convert(core::BeamValue value) const
{
    return findApiItem(beamMap, api::Beam::unspecified, value);
}

api::Accidental Converter::convert(core::AccidentalValue value) const
{
    return findApiItem(accidentalMap, api::Accidental::none, value);
}

core::AccidentalValue Converter::convert(api::Accidental value) const
{
    return findCoreItem(accidentalMap, core::AccidentalValue::natural(), value);
}

core::ClefSign Converter::convert(api::ClefSymbol value) const
{
    return findCoreItem(clefMap, core::ClefSign::g(), value);
}

api::ClefSymbol Converter::convert(core::ClefSign value) const
{
    return findApiItem(clefMap, api::ClefSymbol::none, value);
}

api::Placement Converter::convert(core::AboveBelow value) const
{
    return findApiItem(placementMap, api::Placement::unspecified, value);
}

core::AboveBelow Converter::convert(api::Placement value) const
{
    return findCoreItem(placementMap, core::AboveBelow::below(), value);
}

api::Bool Converter::convert(core::YesNo value) const
{
    return findApiItem(boolMap, api::Bool::unspecified, value);
}

core::YesNo Converter::convert(api::Bool value) const
{
    return findCoreItem(boolMap, core::YesNo::no(), value);
}

api::VerticalAlignment Converter::convert(core::Valign value) const
{
    return findApiItem(valignMap, api::VerticalAlignment::unspecified, value);
}

core::Valign Converter::convert(api::VerticalAlignment value) const
{
    return findCoreItem(valignMap, core::Valign::baseline(), value);
}

api::HorizontalAlignment Converter::convert(core::LeftCenterRight value) const
{
    return findApiItem(halignMap, api::HorizontalAlignment::unspecified, value);
}

core::LeftCenterRight Converter::convert(api::HorizontalAlignment value) const
{
    return findCoreItem(halignMap, core::LeftCenterRight::left(), value);
}

core::CSSFontSize Converter::convert(api::CssSize value) const
{
    return findCoreItem(cssMap, core::CSSFontSize::medium(), value);
}

api::CssSize Converter::convert(core::CSSFontSize value) const
{
    return findApiItem(cssMap, api::CssSize::unspecified, value);
}

core::FontStyle Converter::convert(api::FontStyle value) const
{
    return findCoreItem(fontStyleMap, core::FontStyle::normal(), value);
}

api::FontStyle Converter::convert(core::FontStyle value) const
{
    return findApiItem(fontStyleMap, api::FontStyle::unspecified, value);
}

core::FontWeight Converter::convert(api::FontWeight value) const
{
    return findCoreItem(fontWeightMap, core::FontWeight::normal(), value);
}

api::FontWeight Converter::convert(core::FontWeight value) const
{
    return findApiItem(fontWeightMap, api::FontWeight::unspecified, value);
}

core::ArticulationsChoice::Kind Converter::convertArticulation(api::MarkType value) const
{
    return findCoreItem(articulationsMap, core::ArticulationsChoice::Kind::otherArticulation, value);
}

api::MarkType Converter::convertArticulation(core::ArticulationsChoice::Kind value) const
{
    return findApiItem(articulationsMap, api::MarkType::unspecified, value);
}

core::DynamicsChoice::Kind Converter::convert(api::StandardDynamic value) const
{
    return findCoreItem(standardDynamicsMap, core::DynamicsChoice::Kind::p, value);
}

api::StandardDynamic Converter::convertStandardDynamic(core::DynamicsChoice::Kind value) const
{
    return findApiItem(standardDynamicsMap, api::StandardDynamic::p, value);
}

core::StartStopSingle Converter::convert(api::OtherNotationType value) const
{
    return findCoreItem(otherNotationTypeMap, core::StartStopSingle::single(), value);
}

api::OtherNotationType Converter::convert(core::StartStopSingle value) const
{
    return findApiItem(otherNotationTypeMap, api::OtherNotationType::single, value);
}

core::StartStopSingle Converter::convertLevelType(api::LevelType value) const
{
    return findCoreItem(levelTypeMap, core::StartStopSingle::single(), value);
}

api::LevelType Converter::convertLevelType(core::StartStopSingle value) const
{
    return findApiItem(levelTypeMap, api::LevelType::unspecified, value);
}

core::OrnamentsGroupChoice::Kind Converter::convertOrnament(api::MarkType value) const
{
    // All tremolo variants map to Kind::tremolo; the specific slash count is encoded
    // separately in the Tremolo element's value.
    if (api::isMarkTremolo(value))
    {
        return core::OrnamentsGroupChoice::Kind::tremolo;
    }
    return findCoreItem(ornamentsMap, core::OrnamentsGroupChoice::Kind::otherOrnament, value);
}

api::MarkType Converter::convertOrnament(core::OrnamentsGroupChoice::Kind value) const
{
    return findApiItem(ornamentsMap, api::MarkType::unspecified, value);
}

core::AccidentalValue Converter::convertAccidentalMark(api::MarkType value) const
{
    return findCoreItem(accidentalMarkMap, core::AccidentalValue::natural(), value);
}

api::MarkType Converter::convertAccidentalMark(core::AccidentalValue value) const
{
    return findApiItem(accidentalMarkMap, api::MarkType::unspecified, value);
}

core::TechnicalChoice::Kind Converter::convertTechnicalMark(api::MarkType value) const
{
    return findCoreItem(technicalMarkMap, core::TechnicalChoice::Kind::otherTechnical, value);
}

api::MarkType Converter::convertTechnicalMark(core::TechnicalChoice::Kind value) const
{
    return findApiItem(technicalMarkMap, api::MarkType::unspecified, value);
}

core::MeasureNumberingValue Converter::convertMeasureNumbering(api::MeasureNumbering value) const
{
    return findCoreItem(measureNumberingMap, core::MeasureNumberingValue::none(), value);
}

api::MeasureNumbering Converter::convertMeasureNumbering(core::MeasureNumberingValue value) const
{
    return findApiItem(measureNumberingMap, api::MeasureNumbering::unspecified, value);
}

core::SystemRelationNumber Converter::convertSystemRelation(api::SystemRelation value) const
{
    return findCoreItem(systemRelationMap, core::SystemRelationNumber::none(), value);
}

api::SystemRelation Converter::convertSystemRelation(core::SystemRelationNumber value) const
{
    return findApiItem(systemRelationMap, api::SystemRelation::unspecified, value);
}

std::optional<core::SystemRelation> Converter::convertDirectionSystemRelation(api::SystemRelation value) const
{
    const auto compare = [&value](const std::pair<core::SystemRelation, api::SystemRelation> &v) {
        return v.second == value;
    };
    const auto it = std::find_if(directionSystemRelationMap.cbegin(), directionSystemRelationMap.cend(), compare);
    if (it == directionSystemRelationMap.cend())
    {
        return std::nullopt;
    }
    return it->first;
}

api::SystemRelation Converter::convertDirectionSystemRelation(core::SystemRelation value) const
{
    return findApiItem(directionSystemRelationMap, api::SystemRelation::unspecified, value);
}

core::StemValue Converter::convert(api::Stem value) const
{
    return findCoreItem(stemMap, core::StemValue::up(), value);
}

api::Stem Converter::convert(core::StemValue value) const
{
    return findApiItem(stemMap, api::Stem::unspecified, value);
}

core::LineType Converter::convert(api::LineType value) const
{
    return findCoreItem(lineType, core::LineType::solid(), value);
}

api::LineType Converter::convert(core::LineType value) const
{
    return findApiItem(lineType, api::LineType::unspecified, value);
}

core::ShowFrets Converter::convert(api::ShowFrets value) const
{
    return findCoreItem(showFretsMap, core::ShowFrets::numbers(), value);
}

api::ShowFrets Converter::convert(core::ShowFrets value) const
{
    return findApiItem(showFretsMap, api::ShowFrets::unspecified, value);
}

core::StaffType Converter::convert(api::StaffType value) const
{
    return findCoreItem(staffTypeMap, core::StaffType::regular(), value);
}

api::StaffType Converter::convert(core::StaffType value) const
{
    return findApiItem(staffTypeMap, api::StaffType::unspecified, value);
}

core::LineShape Converter::convert(api::TupletLineShape value) const
{
    return findCoreItem(lineShape, core::LineShape::straight(), value);
}

api::TupletLineShape Converter::convert(core::LineShape value) const
{
    return findApiItem(lineShape, api::TupletLineShape::unspecified, value);
}

core::WedgeType Converter::convert(api::WedgeType value) const
{
    return findCoreItem(wedgeMap, core::WedgeType::continue_(), value);
}

api::WedgeType Converter::convert(core::WedgeType value) const
{
    return findApiItem(wedgeMap, api::WedgeType::unspecified, value);
}

core::BarStyle Converter::convert(api::BarlineType value) const
{
    return findCoreItem(barlineMap, core::BarStyle::regular(), value);
}

core::StartStopDiscontinue Converter::convert(api::EndingType value) const
{
    return findCoreItem(endingMap, core::StartStopDiscontinue::start(), value);
}

api::EndingType Converter::convert(core::StartStopDiscontinue value) const
{
    return findApiItem(endingMap, api::EndingType::start, value);
}

core::BackwardForward Converter::convert(api::RepeatDirection value) const
{
    return findCoreItem(repeatDirectionMap, core::BackwardForward::backward(), value);
}

api::RepeatDirection Converter::convert(core::BackwardForward value) const
{
    return findApiItem(repeatDirectionMap, api::RepeatDirection::unspecified, value);
}

core::Winged Converter::convert(api::RepeatWinged value) const
{
    return findCoreItem(wingedMap, core::Winged::none(), value);
}

api::RepeatWinged Converter::convert(core::Winged value) const
{
    return findApiItem(wingedMap, api::RepeatWinged::unspecified, value);
}

api::BarlineType Converter::convert(core::BarStyle value) const
{
    return findApiItem(barlineMap, api::BarlineType::unsupported, value);
}

core::RightLeftMiddle Converter::convertBarlinePlacement(api::HorizontalAlignment value) const
{
    return findCoreItem(barlinePlacementMap, core::RightLeftMiddle::right(), value);
}

api::HorizontalAlignment Converter::convertBarlinePlacement(core::RightLeftMiddle value) const
{
    return findApiItem(barlinePlacementMap, api::HorizontalAlignment::unspecified, value);
}

core::LineEnd Converter::convert(api::LineHook value) const
{
    return findCoreItem(lineStopMap, core::LineEnd::none(), value);
}

api::LineHook Converter::convert(core::LineEnd value) const
{
    return findApiItem(lineStopMap, api::LineHook::unspecified, value);
}

core::GroupSymbolValue Converter::convert(api::BracketType value) const
{
    return findCoreItem(bracketMap, core::GroupSymbolValue::none(), value);
}

api::BracketType Converter::convert(core::GroupSymbolValue value) const
{
    return findApiItem(bracketMap, api::BracketType::unspecified, value);
}

core::GroupBarlineValue Converter::convert(api::GroupBarline value) const
{
    return findCoreItem(groupBarlineMap, core::GroupBarlineValue::yes(), value);
}

api::GroupBarline Converter::convert(core::GroupBarlineValue value) const
{
    return findApiItem(groupBarlineMap, api::GroupBarline::unspecified, value);
}

core::FermataShape Converter::convertFermata(api::MarkType value) const
{
    return findCoreItem(fermataMap, core::FermataShape::empty(), value);
}

api::MarkType Converter::convertFermata(core::FermataShape value) const
{
    return findApiItem(fermataMap, api::MarkType::unspecified, value);
}

core::SoundID Converter::convert(api::SoundID value) const
{
    return findCoreItem(instrumentMap, core::SoundID::keyboardPiano(), value);
}

api::SoundID Converter::convert(core::SoundID value) const
{
    return findApiItem(instrumentMap, api::SoundID::unspecified, value);
}

core::KindValue Converter::convert(api::ChordKind value) const
{
    return findCoreItem(kindMap, core::KindValue::none(), value);
}

api::ChordKind Converter::convert(core::KindValue value) const
{
    return findApiItem(kindMap, api::ChordKind::unspecified, value);
}

core::CancelLocation Converter::convert(api::CancelLocation value) const
{
    return findCoreItem(cancelLocationMap, core::CancelLocation::left(), value);
}

api::CancelLocation Converter::convert(core::CancelLocation value) const
{
    return findApiItem(cancelLocationMap, api::CancelLocation::unspecified, value);
}

core::LeftRight Converter::convert(api::FirstFretLocation value) const
{
    return findCoreItem(firstFretLocationMap, core::LeftRight::right(), value);
}

api::FirstFretLocation Converter::convert(core::LeftRight value) const
{
    return findApiItem(firstFretLocationMap, api::FirstFretLocation::unspecified, value);
}

core::HarmonyArrangement Converter::convert(api::BassArrangement value) const
{
    return findCoreItem(bassArrangementMap, core::HarmonyArrangement::horizontal(), value);
}

api::BassArrangement Converter::convert(core::HarmonyArrangement value) const
{
    return findApiItem(bassArrangementMap, api::BassArrangement::unspecified, value);
}

core::Mode Converter::convert(api::KeyMode value) const
{
    return findCoreItem(keyModeMap, core::Mode{}, value);
}

api::KeyMode Converter::convert(const core::Mode &value) const
{
    return findApiItem(keyModeMap, api::KeyMode::unsupported, value);
}

core::TimeSymbol Converter::convert(api::TimeSignatureSymbol value) const
{
    return findCoreItem(simpleTimeSymbolMap, core::TimeSymbol::normal(), value);
}

core::TimeSymbol Converter::convert(api::ComplexTimeSymbol value) const
{
    return findCoreItem(complexTimeSymbolMap, core::TimeSymbol::normal(), value);
}

api::ComplexTimeSymbol Converter::convert(core::TimeSymbol value) const
{
    return findApiItem(complexTimeSymbolMap, api::ComplexTimeSymbol::unspecified, value);
}

core::TimeSeparator Converter::convert(api::TimeSeparator value) const
{
    return findCoreItem(timeSeparatorMap, core::TimeSeparator::none(), value);
}

api::TimeSeparator Converter::convert(core::TimeSeparator value) const
{
    return findApiItem(timeSeparatorMap, api::TimeSeparator::unspecified, value);
}

core::TimeRelation Converter::convert(api::TimeRelation value) const
{
    return findCoreItem(timeRelationMap, core::TimeRelation::parentheses(), value);
}

api::TimeRelation Converter::convert(core::TimeRelation value) const
{
    return findApiItem(timeRelationMap, api::TimeRelation::unspecified, value);
}

api::GlassInstrument Converter::convert(core::GlassValue value) const
{
    return findApiItem(glassMap, api::GlassInstrument::glassHarmonica, value);
}

core::GlassValue Converter::convert(api::GlassInstrument value) const
{
    return findCoreItem(glassMap, core::GlassValue::glassHarmonica(), value);
}

api::MetalInstrument Converter::convert(core::MetalValue value) const
{
    return findApiItem(metalMap, api::MetalInstrument::agogo, value);
}

core::MetalValue Converter::convert(api::MetalInstrument value) const
{
    return findCoreItem(metalMap, core::MetalValue::agogo(), value);
}

api::WoodInstrument Converter::convert(core::WoodValue value) const
{
    return findApiItem(woodMap, api::WoodInstrument::bambooScraper, value);
}

core::WoodValue Converter::convert(api::WoodInstrument value) const
{
    return findCoreItem(woodMap, core::WoodValue::bambooScraper(), value);
}

api::PitchedInstrument Converter::convert(core::PitchedValue value) const
{
    return findApiItem(pitchedMap, api::PitchedInstrument::celesta, value);
}

core::PitchedValue Converter::convert(api::PitchedInstrument value) const
{
    return findCoreItem(pitchedMap, core::PitchedValue::celesta(), value);
}

api::MembraneInstrument Converter::convert(core::MembraneValue value) const
{
    return findApiItem(membraneMap, api::MembraneInstrument::bassDrum, value);
}

core::MembraneValue Converter::convert(api::MembraneInstrument value) const
{
    return findCoreItem(membraneMap, core::MembraneValue::bassDrum(), value);
}

api::EffectInstrument Converter::convert(core::EffectValue value) const
{
    return findApiItem(effectMap, api::EffectInstrument::anvil, value);
}

core::EffectValue Converter::convert(api::EffectInstrument value) const
{
    return findCoreItem(effectMap, core::EffectValue::anvil(), value);
}

api::BeaterValue Converter::convert(core::BeaterValue value) const
{
    return findApiItem(beaterMap, api::BeaterValue::bow, value);
}

core::BeaterValue Converter::convert(api::BeaterValue value) const
{
    return findCoreItem(beaterMap, core::BeaterValue::bow(), value);
}

api::StickType Converter::convert(core::StickType value) const
{
    return findApiItem(stickTypeMap, api::StickType::bassDrum, value);
}

core::StickType Converter::convert(api::StickType value) const
{
    return findCoreItem(stickTypeMap, core::StickType::bassDrum(), value);
}

api::StickMaterial Converter::convert(core::StickMaterial value) const
{
    return findApiItem(stickMaterialMap, api::StickMaterial::soft, value);
}

core::StickMaterial Converter::convert(api::StickMaterial value) const
{
    return findCoreItem(stickMaterialMap, core::StickMaterial::soft(), value);
}

api::StickLocation Converter::convert(core::StickLocation value) const
{
    return findApiItem(stickLocationMap, api::StickLocation::center, value);
}

core::StickLocation Converter::convert(api::StickLocation value) const
{
    return findCoreItem(stickLocationMap, core::StickLocation::center(), value);
}

api::TipDirection Converter::convert(core::TipDirection value) const
{
    return findApiItem(tipDirectionMap, api::TipDirection::unspecified, value);
}

core::TipDirection Converter::convert(api::TipDirection value) const
{
    return findCoreItem(tipDirectionMap, core::TipDirection::up(), value);
}

api::Enclosure Converter::convert(core::EnclosureShape value) const
{
    return findApiItem(enclosureMap, api::Enclosure::unspecified, value);
}

core::EnclosureShape Converter::convert(api::Enclosure value) const
{
    return findCoreItem(enclosureMap, core::EnclosureShape::none(), value);
}

api::SymbolSize Converter::convert(core::SymbolSize value) const
{
    return findApiItem(symbolSizeMap, api::SymbolSize::unspecified, value);
}

core::SymbolSize Converter::convert(api::SymbolSize value) const
{
    return findCoreItem(symbolSizeMap, core::SymbolSize::full(), value);
}

api::XmlSpace Converter::convert(core::XMLSpace value) const
{
    return findApiItem(xmlSpaceMap, api::XmlSpace::unspecified, value);
}

core::XMLSpace Converter::convert(api::XmlSpace value) const
{
    return findCoreItem(xmlSpaceMap, core::XMLSpace::default_(), value);
}

double Converter::convertToAlter(int semitones, double cents)
{
    double alter = 0.0;
    if (semitones != 0 || cents != 0.0)
    {
        double microtones = 0.0;
        if (cents != 0.0)
        {
            microtones = cents / 100.0;
        }
        alter = semitones + microtones;
        // Round to 6 decimal places to avoid floating-point representation noise
        // (e.g. -99.9999 / 100.0 gives -0.9999990000000001 instead of -0.999999).
        alter = std::round(alter * 1000000.0) / 1000000.0;
    }
    return alter;
}

std::pair<int, double> Converter::convertToSemitonesAndCents(double xmlAlter)
{
    double myCents = 0.0;
    const auto intAlter = static_cast<int>(xmlAlter);
    const auto micro = xmlAlter - static_cast<double>(intAlter);
    const auto microDistance = std::abs(micro);
    if (microDistance >= 0.000000000001)
    {
        const auto theCents = micro * 100.0;
        const auto theNarrowCents = static_cast<decltype(mx::api::PitchData::cents)>(theCents);
        myCents = theNarrowCents;
    }
    return {intAlter, myCents};
}

mx::core::Transpose Converter::convertToTranspose(const mx::api::TransposeData &inTransposeData)
{
    mx::core::Transpose transpose;
    transpose.setTranspose(convertToTransposeGroup(inTransposeData.chromatic, inTransposeData.diatonic));
    return transpose;
}

mx::core::TransposeGroup Converter::convertToTransposeGroup(int inChromatic, int inDiatonic)
{
    // the transpose element uses an octave-change element for intervals larger than an octave.
    // mx::api does away with the octave-change concept. so a translation is necessary.
    mx::core::TransposeGroup group;
    int octave = 0;

    if (inChromatic != 0)
    {
        octave = inChromatic / 12;
        const auto negative = inChromatic < 0;
        const auto absMod = std::abs(inChromatic) % 12;
        const auto chromatic = negative ? -1 * absMod : absMod;
        if (octave != 0)
        {
            group.setOctaveChange(octave);
        }
        group.setChromatic(mx::core::Semitones{mx::core::Decimal{static_cast<double>(chromatic)}});
    }

    auto harmonic = inDiatonic;
    if (octave != 0)
    {
        harmonic += octave * -7;
    }
    group.setDiatonic(harmonic);
    return group;
}

inline int figureOutDiatonic(int inChromatic)
{
    // guess the transposition based on chromatic only. try to choose less evil options based
    // on common transpositions and key signature accidental counts.
    switch (inChromatic)
    {
    case -11:
        return -6; // in Db
    case -10:
        return -6; // in D
    case -9:
        return -5; // in Eb
    case -8:
        return -5; // in E
    case -7:
        return -4; // in F
    case -6:
        return -3; // in Gb
    case -5:
        return -3; // in G
    case -4:
        return -2; // in Ab
    case -3:
        return -2; // in A
    case -2:
        return -1; // in Bb
    case -1:
        return -1; // in B
    case 0:
        return 0; // in C
    case 1:
        return 1; // in Db
    case 2:
        return 1; // in D
    case 3:
        return 2; // in Eb
    case 4:
        return 2; // in E
    case 5:
        return 3; // in F
    case 6:
        return 3; // in F#
    case 7:
        return 4; // in G
    case 8:
        return 5; // in Ab
    case 9:
        return 5; // in A
    case 10:
        return 6; // in Bb
    case 11:
        return 6; // in B
    default:
        return -1; // error
    }
}

mx::api::TransposeData Converter::convertToTransposeData(const mx::core::Transpose &inTranspose)
{
    auto out = convertToTransposeData(inTranspose.transpose());
    out.id = getId(inTranspose);
    return out;
}

mx::api::TransposeData Converter::convertToTransposeData(const mx::core::TransposeGroup &group)
{
    // the transpose element has restrictions in its usage that are not enforced by XSD range restrictions.
    // we do our best if the transpose element is used incorrectly, or the diatonic element (which is
    // optional in musicxml) is not present. TransposeData does away with the octave-change concept and
    // requires use of the diatonic value, so we translate as necessary.
    const int specifiedChromatic = static_cast<int>(group.chromatic().value().value());
    const std::optional<int> specifiedOctave = group.octaveChange();
    const std::optional<int> specifiedDiatonic = group.diatonic();
    int diatonic = 0;
    if (specifiedDiatonic.has_value())
    {
        // if diatonic is specified we will use it as-is
        diatonic = specifiedDiatonic.value();
    }
    else if (specifiedChromatic >= -11 && specifiedChromatic <= 11)
    {
        // if chromatic is used correctly, and diatonic is not given, we guess its value
        diatonic = figureOutDiatonic(specifiedChromatic);
    }
    else
    {
        // the transpose element is badly misused, make shit up
        const int octaves = specifiedChromatic / 12;
        int semitones = std::abs(specifiedChromatic) % 12;
        semitones *= specifiedChromatic < 0 ? -1 : 1;
        diatonic = figureOutDiatonic(semitones);
        diatonic += octaves * 7;
    }
    const auto octaves = specifiedOctave.has_value() ? specifiedOctave.value() : 0;
    diatonic += octaves * 7;
    const auto chromatic = specifiedChromatic + (octaves * 12);
    return mx::api::TransposeData{chromatic, diatonic};
}
} // namespace impl
} // namespace mx
