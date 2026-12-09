// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ApiCommon.h"
#include "mx/api/AppearanceData.h"
#include "mx/api/PageMarginsData.h"
#include "mx/api/SizeData.h"

#include <string>
#include <vector>

namespace mx
{
namespace api
{
/// A page size and page margins, in tenths. In DefaultsData::pageLayout it sets them for every
/// page. In PageData it changes them for one page; anything left unset there comes from the
/// defaults. See "How page layout works" in LayoutData.h.
class PageLayoutData
{
  public:
    /// The width and height of the page, in tenths. Absent means it is not given here.
    std::optional<SizeData> size;

    /// The page margins, which can differ for odd and even pages.
    ///
    /// In PageData the change covers one page, which is either odd or even. Set odd and even to the
    /// same margins there; mx then writes them once, for whichever side the page falls on.
    PageMarginsData margins;

    PageLayoutData() : size(std::nullopt), margins{}
    {
    }

    inline bool isUsed() const
    {
        return size || margins.isUsed();
    }
};

MXAPI_EQUALS_BEGIN(PageLayoutData)
MXAPI_EQUALS_MEMBER(size)
MXAPI_EQUALS_MEMBER(margins)
MXAPI_EQUALS_END;
MXAPI_NOT_EQUALS_AND_VECTORS(PageLayoutData);
} // namespace api
} // namespace mx
