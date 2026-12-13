// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/core/Attribution.h"

#include "mx/core/Version.h"
#include "mx/core/Xml.h"
#include "mx/core/generated/Document.h"

#include "mx/xml/Xml.h"

#include <initializer_list>
#include <string_view>
#include <vector>

namespace mx::core
{

// The first child of `parent` whose tag is one of `names`, or the null node.
xml::Node attributionFirstChildNamed(xml::Node parent, std::initializer_list<std::string_view> names)
{
    for (xml::Node child : parent.children())
    {
        for (const auto name : names)
        {
            if (std::string_view{child.name()} == name)
            {
                return child;
            }
        }
    }
    return xml::Node{};
}

// Returns the child element `tag` of `parent`, creating it when it is missing. A new element goes
// just before the first sibling that the schema puts after it, named in `laterSiblings`, or at the
// end when there is none.
xml::Node attributionChildOrInsert(xml::Node parent, const char *tag,
                                   std::initializer_list<std::string_view> laterSiblings)
{
    if (xml::Node existing = parent.child(tag))
    {
        return existing;
    }
    if (xml::Node before = attributionFirstChildNamed(parent, laterSiblings))
    {
        return parent.insertChildBefore(tag, before);
    }
    return parent.appendChild(tag);
}

std::string mxSoftwareAttribution()
{
    return std::string{kMxSoftwareMarker} + " version=" + gitSha;
}

void stampAttribution(xml::Node scoreElement)
{
    // The score header is the same in score-partwise and score-timewise. <identification> comes
    // after <work>, <movement-number> and <movement-title>, and before everything else.
    xml::Node identification = attributionChildOrInsert(scoreElement, "identification",
                                                        {"defaults", "credit", "part-list", "part", "measure"});

    // Inside <identification>, <encoding> comes after <creator> and <rights>.
    xml::Node encoding = attributionChildOrInsert(identification, "encoding", {"source", "relation", "miscellaneous"});

    // The children of <encoding> can come in any order, so the stamp goes at the end, replacing
    // any stamp an earlier write left behind.
    std::vector<xml::Node> oldStamps;
    for (xml::Node child : encoding.children())
    {
        if (std::string_view{child.name()} == "software" &&
            std::string_view{child.text()}.starts_with(kMxSoftwareMarker))
        {
            oldStamps.push_back(child);
        }
    }
    for (xml::Node oldStamp : oldStamps)
    {
        encoding.removeChild(oldStamp);
    }
    setText(encoding.appendChild("software"), mxSoftwareAttribution());
}

void serializeWithAttribution(const Document &d, xml::Document &out)
{
    serialize(d, out);
    stampAttribution(out.documentElement());
}

} // namespace mx::core
