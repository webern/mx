// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Fuzzes mx's own XML reader, TextReader: gives it made-up documents and checks that it reads each one the way
// pugixml does. `make fuzz` builds this with libFuzzer, which has the main function, makes up the documents and
// calls LLVMFuzzerTestOneInput with each. `make fuzz-replay` builds it with the main function at the end, which
// reads one document from a file, because not every compiler has libFuzzer. Both stop at a memory error or
// undefined behavior, which the compiler's sanitizers find, and when one document takes too long.
//
// When a document fails, scripts/fuzz_report.py takes the reason from what is printed here.

#include "mxtest/xmlread/XmlReaderParity.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef MXFUZZ_REPLAY_SECONDS
#include <csignal>
#include <sanitizer/common_interface_defs.h>
#include <unistd.h>
#endif

// The sanitizers call these two functions to get their options.
//
// With a dedup token a stack trace ends with the names of its three innermost functions. libFuzzer compares
// them while it makes a failing document smaller, so that it does not end up with another failure.
extern "C" const char *__asan_default_options()
{
    return "dedup_token_length=3";
}

extern "C" const char *__ubsan_default_options()
{
    return "print_stacktrace=1";
}

// Calls the reader's functions in any order, which the XmlReader concept does not allow. pugixml cannot tell
// what should happen then. TextReader promises that it does no harm: it stays in its memory, and the strings
// that it gave out stay as they were. Returns a description of the problem, or an empty string.
std::string mxfuzzCallInAnyOrder(std::string_view bytes, std::mt19937 &random)
{
    // Enough to go into a few elements and come out again. More calls would make every document slower.
    constexpr int calls = 64;

    mx::xml::TextReader reader;
    std::vector<std::pair<std::string_view, std::string>> strings;
    const auto keep = [&strings](std::string_view view) { strings.emplace_back(view, view); };
    // One document in eight is not opened at first.
    if (random() % 8 != 0)
    {
        reader.openString(bytes);
    }
    for (int i = 0; i < calls; ++i)
    {
        switch (random() % 5)
        {
        case 0:
            for (const mx::xml::AttributeView &attribute : reader.attributes())
            {
                keep(attribute.name);
                keep(attribute.value);
            }
            break;
        case 1:
            keep(reader.text());
            break;
        case 2:
            reader.descend();
            break;
        case 3:
            reader.next();
            break;
        default:
            reader.ascend();
        }
        keep(reader.name());
    }
    for (const auto &[view, copy] : strings)
    {
        if (view != copy)
        {
            return "a string that TextReader gave out has changed\nwhen its functions are called in any order\n" +
                   writeBytesDifference(copy, view);
        }
    }
    return {};
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
    // The random choices come from the document, so that the same document always fails in the same way. The
    // C++ standard says what numbers these two classes give, so they are the same on every platform.
    std::seed_seq seed(data, data + size);
    std::mt19937 random{seed};

    const std::string_view bytes{reinterpret_cast<const char *>(data), size};
    std::string problem = mxtest::xmlReaderParityDifference(bytes, random);
    if (problem.empty())
    {
        problem = mxfuzzCallInAnyOrder(bytes, random);
    }
    if (!problem.empty())
    {
        // The first line of the problem is the dedup token, see above. It says what kind of failure this is.
        std::fprintf(stderr, "DEDUP_TOKEN: mxfuzz: %s\n", problem.c_str());
        std::abort();
    }
    return 0;
}

#ifdef MXFUZZ_REPLAY_SECONDS
// Called when reading takes too long, like in an endless loop. Shows where the program is.
void mxfuzzTimeIsUp(int)
{
    std::fprintf(stderr, "Failure: reading the document took longer than %d seconds. It was here:\n",
                 MXFUZZ_REPLAY_SECONDS);
    __sanitizer_print_stack_trace();
    _exit(1);
}

int main(int argc, char *argv[])
{
    std::ifstream file{argc == 2 ? argv[1] : "", std::ios::binary};
    if (!file)
    {
        std::fprintf(stderr, "usage: mxfuzz-replay <file>\n");
        return 2;
    }
    const std::string contents{std::istreambuf_iterator<char>{file}, {}};
    // A string can have memory that it does not use. This copy has exactly the size of the document, so that
    // reading past its end is an error.
    const auto document = std::make_unique<std::uint8_t[]>(contents.size());
    std::copy(contents.begin(), contents.end(), document.get());
    std::signal(SIGALRM, mxfuzzTimeIsUp);
    alarm(MXFUZZ_REPLAY_SECONDS);
    LLVMFuzzerTestOneInput(document.get(), contents.size());
    std::printf("No failure: TextReader and pugixml agree about %s (%zu bytes).\n", argv[1], contents.size());
}
#endif
