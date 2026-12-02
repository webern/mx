// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/MarkData.h"
#include "mx/api/NoteAttachmentData.h"
#include "mx/core/generated/TechnicalChoice.h"
#include "mx/impl/Cursor.h"

#include <span>

// TODO - import tap

namespace mx
{
namespace impl
{
class TechnicalFunctions
{

  public:
    TechnicalFunctions(std::span<const core::TechnicalChoice> inTechnicalChoiceSet, Cursor inCursor);

    // Reads the whole <technical> element: hammer-ons and pull-offs go to their start/stop
    // vectors, everything else becomes a mark.
    void parseTechnical(api::NoteAttachmentData &outAttachments) const;

    void parseTechnicalMarks(std::vector<api::MarkData> &outMarks) const;

  private:
    std::span<const core::TechnicalChoice> myTechnicalChoiceSet;
    const Cursor myCursor;

  private:
    bool parseTechnicalMark(const core::TechnicalChoice &technicalChoice, api::MarkData &outMarkData) const;
};
} // namespace impl
} // namespace mx
