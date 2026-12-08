// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_IMPL_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/Diagnostics.h"
#include "mx/impl/DiagnosticsContext.h"
#include "mx/impl/StaffAttributesFunctions.h"

using namespace mx;
using namespace mx::impl;

// A clef change at inTick.
inline api::ClefData staffAttributesFunctionsClef(int inTick)
{
    api::ClefData clef;
    clef.setBass();
    clef.tickTimePosition = inTick;
    return clef;
}

// The location of staff 2 of measure 1 of part 1.
inline api::Location staffAttributesFunctionsLocation()
{
    api::Location location;
    location.partIndex = 0;
    location.measureIndex = 0;
    location.staffIndex = 1;
    return location;
}

TEST(clefsOutOfOrderAreSortedAndReported, StaffAttributesFunctions)
{
    api::Diagnostics diagnostics;
    const DiagnosticsContext context{diagnostics};
    api::StaffData staff;
    auto alto = staffAttributesFunctionsClef(10);
    alto.setAlto();
    staff.clefs = {staffAttributesFunctionsClef(30), alto, staffAttributesFunctionsClef(10)};

    const auto changes = makeStaffAttributesChanges(staff, 40, context, staffAttributesFunctionsLocation());

    REQUIRE(diagnostics.all().size() == 1);
    const auto &diagnostic = diagnostics.all().front();
    CHECK(api::Severity::warning == diagnostic.severity);
    CHECK(api::DiagnosticCode::valueAdjusted == diagnostic.code);
    CHECK_EQUAL(1, diagnostic.location.staffIndex);
    CHECK_EQUAL(std::string{"the clefs of staff 2 are not in tick order; they are written in tick order"},
                diagnostic.message);

    REQUIRE(changes.size() == 2);
    CHECK_EQUAL(10, changes.at(0).tickTimePosition);
    REQUIRE(changes.at(0).clefs.size() == 2);
    CHECK(changes.at(0).clefs.at(0).isAlto());
    CHECK(changes.at(0).clefs.at(1).isBass());
    CHECK_EQUAL(30, changes.at(1).tickTimePosition);
    REQUIRE(changes.at(1).clefs.size() == 1);
}

T_END

TEST(measureEndTickIsTheLatestNoteEnd, StaffAttributesFunctions)
{
    api::MeasureData measure;
    measure.staves.resize(2);
    api::NoteData note;
    note.tickTimePosition = 2;
    note.durationData.durationTimeTicks = 3;
    measure.staves.at(0).voices[0].notes = {note};
    note.tickTimePosition = 6;
    note.isGrace = true;
    measure.staves.at(1).voices[0].notes = {note};
    note.tickTimePosition = -4;
    note.isGrace = false;
    note.durationData.durationTimeTicks = 20;
    measure.staves.at(1).voices[1].notes = {note};

    CHECK_EQUAL(6, measureEndTick(measure));
    CHECK_EQUAL(0, measureEndTick(api::MeasureData{}));
}

T_END

#endif
