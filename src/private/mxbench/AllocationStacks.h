// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include <string>
#include <string_view>

namespace mxbench
{

// Records the call stack of every counted allocation, for `mxbench profile
// --alloc-stacks`. It sets the allocation observer (AllocationCounter.h),
// which captures the stack and adds the allocation's count and bytes to a
// table keyed by stack. The table lives in memory from std::malloc, so
// recording does not count or observe itself.

// Starts recording. Each recording adds to the table that earlier ones
// left, so a loop can start and stop around each run of a step and get one
// table for all of them. Returns false, with a reason in error, when stacks
// cannot be captured on this platform.
bool startAllocationStacks(std::string &error);

// Stops recording. The table is kept for writeAllocationStacks.
void stopAllocationStacks();

// Symbolizes the recorded stacks and writes them as folded stacks, one file
// weighted by allocation count and one by allocated bytes. The counter's own
// frames and the frames below main are trimmed. The table is emptied.
// Returns false, with a reason in error, when a file cannot be written.
bool writeAllocationStacks(const std::string &countPath, const std::string &bytesPath, std::string &error);

// The name a symbol is written under in the folded stacks: demangled, with
// the suffix of a compiler-made copy of a function removed, so the copy
// counts as the function, and without the return type that the demangled
// name of a function template's instance starts with.
std::string allocationStacksFunctionName(std::string_view symbol);

} // namespace mxbench
