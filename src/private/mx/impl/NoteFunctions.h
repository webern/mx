// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/NoteData.h"
#include "mx/core/generated/Note.h"
#include "mx/core/generated/Tied.h"
#include "mx/impl/Converter.h"
#include "mx/impl/DiagnosticsContext.h"
#include "mx/impl/MeasureCursor.h"

#include <mutex>
#include <vector>

namespace mx
{
namespace impl
{
class NoteReader;

class NoteFunctions
{
  public:
    // The cursor is held by reference: it must outlive this object, so a temporary cursor is refused,
    // and this object sees any change made to the cursor after it was built.
    NoteFunctions(const core::Note &inMxNote, const MeasureCursor &cursor, DiagnosticsContext diagnostics = {});
    NoteFunctions(const core::Note &, MeasureCursor &&, DiagnosticsContext = {}) = delete;
    ~NoteFunctions() = default;
    api::NoteData parseNote() const;

  private:
    const core::Note &myNote;
    const MeasureCursor &myCursor;
    DiagnosticsContext myDiagnostics;
    mutable api::NoteData myOutNoteData;
    mutable std::mutex myMutex;
    // The <tied> elements that findPartialTies turned into a partial tie, which parseNotations
    // must not also read as curves.
    mutable std::vector<const core::Tied *> myPartialTieElements;

  private:
    api::DurationName deriveNoteTypeFromDurationValue(const NoteReader &reader) const;
    void parseNotations() const;
    void findPartialTies(const NoteReader &reader) const;
};
} // namespace impl
} // namespace mx
