// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/DurationData.h"
#include "mx/api/TupletData.h"
#include "mx/impl/DiagnosticsContext.h"
#include "mx/impl/MeasureCursor.h"

#include <vector>

namespace mx
{
namespace core
{
class Tuplet;
class Note;
} // namespace core

namespace impl
{
class TupletReader
{
  public:
    // The cursor is held by reference: it must outlive this object, so a temporary cursor is refused,
    // and this object sees any change made to the cursor after it was built.
    TupletReader(const core::Tuplet &inMxTuplet, const MeasureCursor &inCursor, const core::Note &inNote,
                 DiagnosticsContext diagnostics = {});
    TupletReader(const core::Tuplet &, MeasureCursor &&, const core::Note &, DiagnosticsContext = {}) = delete;
    void parseTuplet(std::vector<api::TupletStart> &outTupletStarts, std::vector<api::TupletStop> &outTupletStops);

  private:
    const core::Tuplet &myTuplet;
    const core::Note &myNote;
    const MeasureCursor &myCursor;
    DiagnosticsContext myDiagnostics;

  private:
    void guessNormalFromNote(api::TupletStart &outTupletStart);
    void guessActualFromNote(api::TupletStart &outTupletStart);
    void guessFigureFromNote(api::DurationName &outDurationName, int &outDots) const;
    void checkDurationAgainstGuess() const;
    static double quartersOf(api::DurationName inDurationName, int inDots);
};
} // namespace impl
} // namespace mx
