// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxbench/InstructionCounter.h"

namespace mxbench
{

InstructionCounter::InstructionCounter()
    : m_unavailableReason{"instruction counting is not implemented yet on this platform"}
{
}

InstructionCounter::~InstructionCounter() = default;

bool InstructionCounter::available() const
{
    return m_available;
}

const std::string &InstructionCounter::unavailableReason() const
{
    return m_unavailableReason;
}

void InstructionCounter::start()
{
}

std::uint64_t InstructionCounter::stop()
{
    return 0;
}

} // namespace mxbench
