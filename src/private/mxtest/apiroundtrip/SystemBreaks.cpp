// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/apiroundtrip/SystemBreaks.h"

#include <string_view>
#include <vector>

namespace mxtest
{
namespace apiroundtrip
{

// Removes inName from inPrint when its value is "yes". Returns true when it was removed.
bool systemBreaksRemoveYes(mxpugi::xml_node inPrint, const char *inName)
{
    const mxpugi::xml_attribute attribute = inPrint.attribute(inName);
    if (!attribute || std::string_view{attribute.value()} != "yes")
    {
        return false;
    }
    return inPrint.remove_attribute(attribute);
}

// Normalizes the <print> elements of one measure. inIsFirst is true for the first measure of a part.
void systemBreaksNormalizeMeasure(mxpugi::xml_node inMeasure, bool inIsFirst)
{
    std::vector<mxpugi::xml_node> emptied;
    for (mxpugi::xml_node print = inMeasure.child("print"); print; print = print.next_sibling("print"))
    {
        bool isChanged = false;
        if (inIsFirst)
        {
            isChanged = systemBreaksRemoveYes(print, "new-system") || isChanged;
            isChanged = systemBreaksRemoveYes(print, "new-page") || isChanged;
        }
        else if (std::string_view{print.attribute("new-page").value()} == "yes")
        {
            isChanged = systemBreaksRemoveYes(print, "new-system");
        }
        if (isChanged && !print.first_attribute() && !print.first_child())
        {
            emptied.push_back(print);
        }
    }
    for (const auto &print : emptied)
    {
        inMeasure.remove_child(print);
    }
}

void normalizeSystemBreaks(mxpugi::xml_node node)
{
    for (mxpugi::xml_node part = node.child("part"); part; part = part.next_sibling("part"))
    {
        bool isFirst = true;
        for (mxpugi::xml_node measure = part.child("measure"); measure; measure = measure.next_sibling("measure"))
        {
            systemBreaksNormalizeMeasure(measure, isFirst);
            isFirst = false;
        }
    }
}

} // namespace apiroundtrip
} // namespace mxtest
