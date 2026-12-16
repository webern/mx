// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Checks whichever reader the build selected, and TextReader, which every build
// has. The cases are in XmlReaderCases.h.

#include "cpul/cpulTestHarness.h"

#include "mx/xml/Backend.h"
#include "mx/xml/text/TextReader.h"
#include "mxtest/core/XmlReaderCases.h"

TEST(DoesWhatEveryReaderHasToDo, XmlReader)
{
    checkXmlReader<mx::xml::Reader>();
}

TEST(TextReaderDoesWhatEveryReaderHasToDo, XmlReader)
{
    checkXmlReader<mx::xml::TextReader>();
}
