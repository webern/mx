// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/corert/DirectionPlacement.h"

#include "mxtest/corert/Compare.h"
#include "mxtest/corert/NotationsOrder.h"

#include <cmath>
#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace mxtest
{
namespace corert
{

// One element child of a measure and the time where it sits, in divisions.
struct DirectionPlacementItem
{
    enum class Kind
    {
        // A <direction>, which may move.
        direction,
        // A <forward> or <backup>, which only moves the position.
        move,
        // Anything else. It must stay where it is.
        fixed
    };

    mxpugi::xml_node node;
    Kind kind = Kind::fixed;
    double time = 0.0;
};

// Durations can be decimals, so times are compared with a small tolerance.
bool directionPlacementSameTime(double left, double right)
{
    return std::fabs(left - right) < 0.00000001;
}

// The value of a child such as <duration> or <offset>, or zero when it is missing.
double directionPlacementChildValue(mxpugi::xml_node parent, const char *childName)
{
    const mxpugi::xml_node child = parent.child(childName);
    return child ? child.text().as_double() : 0.0;
}

// True when a <forward> or <backup> holds only its <duration>. A <forward> can also name a voice
// and a staff. The writer does not keep those, so such a measure is left for the comparison to
// report.
bool directionPlacementIsBareMove(mxpugi::xml_node move)
{
    for (mxpugi::xml_node c = move.first_child(); c; c = c.next_sibling())
    {
        if (c.type() == mxpugi::node_element && std::string_view{c.name()} != "duration")
        {
            return false;
        }
    }
    return true;
}

// Walks the element children of a measure and gives each one its time. A note sits at the current
// position and moves it forward by its duration. A chord note sits where the note before it
// started and does not move it. A grace note has no duration. Empty when the measure has a
// <forward> or <backup> that holds more than a duration.
std::optional<std::vector<DirectionPlacementItem>> directionPlacementWalk(mxpugi::xml_node measure)
{
    std::vector<DirectionPlacementItem> items;
    double position = 0.0;
    double noteStart = 0.0;
    for (mxpugi::xml_node c = measure.first_child(); c; c = c.next_sibling())
    {
        if (c.type() != mxpugi::node_element)
        {
            continue;
        }
        const std::string_view name{c.name()};
        DirectionPlacementItem item;
        item.node = c;
        item.time = position;
        if (name == "note")
        {
            if (c.child("chord"))
            {
                item.time = noteStart;
            }
            else
            {
                noteStart = position;
                position += directionPlacementChildValue(c, "duration");
            }
        }
        else if (name == "backup" || name == "forward")
        {
            if (!directionPlacementIsBareMove(c))
            {
                return std::nullopt;
            }
            item.kind = DirectionPlacementItem::Kind::move;
            const double duration = directionPlacementChildValue(c, "duration");
            position += name == "forward" ? duration : -duration;
        }
        else if (name == "direction")
        {
            item.kind = DirectionPlacementItem::Kind::direction;
            item.time = position + directionPlacementChildValue(c, "offset");
        }
        items.push_back(item);
    }
    return items;
}

std::vector<DirectionPlacementItem> directionPlacementOfKind(const std::vector<DirectionPlacementItem> &items,
                                                             DirectionPlacementItem::Kind kind)
{
    std::vector<DirectionPlacementItem> result;
    for (const auto &item : items)
    {
        if (item.kind == kind)
        {
            result.push_back(item);
        }
    }
    return result;
}

// True when the elements that are not directions, forwards or backups are equal on both sides, in
// the same order, at the same times.
bool directionPlacementFixedMatch(const std::vector<DirectionPlacementItem> &expected,
                                  const std::vector<DirectionPlacementItem> &actual)
{
    if (expected.size() != actual.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        if (!directionPlacementSameTime(expected[i].time, actual[i].time))
        {
            return false;
        }
        // The children of <notations> may be in another order. That is settled first, so that a
        // note does not fail here for a reason the comparison would accept.
        alignNotationsChildOrder(expected[i].node, actual[i].node);
        if (compareElements(expected[i].node, actual[i].node).isFailure)
        {
            return false;
        }
    }
    return true;
}

// For each actual direction in turn, the index of the first expected direction not yet taken that
// is equal to it and sounds at the same time. Empty when some actual direction has no such match,
// or when two directions at the same time would swap their order.
std::optional<std::vector<std::size_t>> directionPlacementMatch(const std::vector<DirectionPlacementItem> &expected,
                                                                const std::vector<DirectionPlacementItem> &actual)
{
    if (expected.size() != actual.size())
    {
        return std::nullopt;
    }
    std::vector<bool> taken(expected.size(), false);
    std::vector<std::size_t> order;
    order.reserve(actual.size());
    for (const auto &a : actual)
    {
        bool found = false;
        for (std::size_t i = 0; i < expected.size(); ++i)
        {
            if (!taken[i] && directionPlacementSameTime(expected[i].time, a.time) &&
                !compareElements(expected[i].node, a.node).isFailure)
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

    // Two directions at the same time can depend on their order, such as a wedge that stops and
    // one that starts there with the same number.
    for (std::size_t j = 0; j < order.size(); ++j)
    {
        for (std::size_t k = j + 1; k < order.size(); ++k)
        {
            if (order[k] < order[j] && directionPlacementSameTime(expected[order[j]].time, expected[order[k]].time))
            {
                return std::nullopt;
            }
        }
    }
    return order;
}

void directionPlacementAlignMeasure(mxpugi::xml_node expected, mxpugi::xml_node actual)
{
    const auto expectedItems = directionPlacementWalk(expected);
    const auto actualItems = directionPlacementWalk(actual);
    if (!expectedItems || !actualItems)
    {
        return;
    }

    const auto expectedDirections = directionPlacementOfKind(*expectedItems, DirectionPlacementItem::Kind::direction);
    const auto actualDirections = directionPlacementOfKind(*actualItems, DirectionPlacementItem::Kind::direction);
    if (expectedDirections.empty())
    {
        return;
    }

    const auto expectedFixed = directionPlacementOfKind(*expectedItems, DirectionPlacementItem::Kind::fixed);
    const auto actualFixed = directionPlacementOfKind(*actualItems, DirectionPlacementItem::Kind::fixed);
    if (!directionPlacementFixedMatch(expectedFixed, actualFixed))
    {
        return;
    }

    const auto order = directionPlacementMatch(expectedDirections, actualDirections);
    if (!order)
    {
        return;
    }

    // Lay the expected measure out like the actual one. Its own elements are moved into the actual
    // order, each <forward> and <backup> is copied from the actual side, and its old ones are
    // removed. Moving each element to the end in turn leaves the old moves in front.
    const auto expectedMoves = directionPlacementOfKind(*expectedItems, DirectionPlacementItem::Kind::move);
    std::size_t fixedIndex = 0;
    std::size_t directionIndex = 0;
    for (const auto &item : *actualItems)
    {
        switch (item.kind)
        {
        case DirectionPlacementItem::Kind::fixed:
            expected.append_move(expectedFixed[fixedIndex++].node);
            break;
        case DirectionPlacementItem::Kind::direction:
            expected.append_move(expectedDirections[(*order)[directionIndex++]].node);
            break;
        case DirectionPlacementItem::Kind::move:
            expected.append_copy(item.node);
            break;
        }
    }
    for (const auto &move : expectedMoves)
    {
        expected.remove_child(move.node);
    }
}

void alignDirectionPlacement(mxpugi::xml_node expected, mxpugi::xml_node actual)
{
    const std::string_view name{expected.name()};
    if (name != actual.name())
    {
        return;
    }

    // A partwise measure, or a part inside a timewise measure, holds the notes and directions.
    const std::string_view parentName{expected.parent().name()};
    if ((name == "measure" && parentName == "part") || (name == "part" && parentName == "measure"))
    {
        directionPlacementAlignMeasure(expected, actual);
        return;
    }

    // Children are paired by position, the way compareElements pairs them. A pair whose names
    // differ is skipped and the comparison reports the difference anyway.
    mxpugi::xml_node e = expected.first_child();
    mxpugi::xml_node a = actual.first_child();
    while (e && a)
    {
        if (e.type() != mxpugi::node_element)
        {
            e = e.next_sibling();
            continue;
        }
        if (a.type() != mxpugi::node_element)
        {
            a = a.next_sibling();
            continue;
        }
        alignDirectionPlacement(e, a);
        e = e.next_sibling();
        a = a.next_sibling();
    }
}

} // namespace corert
} // namespace mxtest
