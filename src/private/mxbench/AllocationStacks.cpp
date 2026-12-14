// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxbench/AllocationStacks.h"

#include "mxbench/AllocationCounter.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <new>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#if __has_include(<execinfo.h>) && __has_include(<dlfcn.h>) && __has_include(<cxxabi.h>)
#include <cxxabi.h>
#include <dlfcn.h>
#include <execinfo.h>
#define MXBENCH_ALLOCATION_STACKS 1
#else
#define MXBENCH_ALLOCATION_STACKS 0
#endif

namespace mxbench
{

#if MXBENCH_ALLOCATION_STACKS

// The deepest stack kept. A deeper one loses its frames nearest main, and is
// written under a "[truncated]" root.
constexpr int kAllocationStacksMaxFrames = 128;

// Hands out memory from std::malloc, which the allocation counter does not
// see, so the table's own memory is never counted or recorded.
template <typename T> struct AllocationStacksMallocAllocator
{
    using value_type = T;

    AllocationStacksMallocAllocator() = default;

    template <typename U> AllocationStacksMallocAllocator(const AllocationStacksMallocAllocator<U> &)
    {
    }

    T *allocate(std::size_t count)
    {
        if (void *block = std::malloc(count * sizeof(T)))
        {
            return static_cast<T *>(block);
        }
        throw std::bad_alloc{};
    }

    void deallocate(T *block, std::size_t)
    {
        std::free(block);
    }

    template <typename U> bool operator==(const AllocationStacksMallocAllocator<U> &) const
    {
        return true;
    }
};

// Return addresses, the allocating frame first.
using AllocationStacksFrames = std::vector<void *, AllocationStacksMallocAllocator<void *>>;

struct AllocationStacksTotals
{
    std::uint64_t count = 0;
    std::uint64_t bytes = 0;
};

struct AllocationStacksHash
{
    std::size_t operator()(const AllocationStacksFrames &frames) const
    {
        std::uint64_t hash = 1469598103934665603ULL;
        for (void *frame : frames)
        {
            hash ^= static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(frame));
            hash *= 1099511628211ULL;
        }
        return static_cast<std::size_t>(hash ^ (hash >> 29));
    }
};

using AllocationStacksTable = std::unordered_map<
    AllocationStacksFrames, AllocationStacksTotals, AllocationStacksHash, std::equal_to<AllocationStacksFrames>,
    AllocationStacksMallocAllocator<std::pair<const AllocationStacksFrames, AllocationStacksTotals>>>;

// Made on first use and never destroyed, so it is still there for an
// allocation made while static objects are being destroyed.
AllocationStacksTable &allocationStacksTable()
{
    static AllocationStacksTable *table = new (std::malloc(sizeof(AllocationStacksTable))) AllocationStacksTable{};
    return *table;
}

std::mutex gAllocationStacksMutex;

// Reused for every lookup, so that finding a stack already in the table
// does not allocate.
thread_local AllocationStacksFrames tAllocationStacksLookup;

// The observer. It runs inside the counter's operator new, with the
// counter paused for this thread.
void allocationStacksObserve(std::size_t size)
{
    void *frames[kAllocationStacksMaxFrames];
    const int depth = ::backtrace(frames, kAllocationStacksMaxFrames);
    if (depth <= 0)
    {
        return;
    }
    try
    {
        AllocationStacksFrames &lookup = tAllocationStacksLookup;
        lookup.assign(frames, frames + depth);
        const std::lock_guard<std::mutex> lock{gAllocationStacksMutex};
        AllocationStacksTotals &totals = allocationStacksTable()[lookup];
        ++totals.count;
        totals.bytes += size;
    }
    catch (...)
    {
        // Out of memory for the table. The allocation goes unrecorded, and
        // the totals in the folded files come out short of the counter's.
    }
}

// The counter's and the recorder's own functions, which sit between the
// code that allocated and backtrace.
bool allocationStacksIsRecorderFrame(std::string_view name)
{
    constexpr std::string_view prefixes[] = {
        "mxbench::counted",
        "mxbench::allocationStacks",
        "operator new",
    };
    for (const std::string_view prefix : prefixes)
    {
        if (name.substr(0, prefix.size()) == prefix)
        {
            return true;
        }
    }
    return false;
}

std::string allocationStacksModuleName(const char *path)
{
    if (path == nullptr)
    {
        return "[unknown]";
    }
    const char *slash = std::strrchr(path, '/');
    return slash ? slash + 1 : path;
}

