// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

#pragma once

#include <cstddef>
#include <exception>
#include <string>
#include <utility>

namespace mx::core
{

/// The error vocabulary of the two error boundaries (parse and bounded
/// append). No other API in mx::core produces an error.
enum class ErrorCode
{
    unknownElement,
    unknownAttribute,
    missingRequiredElement,
    missingRequiredAttribute,
    wrongElementOrder,
    tooManyElements,
    invalidDocument,
    unsupportedVersion,

    /// The file or stream could not be read.
    unreadableInput,

    /// The input is not well-formed XML.
    malformedXml,
};

struct Error
{
    ErrorCode code;
    std::string path; // e.g. /score-partwise/part[1]/measure[3]/note[2]
    std::string message;

    /// For unreadableInput and malformedXml, how many bytes into the input the
    /// problem is, counted after the input is converted to UTF-8. -1 for every
    /// other error, which has a path instead.
    std::ptrdiff_t offset = -1;
};

/// Internal: generated per-type parse functions throw this; the document
/// level `parse` catches and converts to Result so the public boundary stays
/// exception-free. Not part of the public contract.
class ParseError : public std::exception
{
  public:
    explicit ParseError(Error error) : m_error{std::move(error)}
    {
    }

    const Error &error() const noexcept
    {
        return m_error;
    }

    Error &error() noexcept
    {
        return m_error;
    }

    const char *what() const noexcept override
    {
        return m_error.message.c_str();
    }

  private:
    Error m_error;
};

} // namespace mx::core
