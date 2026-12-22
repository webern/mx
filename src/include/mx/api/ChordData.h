// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/FontData.h"
#include "mx/api/FootnoteData.h"
#include "mx/api/Id.h"
#include "mx/api/LevelData.h"
#include "mx/api/MiscData.h"
#include "mx/api/PitchData.h"
#include "mx/api/PositionData.h"

namespace mx
{
namespace api
{
enum class ChordKind
{
    unspecified,
    major,
    minor,
    augmented,
    diminished,
    dominant,
    majorSeventh,
    minorSeventh,
    diminishedSeventh,
    augmentedSeventh,
    halfDiminished,
    majorMinor,
    majorSixth,
    minorSixth,
    dominantNinth,
    majorNinth,
    minorNinth,
    dominant11Th,
    major11Th,
    minor11Th,
    dominant13Th,
    major13Th,
    minor13Th,
    suspendedSecond,
    suspendedFourth,
    neapolitan,
    italian,
    french,
    german,
    pedal,
    power,
    tristan,
    other,
    none
};

enum class ExtensionType
{
    add,
    remove,
    alter
};

enum class ExtensionNumber
{
    first,
    second,
    third,
    fourth,
    fifth,
    sixth,
    seventh,
    ninth,
    eleventh,
    thirteenth,
};

enum class ExtensionAlter
{
    none,
    flat,
    sharp,
    doubleFlat,
    doubleSharp
};

// The fonts of the pieces of a chord-symbol degree, such as the "add", the sharp, and the "9" of
// "add#9". Leave a piece's font unspecified to print it in the chord symbol's font.
class ExtensionComponentFonts
{
  public:
    ExtensionComponentFonts();

    // The degree number, such as the 9 of "#9".
    FontData value;
    // The accidental before the degree number, such as the sharp of "#9".
    FontData alter;
    // The word that says what the degree does, such as "add" or "omit".
    FontData type;
};

MXAPI_EQUALS_BEGIN(ExtensionComponentFonts)
MXAPI_EQUALS_MEMBER(value)
MXAPI_EQUALS_MEMBER(alter)
MXAPI_EQUALS_MEMBER(type)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(ExtensionComponentFonts);

class Extension
{
  public:
    Extension();

    ExtensionType extensionType;
    ExtensionAlter extensionAlter;
    ExtensionNumber extensionNumber;
    Bool printObject;
    // Fonts for the pieces of this degree that print differently from the rest of the chord symbol.
    ExtensionComponentFonts componentFonts;

    inline int getAlterValue() const
    {
        switch (extensionAlter)
        {
        case ExtensionAlter::none:
            return 0;
        case ExtensionAlter::flat:
            return -1;
        case ExtensionAlter::sharp:
            return 1;
        case ExtensionAlter::doubleFlat:
            return -2;
        case ExtensionAlter::doubleSharp:
            return 2;
        }
        return 0;
    }

    inline void setAlterValue(int inAlterValue)
    {
        if (inAlterValue <= -2)
        {
            extensionAlter = ExtensionAlter::doubleFlat;
        }
        else if (inAlterValue == -1)
        {
            extensionAlter = ExtensionAlter::flat;
        }
        else if (inAlterValue == 0)
        {
            extensionAlter = ExtensionAlter::none;
        }
        else if (inAlterValue == 1)
        {
            extensionAlter = ExtensionAlter::sharp;
        }
        else if (inAlterValue >= 2)
        {
            extensionAlter = ExtensionAlter::doubleSharp;
        }
    }
};

MXAPI_EQUALS_BEGIN(Extension)
MXAPI_EQUALS_MEMBER(extensionType)
MXAPI_EQUALS_MEMBER(extensionAlter)
MXAPI_EQUALS_MEMBER(extensionNumber)
MXAPI_EQUALS_MEMBER(printObject)
MXAPI_EQUALS_MEMBER(componentFonts)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(Extension);

enum class FrameBarre
{
    none,
    start,
    stop
};

// Which side of the frame the first-fret label is printed on. Guitar chord diagrams conventionally
// carry it to the right of the grid.
enum class FirstFretLocation
{
    unspecified,
    left,
    right
};

class FrameNoteData
{
  public:
    FrameNoteData();

