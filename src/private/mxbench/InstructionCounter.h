// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace mxbench
{

// The open counter, which looks different on each platform.
struct InstructionCounterPlatform;

// Reads the processor's count of instructions retired in user mode by the
// calling thread: perf_event_open on Linux, the kperf framework on macOS.
// Both need permission, so the counter may be unavailable; the run then
// carries on without the metric and prints unavailableReason().
class InstructionCounter
{
  public:
    // Tries to open the counter. Does not throw.
    InstructionCounter();
    ~InstructionCounter();
    InstructionCounter(const InstructionCounter &) = delete;
    InstructionCounter &operator=(const InstructionCounter &) = delete;

    // True when start and stop give real counts.
    bool available() const;

    // Why the counter is unavailable, in a sentence a user can act on.
    // Empty when it is available.
    const std::string &unavailableReason() const;

    // Starts counting from zero.
    void start();

    // The instructions retired since start. Nothing when the counter is
    // unavailable, or when it could not be started or read this time, so
    // that a failed read is never mistaken for a count.
    std::optional<std::uint64_t> stop();

  private:
    bool m_available = false;
    std::string m_unavailableReason;
    std::unique_ptr<InstructionCounterPlatform> m_platform;
};

} // namespace mxbench
