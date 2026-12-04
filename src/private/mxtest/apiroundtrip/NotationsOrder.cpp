// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/apiroundtrip/NotationsOrder.h"

#include "mxtest/corert/Compare.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mxtest
{
namespace apiroundtrip
{

std::vector<mxpugi::xml_node> notationsOrderElementChildren(mxpugi::xml_node parent)
{
    std::vector<mxpugi::xml_node> children;
    for (mxpugi::xml_node c = parent.first_child(); c; c = c.next_sibling())
    {
        if (c.type() == mxpugi::node_element)
        {
            children.push_back(c);
        }
    }
    return children;
}

// The ordering group of one <notations> child: its element name and its number. A missing number
// means number 1, as it does for slurs. Elements that have no number attribute, such as
// <articulations>, are grouped by name alone, so two of them keep their order too.
std::string notationsOrderGroup(mxpugi::xml_node child)
{
    const mxpugi::xml_attribute number = child.attribute("number");
    return std::string{child.name()} + "/" + (number ? number.value() : "1");
}

// For each actual child in turn, the index of the first expected child not yet taken that compares
// equal to it. Empty when some actual child has no equal on the expected side.
std::optional<std::vector<std::size_t>> notationsOrderMatch(const std::vector<mxpugi::xml_node> &expected,
                                                            const std::vector<mxpugi::xml_node> &actual)
{
    std::vector<bool> taken(expected.size(), false);
    std::vector<std::size_t> order;
    order.reserve(actual.size());
    for (const auto &a : actual)
    {
        bool found = false;
        for (std::size_t i = 0; i < expected.size(); ++i)
        {
            if (!taken[i] && !corert::compareElements(expected[i], a).isFailure)
            {
                taken[i] = true;
                order.push_back(i);
                found = true;
                break;
            }
        }
        if (!found)
        {
            return std::nullopt;
        }
    }
    return order;
}

// True when the new order keeps every group's children in their original relative order.
bool notationsOrderKeepsGroups(const std::vector<mxpugi::xml_node> &expected, const std::vector<std::size_t> &order)
{
    for (std::size_t j = 0; j < order.size(); ++j)
    {
        const std::string group = notationsOrderGroup(expected[order[j]]);
        for (std::size_t k = j + 1; k < order.size(); ++k)
        {
            if (order[k] < order[j] && notationsOrderGroup(expected[order[k]]) == group)
            {
                return false;
            }
        }
    }
    return true;
}

// The children of a <notations> that follow its leading editorial <footnote> and <level>. Those
// come first in the schema, so they are left where they are.
std::vector<mxpugi::xml_node> notationsOrderChoiceChildren(mxpugi::xml_node notations)
{
    auto children = notationsOrderElementChildren(notations);
    std::size_t editorialCount = 0;
    while (editorialCount < children.size() && (std::string_view{children[editorialCount].name()} == "footnote" ||
                                                std::string_view{children[editorialCount].name()} == "level"))
    {
        ++editorialCount;
    }
    children.erase(children.begin(), children.begin() + static_cast<std::ptrdiff_t>(editorialCount));
    return children;
}

void notationsOrderAlign(mxpugi::xml_node expected, mxpugi::xml_node actual)
{
    const auto expectedChildren = notationsOrderChoiceChildren(expected);
    const auto actualChildren = notationsOrderChoiceChildren(actual);
    if (expectedChildren.size() != actualChildren.size() || expectedChildren.size() < 2)
    {
        return;
    }

    const auto order = notationsOrderMatch(expectedChildren, actualChildren);
    if (!order || !notationsOrderKeepsGroups(expectedChildren, *order))
    {
        return;
    }

    // The editorial children are all ahead of the choice, so moving each choice child to the end in
    // the new order leaves them in front.
    for (const std::size_t i : *order)
    {
        expected.append_move(expectedChildren[i]);
    }
}

void alignNotationsChildOrder(mxpugi::xml_node expected, mxpugi::xml_node actual)
{
    if (std::string_view{expected.name()} != actual.name())
    {
        return;
    }

    if (std::string_view{expected.name()} == "notations")
    {
        notationsOrderAlign(expected, actual);
        return;
    }

    // Children are paired by position, the way compareElements pairs them. Once the two sides
    // differ in shape the pairs stop meaning anything, but a pair whose names differ is skipped
    // and the comparison reports the difference anyway.
    const auto expectedChildren = notationsOrderElementChildren(expected);
    const auto actualChildren = notationsOrderElementChildren(actual);
    const std::size_t count = std::min(expectedChildren.size(), actualChildren.size());
    for (std::size_t i = 0; i < count; ++i)
    {
        alignNotationsChildOrder(expectedChildren[i], actualChildren[i]);
    }
}

} // namespace apiroundtrip
} // namespace mxtest
