// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/apiroundtrip/DirectionPlacement.h"

#include "mxtest/apiroundtrip/NotationsOrder.h"
#include "mxtest/corert/Compare.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace mxtest
{
namespace apiroundtrip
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
    // How many fixed elements come before this one in its measure. Two directions that match but
    // have a different count here sit on different sides of the fixed elements between them.
    std::size_t fixedBefore = 0;
    // True for a note that takes time. A grace note does not, and neither does anything that is not
    // a note.
    bool takesTime = false;
};

// The elements of one measure, with their times, and the furthest position the measure reaches.
struct DirectionPlacementMeasure
{
    std::vector<DirectionPlacementItem> items;
    double furthest = 0.0;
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
// started and does not move it. A grace note has no duration. Empty when the walk cannot be
// trusted: a <forward> or <backup> holds more than a duration, or <divisions> changes after the
// first note, so that durations on either side of it are counted in different units.
std::optional<DirectionPlacementMeasure> directionPlacementWalk(mxpugi::xml_node measure)
{
    DirectionPlacementMeasure result;
    double position = 0.0;
    double noteStart = 0.0;
    bool sawNote = false;
    std::size_t fixedCount = 0;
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
        item.fixedBefore = fixedCount;
        if (name == "note")
        {
            sawNote = true;
            const double duration = directionPlacementChildValue(c, "duration");
            item.takesTime = duration > 0.0;
            if (c.child("chord"))
            {
                item.time = noteStart;
            }
            else
            {
                noteStart = position;
                position += duration;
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
        else if (name == "attributes" && sawNote && c.child("divisions"))
        {
            return std::nullopt;
        }
        if (item.kind == DirectionPlacementItem::Kind::fixed)
        {
            ++fixedCount;
        }
        result.furthest = std::max(result.furthest, position);
        result.items.push_back(item);
    }
    return result;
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

// True when two fixed elements are equal, allowing the children of a <notations> to be in another
// order the way alignNotationsChildOrder allows. The check runs on a copy, so the expected side is
// not changed unless the whole measure is accepted.
bool directionPlacementFixedEqual(mxpugi::xml_node expected, mxpugi::xml_node actual)
{
    if (!corert::compareElements(expected, actual).isFailure)
    {
        return true;
    }
    mxpugi::xml_document scratch;
    const mxpugi::xml_node copy = scratch.append_copy(expected);
    alignNotationsChildOrder(copy, actual);
    return !corert::compareElements(copy, actual).isFailure;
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
        if (!directionPlacementSameTime(expected[i].time, actual[i].time) ||
            !directionPlacementFixedEqual(expected[i].node, actual[i].node))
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
                !corert::compareElements(expected[i].node, a.node).isFailure)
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

// True when the part that holds this measure has more than one staff somewhere. In a partwise
// score the measure's parent is the part. In a timewise score the measure is a <part> inside a
// <measure>, and the same part id is looked up in every measure.
bool directionPlacementPartHasManyStaves(mxpugi::xml_node measure)
{
    const auto hasManyStaves = [](mxpugi::xml_node container) {
        for (mxpugi::xml_node m = container.first_child(); m; m = m.next_sibling())
        {
            for (mxpugi::xml_node a = m.child("attributes"); a; a = a.next_sibling("attributes"))
            {
                if (a.child("staves").text().as_int() > 1)
                {
                    return true;
                }
            }
        }
        return false;
    };

    if (std::string_view{measure.name()} == "measure")
    {
        return hasManyStaves(measure.parent());
    }

    const std::string_view id{measure.attribute("id").value()};
    const mxpugi::xml_node score = measure.parent().parent();
    for (mxpugi::xml_node m = score.child("measure"); m; m = m.next_sibling("measure"))
    {
        for (mxpugi::xml_node p = m.child("part"); p; p = p.next_sibling("part"))
        {
            if (std::string_view{p.attribute("id").value()} != id)
            {
                continue;
            }
            for (mxpugi::xml_node a = p.child("attributes"); a; a = a.next_sibling("attributes"))
            {
                if (a.child("staves").text().as_int() > 1)
                {
                    return true;
                }
            }
        }
    }
    return false;
}

// True when moving a direction from one side's spot to the other's keeps its meaning. On the way it
// may pass notes that take time. It may not pass, at its own time, an element that takes no time:
// a grace note, <attributes>, a <barline>, <harmony> and so on. Which side of those it is on can
// matter, such as a dynamic before or after a grace note. When the part has more than one staff, a
// direction that moves must name its staff, so that it does not depend on the notes around it.
bool directionPlacementMoveIsSafe(const DirectionPlacementItem &expected, const DirectionPlacementItem &actual,
                                  const std::vector<DirectionPlacementItem> &fixed, bool manyStaves)
{
    const std::size_t from = std::min(expected.fixedBefore, actual.fixedBefore);
    const std::size_t to = std::max(expected.fixedBefore, actual.fixedBefore);
    if (from == to)
    {
        return true;
    }
    if (manyStaves && !expected.node.child("staff"))
    {
        return false;
    }
    for (std::size_t i = from; i < to; ++i)
    {
        if (!fixed[i].takesTime && directionPlacementSameTime(fixed[i].time, expected.time))
        {
            return false;
        }
    }
    return true;
}

void directionPlacementAlignMeasure(mxpugi::xml_node expected, mxpugi::xml_node actual)
{
    const auto expectedMeasure = directionPlacementWalk(expected);
    const auto actualMeasure = directionPlacementWalk(actual);
    if (!expectedMeasure || !actualMeasure ||
        !directionPlacementSameTime(expectedMeasure->furthest, actualMeasure->furthest))
    {
        return;
    }
    const auto &expectedItems = expectedMeasure->items;
    const auto &actualItems = actualMeasure->items;

    const auto expectedDirections = directionPlacementOfKind(expectedItems, DirectionPlacementItem::Kind::direction);
    const auto actualDirections = directionPlacementOfKind(actualItems, DirectionPlacementItem::Kind::direction);
    if (expectedDirections.empty())
    {
        return;
    }

    const auto expectedFixed = directionPlacementOfKind(expectedItems, DirectionPlacementItem::Kind::fixed);
    const auto actualFixed = directionPlacementOfKind(actualItems, DirectionPlacementItem::Kind::fixed);
    if (!directionPlacementFixedMatch(expectedFixed, actualFixed))
    {
        return;
    }

    const auto order = directionPlacementMatch(expectedDirections, actualDirections);
    if (!order)
    {
        return;
    }

    const bool manyStaves = directionPlacementPartHasManyStaves(expected);
    for (std::size_t j = 0; j < actualDirections.size(); ++j)
    {
        if (!directionPlacementMoveIsSafe(expectedDirections[(*order)[j]], actualDirections[j], expectedFixed,
                                          manyStaves))
        {
            return;
        }
    }

    // The measure is accepted. Settle the order of <notations> children in each note now, so that
    // the expected notes compare equal as they did in the check above.
    for (std::size_t i = 0; i < expectedFixed.size(); ++i)
    {
        alignNotationsChildOrder(expectedFixed[i].node, actualFixed[i].node);
    }

    // Lay the expected measure out like the actual one. Its own elements are moved into the actual
    // order, each <forward> and <backup> is copied from the actual side, and its old ones are
    // removed. Moving each element to the end in turn leaves the old moves in front.
    const auto expectedMoves = directionPlacementOfKind(expectedItems, DirectionPlacementItem::Kind::move);
    std::size_t fixedIndex = 0;
    std::size_t directionIndex = 0;
    for (const auto &item : actualItems)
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

} // namespace apiroundtrip
} // namespace mxtest
