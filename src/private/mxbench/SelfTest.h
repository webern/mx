// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

namespace mxbench
{

// Checks the allocation counter with exact expectations, and checks that
// each step gives the same counts when it runs twice. Prints each check and
// returns the exit code: 0 when every check passed.
int runSelfTest();

} // namespace mxbench