    int stringNumber;
    int fretNumber;
    int fingering;
    bool isFingeringSpecified;
    FrameBarre barre;
};

MXAPI_EQUALS_BEGIN(FrameNoteData)
MXAPI_EQUALS_MEMBER(stringNumber)
MXAPI_EQUALS_MEMBER(fretNumber)
MXAPI_EQUALS_MEMBER(fingering)
MXAPI_EQUALS_MEMBER(isFingeringSpecified)
MXAPI_EQUALS_MEMBER(barre)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(FrameNoteData);

class FrameData
{
  public:
    FrameData();

    int stringCount;
    int fretCount;
    // What to display above a string without a frame note, such as "x" for a muted string.
    std::optional<std::string> unplayed;
    int firstFret;
    bool isFirstFretSpecified;
    // The label printed beside the frame naming the fret it starts on, such as "5fr." for a frame
    // whose top space is the fifth fret. Leave absent to print the fret number by itself.
    std::optional<std::string> firstFretText;
    FirstFretLocation firstFretLocation;
    std::vector<FrameNoteData> notes;

    // The id attribute of the <frame> element (see Id.h).
    std::optional<Id> id;
};

MXAPI_EQUALS_BEGIN(FrameData)
MXAPI_EQUALS_MEMBER(stringCount)
MXAPI_EQUALS_MEMBER(fretCount)
MXAPI_EQUALS_MEMBER(unplayed)
MXAPI_EQUALS_MEMBER(firstFret)
MXAPI_EQUALS_MEMBER(isFirstFretSpecified)
MXAPI_EQUALS_MEMBER(firstFretText)
MXAPI_EQUALS_MEMBER(firstFretLocation)
MXAPI_EQUALS_MEMBER(notes)
MXAPI_EQUALS_MEMBER(id)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(FrameData);

// A harmony-chord identifies its pitch source one of three mutually exclusive ways (the MusicXML
// harmony-chord choice): a 'root' (pop-style chord symbol, the default), a 'numeral' (Roman numeral
// / Nashville number for functional harmony, MusicXML 4.0), or the deprecated 'function' string.
enum class HarmonyChordSource
{
    root,
    numeral,
    function
};

// The mode used to interpret a numeral when it differs from the key signature
// (the MusicXML numeral-mode element). MusicXML requires a numeral-mode inside every numeral-key,
// so 'unspecified' is only meaningful when there is no numeral-key; combined with hasNumeralKey it
// is written out as 'major' (see DirectionWriter and the numeralMode field below).
enum class NumeralMode
{
    unspecified,
    major,
    minor,
    naturalMinor,
    melodicMinor,
    harmonicMinor
};

// Where the bass note of a slash chord is printed relative to the chord symbol before it. vertical
// puts the bass below the chord, as in a fraction. horizontal puts it to the right, as in C/G.
// diagonal puts it below and to the right. unspecified leaves the choice to the notation software.
enum class BassArrangement
{
    unspecified,
    vertical,
    horizontal,
    diagonal
};

// The fonts of the pieces of a chord symbol, for a symbol whose pieces do not all print in the same
// font. A chord symbol often prints its accidentals in a music font and its letters in a text font,
// or its suffix in a smaller size than its root. Leave a piece's font unspecified to print it in the
// chord symbol's font (ChordData::fontData).
class ChordComponentFonts
{
  public:
    ChordComponentFonts();

