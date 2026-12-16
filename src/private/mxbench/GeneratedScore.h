// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mx/api/ScoreData.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace mxbench
{

// The size of a generated score. The defaults are what `mxbench run` uses
// when it is not told otherwise: one part for each instrument of a full
// orchestra, and enough measures for about 60 MB of MusicXML.
struct GeneratedScoreParameters
{
    int parts = 33;
    int measures = 1200;

    bool operator==(const GeneratedScoreParameters &) const = default;
};

// Builds a score in code, so that a large score can be measured without
// checking in a large file. It looks like an orchestral score: woodwinds,
// brass, percussion, harp, piano, a soprano with lyrics and strings, with the
// usual notation of each, in sections that change meter, key and tempo. More
// parts than the orchestra has repeat the orchestra. The same parameters
// always give the same score, with every compiler and standard library.
// Precondition: parts and measures are at least 1.
mx::api::ScoreData makeGeneratedScore(const GeneratedScoreParameters &parameters);

// The size and the generatedScoreHash of the MusicXML that mx writes for the
// score that kPinnedScoreParameters gives. mxbench's self-test and mxtest both
// check them, so that a change to the generator, or to how mx writes it, is
// noticed. Update both numbers when the change is intended.
//
// 33 parts are one of each instrument, and 18 measures reach the second
// section, where the meter, key and tempo change.
inline constexpr GeneratedScoreParameters kPinnedScoreParameters{33, 18};
inline constexpr std::size_t kPinnedScoreSize = 1017243;
inline constexpr std::uint64_t kPinnedScoreHash = 17006058603334970566ULL;

// Turns text of any length into one 64-bit number. The same text always gives
// the same number, and a change of even one character almost certainly gives a
// different one. A test can keep this number, together with the size, instead
// of a copy of a large text, to check that the text has not changed. It cannot
// say what changed.
//
// The method is the published hash FNV-1a. It is used here because std::hash
// can give a different number with each compiler and standard library. It is
// not secure, so do not use it to protect anything.
std::uint64_t generatedScoreHash(std::string_view text);

// The name a generated score has in results and on the command line, such
// as "generated:parts=33,measures=1200".
std::string generatedScoreName(const GeneratedScoreParameters &parameters);

// True when name starts with "generated:", whether or not the rest is valid.
bool isGeneratedScoreName(std::string_view name);

// Reads a name made by generatedScoreName. Returns nothing when it is not
// one, or when its parameters are not valid.
std::optional<GeneratedScoreParameters> parseGeneratedScoreName(std::string_view name);

// The name generatedScoreName gives the score that name names, so that
// "generated:measures=10" and "generated:parts=33,measures=10", which are the
// same score, get the same name. Returns nothing when name is not a valid
// generated score name.
std::optional<std::string> canonicalGeneratedScoreName(std::string_view name);

// Reads the text after "generated:", or the value of --generate, such as
// "parts=33,measures=1200". A parameter that is not given keeps its value from
// base. Returns nothing when the text has an unknown key, a value that is
// not a whole number of at least 1, or is empty.
std::optional<GeneratedScoreParameters> parseGeneratedScoreParameters(std::string_view text,
                                                                      const GeneratedScoreParameters &base);

} // namespace mxbench
