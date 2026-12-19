// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/core/PackWrite.h"

#include "mx/core/Emitter.h"

namespace mx::core
{

void packWriteEmptyElement(Emitter &out, const char *name)
{
    out.start(name);
    out.end();
}

} // namespace mx::core
