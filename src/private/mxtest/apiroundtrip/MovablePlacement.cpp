// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/apiroundtrip/MovablePlacement.h"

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

// One element child of a measure, or one child of a movable <attributes>, and the time where it
// sits, in divisions.
struct MovablePlacementItem
{
    enum class Kind
    {
        // A <direction>, or a <clef> or <staff-details> of a movable <attributes>. It may move.
        movable,
        // A <forward> or <backup>, which only moves the position.
        move,
        // Anything else. It must stay where it is.
        fixed
    };

    mxpugi::xml_node node;
    // For a <clef> or <staff-details>, the <attributes> that holds it. Empty for anything else.
    mxpugi::xml_node attributes;
    Kind kind = Kind::fixed;
    // Where the element sits, which for a <direction> is where it sounds: the position where it is
    // written plus its <offset>.
    double time = 0.0;
    // The position where the element is written. It differs from time only for a <direction> with
    // an <offset>.
    double writtenTime = 0.0;
    // How many fixed elements come before this one in its measure. Two movable elements that match
    // but have a different count here sit on different sides of the fixed elements between them.
    std::size_t fixedBefore = 0;
    // True for a note that takes time. A grace note does not, and neither does anything that is not
    // a note.
    bool takesTime = false;
};

// The elements of one measure, with their times, and the furthest position the measure reaches.
struct MovablePlacementMeasure
{
    std::vector<MovablePlacementItem> items;
    double furthest = 0.0;
};

// Durations can be decimals, so times are compared with a small tolerance.
bool movablePlacementSameTime(double left, double right)
{
    return std::fabs(left - right) < 0.00000001;
}

// The value of a child such as <duration> or <offset>, or zero when it is missing.
double movablePlacementChildValue(mxpugi::xml_node parent, const char *childName)
{
    const mxpugi::xml_node child = parent.child(childName);
    return child ? child.text().as_double() : 0.0;
}

// True when a <forward> or <backup> holds only its <duration>. A <forward> can also name a voice
// and a staff. The writer does not keep those, so such a measure is left for the comparison to
// report.
bool movablePlacementIsBareMove(mxpugi::xml_node move)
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

// True when an <attributes> holds only <clef> and <staff-details> children, at least one of them.
bool movablePlacementIsClefsAndStaffDetails(mxpugi::xml_node attributes)
{
    bool hasChild = false;
    for (mxpugi::xml_node c = attributes.first_child(); c; c = c.next_sibling())
    {
        if (c.type() != mxpugi::node_element)
        {
            continue;
        }
        const std::string_view name{c.name()};
        if (name != "clef" && name != "staff-details")
        {
            return false;
        }
        hasChild = true;
    }
    return hasChild;
}

// Walks the element children of a measure and gives each one its time. A note sits at the current
// position and moves it forward by its duration. A chord note sits where the note before it
// started and does not move it. A grace note has no duration. A movable <attributes> becomes one
// item for each of its children. Empty when the walk cannot be trusted: a <forward> or <backup>
// holds more than a duration, or <divisions> changes after the first note, so that durations on
// either side of it are counted in different units.
std::optional<MovablePlacementMeasure> movablePlacementWalk(mxpugi::xml_node measure)
{
    MovablePlacementMeasure result;
    double position = 0.0;
    double noteStart = 0.0;
    bool sawNote = false;
    // True after the first <note>, <forward> or <backup>. An <attributes> before them is part of
    // the measure's opening and stays fixed.
    bool sawTimedElement = false;
    std::size_t fixedCount = 0;
    for (mxpugi::xml_node c = measure.first_child(); c; c = c.next_sibling())
    {
        if (c.type() != mxpugi::node_element)
        {
            continue;
        }
        const std::string_view name{c.name()};
        MovablePlacementItem item;
        item.node = c;
        item.time = position;
        item.writtenTime = position;
        item.fixedBefore = fixedCount;
        if (name == "attributes" && sawTimedElement && movablePlacementIsClefsAndStaffDetails(c))
        {
            for (mxpugi::xml_node u = c.first_child(); u; u = u.next_sibling())
            {
                if (u.type() != mxpugi::node_element)
                {
                    continue;
                }
                MovablePlacementItem unit = item;
                unit.node = u;
                unit.attributes = c;
                unit.kind = MovablePlacementItem::Kind::movable;
                result.items.push_back(unit);
            }
            continue;
        }
        if (name == "note")
        {
            sawNote = true;
            sawTimedElement = true;
            const double duration = movablePlacementChildValue(c, "duration");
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
            if (!movablePlacementIsBareMove(c))
            {
                return std::nullopt;
            }
            sawTimedElement = true;
            item.kind = MovablePlacementItem::Kind::move;
            const double duration = movablePlacementChildValue(c, "duration");
            position += name == "forward" ? duration : -duration;
        }
        else if (name == "direction")
        {
            item.kind = MovablePlacementItem::Kind::movable;
            item.time = position + movablePlacementChildValue(c, "offset");
        }
        else if (name == "attributes" && sawNote && c.child("divisions"))
        {
            return std::nullopt;
        }
        if (item.kind == MovablePlacementItem::Kind::fixed)
        {
            ++fixedCount;
        }
        result.furthest = std::max(result.furthest, position);
        result.items.push_back(item);
    }
    return result;
}

