// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mxpugi/mxpugi.hpp"

namespace mxtest
{
namespace apiroundtrip
{

// A <staff-layout> without a number applies to staff 1. mx::api keeps the space above each staff
// by staff index, so mx always writes the number, including number="1".
//
// This gives number="1" to the first <staff-layout> of each <defaults> and <print> on the expected
// side when it does not have a number. A <staff-layout> without a number after the first one is
// left alone, so the comparison still reports it.
//
// Only the mx::api round-trip harness uses this; the core round-trip compares strictly.
void numberFirstStaffLayout(mxpugi::xml_node node);

} // namespace apiroundtrip
} // namespace mxtest
