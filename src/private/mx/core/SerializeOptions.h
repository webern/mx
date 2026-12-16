// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.
//
// Apart from Emitter.h, because Document.h needs the options and nearly
// everything includes Document.h.

#pragma once

#include "mx/xml/Concept.h"

#include <optional>
#include <string>

namespace mx::core
{

/// What can be chosen about writing a document.
struct SerializeOptions
{
    /// The layout of the text.
    xml::WriteOptions write;

    /// When set, the version attribute of the root element has this value,
    /// whatever version the document holds. It is written as it is, so it must
    /// not contain control characters.
    std::optional<std::string> rootVersion;

    /// When true, the <encoding> of the score says that mx wrote it, in a
    /// <software> element with the text mxSoftwareAttribution().
    /// <identification> and <encoding> are created when the document does not
    /// have them, and a stamp that an earlier write left behind is replaced.
    bool stampAttribution = false;
};

} // namespace mx::core