std::vector<MovablePlacementItem> movablePlacementOfKind(const std::vector<MovablePlacementItem> &items,
                                                         MovablePlacementItem::Kind kind)
{
    std::vector<MovablePlacementItem> result;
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
bool movablePlacementFixedEqual(mxpugi::xml_node expected, mxpugi::xml_node actual)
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

// True when the fixed elements are equal on both sides, in the same order, at the same times.
bool movablePlacementFixedMatch(const std::vector<MovablePlacementItem> &expected,
                                const std::vector<MovablePlacementItem> &actual)
{
    if (expected.size() != actual.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        if (!movablePlacementSameTime(expected[i].time, actual[i].time) ||
            !movablePlacementFixedEqual(expected[i].node, actual[i].node))
        {
            return false;
        }
    }
    return true;
}

// The staff a clef or staff-details belongs to, from its number attribute, or the staff a note is
// on, from its <staff>. MusicXML means staff 1 when either is missing.
int movablePlacementStaffNumber(mxpugi::xml_node node)
{
    if (const auto number = node.attribute("number"))
    {
        return number.as_int(1);
    }
    if (const auto staff = node.child("staff"))
    {
        return staff.text().as_int(1);
    }
    return 1;
}

// True when two movable elements are clef or staff-details changes of different staves. Each staff
// has its own clef and staff settings, so the order of such changes at one time does not matter.
bool movablePlacementIsOtherStaffChange(const MovablePlacementItem &left, const MovablePlacementItem &right)
{
    if (!left.attributes || !right.attributes)
    {
        return false;
    }
    return movablePlacementStaffNumber(left.node) != movablePlacementStaffNumber(right.node);
}

// For each actual movable element in turn, the index of the first expected movable element not yet
// taken that is equal to it and sits at the same time. Empty when some actual movable element has
// no such match, or when two movable elements at the same time would swap their order.
std::optional<std::vector<std::size_t>> movablePlacementMatch(const std::vector<MovablePlacementItem> &expected,
                                                              const std::vector<MovablePlacementItem> &actual)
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
            if (!taken[i] && movablePlacementSameTime(expected[i].time, a.time) &&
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
    // one that starts there with the same number. So can two clefs of one staff, or a direction and
    // a clef.
    for (std::size_t j = 0; j < order.size(); ++j)
    {
        for (std::size_t k = j + 1; k < order.size(); ++k)
        {
            if (order[k] < order[j] && movablePlacementSameTime(expected[order[j]].time, expected[order[k]].time) &&
                !movablePlacementIsOtherStaffChange(expected[order[j]], expected[order[k]]))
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
bool movablePlacementPartHasManyStaves(mxpugi::xml_node measure)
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

// True when moving a movable element from one side's spot to the other's keeps its meaning. On the
// way it may pass notes that take time.
//
// It may not pass, at its own time, an element that takes no time: a grace note, a fixed
// <attributes>, a <barline>, <harmony> and so on. Which side of those it is on can matter, such as a
// dynamic before or after a grace note.
//
// For a <direction> with an <offset>, its own time is where it sounds and also where it is written
// on either side: it belongs to the next note in its voice after where it is written, wherever the
// offset draws it.
//
// When the part has more than one staff, an element that moves must say which staff it belongs to,
// so that it does not depend on the notes around it: a direction names its <staff>, and a clef or
// staff-details has a number.
//
// A clef or staff-details that the source puts before a note of its staff starting at its time
// must also be written before that note. A program that reads the changes in document order
// would otherwise draw the note with the old clef or staff.
bool movablePlacementMoveIsSafe(const MovablePlacementItem &expected, const MovablePlacementItem &actual,
                                const std::vector<MovablePlacementItem> &fixed, bool manyStaves)
{
    const std::size_t from = std::min(expected.fixedBefore, actual.fixedBefore);
    const std::size_t to = std::max(expected.fixedBefore, actual.fixedBefore);
    if (from == to)
    {
        return true;
    }
    if (manyStaves)
    {
        const bool namesStaff = expected.attributes ? static_cast<bool>(expected.node.attribute("number"))
                                                    : static_cast<bool>(expected.node.child("staff"));
        if (!namesStaff)
        {
            return false;
        }
    }
    // When the actual spot is later, the fixed elements passed on the way come before the
    // element on the actual side.
    const bool movesLater = expected.fixedBefore < actual.fixedBefore;
    for (std::size_t i = from; i < to; ++i)
    {
        const double time = fixed[i].time;
        if (!movablePlacementSameTime(time, expected.time) && !movablePlacementSameTime(time, expected.writtenTime) &&
            !movablePlacementSameTime(time, actual.writtenTime))
        {
            continue;
        }
        if (!fixed[i].takesTime)
        {
            return false;
        }
        if (movesLater && expected.attributes && std::string_view{fixed[i].node.name()} == "note" &&
            movablePlacementStaffNumber(fixed[i].node) == movablePlacementStaffNumber(expected.node))
        {
            return false;
        }
    }
    return true;
}

void movablePlacementAlignMeasure(mxpugi::xml_node expected, mxpugi::xml_node actual)
{
    const auto expectedMeasure = movablePlacementWalk(expected);
    const auto actualMeasure = movablePlacementWalk(actual);
    if (!expectedMeasure || !actualMeasure ||
        !movablePlacementSameTime(expectedMeasure->furthest, actualMeasure->furthest))
    {
        return;
    }
    const auto &expectedItems = expectedMeasure->items;
    const auto &actualItems = actualMeasure->items;

    const auto expectedMovables = movablePlacementOfKind(expectedItems, MovablePlacementItem::Kind::movable);
    const auto actualMovables = movablePlacementOfKind(actualItems, MovablePlacementItem::Kind::movable);
    if (expectedMovables.empty())
    {
        return;
    }

    const auto expectedFixed = movablePlacementOfKind(expectedItems, MovablePlacementItem::Kind::fixed);
    const auto actualFixed = movablePlacementOfKind(actualItems, MovablePlacementItem::Kind::fixed);
    if (!movablePlacementFixedMatch(expectedFixed, actualFixed))
    {
        return;
    }

    const auto order = movablePlacementMatch(expectedMovables, actualMovables);
    if (!order)
    {
        return;
    }

    const bool manyStaves = movablePlacementPartHasManyStaves(expected);
    for (std::size_t j = 0; j < actualMovables.size(); ++j)
    {
        if (!movablePlacementMoveIsSafe(expectedMovables[(*order)[j]], actualMovables[j], expectedFixed, manyStaves))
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

    // Lay the expected measure out like the actual one. Its own fixed elements and directions are
    // moved into the actual order, and each <forward> and <backup> is copied from the actual side.
    // Each actual movable <attributes> is copied too, since every child of it matched an equal
    // expected child at the same time. Moving each element to the end in turn leaves the old moves
    // and the old movable <attributes> in front, and they are removed.
    std::vector<mxpugi::xml_node> expectedLeftovers;
    for (const auto &item : expectedItems)
    {
        const bool isMovableAttributes = item.kind == MovablePlacementItem::Kind::movable && item.attributes;
        if (item.kind == MovablePlacementItem::Kind::move ||
            (isMovableAttributes && (expectedLeftovers.empty() || expectedLeftovers.back() != item.attributes)))
        {
            expectedLeftovers.push_back(isMovableAttributes ? item.attributes : item.node);
        }
    }
    std::size_t fixedIndex = 0;
    std::size_t movableIndex = 0;
    mxpugi::xml_node lastCopiedAttributes;
    for (const auto &item : actualItems)
    {
        switch (item.kind)
        {
        case MovablePlacementItem::Kind::fixed:
            expected.append_move(expectedFixed[fixedIndex++].node);
            break;
        case MovablePlacementItem::Kind::movable:
            if (!item.attributes)
            {
                expected.append_move(expectedMovables[(*order)[movableIndex]].node);
            }
            else if (item.attributes != lastCopiedAttributes)
            {
                expected.append_copy(item.attributes);
                lastCopiedAttributes = item.attributes;
            }
            ++movableIndex;
            break;
        case MovablePlacementItem::Kind::move:
            expected.append_copy(item.node);
            break;
        }
    }
    for (const auto &leftover : expectedLeftovers)
    {
        expected.remove_child(leftover);
    }
}

void alignMovablePlacement(mxpugi::xml_node expected, mxpugi::xml_node actual)
{
    const std::string_view name{expected.name()};
    if (name != actual.name())
    {
        return;
    }

    // A partwise measure, or a part inside a timewise measure, holds the notes, directions and attributes.
    const std::string_view parentName{expected.parent().name()};
    if ((name == "measure" && parentName == "part") || (name == "part" && parentName == "measure"))
    {
        movablePlacementAlignMeasure(expected, actual);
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
        alignMovablePlacement(e, a);
        e = e.next_sibling();
        a = a.next_sibling();
    }
}

} // namespace apiroundtrip
} // namespace mxtest
