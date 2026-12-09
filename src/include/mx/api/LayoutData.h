// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/MeasureData.h"
#include "mx/api/PageData.h"
#include "mx/api/SystemData.h"

#include <map>

namespace mx
{
namespace api
{
// How page layout works
// ======================
//
// This note describes the whole picture in one place. Each layout type explains its own role and
// points back here.
//
// Tenths
// ------
//
// Every layout distance is in tenths of a staff space. A staff space is the gap between two lines
// of a normal-sized staff, so a normal five-line staff is 40 tenths tall.
//
// A tenth is the same size everywhere in the score. A staff drawn smaller or larger than normal,
// such as a cue staff or an ossia, does not change it. Distances near that staff are still
// measured in the score's tenths, which come from a normal-sized staff.
//
// To turn tenths into real sizes, DefaultsData::scalingMillimeters and DefaultsData::scalingTenths
// say how many millimeters equal how many tenths. When scalingTenths is 40, scalingMillimeters is
// the height of a normal staff. Changing them makes the whole layout grow or shrink together.
//
// Pages, systems and staves
// -------------------------
//
// A page has a size and four margins. A system is one line of music across the page: the staves
// that are read at the same time, from top to bottom. Systems are stacked down the page. Each
// system has its own left and right margins, measured in from the page margins, which is how the
// first system gets its indent.
//
// A part, here and throughout mx, is one instrument's music in the score: a PartData, which is
// MusicXML's `<part>`. A flute part has one staff, and a piano part usually has two. It does not
// mean the printed part handed to a player; mx does not describe the layout of those.
//
// The vertical spacing comes from three distances. Each one is set on the lower thing and gives the
// empty space above it, measured up from its top staff line:
//
//   - The top system distance is set on the first system of a page. It is the space from the
//     page's top margin down to that system.
//   - The system distance is set on a system. It is the space from the bottom line of the system
//     above down to this one. The first system on a page uses the top system distance instead.
//   - The staff distance is set on a staff. It is the space from the bottom line of the staff above
//     down to this one, in the same system. The top staff of a system does not use it.
//
// Defaults, and changes for one system or page
// --------------------------------------------
//
// Layout is given in two layers. ScoreData::defaults (DefaultsData) holds the values for the whole
// score. ScoreData::layout holds LayoutData entries, keyed by measure index, that can start a new
// system or page and can change the layout of that one system or page.
//
// A change does not carry forward. It applies only to the system or page that its measure is on.
// The next system or page goes back to the defaults. Anything that a change leaves unset also
// comes from the defaults. To keep a change going over several pages, repeat it at the start of
// each page.
//
// The space between staves follows the same two layers, but it is stored with the parts. The
// defaults are in DefaultsData::staffDistances. A change for one system is StaffData::staffDistance,
// set on the staff in the measure where the system begins.
// It sits on the part's staves rather than in ScoreData::layout because in MusicXML each part
// gives the spacing of its staves.
//
// Breaks
// ------
//
// SystemData::newSystem and PageData::newPage make the keyed measure the first measure of a new
// system or page. `no` asks the reading program not to break there, and `unspecified` leaves it
// to the program. A score without any breaks lets the reading program decide where each line ends.
//
// In MusicXML
// -----------
//
// DefaultsData is the `<defaults>` element. Each LayoutData is a `<print>` element at the start of
// a measure. Each StaffData::staffDistance is a `<staff-layout>` inside the `<print>` of that
// part's measure.
//
// MusicXML says that a `<print>`'s system layout need only be written to and read from the first
// visible part in the score. It does not say where the page layout or page number go, but
// programs put them in the top part too.
//
// mx writes breaks into every part, and writes page and system layout and the page number into the
// top part only. It reads them from the top part only.

/// One entry in ScoreData::layout: a system break, a page break, or a change of layout for one
/// system or page. It is keyed by the index of the measure where it takes effect. See "How page
/// layout works" at the top of this file.
///
/// For example, to start a new page at measure index 39:
/// `score.layout.emplace( 39, LayoutData{ true, true } );`
class LayoutData
{
  public:
    /// A system break, and changes to the layout of the system that this measure is on.
    SystemData system;

    /// A page break, and changes to the layout of the page that this measure is on.
    PageData page;

    /// Convenience constructor for the use case where we only care
    /// about specifying system breaks and page breaks. That is, if you
    /// do not need to fuss with margins or spacing and only want to
    /// indicate the start of a new system or page, you can use this
    /// constructor. The first bool indicates that a new system should
    /// start. The second bool indicates that a new page should also
    /// start. For example: `LayoutData{ true }` produces
    /// `<print new-system="yes" />` and `LayoutData{ true, true }`
    /// produces `<print new-system="yes" new-page="yes" />`
    inline explicit LayoutData(bool inNewSystem, bool inNewPage = false)
        : system{inNewSystem ? Bool::yes : Bool::unspecified}, page{inNewPage ? Bool::yes : Bool::unspecified}
    {
    }

    /// The default constructor does not specify any page or system
    /// details. i.e. a default constructed object will not produce a
    /// `<print>` element.
    inline LayoutData() : LayoutData{SystemData{}, PageData{}}
    {
    }

    /// The explicit constructor takes fully constructed members.
    inline explicit LayoutData(SystemData inSystem, PageData inPage)
        : system{std::move(inSystem)}, page{std::move(inPage)}
    {
    }

    /// Tells us whether any members have been specified or not.
    inline bool isUsed() const
    {
        return system.isUsed() || page.isUsed();
    }
};

MXAPI_EQUALS_BEGIN(LayoutData)
MXAPI_EQUALS_MEMBER(system)
MXAPI_EQUALS_MEMBER(page)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(LayoutData);

inline bool operator==(const std::map<MeasureIndex, LayoutData> &a, const std::map<MeasureIndex, LayoutData> &b)
{
    if (a.size() != b.size())
    {
        return false;
    }
    auto ai = a.cbegin();
    auto bi = b.cbegin();
    const auto aend = a.cend();
    const auto bend = b.cend();
    for (; ai != aend && bi != bend; ++ai, ++bi)
    {
        if (ai->first != bi->first)
        {
            return false;
        }
        if (ai->second != bi->second)
        {
            return false;
        }
    }
    return true;
}
} // namespace api
} // namespace mx
