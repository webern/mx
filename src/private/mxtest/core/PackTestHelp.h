// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// What the tests for mx/core/Pack.h and mx/core/PackChoice.h share. PackTest.cpp
// replaces operator new and delete for the whole test program, and they keep the
// counts that are declared here.

#pragma once

#include "cpul/cpulTestHarness.h"

#include "mx/core/OptRef.h"
#include "mx/core/Pack.h"

#include <atomic>
#include <cstdint>
#include <new>
#include <utility>

// --- Counting allocations ---------------------------------------------------

// The allocations that have not been freed, and all that were ever made.
inline std::atomic<std::int64_t> gPackTestLive{0};
inline std::atomic<std::int64_t> gPackTestMade{0};

// How many more allocations work before one fails. Only that one fails, and then
// this is negative, which means that none fails.
inline std::atomic<std::int64_t> gPackTestFailAfter{-1};

// The number of allocations that `work` makes.
template <typename Work> std::int64_t packTestAllocations(Work work)
{
    const std::int64_t before = gPackTestMade;
    work();
    return gPackTestMade - before;
}

// --- Member types -----------------------------------------------------------

// A value that may not be moved by copying its bytes, because it has a pointer to
// itself. It notices when that happens anyway. Copying it allocates.
class PackTestCounted
{
  public:
    PackTestCounted() noexcept : m_self{this}, m_value{nullptr}
    {
        ++alive;
    }

    explicit PackTestCounted(int value) : m_self{this}, m_value{new int{value}}
    {
        ++alive;
    }

    PackTestCounted(const PackTestCounted &other) : PackTestCounted{other.value()}
    {
    }

    PackTestCounted(PackTestCounted &&other) noexcept : m_self{this}, m_value{std::exchange(other.m_value, nullptr)}
    {
        other.checkPlace();
        ++alive;
    }

    PackTestCounted &operator=(PackTestCounted other) noexcept
    {
        checkPlace();
        std::swap(m_value, other.m_value);
        return *this;
    }

    ~PackTestCounted()
    {
        checkPlace();
        delete m_value;
        --alive;
    }

    bool operator==(const PackTestCounted &other) const noexcept
    {
        return value() == other.value();
    }

    int value() const noexcept
    {
        checkPlace();
        return m_value != nullptr ? *m_value : -1;
    }

    inline static std::int64_t alive = 0;
    inline static std::int64_t misplaced = 0;

  private:
    void checkPlace() const noexcept
    {
        misplaced += m_self == this ? 0 : 1;
    }

    const PackTestCounted *m_self;
    int *m_value;
};

// OptRef makes one default value for each type, the first time it is needed. This
// makes it before any test starts, so that it does not change `alive` during one.
inline const PackTestCounted &gPackTestDefault = mx::core::OptRef<PackTestCounted>{}.value();

// A value that owns memory and may be moved by copying its bytes.
class PackTestOwner
{
  public:
    PackTestOwner() noexcept : m_value{nullptr}
    {
    }

    explicit PackTestOwner(int value) : m_value{new int{value}}
    {
    }

    PackTestOwner(const PackTestOwner &other) : PackTestOwner{other.value()}
    {
    }

    PackTestOwner(PackTestOwner &&other) noexcept : m_value{std::exchange(other.m_value, nullptr)}
    {
    }

    PackTestOwner &operator=(PackTestOwner other) noexcept
    {
        std::swap(m_value, other.m_value);
        return *this;
    }

    ~PackTestOwner()
    {
        delete m_value;
    }

    bool operator==(const PackTestOwner &other) const noexcept
    {
        return value() == other.value();
    }

    int value() const noexcept
    {
        return m_value != nullptr ? *m_value : -1;
    }

  private:
    int *m_value;
};

namespace mx::core
{
template <> inline constexpr bool kAttributeRelocatable<PackTestOwner> = true;
} // namespace mx::core

// --- Failing allocations ----------------------------------------------------

// Runs operation(element, argument) on a copy of `start` again and again. The
// first allocation fails in the first run, the second one in the second run, and
// so on, until a run does not fail. After a failure the element has to be equal
// to `start`, and without one it has to be equal to `expected`. Returns how many
// runs have failed, which is the number of allocations that the operation makes.
//
// makeArgument() makes the argument before allocations can fail. The operation
// only gets a reference to it. Passing it by value would move it, and in a debug
// build of the Microsoft library, moving a std::vector allocates.
template <typename Element, typename MakeArgument, typename Operation>
int packTestFailEach(const Element &start, const Element &expected, MakeArgument makeArgument, Operation operation)
{
    constexpr int tooMany = 100;
    for (int works = 0; works < tooMany; ++works)
    {
        const std::int64_t alive = PackTestCounted::alive;
        const std::int64_t liveBefore = gPackTestLive;
        bool failed = false;
        bool good = true;
        std::int64_t leaked = 0;
        {
            Element element = start;
            auto argument = makeArgument();
            const std::int64_t live = gPackTestLive;
            gPackTestFailAfter = works;
            try
            {
                operation(element, argument);
            }
            catch (const std::bad_alloc &)
            {
                failed = true;
            }
            gPackTestFailAfter = -1;
            leaked = failed ? gPackTestLive - live : 0;
            good = element == (failed ? start : expected);
        }
        leaked += gPackTestLive - liveBefore;
        CHECK(good);
        CHECK(leaked == 0);
        CHECK(PackTestCounted::alive == alive);
        if (!failed)
        {
            return works;
        }
    }
    return tooMany;
}
