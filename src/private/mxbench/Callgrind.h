// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Marks the counted run of each step for Callgrind, so that its counts cover
// that run and nothing else. `make bench-instructions` runs mxbench under
// Callgrind with instrumentation off at the start, so loading files, warm-up
// runs and timing runs are not counted.
//
// MXBENCH_CALLGRIND_BEGIN() turns instrumentation on and zeroes the counts.
// MXBENCH_CALLGRIND_END(name) writes the counts to a new part of Callgrind's
// output, described by name (a const char *), and turns instrumentation off.
//
// The macros use Valgrind's client requests when its header is installed
// (on Debian and Ubuntu it comes with the valgrind package). Outside
// Valgrind a client request is a few instructions that do nothing. Without
// the header the macros are empty.

#pragma once

#if defined(__has_include)
#if __has_include(<valgrind/callgrind.h>)
#include <valgrind/callgrind.h>
#define MXBENCH_HAS_CALLGRIND 1
#endif
#endif

#if defined(MXBENCH_HAS_CALLGRIND)

#define MXBENCH_CALLGRIND_BEGIN()                                                                                      \
    do                                                                                                                 \
    {                                                                                                                  \
        CALLGRIND_START_INSTRUMENTATION;                                                                               \
        CALLGRIND_ZERO_STATS;                                                                                          \
    } while (false)

#define MXBENCH_CALLGRIND_END(name)                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        CALLGRIND_DUMP_STATS_AT(name);                                                                                 \
        CALLGRIND_STOP_INSTRUMENTATION;                                                                                \
    } while (false)

#else

#define MXBENCH_CALLGRIND_BEGIN()                                                                                      \
    do                                                                                                                 \
    {                                                                                                                  \
    } while (false)

#define MXBENCH_CALLGRIND_END(name)                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        static_cast<void>(name);                                                                                       \
    } while (false)

#endif
