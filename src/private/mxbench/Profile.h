// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mxbench/Steps.h"

#include <string>
#include <vector>

namespace mxbench
{

// The options of `mxbench profile --step S --file F [--loop N]
// [--alloc-stacks] [--output-dir D] [--data-dir D]`.
struct ProfileOptions
{
    // The one step to repeat.
    StepId step = StepId::xmlParse;

    // A data/-relative path or a generated score's name.
    std::string file;

    // How many times to run the step.
    int loop = 50;

    // Record each allocation's call stack and write folded stacks.
    bool allocStacks = false;

    // Where the folded stacks go.
    std::string outputDir = "build/bench/profile";

    // Where the corpus files are.
    std::string dataDir = "data";
};

// Reads the arguments that follow `mxbench profile`. Returns false, with a
// message in error, when one is unknown, missing or not valid.
bool parseProfileOptions(const std::vector<std::string> &arguments, ProfileOptions &options, std::string &error);

// Prepares the step's input once, then runs the step options.loop times on
// fresh copies made before the loop, so that the step dominates what a
// profiler sees. With allocStacks it writes heap-count.folded and
// heap-bytes.folded to the output directory. Returns the exit code.
int runProfile(const ProfileOptions &options);

} // namespace mxbench
