// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include <string>
#include <string_view>

namespace mxbench
{

// text as a JSON string, quotes included. JSON text must be UTF-8, and text
// may not be: a file name, for one, is whatever bytes the file system holds.
// So each byte that is not part of a valid UTF-8 sequence is written as
// U+FFFD, the replacement character, and the result is always valid JSON.
std::string jsonString(std::string_view text);

} // namespace mxbench
