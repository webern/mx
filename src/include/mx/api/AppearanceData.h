// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"

#include <optional>
#include <string>

namespace mx
{
namespace api
{
enum class AppearanceType
{
    /// The line-width-type defines what type of line is being defined
    /// in a line-width element. Values include beam, bracket, dashes,
    /// enclosure, ending, extend, heavy barline, leger, light barline,
    /// octave shift, pedal, slur middle, slur tip, staff, stem, tie middle,
    /// tie tip, tuplet bracket, and wedge. This is left as a string so that
    /// other application-specific types can be defined, but it is made a
    /// separate type so that it can be redefined more strictly.
    LineWidth,

    /// The note-size-type type indicates the type of note being defined
    /// by a note-size element. The grace type is used for notes of cue
    /// size that that include a grace element. The cue type is used for
    /// all other notes with cue size, whether defined explicitly or
    /// implicitly via a cue element. The large type is used for notes of
    /// large size.
    NoteSize,

    /// The distance-type defines what type of distance is being defined
    /// in a distance element. Values include beam and hyphen. This is
    /// left as a string so that other application-specific types can be
    /// defined, but it is made a separate type so that it can be redefined
    /// more strictly.
    Distance,

    /// A graphical setting that MusicXML does not define. Programs choose their
    /// own names and contents for these, so another program may not understand
    /// them. The content can be a number or words; see AppearanceData::text.
    OtherAppearance,
};

class AppearanceData
{
  public:
    AppearanceData();

  public:
    AppearanceType appearanceType;
    std::string appearanceSubType;

    /// The setting's number. For an OtherAppearance that has text, leave it at
    /// 0, because the text is written in its place.
    double value;

    /// The content of an OtherAppearance that is words and not a number, such
    /// as "hide". It is an empty string when the element is empty. Leave it
    /// absent when the content is a number, and use value. The other appearance
    /// types are always numbers and ignore it.
    std::optional<std::string> text;
};

MXAPI_EQUALS_BEGIN(AppearanceData)
MXAPI_EQUALS_MEMBER(appearanceType)
MXAPI_EQUALS_MEMBER(appearanceSubType)
MXAPI_EQUALS_MEMBER(value)
MXAPI_EQUALS_MEMBER(text)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(AppearanceData);

} // namespace api
} // namespace mx