    // The root's letter, or its rootText, such as the C of "C#m7".
    FontData root;
    // The accidental after the root, such as the sharp of "C#m7".
    FontData rootAlter;
    // The chord kind's text after the root, such as the "m7" of "C#m7".
    FontData kind;
    // The bass note's letter, or its bassText, such as the G of "C/G".
    FontData bass;
    // The accidental after the bass note, such as the flat of "C/Bb".
    FontData bassAlter;
    // The text between the chord and its bass note, such as the "/" of "C/G" or the "on" of "C on G".
    FontData bassSeparator;
    // The numeral of a Roman-numeral or Nashville-number chord, such as the "V" of "V7".
    FontData numeralRoot;
    // The accidental before the numeral, such as the flat of "bVII".
    FontData numeralAlter;
    // The text of a chord written with functionText.
    FontData function;
    // The inversion number of a chord that shows its inversion.
    FontData inversion;
};

MXAPI_EQUALS_BEGIN(ChordComponentFonts)
MXAPI_EQUALS_MEMBER(root)
MXAPI_EQUALS_MEMBER(rootAlter)
MXAPI_EQUALS_MEMBER(kind)
MXAPI_EQUALS_MEMBER(bass)
MXAPI_EQUALS_MEMBER(bassAlter)
MXAPI_EQUALS_MEMBER(bassSeparator)
MXAPI_EQUALS_MEMBER(numeralRoot)
MXAPI_EQUALS_MEMBER(numeralAlter)
MXAPI_EQUALS_MEMBER(function)
MXAPI_EQUALS_MEMBER(inversion)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(ChordComponentFonts);

class ChordData
{
  public:
    ChordData();

  public:
    // Which of the mutually exclusive harmony-chord alternatives is in use. Defaults to 'root',
    // which preserves the historical behavior; 'root', 'rootAlter', 'numeral*', and 'functionText'
    // are interpreted according to this value.
    HarmonyChordSource harmonyChordSource;

    Step root;
    int rootAlter;
    // How the root is spelled in place of its letter name, such as "Do" for C in solfege or "H" for
    // B in German. Leave absent to print the letter. An empty string is different from absent: it
    // prints an empty root, and the rest of the chord symbol still prints. Spell only the
    // step, because rootAlter is still printed beside the text: B-flat in solfege is "Si" with a
    // rootAlter of -1, not "Sib". Used only when harmonyChordSource == root.
    std::optional<std::string> rootText;

    // The deprecated MusicXML <function> element: Roman numeral text such as "V". Used only when
    // harmonyChordSource == function.
    std::string functionText;

    // The MusicXML 4.0 <numeral>. Used only when harmonyChordSource == numeral.
    // numeralRoot is a scale degree 1-7; numeralRootText is how it is shown, such as "V" as a Roman
    // numeral or "5" as a Nashville number. Leave numeralRootText empty to let the notation software
    // choose.
    int numeralRoot;
    std::string numeralRootText;
    // The numeral-alter (chromatic alteration of the numeral root), in semitones.
    int numeralAlter;
    bool hasNumeralAlter;
    // The optional <numeral-key> (key local to the numeral): numeral-fifths plus numeral-mode.
    // When hasNumeralKey is true, numeralMode must name a concrete mode: numeral-mode is required by
    // MusicXML inside numeral-key, so leaving it 'unspecified' is a contradiction that the writer
    // resolves by emitting 'major'.
    bool hasNumeralKey;
    int numeralKeyFifths;
    NumeralMode numeralMode;

