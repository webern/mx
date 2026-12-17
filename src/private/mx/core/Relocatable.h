// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

#pragma once

#include <type_traits>

namespace mx::core
{

// An element keeps its members in one block of bytes (see Pack.h). When the block
// grows, all of its members move to another address. For most of them, copying the
// bytes and forgetting the original is enough, and that is faster than moving one
// member at a time.
//
// C++ does not allow that for every type. A std::string in libstdc++, GCC's
// library, keeps short text inside itself and has a pointer to it. After a copy of
// the bytes, that pointer would still point into the old string.
//
// For a trivially copyable type, such as an integer or an enum, the standard
// promises that copying the bytes copies the value. It does not promise it for a
// type that has a destructor, such as Decimal. This code goes beyond the standard
// there. The major compilers do what one expects, and widely used libraries such as
// Qt and Folly move objects this way.

/// True when a T can be moved to another address by copying its bytes and
/// forgetting the original. Every trivially copyable type can. Another type says so
/// by specializing this right below its definition. That is only correct when the
/// type does not hold a pointer into itself, and the compiler cannot check it.
///
/// A type that could be moved this way but does not say so is moved with its move
/// constructor, which takes longer and is also correct.
template <typename T> inline constexpr bool kRelocatable = std::is_trivially_copyable_v<T>;

} // namespace mx::core
