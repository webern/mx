// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/MeasureData.h"
#include "mx/api/SystemLayoutData.h"

#include <map>
#include <string>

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
// Systems and pages
// -----------------
//
// ScoreData::systems lists the systems of the score in measure order. Each SystemData names the
// measure where its system begins, and the system ends at the next listed system at the latest, or
// at the end of the score. To find the listed system that a measure belongs to, take the last system
// that begins at or before it.
//
// A listed system is a line break that the score asks for, not a promise that its measures fit on
// one line. The program that lays out the score may still break a long system into several lines.
// The system's layout and staff distances then apply to the first of those lines only, and the
// lines after it use the defaults. Set SystemData::keepTogether to ask for one line. When every
// listed system fits on its line and the list begins at measure 0, systems[2] is the third line of
// music in the score.
//
// ScoreData::pages lists the pages the same way. Each page should begin with the first measure of a
// listed system, so that a page break is also a line break that the systems list shows.
//
// A score with empty systems and pages lets the program that reads it decide where each line and
// page ends. Listing systems makes those line breaks part of the score, and listing pages does the
// same for page breaks. The first system and the first page always begin at measure 0, whether or
// not they are listed. List them to change their layout or to give the first page a number, and to
// keep each index equal to the position of its system or page in the score.
//
// Defaults, and changes for one system or page
// --------------------------------------------
//
// Layout is given in two layers. ScoreData::defaults (DefaultsData) holds the values for the whole
// score. A SystemData or PageData can change some of them for that one system or page.
//
// A change does not carry forward. It applies only to its own system or page, and the next one goes
// back to the defaults. Anything that a change leaves unset also comes from the defaults. To keep a
// change going over several pages, repeat it on each page.
//
// The space between staves follows the same two layers. The defaults are in
// DefaultsData::staffDistances, and SystemData::staffDistances changes them for one system.
//
// In MusicXML
// -----------
//
// DefaultsData is the `<defaults>` element. MusicXML does not have an element for a system or a
// page. It puts a `<print>` element at the start of the measure where a system or page begins,
// with `new-system="yes"` or `new-page="yes"`, and that `<print>` also holds the layout changes for
// that system or page.
//
// mx writes the breaks into every part and reads them from the top part. It writes the system
// layout, the page layout and the page number into the top part only. MusicXML suggests the first
// part that is shown, and some programs leave them out of a hidden top part, so mx reads each of
// them from the first part that has it. It writes each part's staff distances into the `<print>`
// of that part, as `<staff-layout>` elements.

/// One system of the score: a line of music across the page, and the changes to its layout. The
/// changes apply to this system only, and the next system goes back to the defaults. See "How page
/// layout works" at the top of this file.
///
/// For example, to start the third system at measure index 8 with more room above the cello:
///
/// ```
/// score.systems.resize(3);
/// score.systems[1].firstMeasureIndex = 4;
/// score.systems[2].firstMeasureIndex = 8;
/// score.systems[2].staffDistances["cello"][0] = 90.0;
/// ```
class SystemData
{
  public:
    /// The index of the measure where this system begins. Measure 0 always begins the first system.
    ///
    /// Keep ScoreData::systems in measure order, with at most one system for each measure. mx writes
    /// them in measure order and joins two systems that begin at the same measure, and reports
    /// either change as a diagnostic. A system that begins before measure 0 or after the last
    /// measure is not written.
    MeasureIndex firstMeasureIndex = 0;

    /// Changes to the margins and spacing of this one system. Anything left unset comes from
    /// DefaultsData::systemLayout.
    SystemLayoutData layout{};

    /// The space above particular staves in this system, in tenths, for the staves that need more
    /// or less room than DefaultsData::staffDistances gives them.
    ///
    /// The outer key names the part by its ID, PartData::uniqueId, so the spacing stays with its
    /// instrument when parts are added or removed. For this to work, give every part an ID that no
    /// other part has. A part ID that several parts share sets the spacing of the first of them only.
    /// The inner map has the same shape as
    /// DefaultsData::staffDistances, for that one part: a zero-based staff index within the part,
    /// to the space from the bottom line of the staff above to the top line of that staff.
    ///
    /// The staff above is the staff drawn just above, even when it belongs to another part. For the
    /// second staff of a piano part, it is the piano's first staff. For the first staff of a part,
    /// it is the bottom staff of the part above. The top staff of the system does not have a staff
    /// above it, so a value there does not do anything.
    ///
    /// A part ID that no part has, or a staff index that the part does not have, is not written.
    std::map<std::string, std::map<int, double>> staffDistances;

    /// True asks the program that lays out the score to keep all of this system's measures on one
    /// line, rather than starting a new line partway through. False, the default, lets it start a
    /// new line where it needs to.
    ///
    /// In MusicXML this is `new-system="no"` on each measure of the system after its first.
    bool keepTogether = false;
};

MXAPI_EQUALS_BEGIN(SystemData)
MXAPI_EQUALS_MEMBER(firstMeasureIndex)
MXAPI_EQUALS_MEMBER(layout)
MXAPI_EQUALS_MEMBER(staffDistances)
MXAPI_EQUALS_MEMBER(keepTogether)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(SystemData);
} // namespace api
} // namespace mx
