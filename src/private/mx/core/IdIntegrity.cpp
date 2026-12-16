// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/core/IdIntegrity.h"

#include <string>
#include <string_view>
#include <unordered_map>

namespace mx::core
{

const IdAttributeKind kIdDefines = IdAttributeKind::definition;
const IdAttributeKind kIdRefers = IdAttributeKind::reference;

// xs:ID. All but the last four come from the optional-unique-id attribute
// group; bookmark, player, score-instrument and score-part declare their own
// and require it.
const IdAttribute kIdAttributes[] = {
    {"accidental-mark", "id", kIdDefines, ""},
    {"accordion-registration", "id", kIdDefines, ""},
    {"arpeggiate", "id", kIdDefines, ""},
    {"articulations", "id", kIdDefines, ""},
    {"barline", "id", kIdDefines, ""},
    {"beam", "id", kIdDefines, ""},
    {"bracket", "id", kIdDefines, ""},
    {"clef", "id", kIdDefines, ""},
    {"coda", "id", kIdDefines, ""},
    {"credit", "id", kIdDefines, ""},
    {"credit-image", "id", kIdDefines, ""},
    {"credit-symbol", "id", kIdDefines, ""},
    {"credit-words", "id", kIdDefines, ""},
    {"damp", "id", kIdDefines, ""},
    {"damp-all", "id", kIdDefines, ""},
    {"dashes", "id", kIdDefines, ""},
    {"direction", "id", kIdDefines, ""},
    {"direction-type", "id", kIdDefines, ""},
    {"dynamics", "id", kIdDefines, ""},
    {"eyeglasses", "id", kIdDefines, ""},
    {"fermata", "id", kIdDefines, ""},
    {"figured-bass", "id", kIdDefines, ""},
    {"for-part", "id", kIdDefines, ""},
    {"frame", "id", kIdDefines, ""},
    {"glissando", "id", kIdDefines, ""},
    {"grouping", "id", kIdDefines, ""},
    {"harmony", "id", kIdDefines, ""},
    {"harp-pedals", "id", kIdDefines, ""},
    {"image", "id", kIdDefines, ""},
    {"key", "id", kIdDefines, ""},
    {"lyric", "id", kIdDefines, ""},
    {"measure", "id", kIdDefines, ""},
    {"measure-style", "id", kIdDefines, ""},
    {"metronome", "id", kIdDefines, ""},
    {"non-arpeggiate", "id", kIdDefines, ""},
    {"notations", "id", kIdDefines, ""},
    {"note", "id", kIdDefines, ""},
    {"octave-shift", "id", kIdDefines, ""},
    {"ornaments", "id", kIdDefines, ""},
    {"other-direction", "id", kIdDefines, ""},
    {"other-notation", "id", kIdDefines, ""},
    {"pedal", "id", kIdDefines, ""},
    {"percussion", "id", kIdDefines, ""},
    {"principal-voice", "id", kIdDefines, ""},
    {"print", "id", kIdDefines, ""},
    {"rehearsal", "id", kIdDefines, ""},
    {"scordatura", "id", kIdDefines, ""},
    {"segno", "id", kIdDefines, ""},
    {"slide", "id", kIdDefines, ""},
    {"slur", "id", kIdDefines, ""},
    {"sound", "id", kIdDefines, ""},
    {"staff-divide", "id", kIdDefines, ""},
    {"string-mute", "id", kIdDefines, ""},
    {"symbol", "id", kIdDefines, ""},
    {"technical", "id", kIdDefines, ""},
    {"tied", "id", kIdDefines, ""},
    {"time", "id", kIdDefines, ""},
    {"transpose", "id", kIdDefines, ""},
    {"tuplet", "id", kIdDefines, ""},
    {"wedge", "id", kIdDefines, ""},
    {"words", "id", kIdDefines, ""},
    {"bookmark", "id", kIdDefines, ""},
    {"player", "id", kIdDefines, ""},
    {"score-instrument", "id", kIdDefines, ""},
    {"score-part", "id", kIdDefines, ""},

    // xs:IDREF, with the element each one has to name. The schema says so in
    // its documentation; nothing in it enforces the target.
    {"assess", "player", kIdRefers, "player"},
    {"instrument", "id", kIdRefers, "score-instrument"},
    {"instrument-change", "id", kIdRefers, "score-instrument"},
    {"instrument-link", "id", kIdRefers, "score-instrument"},
    {"midi-device", "id", kIdRefers, "score-instrument"},
    {"midi-instrument", "id", kIdRefers, "score-instrument"},
    {"other-listen", "player", kIdRefers, "player"},
    {"other-listening", "player", kIdRefers, "player"},
    {"part", "id", kIdRefers, "score-part"},
    {"play", "id", kIdRefers, "score-instrument"},
    {"sync", "player", kIdRefers, "player"},
    {"wait", "player", kIdRefers, "player"},
};

// An element name is enough to classify: no MusicXML element declares an
// identity attribute one way in one place and the other way somewhere else.
// IdSchemaDriftTest checks that against the schema.
const IdAttribute *classifyIdAttribute(std::string_view elementName)
{
    static const std::unordered_map<std::string_view, const IdAttribute *> byName = [] {
        std::unordered_map<std::string_view, const IdAttribute *> out;
        for (const IdAttribute &entry : kIdAttributes)
        {
            out.emplace(entry.element, &entry);
        }
        return out;
    }();
    const auto found = byName.find(elementName);
    return found == byName.end() ? nullptr : found->second;
}

std::string danglingIdMessage(const IdAttribute &reference, std::string_view value, const char *foundElement)
{
    std::string message = "ID reference \"";
    message += value;
    message += "\" in attribute \"";
    message += reference.attribute;
    message += "\" ";
    if (!foundElement)
    {
        message += "does not match an ID in the document";
        return message;
    }
    message += "names a <";
    message += foundElement;
    message += ">, not a <";
    message += reference.target;
    message += ">";
    return message;
}

std::span<const IdAttribute> idAttributes()
{
    return std::span<const IdAttribute>{kIdAttributes};
}

} // namespace mx::core
