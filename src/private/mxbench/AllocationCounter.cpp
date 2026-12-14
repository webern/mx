// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxbench/AllocationCounter.h"

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <new>

// The XML backend header is chosen by the build. When it is not given, mx
// uses its pugixml adapter, vendored or stock, and the adapter's header says
// which pugixml namespace to call.
#ifndef MX_XML_BACKEND_HEADER
#include "mx/xml/pugixml/Backend.h"
#define MXBENCH_PUGIXML_BACKEND 1
#else
#define MXBENCH_PUGIXML_BACKEND 0
#endif

#ifndef MXBENCH_XML_BACKEND
#define MXBENCH_XML_BACKEND "unknown"
#endif

namespace mxbench
{

// Sits right in front of every block the counter hands out.
struct AllocationHeader
{
    // What malloc returned, which is what free needs.
    void *raw;

    // The requested size, with kAllocationUncountedFlag set when the
    // allocation was not counted.
    std::size_t sizeAndFlags;
};

constexpr std::size_t kAllocationUncountedFlag = std::size_t{1} << (sizeof(std::size_t) * 8 - 1);

// Room for the header that keeps the block at malloc's own alignment.
constexpr std::size_t kAllocationHeaderRoom =
    (sizeof(AllocationHeader) + alignof(std::max_align_t) - 1) / alignof(std::max_align_t) * alignof(std::max_align_t);

// Constant-initialized, so they work before any static constructor runs.
std::atomic<std::uint64_t> gAllocationCount{0};
std::atomic<std::uint64_t> gAllocatedBytes{0};
std::atomic<std::uint64_t> gLiveBytes{0};
std::atomic<std::uint64_t> gPeakLiveBytes{0};
std::atomic<AllocationObserver> gAllocationObserver{nullptr};

// How many threads are inside an UncountedAllocations, so that the common
// case reads one atomic and not the thread-local depth.
std::atomic<int> gUncountedThreads{0};
thread_local int tUncountedDepth = 0;

bool allocationIsUncounted()
{
    return gUncountedThreads.load(std::memory_order_relaxed) > 0 && tUncountedDepth > 0;
}

void raisePeakLiveBytes(std::uint64_t live)
{
    std::uint64_t peak = gPeakLiveBytes.load(std::memory_order_relaxed);
    while (live > peak && !gPeakLiveBytes.compare_exchange_weak(peak, live, std::memory_order_relaxed))
    {
    }
}

// Returns nullptr when malloc fails or the size overflows. alignment is 0
// for malloc's own alignment.
void *countedAllocate(std::size_t size, std::size_t alignment) noexcept
{
    const bool overAligned = alignment > alignof(std::max_align_t);
    const std::size_t extra = kAllocationHeaderRoom + (overAligned ? alignment : 0);
    if (size > (kAllocationUncountedFlag - 1) - extra)
    {
        return nullptr;
    }
    void *raw = std::malloc(size + extra);
    if (raw == nullptr)
    {
        return nullptr;
    }
    std::uintptr_t block = reinterpret_cast<std::uintptr_t>(raw) + kAllocationHeaderRoom;
    if (overAligned)
    {
        block = (block + alignment - 1) & ~(static_cast<std::uintptr_t>(alignment) - 1);
    }
    auto *header = reinterpret_cast<AllocationHeader *>(block - sizeof(AllocationHeader));
    header->raw = raw;
    if (allocationIsUncounted())
    {
        header->sizeAndFlags = size | kAllocationUncountedFlag;
        return reinterpret_cast<void *>(block);
    }
    header->sizeAndFlags = size;
    gAllocationCount.fetch_add(1, std::memory_order_relaxed);
    gAllocatedBytes.fetch_add(size, std::memory_order_relaxed);
    raisePeakLiveBytes(gLiveBytes.fetch_add(size, std::memory_order_relaxed) + size);
    if (const AllocationObserver observer = gAllocationObserver.load(std::memory_order_relaxed))
    {
        UncountedAllocations uncounted;
        observer(size);
    }
    return reinterpret_cast<void *>(block);
}

void countedFree(void *block) noexcept
{
    if (block == nullptr)
    {
        return;
    }
    const auto *header =
        reinterpret_cast<const AllocationHeader *>(reinterpret_cast<std::uintptr_t>(block) - sizeof(AllocationHeader));
    if ((header->sizeAndFlags & kAllocationUncountedFlag) == 0)
    {
        gLiveBytes.fetch_sub(header->sizeAndFlags, std::memory_order_relaxed);
    }
    std::free(header->raw);
}

// operator new's contract: call the new handler until it gives up, then
// throw.
void *countedOperatorNew(std::size_t size, std::size_t alignment)
{
    for (;;)
    {
        if (void *block = countedAllocate(size, alignment))
        {
            return block;
        }
        std::new_handler handler = std::get_new_handler();
        if (handler == nullptr)
        {
            throw std::bad_alloc{};
        }
        handler();
    }
}

void *countedOperatorNewNothrow(std::size_t size, std::size_t alignment) noexcept
{
    try
    {
        return countedOperatorNew(size, alignment);
    }
    catch (...)
    {
        return nullptr;
    }
}

// pugixml's allocation functions. Its blocks only need malloc's alignment.
void *countedXmlAllocate(std::size_t size)
{
    return countedAllocate(size, 0);
}

void countedXmlFree(void *block)
{
    countedFree(block);
}

AllocationScope::AllocationScope()
    : m_startAllocations{gAllocationCount.load(std::memory_order_relaxed)},
      m_startAllocatedBytes{gAllocatedBytes.load(std::memory_order_relaxed)},
      m_startLiveBytes{gLiveBytes.load(std::memory_order_relaxed)}
{
    gPeakLiveBytes.store(m_startLiveBytes, std::memory_order_relaxed);
}

AllocationTotals AllocationScope::finish() const
{
    AllocationTotals totals;
    totals.allocations = gAllocationCount.load(std::memory_order_relaxed) - m_startAllocations;
    totals.allocatedBytes = gAllocatedBytes.load(std::memory_order_relaxed) - m_startAllocatedBytes;
    const std::uint64_t peak = gPeakLiveBytes.load(std::memory_order_relaxed);
    totals.peakLiveBytes = peak > m_startLiveBytes ? peak - m_startLiveBytes : 0;
    totals.retainedBytes = static_cast<std::int64_t>(gLiveBytes.load(std::memory_order_relaxed)) -
                           static_cast<std::int64_t>(m_startLiveBytes);
    return totals;
}

bool installXmlTreeCounting()
{
#if MXBENCH_PUGIXML_BACKEND
    MX_XML_PUGI_NAMESPACE::set_memory_management_functions(countedXmlAllocate, countedXmlFree);
    return true;
#else
    return false;
#endif
}

bool xmlTreeCountable()
{
    return MXBENCH_PUGIXML_BACKEND != 0;
}

const char *xmlBackendName()
{
    return MXBENCH_XML_BACKEND;
}

void setAllocationObserver(AllocationObserver observer)
{
    gAllocationObserver.store(observer, std::memory_order_relaxed);
}

UncountedAllocations::UncountedAllocations()
{
    if (tUncountedDepth++ == 0)
    {
        gUncountedThreads.fetch_add(1, std::memory_order_relaxed);
    }
}

UncountedAllocations::~UncountedAllocations()
{
    if (--tUncountedDepth == 0)
    {
        gUncountedThreads.fetch_sub(1, std::memory_order_relaxed);
    }
}

} // namespace mxbench

