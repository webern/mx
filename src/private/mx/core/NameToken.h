// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

#pragma once

#include "mx/core/CompactString.h"
#include "mx/core/Lexical.h"

#include <string>
#include <string_view>

namespace mx::core
{

/// An xs:NMTOKEN: a non-empty run of XML name characters
/// (letters/digits/'.'/'-'/'_'/':'). Wider than an NCName -- a leading
/// digit is allowed (`<lyric number="1">`) -- but still forbids whitespace
/// and emptiness. Construction and mutation repair to the nearest valid
/// token; the natural zero is "X".
class NameToken final
{
  public:
    NameToken();

    explicit NameToken(std::string_view value);

    /// The view is valid until this object is changed, moved or destroyed.
    std::string_view value() const noexcept MX_LIFETIMEBOUND
    {
        return m_value;
    }

    void setValue(std::string_view value);

    std::string toString() const
    {
        return std::string{m_value.view()};
    }

    /// Strict: a non-empty all-name-character token.
    static bool tryParse(std::string_view text, NameToken &out);

    /// Lenient: repairs into the nearest valid token.
    static NameToken parse(std::string_view text);

    /// Lenient, and says whether the text had to be repaired. Surrounding
    /// XML whitespace is not a repair.
    static NameToken parse(std::string_view text, ValueParseOutcome &outcome);

    bool operator==(const NameToken &other) const noexcept = default;

  private:
    CompactString m_value;
};

/// The only member is a CompactString, so this can be moved as one can.
template <> inline constexpr bool kAttributeRelocatable<NameToken> = true;
static_assert(kAttributeInPlace<NameToken>);

} // namespace mx::core
