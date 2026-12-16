// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Counts every allocation mxbench's process makes. AllocationCounter.cpp
// replaces the global operator new and operator delete, all forms, so the mx
// library is measured without knowing it. In a build that reads and writes with
// pugixml, pugixml gets counting allocation functions too.
//
// Each block carries a small header in front of it that records the
// requested size and the address malloc returned. That lets every delete,
// sized or not, aligned or not, subtract exactly what was added. The header
// is not counted.

#pragma once

#include <cstddef>
#include <cstdint>

namespace mxbench
{

// What happened between the start and the end of an AllocationScope.
struct AllocationTotals
{
    // How many times memory was requested.
    std::uint64_t allocations = 0;

    // The total size of those requests.
    std::uint64_t allocatedBytes = 0;

    // The most memory held at once, above what was held when the scope
    // started.
    std::uint64_t peakLiveBytes = 0;

    // The memory still held at the end, above what was held when the scope
    // started. It is negative when the scope freed more than it kept, for
    // example when a step consumes its input.
    std::int64_t retainedBytes = 0;
};

// Measures the allocations made while it is open. Only one scope may be
// open at a time, because starting one resets the process-wide high-water
// mark of live bytes.
class AllocationScope
{
  public:
    AllocationScope();
    AllocationScope(const AllocationScope &) = delete;
    AllocationScope &operator=(const AllocationScope &) = delete;

    // The totals since the scope started. Can be called more than once.
    AllocationTotals finish() const;

  private:
    std::uint64_t m_startAllocations;
    std::uint64_t m_startAllocatedBytes;
    std::uint64_t m_startLiveBytes;
};

// Makes sure that what the XML backend allocates is counted, and returns whether
// it is. mx's own reader and writer allocate with operator new, so there is
// nothing to do for them. pugixml allocates with malloc, so its memory functions
// are pointed at the counter. Call this first thing in main, before anything
// reads or writes XML: a block that pugixml got from malloc must not be freed by
// the counter. It returns false for a custom backend, whose allocations are only
// counted as far as they use operator new.
bool installXmlBackendCounting();

// The MX_XML_BACKEND this program was built with: text, pugixml or custom.
const char *xmlBackendName();

// Called with the requested size on every counted allocation, including
// pugixml's. It runs inside operator new, so it must not throw.
using AllocationObserver = void (*)(std::size_t size);

// Sets the observer, or clears it with nullptr. Null by default. The
// counter checks it with one relaxed atomic load per allocation.
void setAllocationObserver(AllocationObserver observer);

// While one of these is alive on a thread, that thread's allocations are
// neither counted nor passed to the observer, and their later deletes are
// not counted either. An observer that needs memory can either call
// std::malloc, which the counter does not see, or open one of these first
// so that operator new does not call it again.
class UncountedAllocations
{
  public:
    UncountedAllocations();
    ~UncountedAllocations();
    UncountedAllocations(const UncountedAllocations &) = delete;
    UncountedAllocations &operator=(const UncountedAllocations &) = delete;
};

} // namespace mxbench
