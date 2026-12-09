// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/apiroundtrip/StaffLayoutNumber.h"

namespace mxtest
{
namespace apiroundtrip
{

void numberFirstStaffLayout(mxpugi::xml_node node)
{
    mxpugi::xml_node first = node.child("staff-layout");
    if (first && !first.attribute("number"))
    {
        // number is the only attribute of <staff-layout>, so the attributes stay sorted.
        first.prepend_attribute("number").set_value("1");
    }

    for (mxpugi::xml_node c = node.first_child(); c; c = c.next_sibling())
    {
        if (c.type() == mxpugi::node_element)
        {
            numberFirstStaffLayout(c);
        }
    }
}

} // namespace apiroundtrip
} // namespace mxtest
