// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/PageLayoutData.h"

#include <optional>
#include <string>
#include <vector>

namespace mx
{
namespace api
{
/// One page's entry in ScoreData::layout: a page break, the page number, and changes to the layout
/// of the page that its measure is on. The changes apply to that page only, and the next page goes
/// back to DefaultsData::pageLayout. See "How page layout works" in LayoutData.h.
class PageData
{
  public:
    inline explicit PageData(Bool inNewPage = Bool::unspecified, PageLayoutData inPageLayoutData = PageLayoutData{},
                             std::optional<std::string> inPageNumber = std::nullopt)
        : newPage{inNewPage}, pageLayoutData{inPageLayoutData}, pageNumber{std::move(inPageNumber)}
    {
    }

    /// `yes` makes this measure the first measure of a new page. `no` asks the reading program not
    /// to start a new page here. `unspecified` leaves it to the program.
    Bool newPage;

    /// Changes to the size and margins of this one page. Anything left unset comes from
    /// DefaultsData::pageLayout. A default constructed PageLayoutData does not change anything.
    PageLayoutData pageLayoutData;

    /// The page number to show on the new page, for example "iv" or "12". It is used only when
    /// newPage is `yes`; MusicXML ignores a page number on a measure that does not start a page.
    /// Absent means the score does not give one, and the reading program numbers the page itself.
    std::optional<std::string> pageNumber;

    /// Indicates whether any values have been assigned.
    inline bool isUsed() const
    {
        return isSpecified(newPage) || pageLayoutData.isUsed() || pageNumber;
    }
};

MXAPI_EQUALS_BEGIN(PageData)
MXAPI_EQUALS_MEMBER(newPage)
MXAPI_EQUALS_MEMBER(pageLayoutData)
MXAPI_EQUALS_MEMBER(pageNumber)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(PageData);
} // namespace api
} // namespace mx