    ChordKind chordKind;
    // How the kind is spelled beside the root, such as "maj7" or "m". Leave absent to let the
    // notation software choose the spelling. An empty string is different from absent: the kind is
    // spelled with nothing, so C major is written "C" instead of "Cmaj".
    std::optional<std::string> text;
    Bool useSymbols;
    // How the chord's degree alterations (the 'extensions' below) are laid out next to the chord
    // symbol. stackDegrees stacks them vertically instead of running them left to right;
    // parenthesesDegrees wraps all of them in parentheses, e.g. C7(#9b13). These are the MusicXML
    // stack-degrees and parentheses-degrees attributes; unspecified leaves the choice to the
    // notation software rendering the score.
    Bool stackDegrees;
    Bool parenthesesDegrees;
    Step bass;
    int bassAlter;
    // How the bass note after the slash is spelled in place of its letter name, such as "Sol" for
    // the G of C/G. Leave absent to print the letter. An empty string is different from absent: it
    // prints an empty bass note. Spell only the step, because bassAlter is still printed beside the
    // text. Used only when bass is set.
    std::optional<std::string> bassText;
    // Text printed between the chord symbol and its bass note in place of the usual slash or line,
    // such as "on" for "C on G". Leave absent to print the slash. Used only when bass is set.
    std::optional<std::string> bassSeparator;
    // Where the bass note is printed relative to the chord symbol. Used only when bass is set.
    BassArrangement bassArrangement;
    // The MusicXML <inversion> (0 = root position, 1 = first inversion, ...). Present only when
    // hasInversion is true.
    int inversion;
    bool hasInversion;
    std::vector<Extension> extensions;
    std::vector<MiscData> miscData;
    // The chord diagram, used only when hasFrameData is true. The chords of one direction share a
    // single diagram, so give them all the same one; when they differ, the last chord that has one
    // is used, and the loss of the others is reported (see Diagnostics.h).
    bool hasFrameData;
    FrameData frameData;
    // Whether the chord diagram (frameData) is printed. Unspecified leaves it to the notation
    // software. The chords of one direction share a single print-frame, so give them all the same
    // value; when they differ, the first chord that is not unspecified is used.
    Bool printFrame;
    PositionData positionData;
    // The font the chord symbol prints in. The chords of one direction share a single font, so give
    // them all the same value; when they differ, the first chord that specifies a font is used.
    FontData fontData;
    // Fonts for the pieces of the chord symbol that print differently from fontData.
    ChordComponentFonts componentFonts;

    // The editorial status of the chord symbol (see LevelData), for example a chord the editor
    // supplied. The chords of one direction share a single level, so give them all the same
    // value; when they differ, the first chord that has one is used.
    std::optional<LevelData> level;

    // Editorial commentary about the chord symbol, printed as a footnote (see FootnoteData). The
    // chords of one direction share a single footnote, the same way they share level.
    std::optional<FootnoteData> footnote;
};

MXAPI_EQUALS_BEGIN(ChordData)
MXAPI_EQUALS_MEMBER(harmonyChordSource)
MXAPI_EQUALS_MEMBER(root)
MXAPI_EQUALS_MEMBER(rootAlter)
MXAPI_EQUALS_MEMBER(rootText)
MXAPI_EQUALS_MEMBER(functionText)
MXAPI_EQUALS_MEMBER(numeralRoot)
MXAPI_EQUALS_MEMBER(numeralRootText)
MXAPI_EQUALS_MEMBER(numeralAlter)
MXAPI_EQUALS_MEMBER(hasNumeralAlter)
MXAPI_EQUALS_MEMBER(hasNumeralKey)
MXAPI_EQUALS_MEMBER(numeralKeyFifths)
MXAPI_EQUALS_MEMBER(numeralMode)
MXAPI_EQUALS_MEMBER(chordKind)
MXAPI_EQUALS_MEMBER(text)
MXAPI_EQUALS_MEMBER(useSymbols)
MXAPI_EQUALS_MEMBER(stackDegrees)
MXAPI_EQUALS_MEMBER(parenthesesDegrees)
MXAPI_EQUALS_MEMBER(bass)
MXAPI_EQUALS_MEMBER(bassAlter)
MXAPI_EQUALS_MEMBER(bassText)
MXAPI_EQUALS_MEMBER(bassSeparator)
MXAPI_EQUALS_MEMBER(bassArrangement)
MXAPI_EQUALS_MEMBER(inversion)
MXAPI_EQUALS_MEMBER(hasInversion)
MXAPI_EQUALS_MEMBER(extensions)
MXAPI_EQUALS_MEMBER(miscData)
MXAPI_EQUALS_MEMBER(hasFrameData)
MXAPI_EQUALS_MEMBER(frameData)
MXAPI_EQUALS_MEMBER(printFrame)
MXAPI_EQUALS_MEMBER(positionData)
MXAPI_EQUALS_MEMBER(fontData)
MXAPI_EQUALS_MEMBER(componentFonts)
MXAPI_EQUALS_MEMBER(level)
MXAPI_EQUALS_MEMBER(footnote)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(ChordData);

} // namespace api
} // namespace mx
