// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Checks whichever reader the build selected. The cases are in XmlReaderCases.h
// so that other readers can be checked with them too.

#include "cpul/cpulTestHarness.h"

#include "mx/xml/Backend.h"
#include "mxtest/core/XmlReaderCases.h"

TEST(DoesWhatEveryReaderHasToDo, XmlReader)
{
    checkXmlReader<mx::xml::Reader>();
}