// The name of the function that contains a return address. dladdr only
// knows functions that exist in the binary, so a function the compiler
// inlined shows up as the function it was inlined into. That is what runs,
// though, and the profile build keeps frame pointers, so the stacks are
// whole. A function without a symbol gets its module and offset, which stay
// the same from run to run, unlike its address.
std::string allocationStacksSymbolize(void *returnAddress)
{
    // A return address points after the call, which can be the first
    // instruction of the next function. One byte back is inside the call.
    const auto address = reinterpret_cast<std::uintptr_t>(returnAddress) - 1;
    Dl_info info{};
    if (::dladdr(reinterpret_cast<void *>(address), &info) == 0)
    {
        return "[unknown]";
    }
    std::string name;
    if (info.dli_sname != nullptr)
    {
        int status = 0;
        char *demangled = abi::__cxa_demangle(info.dli_sname, nullptr, nullptr, &status);
        if (status == 0 && demangled != nullptr)
        {
            name = demangled;
        }
        else
        {
            name = info.dli_sname;
        }
        std::free(demangled);
    }
    else
    {
        char offset[32];
        const auto base = reinterpret_cast<std::uintptr_t>(info.dli_fbase);
        std::snprintf(offset, sizeof(offset), "+0x%llx", static_cast<unsigned long long>(address - base));
        name = allocationStacksModuleName(info.dli_fname) + offset;
    }
    // Folded stacks separate frames with ';' and lines with newlines.
    for (char &c : name)
    {
        if (c == ';')
        {
            c = ',';
        }
        else if (c == '\n' || c == '\r')
        {
            c = ' ';
        }
    }
    return name;
}

bool allocationStacksWriteFile(const std::string &path, const std::map<std::string, AllocationStacksTotals> &stacks,
                               bool bytes, std::string &error)
{
    std::ofstream out{path, std::ios::binary};
    for (const auto &[stack, totals] : stacks)
    {
        out << stack << ' ' << (bytes ? totals.bytes : totals.count) << '\n';
    }
    out.flush();
    if (!out)
    {
        error = "could not write '" + path + "'";
        return false;
    }
    return true;
}

bool startAllocationStacks(std::string &)
{
    // glibc's backtrace loads libgcc_s the first time it is called, and
    // that allocates. Called here first, outside any measurement, so the
    // first recorded allocation does not pay for it.
    static const bool warmedUp = [] {
        void *frames[1];
        ::backtrace(frames, 1);
        return true;
    }();
    (void)warmedUp;
    setAllocationObserver(allocationStacksObserve);
    return true;
}

void stopAllocationStacks()
{
    setAllocationObserver(nullptr);
}

bool writeAllocationStacks(const std::string &countPath, const std::string &bytesPath, std::string &error)
{
    // Writing allocates, and nothing here is part of what was measured.
    UncountedAllocations uncounted;

    AllocationStacksTable table;
    {
        const std::lock_guard<std::mutex> lock{gAllocationStacksMutex};
        table.swap(allocationStacksTable());
    }

    // Many stacks share frames, so each address is looked up once. Stacks
    // that differ only by call sites within the same functions come out
    // the same once symbolized, and are added together.
    std::unordered_map<void *, std::string> names;
    std::map<std::string, AllocationStacksTotals> folded;
    std::vector<std::string_view> frames;
    for (const auto &[addresses, totals] : table)
    {
        frames.clear();
        for (void *address : addresses)
        {
            auto found = names.find(address);
            if (found == names.end())
            {
                found = names.emplace(address, allocationStacksSymbolize(address)).first;
            }
            frames.push_back(found->second);
        }

        std::size_t leaf = 0;
        while (leaf < frames.size() && allocationStacksIsRecorderFrame(frames[leaf]))
        {
            ++leaf;
        }
        std::size_t root = frames.size();
        for (std::size_t i = leaf; i < frames.size(); ++i)
        {
            if (frames[i] == "main")
            {
                root = i + 1;
                break;
            }
        }
        const bool truncated = root == frames.size() && addresses.size() == kAllocationStacksMaxFrames;

        std::string line = truncated ? "[truncated]" : "";
        for (std::size_t i = root; i > leaf; --i)
        {
            if (!line.empty())
            {
                line += ';';
            }
            line += frames[i - 1];
        }
        if (line.empty())
        {
            line = "[unknown]";
        }
        AllocationStacksTotals &sum = folded[line];
        sum.count += totals.count;
        sum.bytes += totals.bytes;
    }

    return allocationStacksWriteFile(countPath, folded, false, error) &&
           allocationStacksWriteFile(bytesPath, folded, true, error);
}

#else

bool startAllocationStacks(std::string &error)
{
    error = "allocation stacks need backtrace, dladdr and __cxa_demangle, which this platform does not have";
    return false;
}

void stopAllocationStacks()
{
}

bool writeAllocationStacks(const std::string &, const std::string &, std::string &error)
{
    error = "allocation stacks are not supported on this platform";
    return false;
}

#endif

} // namespace mxbench
