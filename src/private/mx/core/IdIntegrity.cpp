// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/core/IdIntegrity.h"

#include <array>
#include <cstddef>
#include <iterator>
#include <string>
#include <string_view>

namespace mx::core
{

constexpr IdAttributeKind kIdDefines = IdAttributeKind::definition;
constexpr IdAttributeKind kIdRefers = IdAttributeKind::reference;

// xs:ID. All but the last four come from the optional-unique-id attribute
// group; bookmark, player, score-instrument and score-part declare their own
// and require it.
constexpr IdAttribute kIdAttributes[] = {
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

// The serializer looks up the name of every element it writes, so the lookup
// has to be quick. The names are kept in a small table, at a place that comes
// from their length and their first and last letters. A name that is not at its
// place, or at one of the places after it, is not in the table. A place keeps
// the length of its name with it, so a name of another length is passed over
// without reading either name.
constexpr std::size_t kIdAttributeSlots = 256;

// A lookup stops at an empty place, so the table must have one.
static_assert(std::size(kIdAttributes) < kIdAttributeSlots);

struct IdAttributeSlot
{
    std::string_view element;
    const IdAttribute *entry;
};

// Any numbers here give the right answers. These were chosen so that most of
// the names that the corpus has most often, such as note, pitch and duration,
// are found, or found to be absent, at their first place. Some cannot be. The
// place depends only on the length and the first and last letters, and type
// shares those with time, which is in the table. So type always lands on the
// place of time, and is found to be absent after it.
constexpr std::size_t idAttributeSlotOf(std::string_view name) noexcept
{
    if (name.empty())
    {
        return 0;
    }
    return (name.size() * 55u + static_cast<unsigned char>(name.front()) * 39u +
            static_cast<unsigned char>(name.back()) * 7u) %
           kIdAttributeSlots;
}

constexpr std::array<IdAttributeSlot, kIdAttributeSlots> idAttributeTableMake()
{
    std::array<IdAttributeSlot, kIdAttributeSlots> table{};
    for (const IdAttribute &entry : kIdAttributes)
    {
        std::size_t slot = idAttributeSlotOf(entry.element);
        while (table[slot].entry != nullptr)
        {
            slot = (slot + 1) % kIdAttributeSlots;
        }
        table[slot] = IdAttributeSlot{entry.element, &entry};
    }
    return table;
}

constexpr std::array<IdAttributeSlot, kIdAttributeSlots> kIdAttributeTable = idAttributeTableMake();

constexpr const IdAttribute *idAttributeFind(std::string_view elementName) noexcept
{
    for (std::size_t slot = idAttributeSlotOf(elementName);; slot = (slot + 1) % kIdAttributeSlots)
    {
        const IdAttributeSlot &place = kIdAttributeTable[slot];
        if (place.entry == nullptr || place.element == elementName)
        {
            return place.entry;
        }
    }
}

// Whether the lookup finds every entry by its name, at most `places` places
// after the one that its name gives.
consteval bool idAttributeTableFindsEach(std::size_t places)
{
    for (const IdAttribute &entry : kIdAttributes)
    {
        if (idAttributeFind(entry.element) != &entry)
        {
            return false;
        }
        const std::size_t from = idAttributeSlotOf(entry.element);
        std::size_t slot = from;
        while (kIdAttributeTable[slot].entry != &entry)
        {
            slot = (slot + 1) % kIdAttributeSlots;
        }
        if ((slot + kIdAttributeSlots - from) % kIdAttributeSlots > places)
        {
            return false;
        }
    }
    return true;
}

// The longest run of places that are taken. A name that is not in the table
// looks at all of the run that it lands in, and the empty place after it.
consteval std::size_t idAttributeTableLongestRun()
{
    std::size_t longest = 0;
    std::size_t run = 0;
    // Twice around, for a run that goes past the end to the start.
    for (std::size_t i = 0; i < 2 * kIdAttributeSlots; ++i)
    {
        run = kIdAttributeTable[i % kIdAttributeSlots].entry != nullptr ? run + 1 : 0;
        longest = run > longest ? run : longest;
    }
    return longest;
}

static_assert(idAttributeTableFindsEach(1));
static_assert(idAttributeTableLongestRun() <= 4);

// An element name is enough to classify: no MusicXML element declares an
// identity attribute one way in one place and the other way somewhere else.
// IdSchemaDriftTest checks that against the schema.
const IdAttribute *classifyIdAttribute(std::string_view elementName)
{
    return idAttributeFind(elementName);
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
