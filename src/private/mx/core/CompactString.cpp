// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/core/CompactString.h"

#include <new>

namespace mx::core
{

// Every block from operator new has an address that is a multiple of this, so
// the lowest bit of the address is 0.
static_assert(__STDCPP_DEFAULT_NEW_ALIGNMENT__ >= 2);

// m_word keeps the address of a block in 64 bits. A platform with larger
// pointers would lose part of the address.
static_assert(sizeof(std::uintptr_t) <= sizeof(std::uint64_t));

std::uint64_t CompactString::makeWord(std::string_view text)
{
    const std::size_t size = text.size();
    if (size <= kMaxInPlace)
    {
        // The lowest byte is twice the length, plus 1 to mark text in place.
        std::uint64_t word = (static_cast<std::uint64_t>(size) << 1) | 1;
        // The data() of an empty view may be null, which memcpy does not allow.
        if (size > 0)
        {
            std::memcpy(reinterpret_cast<char *>(&word) + kTextOffset, text.data(), size);
        }
        return word;
    }
    char *const block = static_cast<char *>(::operator new(sizeof(size) + size));
    std::memcpy(block, &size, sizeof(size));
    std::memcpy(block + sizeof(size), text.data(), size);
    return reinterpret_cast<std::uintptr_t>(block);
}

CompactString &CompactString::operator=(const CompactString &other)
{
    if (this != &other)
    {
        // Allocating the copy may throw, and then this string is unchanged.
        CompactString copy{other};
        *this = std::move(copy);
    }
    return *this;
}

std::string_view CompactString::heapView() const noexcept
{
    const char *const block = reinterpret_cast<const char *>(static_cast<std::uintptr_t>(m_word));
    std::size_t size = 0;
    std::memcpy(&size, block, sizeof(size));
    return {block + sizeof(size), size};
}

void CompactString::freeBlock() noexcept
{
    ::operator delete(reinterpret_cast<void *>(static_cast<std::uintptr_t>(m_word)));
}

} // namespace mx::core
