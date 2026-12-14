// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ScoreData.h"

#include <optional>
#include <string>
#include <string_view>

namespace mxbench
{

// The size of a generated score. The defaults are what `mxbench run` uses
// when it is not told otherwise.
struct GeneratedScoreParameters
{
    int parts = 4;
    int measures = 32;

    bool operator==(const GeneratedScoreParameters &) const = default;
};

// Builds a score in code, so that a large score can be measured without
// checking in a large file. The same parameters always give the same score.
// Precondition: parts and measures are at least 1.
mx::api::ScoreData makeGeneratedScore(const GeneratedScoreParameters &parameters);

// The name a generated score has in results and on the command line, such
// as "generated:parts=4,measures=32".
std::string generatedScoreName(const GeneratedScoreParameters &parameters);

// True when name starts with "generated:", whether or not the rest is valid.
bool isGeneratedScoreName(std::string_view name);

// Reads a name made by generatedScoreName. Returns nothing when it is not
// one, or when its parameters are not valid.
std::optional<GeneratedScoreParameters> parseGeneratedScoreName(std::string_view name);

// Reads the text after "generated:", or the value of --generate, such as
// "parts=4,measures=32". A parameter that is not given keeps its value from
// base. Returns nothing when the text has an unknown key, a value that is
// not a whole number of at least 1, or is empty.
std::optional<GeneratedScoreParameters> parseGeneratedScoreParameters(std::string_view text,
                                                                      const GeneratedScoreParameters &base);

} // namespace mxbench
