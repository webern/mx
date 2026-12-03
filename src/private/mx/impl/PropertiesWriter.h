// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ClefData.h"
#include "mx/api/ColorData.h"
#include "mx/api/FontData.h"
#include "mx/api/ForPartData.h"
#include "mx/api/KeyData.h"
#include "mx/api/LineDetailData.h"
#include "mx/api/PartSymbolData.h"
#include "mx/api/StaffTuningData.h"
#include "mx/api/TimeChoice.h"
#include "mx/api/TransposeData.h"
#include "mx/core/generated/Attributes.h"
#include "mx/core/generated/Key.h"
#include "mx/core/generated/MeasureStyle.h"
#include "mx/core/generated/PartwiseMeasure.h"
#include "mx/impl/DiagnosticsContext.h"

#include <optional>
#include <span>

namespace mx
{
namespace impl
{

/// Provides a way to ensure that properties (i.e. things in the `<attributes>` element) are
/// added to a single <attributes> element instead of creating a new <attributes> element
/// for each property.
///
/// The design is weird. It holds the current measure that we are writing, and acts like a
/// buffer of properties. You can write things like clefs and time signatures to the
/// PropertiesWriter, and then when you call `flushBuffer()` everything gets written to the
/// measure.
class PropertiesWriter
{
  public:
    // location is the part and measure written, for reports.
    explicit PropertiesWriter(core::PartwiseMeasure &inPartwiseMeasure, DiagnosticsContext diagnostics = {},
                              api::Location location = {});

    // destroy and reallocate a new properties element
    // without inserting it into the measure
    void clearBuffer();

    // if the properties element has any data it will
    // be added to the measure before being cleared
    // and reallocated.  if the properties element
    // does not have any data then nothing happens.
    void flushBuffer();

    // returns true if the properties element does
    // not contain any information
    bool isPropertiesEmpty();

    void writeDivisions(int value);
    void writeKey(int staffIndex, const api::KeyData &inKeyData);
    static void writeTraditionalKey(const api::KeyData &inKeyData, core::Key &ioKey);
    void writeNonTraditionalKey(const api::KeyData &inKeyData, core::Key &ioKey) const;
    // staffIndex is INDEX_UNSPECIFIED for the unscoped <time>, else the zero-based staff index of a
    // <time number="N"> override.
    void writeTime(const api::TimeChoice &value, int staffIndex);
    void writeNumStaves(int value);
    void writeStaffDetails(int staffIndex, int staffLines);
    void writeStaffDetails(int staffIndex, int staffLines, double staffSize);
    void writeStaffDetails(int staffIndex, int staffLines, double staffSize, double staffScaling);
    void writeStaffDetails(int staffIndex, int staffLines, double staffSize, double staffScaling,
                           std::span<const api::StaffTuningData> staffTunings,
                           std::span<const api::LineDetailData> lineDetails);
    void writeClef(int staffIndex, const api::ClefData &inClefData);
    void writePartSymbol(const api::PartSymbolData &inPartSymbolData);
    void writeTranspose(int staffIndex, const api::TransposeData &inTransposeData);
    // <transpose> and <for-part> cannot share an <attributes> element, so writing one while the
    // buffer holds the other flushes the buffer first.
    void writeForPart(const api::ForPartData &inForPartData);
    // staffIndex limits the multiple rest to one staff; absent means every staff.
    void writeMultipleRest(int measureCount, api::Bool useSymbols, std::optional<int> staffIndex,
                           const api::FontData &fontData, const std::optional<api::ColorData> &color);
    void writeMeasureStyle(core::MeasureStyle measureStyle);

  private:
    void allocate();

  private:
    core::Attributes myAttributes;
    bool myHasContent;
    core::PartwiseMeasure &myPartwiseMeasure;
    DiagnosticsContext myDiagnostics;
    api::Location myLocation;
};

} // namespace impl
} // namespace mx
