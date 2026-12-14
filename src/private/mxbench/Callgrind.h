// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Marks the counted run of each step for Callgrind, so that its counts cover
// that run and nothing else. `make bench-instructions` runs mxbench under
// Callgrind with instrumentation off at the start.
//
// For now both macros do nothing. They are meant to zero the counts and
// start instrumenting at BEGIN, and to stop and dump the counts at END,
// using Valgrind's client requests when its header is available.

#pragma once

#define MXBENCH_CALLGRIND_BEGIN()                                                                                      \
    do                                                                                                                 \
    {                                                                                                                  \
    } while (false)

#define MXBENCH_CALLGRIND_END()                                                                                        \
    do                                                                                                                 \
    {                                                                                                                  \
    } while (false)
