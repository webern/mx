// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/apiroundtrip/Divisions.h"

#include <cstddef>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace mxtest
{
namespace apiroundtrip
{

const std::vector<DivisionsField> &divisionsFields()
{
    static const std::vector<DivisionsField> fields = {
        {"attributes", "divisions", false, DivisionsFieldKind::scale},
        {"note", "duration", false, DivisionsFieldKind::length},
        {"backup", "duration", false, DivisionsFieldKind::length},
        {"forward", "duration", false, DivisionsFieldKind::length},
        {"figured-bass", "duration", false, DivisionsFieldKind::length},
        {"direction", "offset", false, DivisionsFieldKind::length},
        {"harmony", "offset", false, DivisionsFieldKind::length},
        {"sound", "offset", false, DivisionsFieldKind::length},
        {"listening", "offset", false, DivisionsFieldKind::length},
        {"grace", "make-time", true, DivisionsFieldKind::length},
        {"note", "attack", true, DivisionsFieldKind::length},
        {"note", "release", true, DivisionsFieldKind::length},
        {"release", "offset", true, DivisionsFieldKind::length},
        {"slur", "bezier-offset", true, DivisionsFieldKind::length},
        {"slur", "bezier-offset2", true, DivisionsFieldKind::length},
        {"tied", "bezier-offset", true, DivisionsFieldKind::length},
        {"tied", "bezier-offset2", true, DivisionsFieldKind::length},
        {"sound", "divisions", true, DivisionsFieldKind::declaration},
        {"barline", "divisions", true, DivisionsFieldKind::declaration},
    };
    return fields;
}

// A decimal number held exactly as mantissa / 10^fractionDigits.
struct DivisionsDecimal
{
    long long mantissa = 0;
    int fractionDigits = 0;
};

// Parses an xs:decimal: an optional sign, digits, and an optional point with more digits. Trailing
// zeros after the point are dropped, so 8.0 reads as the integer 8. Empty when the text is not a
// decimal or has too many digits to hold exactly.
std::optional<DivisionsDecimal> divisionsParseDecimal(std::string_view text)
{
    while (!text.empty() &&
           (text.front() == ' ' || text.front() == '\t' || text.front() == '\n' || text.front() == '\r'))
    {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\n' || text.back() == '\r'))
    {
        text.remove_suffix(1);
    }
    bool isNegative = false;
    if (!text.empty() && (text.front() == '-' || text.front() == '+'))
    {
        isNegative = text.front() == '-';
        text.remove_prefix(1);
    }
    const std::size_t point = text.find('.');
    std::string_view whole = text.substr(0, point);
    std::string_view fraction = point == std::string_view::npos ? std::string_view{} : text.substr(point + 1);
    while (!fraction.empty() && fraction.back() == '0')
    {
        fraction.remove_suffix(1);
    }
    if (whole.empty() && fraction.empty() && point == std::string_view::npos)
    {
        return std::nullopt;
    }
    if (whole.empty() && point != std::string_view::npos && text.size() == 1)
    {
        // a lone "."
        return std::nullopt;
    }
    DivisionsDecimal result;
    const auto appendDigits = [&result](std::string_view digits) {
        for (const char c : digits)
        {
            if (c < '0' || c > '9')
            {
                return false;
            }
            if (result.mantissa > (std::numeric_limits<long long>::max() - (c - '0')) / 10)
            {
                return false;
            }
            result.mantissa = result.mantissa * 10 + (c - '0');
        }
        return true;
    };
    if (!appendDigits(whole) || !appendDigits(fraction))
    {
        return std::nullopt;
    }
    result.fractionDigits = static_cast<int>(fraction.size());
    if (isNegative)
    {
        result.mantissa = -result.mantissa;
    }
    return result;
}

// The value times factor, when that is an integer that fits an int. Exact: no floating point.
std::optional<long long> divisionsScaleExactly(const DivisionsDecimal &value, long long factor)
{
    // 10^18 is the largest power of ten a long long holds.
    if (value.fractionDigits > 18 || factor <= 0)
    {
        return std::nullopt;
    }
    long long powerOfTen = 1;
    for (int i = 0; i < value.fractionDigits; ++i)
    {
        powerOfTen *= 10;
    }
    const long long magnitude = value.mantissa < 0 ? -value.mantissa : value.mantissa;
    if (magnitude > std::numeric_limits<long long>::max() / factor)
    {
        return std::nullopt;
    }
    const long long product = value.mantissa * factor;
    if (product % powerOfTen != 0)
    {
        return std::nullopt;
    }
    const long long result = product / powerOfTen;
    if (result > std::numeric_limits<int>::max() || result < std::numeric_limits<int>::min())
    {
        return std::nullopt;
    }
    return result;
}

// The value as a positive integer, or empty.
std::optional<long long> divisionsPositiveInteger(std::string_view text)
{
    const auto parsed = divisionsParseDecimal(text);
    if (!parsed || parsed->fractionDigits != 0 || parsed->mantissa <= 0)
    {
        return std::nullopt;
    }
    return parsed->mantissa;
}

// One edit to the expected side, applied only when the whole document converts.
struct DivisionsEdit
{
    mxpugi::xml_node node;

    // The attribute to set, or empty to set the element's text.
    std::string attribute;

    std::string value;
};

// The state of the walk over one document.
struct DivisionsWalk
{
    long long scoreScale = 0;

    // The divisions in effect for each part, by part key. A part without an entry has not declared
    // its divisions yet.
    std::map<std::string, long long> inEffect;

    std::vector<DivisionsEdit> edits;

    // Later <divisions> elements to remove.
    std::vector<mxpugi::xml_node> removals;

    bool isDeclined = false;
};

std::optional<DivisionsFieldKind> divisionsFindKind(std::string_view owner, std::string_view name, bool isAttribute)
{
    for (const auto &field : divisionsFields())
    {
        if (field.isAttribute == isAttribute && field.owner == owner && field.name == name)
        {
            return field.kind;
        }
    }
    return std::nullopt;
}

// Converts one length to the score scale, or declines the document.
void divisionsVisitLength(DivisionsWalk &walk, const std::string &partKey, mxpugi::xml_node node,
                          const std::string &attribute, std::string_view text)
{
    const auto found = walk.inEffect.find(partKey);
    if (found == walk.inEffect.end())
    {
        // A length before the part's first <divisions> has no defined scale.
        walk.isDeclined = true;
        return;
    }
    if (found->second == walk.scoreScale)
    {
        return;
    }
    const auto parsed = divisionsParseDecimal(text);
    const auto scaled = parsed ? divisionsScaleExactly(*parsed, walk.scoreScale / found->second) : std::nullopt;
    if (!scaled)
    {
        walk.isDeclined = true;
        return;
    }
    walk.edits.push_back(DivisionsEdit{node, attribute, std::to_string(*scaled)});
}

// Converts one declaration of divisions per quarter, or declines the document.
void divisionsVisitDeclaration(DivisionsWalk &walk, const std::string &partKey, mxpugi::xml_node node,
                               const std::string &attribute, std::string_view text)
{
    const auto found = walk.inEffect.find(partKey);
    const auto declared = divisionsPositiveInteger(text);
    if (found == walk.inEffect.end() || !declared || *declared != found->second)
    {
        walk.isDeclined = true;
        return;
    }
    if (found->second != walk.scoreScale)
    {
        walk.edits.push_back(DivisionsEdit{node, attribute, std::to_string(walk.scoreScale)});
    }
}

// Walks the descendants of node in document order, all within the part with the given key.
void divisionsWalkPart(DivisionsWalk &walk, const std::string &partKey, mxpugi::xml_node node)
{
    for (mxpugi::xml_node child = node.first_child(); child && !walk.isDeclined; child = child.next_sibling())
    {
        if (child.type() != mxpugi::node_element)
        {
            continue;
        }
        const auto elementKind = divisionsFindKind(node.name(), child.name(), false);
        if (elementKind == DivisionsFieldKind::scale)
        {
            // Already checked to be a positive integer when the score scale was found.
            const long long declared = *divisionsPositiveInteger(child.child_value());
            const bool isFirst = walk.inEffect.find(partKey) == walk.inEffect.end();
            walk.inEffect[partKey] = declared;
            if (isFirst)
            {
                walk.edits.push_back(DivisionsEdit{child, "", std::to_string(walk.scoreScale)});
            }
            else
            {
                walk.removals.push_back(child);
            }
        }
        else if (elementKind == DivisionsFieldKind::length)
        {
            divisionsVisitLength(walk, partKey, child, "", child.child_value());
        }
        else if (elementKind == DivisionsFieldKind::declaration)
        {
            divisionsVisitDeclaration(walk, partKey, child, "", child.child_value());
        }

        for (mxpugi::xml_attribute a = child.first_attribute(); a && !walk.isDeclined; a = a.next_attribute())
        {
            const auto attributeKind = divisionsFindKind(child.name(), a.name(), true);
            if (attributeKind == DivisionsFieldKind::length)
            {
                divisionsVisitLength(walk, partKey, child, a.name(), a.value());
            }
            else if (attributeKind == DivisionsFieldKind::declaration)
            {
                divisionsVisitDeclaration(walk, partKey, child, a.name(), a.value());
            }
        }

        divisionsWalkPart(walk, partKey, child);
    }
}

// Every <divisions> element in the document, in document order.
void divisionsCollect(mxpugi::xml_node node, std::vector<mxpugi::xml_node> &out)
{
    for (mxpugi::xml_node child = node.first_child(); child; child = child.next_sibling())
    {
        if (child.type() != mxpugi::node_element)
        {
            continue;
        }
        if (divisionsFindKind(node.name(), child.name(), false) == DivisionsFieldKind::scale)
        {
            out.push_back(child);
        }
        divisionsCollect(child, out);
    }
}

void normalizeDivisions(mxpugi::xml_node scoreRoot)
{
    const std::string_view rootName = scoreRoot.name();
    const bool isPartwise = rootName == "score-partwise";
    if (!isPartwise && rootName != "score-timewise")
    {
        return;
    }

    std::vector<mxpugi::xml_node> declarations;
    divisionsCollect(scoreRoot, declarations);
    if (declarations.empty())
    {
        return;
    }

    // The score scale is the least common multiple of every <divisions>, the smallest value at
    // which every whole-number length in every part stays whole.
    long long scoreScale = 1;
    std::set<long long> values;
    for (const auto &d : declarations)
    {
        const auto value = divisionsPositiveInteger(d.child_value());
        if (!value)
        {
            return;
        }
        if (*value > std::numeric_limits<int>::max())
        {
            return;
        }
        values.insert(*value);
        scoreScale = std::lcm(scoreScale, *value);
        if (scoreScale > std::numeric_limits<int>::max())
        {
            return;
        }
    }
    if (values.size() == 1)
    {
        return;
    }

    DivisionsWalk walk;
    walk.scoreScale = scoreScale;
    if (isPartwise)
    {
        // Each <part> is its own stream, even if two share an id.
        std::size_t index = 0;
        for (mxpugi::xml_node part = scoreRoot.child("part"); part && !walk.isDeclined;
             part = part.next_sibling("part"))
        {
            divisionsWalkPart(walk, "#" + std::to_string(index++), part);
        }
    }
    else
    {
        // A timewise part continues from one measure to the next, matched by id.
        for (mxpugi::xml_node measure = scoreRoot.child("measure"); measure && !walk.isDeclined;
             measure = measure.next_sibling("measure"))
        {
            for (mxpugi::xml_node part = measure.child("part"); part && !walk.isDeclined;
                 part = part.next_sibling("part"))
            {
                divisionsWalkPart(walk, part.attribute("id").value(), part);
            }
        }
    }
    if (walk.isDeclined)
    {
        return;
    }

    for (const auto &edit : walk.edits)
    {
        if (edit.attribute.empty())
        {
            edit.node.text().set(edit.value.c_str());
        }
        else
        {
            edit.node.attribute(edit.attribute.c_str()).set_value(edit.value.c_str());
        }
    }
    for (auto removal : walk.removals)
    {
        mxpugi::xml_node attributes = removal.parent();
        attributes.remove_child(removal);
        if (!attributes.first_child() && !attributes.first_attribute())
        {
            attributes.parent().remove_child(attributes);
        }
    }
}

} // namespace apiroundtrip
} // namespace mxtest
