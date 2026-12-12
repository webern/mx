// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/api/ChordData.h"

namespace mx
{
namespace api
{

////////////////////////////////////////////////////////////////////////////////
// CTOR AND COPY ///////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

ExtensionComponentFonts::ExtensionComponentFonts() : value{}, alter{}, type{}
{
}

Extension::Extension()
    : extensionType{ExtensionType::add}, extensionAlter{ExtensionAlter::none}, extensionNumber{ExtensionNumber::first},
      printObject{Bool::unspecified}, componentFonts{}
{
}

ChordComponentFonts::ChordComponentFonts()
    : root{}, rootAlter{}, kind{}, bass{}, bassAlter{}, bassSeparator{}, numeralRoot{}, numeralAlter{}, function{},
      inversion{}
{
}

FrameNoteData::FrameNoteData()
    : stringNumber{1}, fretNumber{0}, fingering{0}, isFingeringSpecified{false}, barre{FrameBarre::none}
{
}

FrameData::FrameData()
    : stringCount{6}, fretCount{4}, unplayed{}, firstFret{1}, isFirstFretSpecified{false}, firstFretText{},
      firstFretLocation{FirstFretLocation::unspecified}, notes{}, id{}
{
}

ChordData::ChordData()
    : harmonyChordSource{HarmonyChordSource::root}, root{Step::c}, rootAlter{0}, rootText{}, functionText{},
      numeralRoot{0}, numeralRootText{}, numeralAlter{0}, hasNumeralAlter{false}, hasNumeralKey{false},
      numeralKeyFifths{0}, numeralMode{NumeralMode::unspecified}, chordKind{ChordKind::unspecified}, text{},
      useSymbols{Bool::unspecified}, stackDegrees{Bool::unspecified}, parenthesesDegrees{Bool::unspecified},
      bass{Step::unspecified}, bassAlter{0}, bassText{}, bassSeparator{}, bassArrangement{BassArrangement::unspecified},
      inversion{0}, hasInversion{false}, extensions{}, miscData{}, hasFrameData{false}, frameData{},
      printFrame{Bool::unspecified}, positionData{}, fontData{}, componentFonts{}, level{}, footnote{}
{
}

////////////////////////////////////////////////////////////////////////////////
// PUBLIC FUNCTIONS ////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// PRIVATE FUNCTIONS ///////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

} // namespace api
} // namespace mx
