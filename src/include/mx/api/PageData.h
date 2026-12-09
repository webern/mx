// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/MeasureData.h"
#include "mx/api/PageLayoutData.h"

#include <optional>
#include <string>
#include <vector>

namespace mx
{
namespace api
{
/// One page of the score: where it begins, its number, and the changes to its layout. The changes
/// apply to this page only, and the next page goes back to DefaultsData::pageLayout. See "How page
/// layout works" in SystemData.h.
///
/// For example, to start a new page, numbered 2, with the third system:
///
/// ```
/// score.pages.resize(2);
/// score.pages[0].pageNumber = "1";
/// score.pages[1].firstMeasureIndex = score.systems[2].firstMeasureIndex;
/// score.pages[1].pageNumber = "2";
/// ```
class PageData
{
  public:
    /// The index of the measure where this page begins. Measure 0 always begins the first page.
    ///
    /// A page should begin at the first measure of a system in ScoreData::systems. A new page
    /// always begins a new line of music, so a page that begins at another measure also begins a
    /// system that ScoreData::systems does not list. That system uses the defaults, and the listed
    /// system before it ends there. mx writes such a page as given and reports it as a diagnostic.
    ///
    /// Keep ScoreData::pages in measure order, with at most one page for each measure. mx writes
    /// them in measure order and joins two pages that begin at the same measure, and reports either
    /// change as a diagnostic. A page that begins before measure 0 or after the last measure is not
    /// written.
    MeasureIndex firstMeasureIndex = 0;

    /// Changes to the size and margins of this one page. Anything left unset comes from
    /// DefaultsData::pageLayout. A default constructed PageLayoutData does not change anything.
    PageLayoutData layout;

    /// The page number to show on this page, for example "iv" or "12". Absent means the score does
    /// not give one, and the program that lays out the score numbers the page itself.
    ///
    /// On the first page, mx writes the number in the first measure without a page break, as many
    /// programs do. MusicXML says that a page number is used only where a new page begins, so a
    /// program that follows it closely may ignore the first page's number.
    std::optional<std::string> pageNumber;
};

MXAPI_EQUALS_BEGIN(PageData)
MXAPI_EQUALS_MEMBER(firstMeasureIndex)
MXAPI_EQUALS_MEMBER(layout)
MXAPI_EQUALS_MEMBER(pageNumber)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(PageData);
} // namespace api
} // namespace mx