// The replaceable global allocation functions. Every form goes to the same
// two functions above.

void *operator new(std::size_t size)
{
    return mxbench::countedOperatorNew(size, 0);
}

void *operator new[](std::size_t size)
{
    return mxbench::countedOperatorNew(size, 0);
}

void *operator new(std::size_t size, std::align_val_t alignment)
{
    return mxbench::countedOperatorNew(size, static_cast<std::size_t>(alignment));
}

void *operator new[](std::size_t size, std::align_val_t alignment)
{
    return mxbench::countedOperatorNew(size, static_cast<std::size_t>(alignment));
}

void *operator new(std::size_t size, const std::nothrow_t &) noexcept
{
    return mxbench::countedOperatorNewNothrow(size, 0);
}

void *operator new[](std::size_t size, const std::nothrow_t &) noexcept
{
    return mxbench::countedOperatorNewNothrow(size, 0);
}

void *operator new(std::size_t size, std::align_val_t alignment, const std::nothrow_t &) noexcept
{
    return mxbench::countedOperatorNewNothrow(size, static_cast<std::size_t>(alignment));
}

void *operator new[](std::size_t size, std::align_val_t alignment, const std::nothrow_t &) noexcept
{
    return mxbench::countedOperatorNewNothrow(size, static_cast<std::size_t>(alignment));
}

void operator delete(void *block) noexcept
{
    mxbench::countedFree(block);
}

void operator delete[](void *block) noexcept
{
    mxbench::countedFree(block);
}

void operator delete(void *block, std::size_t) noexcept
{
    mxbench::countedFree(block);
}

void operator delete[](void *block, std::size_t) noexcept
{
    mxbench::countedFree(block);
}

void operator delete(void *block, std::align_val_t) noexcept
{
    mxbench::countedFree(block);
}

void operator delete[](void *block, std::align_val_t) noexcept
{
    mxbench::countedFree(block);
}

void operator delete(void *block, std::size_t, std::align_val_t) noexcept
{
    mxbench::countedFree(block);
}

void operator delete[](void *block, std::size_t, std::align_val_t) noexcept
{
    mxbench::countedFree(block);
}

void operator delete(void *block, const std::nothrow_t &) noexcept
{
    mxbench::countedFree(block);
}

void operator delete[](void *block, const std::nothrow_t &) noexcept
{
    mxbench::countedFree(block);
}

void operator delete(void *block, std::align_val_t, const std::nothrow_t &) noexcept
{
    mxbench::countedFree(block);
}

void operator delete[](void *block, std::align_val_t, const std::nothrow_t &) noexcept
{
    mxbench::countedFree(block);
}
