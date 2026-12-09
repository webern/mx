// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/AppearanceData.h"
#include "mx/api/FontData.h"
#include "mx/api/PageLayoutData.h"
#include "mx/api/SystemLayoutData.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace mx
{
namespace api
{
/// Corresponds to a `<lyric-font>` default. It is a `FontData` plus the
/// optional `number` and `name` attributes that identify which lyric
/// line/verse the font applies to.
struct LyricFontData
{
    std::string number;
    std::string name;
    FontData font;
};

MXAPI_EQUALS_BEGIN(LyricFontData)
MXAPI_EQUALS_MEMBER(number)
MXAPI_EQUALS_MEMBER(name)
MXAPI_EQUALS_MEMBER(font)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(LyricFontData);

/// The layout settings for the whole score, along with its default fonts. See "How page layout
/// works" in SystemData.h for how these fit together.
///
/// These values apply everywhere unless something closer changes them. An entry of
/// ScoreData::pages or ScoreData::systems can change the layout of one page or one system, and
/// SystemData::staffDistances can change the space above a staff for one system. When the change
/// ends, the score goes back to these values.
///
/// This is MusicXML's `<defaults>` element.
class DefaultsData
{
  public:
    /// How big a tenth is on paper. Every layout distance in the score is in tenths of a staff
    /// space, and this pair turns them into real sizes: scalingMillimeters millimeters equal
    /// scalingTenths tenths.
    ///
    /// The simplest way to read it is to set scalingTenths to 40, the height of a five-line staff.
    /// Then scalingMillimeters is the height of a staff. For example, Finale writes 7.2319
    /// millimeters for 40 tenths, which means its staves are 7.2319 mm tall.
    ///
    /// Set both values or neither. DOUBLE_UNSPECIFIED (the default) means the score does not give
    /// a scaling. A later version of mx may give tenths and millimeters their own types; see
    /// https://github.com/webern/mx/issues/99.
    Double scalingMillimeters;

    /// The number of tenths that equal scalingMillimeters millimeters. Usually 40. A tenth is the
    /// same size everywhere in the score, even next to a staff drawn smaller or larger than normal;
    /// see "How page layout works" in SystemData.h.
    Double scalingTenths;

    inline Double tenthsPerMillimeter() const
    {
        return scalingTenths / scalingMillimeters;
    }

    inline Double tenthsPerInch() const
    {
        return tenthsPerMillimeter() * 25.4;
    }

    /// The page size and margins for every page. PageData can change them for one page.
    PageLayoutData pageLayout;

    /// The system margins and the space above each system, for every system. SystemData can change
    /// them for one system.
    SystemLayoutData systemLayout;

    /// The space above particular staves, for every system, in tenths. SystemData::staffDistances
    /// can change an entry for one system. See "How page layout works" in SystemData.h.
    ///
    /// The key is a zero-based staff index within a part, and an entry applies to that staff in every
    /// part that has it. Each entry is measured from the bottom line of the staff above to the top
    /// line of the keyed staff. Only the staves that the score gives a spacing are here.
    ///
    /// Key 0 is the space above the first staff of every part. The staff above it is the last staff
    /// of the part above, so key 0 is the gap between two instruments. The top part of a system
    /// does not have a staff above it, so it does not use key 0.
    ///
    /// Key 1 and higher are spaces inside a part. For example, key 1 is the space between the first
    /// and second staves of every part that has two or more, such as a piano.
    std::map<int, double> staffDistances;

    std::vector<AppearanceData> appearance;

    /// The `<music-font>` default. Engaged when the score declares a default
    /// font for musical symbols.
    std::optional<FontData> musicFont;

    /// The `<word-font>` default. Engaged when the score declares a default
    /// font for text directions and words.
    std::optional<FontData> wordFont;

    /// The `<lyric-font>` defaults (one per lyric line/verse).
    std::vector<LyricFontData> lyricFonts;

    DefaultsData()
        : scalingMillimeters{DOUBLE_UNSPECIFIED}, scalingTenths{DOUBLE_UNSPECIFIED}, pageLayout{}, systemLayout{},
          staffDistances{}, appearance{}, musicFont{}, wordFont{}, lyricFonts{}
    {
    }
};

MXAPI_EQUALS_BEGIN(DefaultsData)
MXAPI_EQUALS_MEMBER(pageLayout)
MXAPI_EQUALS_MEMBER(systemLayout)
MXAPI_EQUALS_MEMBER(staffDistances)
MXAPI_EQUALS_MEMBER(appearance)
MXAPI_EQUALS_MEMBER(musicFont)
MXAPI_EQUALS_MEMBER(wordFont)
if (!areVectorsEqual(lhs.lyricFonts, rhs.lyricFonts))
{
    MX_SHOW_UNEQUAL("DefaultsData", "lyricFonts");
    return false;
}
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(DefaultsData);
} // namespace api
} // namespace mx
