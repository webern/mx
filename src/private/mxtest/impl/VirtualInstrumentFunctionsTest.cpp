// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/control/CompileControl.h"

#ifdef MX_COMPILE_IMPL_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/core/generated/PositiveIntegerOrEmpty.h"
#include "mx/core/generated/VirtualInstrumentDataGroup.h"
#include "mx/core/generated/VirtualInstrumentDataGroupChoice.h"
#include "mx/impl/VirtualInstrumentFunctions.h"

using namespace mx;
using namespace mx::impl;

// The api does not keep the number of players in an ensemble, so an ensemble writes as an empty
// <ensemble/>, which means the size is not stated.
TEST(ensembleWritesEmpty, VirtualInstrumentFunctions)
{
    api::InstrumentChangeData data{};
    data.soloOrEnsemble = api::SoloOrEnsemble::ensemble;
    core::PackContext packContext;
    const auto group = writeVirtualInstrumentData(data, packContext);
    CHECK(group.choice().has_value());
    CHECK(group.choice()->isEnsemble());
    CHECK(group.choice()->asEnsemble().isEmpty());
}

T_END

#endif
