// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxbench/GeneratedScore.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <utility>
#include <vector>

namespace mxbench
{

constexpr std::string_view kGeneratedScorePrefix = "generated:";

// 120 ticks to a quarter note gives whole numbers for every duration the
// score uses, from dotted whole notes down to sixteenth notes and
// eighth-note triplets.
constexpr int kGeneratedScoreTicksPerQuarter = 120;

// The score is a series of sections of this many measures. Each section has
// its own time signature, key, tempo and dynamic.
constexpr int kGeneratedScoreSectionLength = 16;

// A small pseudo-random number generator (splitmix64). It is written out here,
// and its numbers are turned into choices with plain arithmetic, so that every
// compiler and standard library makes the same score from the same parameters.
class GeneratedScoreRandom
{
  public:
    explicit GeneratedScoreRandom(std::uint64_t seed) : m_state{seed}
    {
    }

    std::uint64_t next()
    {
        m_state += 0x9E3779B97F4A7C15ULL;
        std::uint64_t z = m_state;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }

    // A number from 0 to count - 1.
    int below(int count)
    {
        return static_cast<int>(next() % static_cast<std::uint64_t>(count));
    }

    // True about chance times in 100.
    bool percent(int chance)
    {
        return below(100) < chance;
    }

  private:
    std::uint64_t m_state;
};

// What kind of music an instrument plays in the generated score.
enum class GeneratedScoreRole
{
    melody,  // tunes: runs, tuplets, slurs, grace notes, ornaments
    sustain, // held notes and chords that fill in the harmony
    bass,    // the bass line
    timpani, // two pitches, strokes and rolls
    snare,   // an unpitched drum
    harp,    // arpeggios over chords, on two staves
    piano,   // two voices over chords, with pedal, on two staves
    voice    // a sung line with lyrics
};

enum class GeneratedScoreFamily
{
    woodwind,
    brass,
    percussion,
    keyboard,
    voice,
    strings
};

enum class GeneratedScoreClef
{
    treble,
    bass,
    alto,
    tenor,
    percussion
};

// One instrument of the orchestra. Ranges are written pitches, counted in
// diatonic steps from C0, so middle C (C4) is 28.
struct GeneratedScoreInstrument
{
    const char *name;
    const char *abbreviation;
    mx::api::SoundID sound;
    int midiProgram;
    GeneratedScoreFamily family;
    GeneratedScoreRole role;
    GeneratedScoreClef clef;
    int low;
    int high;

    // From written to sounding pitch, as in MusicXML's <transpose>.
    int chromatic;
    int diatonic;

    // How many fifths the written key is above the concert key.
    int keyShift;

    // Carries the tempo marks and rehearsal letters, as the top part of a
    // group does in a printed score.
    bool marksSections;

    // Switches to tenor clef in some sections, as bassoons and cellos do.
    bool usesTenorClef;
};

using mx::api::SoundID;
constexpr GeneratedScoreFamily kGeneratedScoreWoodwind = GeneratedScoreFamily::woodwind;
constexpr GeneratedScoreFamily kGeneratedScoreBrass = GeneratedScoreFamily::brass;
constexpr GeneratedScoreFamily kGeneratedScoreStrings = GeneratedScoreFamily::strings;

// The parts of the generated score in score order. A score with more parts
// than this repeats the list, as if several orchestras played together.
constexpr GeneratedScoreInstrument kGeneratedScoreOrchestra[] = {
    {"Piccolo", "Picc.", SoundID::windFlutesFlutePiccolo, 73, kGeneratedScoreWoodwind, GeneratedScoreRole::melody,
     GeneratedScoreClef::treble, 30, 46, 12, 7, 0, true, false},
    {"Flute 1", "Fl. 1", SoundID::windFlutesFlute, 74, kGeneratedScoreWoodwind, GeneratedScoreRole::melody,
     GeneratedScoreClef::treble, 30, 45, 0, 0, 0, false, false},
    {"Flute 2", "Fl. 2", SoundID::windFlutesFlute, 74, kGeneratedScoreWoodwind, GeneratedScoreRole::sustain,
     GeneratedScoreClef::treble, 29, 42, 0, 0, 0, false, false},
    {"Oboe 1", "Ob. 1", SoundID::windReedOboe, 69, kGeneratedScoreWoodwind, GeneratedScoreRole::melody,
     GeneratedScoreClef::treble, 28, 42, 0, 0, 0, false, false},
    {"Oboe 2", "Ob. 2", SoundID::windReedOboe, 69, kGeneratedScoreWoodwind, GeneratedScoreRole::sustain,
     GeneratedScoreClef::treble, 28, 40, 0, 0, 0, false, false},
    {"English Horn", "E. H.", SoundID::windReedEnglishHorn, 70, kGeneratedScoreWoodwind, GeneratedScoreRole::sustain,
     GeneratedScoreClef::treble, 28, 40, -7, -4, 1, false, false},
    {"Clarinet in Bb 1", "Cl. 1", SoundID::windReedClarinet, 72, kGeneratedScoreWoodwind, GeneratedScoreRole::melody,
     GeneratedScoreClef::treble, 27, 42, -2, -1, 2, false, false},
    {"Clarinet in Bb 2", "Cl. 2", SoundID::windReedClarinet, 72, kGeneratedScoreWoodwind, GeneratedScoreRole::sustain,
     GeneratedScoreClef::treble, 26, 39, -2, -1, 2, false, false},
    {"Bass Clarinet in Bb", "B. Cl.", SoundID::windReedClarinetBass, 72, kGeneratedScoreWoodwind,
     GeneratedScoreRole::bass, GeneratedScoreClef::treble, 26, 38, -14, -8, 2, false, false},
    {"Bassoon 1", "Bsn. 1", SoundID::windReedBassoon, 71, kGeneratedScoreWoodwind, GeneratedScoreRole::sustain,
     GeneratedScoreClef::bass, 16, 29, 0, 0, 0, false, true},
    {"Bassoon 2", "Bsn. 2", SoundID::windReedBassoon, 71, kGeneratedScoreWoodwind, GeneratedScoreRole::bass,
     GeneratedScoreClef::bass, 14, 26, 0, 0, 0, false, false},
    {"Contrabassoon", "Cbsn.", SoundID::windReedContrabassoon, 71, kGeneratedScoreWoodwind, GeneratedScoreRole::bass,
     GeneratedScoreClef::bass, 15, 26, -12, -7, 0, false, false},
    {"Horn in F 1", "Hn. 1", SoundID::brassFrenchHorn, 61, kGeneratedScoreBrass, GeneratedScoreRole::melody,
     GeneratedScoreClef::treble, 27, 38, -7, -4, 1, true, false},
    {"Horn in F 2", "Hn. 2", SoundID::brassFrenchHorn, 61, kGeneratedScoreBrass, GeneratedScoreRole::sustain,
     GeneratedScoreClef::treble, 25, 35, -7, -4, 1, false, false},
    {"Horn in F 3", "Hn. 3", SoundID::brassFrenchHorn, 61, kGeneratedScoreBrass, GeneratedScoreRole::sustain,
     GeneratedScoreClef::treble, 27, 37, -7, -4, 1, false, false},
    {"Horn in F 4", "Hn. 4", SoundID::brassFrenchHorn, 61, kGeneratedScoreBrass, GeneratedScoreRole::sustain,
     GeneratedScoreClef::treble, 24, 34, -7, -4, 1, false, false},
    {"Trumpet in Bb 1", "Tpt. 1", SoundID::brassTrumpet, 57, kGeneratedScoreBrass, GeneratedScoreRole::melody,
     GeneratedScoreClef::treble, 28, 40, -2, -1, 2, false, false},
    {"Trumpet in Bb 2", "Tpt. 2", SoundID::brassTrumpet, 57, kGeneratedScoreBrass, GeneratedScoreRole::sustain,
     GeneratedScoreClef::treble, 27, 38, -2, -1, 2, false, false},
    {"Trumpet in Bb 3", "Tpt. 3", SoundID::brassTrumpet, 57, kGeneratedScoreBrass, GeneratedScoreRole::sustain,
     GeneratedScoreClef::treble, 26, 36, -2, -1, 2, false, false},
    {"Trombone 1", "Tbn. 1", SoundID::brassTrombone, 58, kGeneratedScoreBrass, GeneratedScoreRole::sustain,
     GeneratedScoreClef::bass, 18, 30, 0, 0, 0, false, true},
    {"Trombone 2", "Tbn. 2", SoundID::brassTrombone, 58, kGeneratedScoreBrass, GeneratedScoreRole::sustain,
     GeneratedScoreClef::bass, 16, 28, 0, 0, 0, false, false},
    {"Bass Trombone", "B. Tbn.", SoundID::brassTromboneBass, 58, kGeneratedScoreBrass, GeneratedScoreRole::bass,
     GeneratedScoreClef::bass, 13, 26, 0, 0, 0, false, false},
    {"Tuba", "Tba.", SoundID::brassTuba, 59, kGeneratedScoreBrass, GeneratedScoreRole::bass, GeneratedScoreClef::bass,
     10, 23, 0, 0, 0, false, false},
    {"Timpani", "Timp.", SoundID::drumTimpani, 48, GeneratedScoreFamily::percussion, GeneratedScoreRole::timpani,
     GeneratedScoreClef::bass, 15, 21, 0, 0, 0, false, false},
    {"Snare Drum", "S. D.", SoundID::drumSnareDrum, 1, GeneratedScoreFamily::percussion, GeneratedScoreRole::snare,
     GeneratedScoreClef::percussion, 35, 35, 0, 0, 0, false, false},
    {"Harp", "Hp.", SoundID::pluckHarp, 47, GeneratedScoreFamily::keyboard, GeneratedScoreRole::harp,
     GeneratedScoreClef::treble, 28, 45, 0, 0, 0, false, false},
    {"Piano", "Pno.", SoundID::keyboardPiano, 1, GeneratedScoreFamily::keyboard, GeneratedScoreRole::piano,
     GeneratedScoreClef::treble, 28, 46, 0, 0, 0, false, false},
    {"Soprano", "S.", SoundID::voiceSoprano, 54, GeneratedScoreFamily::voice, GeneratedScoreRole::voice,
     GeneratedScoreClef::treble, 28, 40, 0, 0, 0, false, false},
    {"Violin I", "Vln. I", SoundID::stringsViolin, 41, kGeneratedScoreStrings, GeneratedScoreRole::melody,
     GeneratedScoreClef::treble, 25, 45, 0, 0, 0, true, false},
    {"Violin II", "Vln. II", SoundID::stringsViolin, 41, kGeneratedScoreStrings, GeneratedScoreRole::sustain,
     GeneratedScoreClef::treble, 25, 41, 0, 0, 0, false, false},
    {"Viola", "Vla.", SoundID::stringsViola, 42, kGeneratedScoreStrings, GeneratedScoreRole::sustain,
     GeneratedScoreClef::alto, 21, 35, 0, 0, 0, false, false},
    {"Violoncello", "Vc.", SoundID::stringsCello, 43, kGeneratedScoreStrings, GeneratedScoreRole::bass,
     GeneratedScoreClef::bass, 14, 30, 0, 0, 0, false, true},
    {"Contrabass", "Cb.", SoundID::stringsContrabass, 44, kGeneratedScoreStrings, GeneratedScoreRole::bass,
     GeneratedScoreClef::bass, 15, 27, -12, -7, 0, false, false},
};

constexpr int kGeneratedScoreOrchestraSize =
    static_cast<int>(sizeof(kGeneratedScoreOrchestra) / sizeof(kGeneratedScoreOrchestra[0]));

// The brackets that join families of instruments at the left of each system,
// by position in kGeneratedScoreOrchestra.
struct GeneratedScoreGroup
{
    int first;
    int last;
    mx::api::BracketType bracket;
};

constexpr GeneratedScoreGroup kGeneratedScoreGroups[] = {
    {0, 11, mx::api::BracketType::bracket},  // woodwinds
    {12, 22, mx::api::BracketType::bracket}, // brass
    {12, 15, mx::api::BracketType::square},  // horns
    {23, 24, mx::api::BracketType::bracket}, // percussion
    {28, 32, mx::api::BracketType::bracket}, // strings
    {28, 29, mx::api::BracketType::square},  // violins
};

// What changes from one section of the score to the next.
struct GeneratedScoreSection
{
    const char *beats;
    const char *beatType;
    mx::api::TimeSignatureSymbol symbol;
    int fifths; // the concert key
    mx::api::KeyMode mode;
    const char *tempoText;
    mx::api::DurationName tempoUnit;
    int tempoUnitDots;
    int tempoUnitsPerMinute;
    int quartersPerMinute;
    mx::api::StandardDynamic dynamic;
    int energy; // 0 is calm, 2 is busy
    const char *character;
    bool stringsPizzicato;
    bool repeated;
};

constexpr GeneratedScoreSection kGeneratedScoreSections[] = {
    {"4", "4", mx::api::TimeSignatureSymbol::common, 0, mx::api::KeyMode::major, "Allegro moderato",
     mx::api::DurationName::quarter, 0, 112, 112, mx::api::StandardDynamic::mf, 1, "cantabile", false, false},
    {"3", "4", mx::api::TimeSignatureSymbol::unspecified, -3, mx::api::KeyMode::minor, "Andante",
     mx::api::DurationName::quarter, 0, 76, 76, mx::api::StandardDynamic::p, 0, "dolce", false, false},
    {"6", "8", mx::api::TimeSignatureSymbol::unspecified, 2, mx::api::KeyMode::major, "Vivace",
     mx::api::DurationName::quarter, 1, 132, 198, mx::api::StandardDynamic::f, 2, "leggiero", true, false},
    {"2", "2", mx::api::TimeSignatureSymbol::cut, -1, mx::api::KeyMode::major, "Maestoso", mx::api::DurationName::half,
     0, 72, 144, mx::api::StandardDynamic::ff, 1, "pesante", false, false},
    {"5", "4", mx::api::TimeSignatureSymbol::unspecified, 1, mx::api::KeyMode::minor, "Lento",
     mx::api::DurationName::quarter, 0, 60, 60, mx::api::StandardDynamic::pp, 0, "espressivo", false, false},
    {"2", "4", mx::api::TimeSignatureSymbol::unspecified, -2, mx::api::KeyMode::major, "Presto",
     mx::api::DurationName::quarter, 0, 152, 152, mx::api::StandardDynamic::mp, 2, "scherzando", true, true},
};

constexpr int kGeneratedScoreSectionCount =
    static_cast<int>(sizeof(kGeneratedScoreSections) / sizeof(kGeneratedScoreSections[0]));

// The words the soprano sings, one syllable to a note. A syllable that ends
// with '-' is followed by another syllable of the same word.
constexpr const char *kGeneratedScoreLyrics[] = {
    "Ky-", "ri-", "e",   "e-",  "lei-", "son", "Chri-", "ste", "e-",   "lei-", "son",  "Glo-",
    "ri-", "a",   "in",  "ex-", "cel-", "sis", "De-",   "o",   "et",   "in",   "ter-", "ra",
    "pax", "ho-", "mi-", "ni-", "bus",  "bo-", "nae",   "vo-", "lun-", "ta-",  "tis",
};

constexpr int kGeneratedScoreLyricCount =
    static_cast<int>(sizeof(kGeneratedScoreLyrics) / sizeof(kGeneratedScoreLyrics[0]));

const GeneratedScoreSection &generatedScoreSection(int measureIndex)
{
    return kGeneratedScoreSections[(measureIndex / kGeneratedScoreSectionLength) % kGeneratedScoreSectionCount];
}

// How a measure divides into beats.
struct GeneratedScoreMeter
{
    int measureTicks;
    int beatTicks;
    int beatCount;
    bool compound; // beats of three eighth notes, as in 6/8
};

GeneratedScoreMeter generatedScoreMeter(const GeneratedScoreSection &section)
{
    const int beats = section.beats[0] - '0';
    const int beatType = section.beatType[0] - '0';
    GeneratedScoreMeter meter;
    meter.measureTicks = beats * kGeneratedScoreTicksPerQuarter * 4 / beatType;
    meter.compound = beatType == 8 && beats % 3 == 0;
    meter.beatTicks = meter.compound ? kGeneratedScoreTicksPerQuarter * 3 / 2 : kGeneratedScoreTicksPerQuarter;
    meter.beatCount = meter.measureTicks / meter.beatTicks;
    return meter;
}

// One note, chord or rest in time, before it has a pitch.
struct GeneratedScoreEvent
{
    int tick = 0;
    int ticks = 0;
    mx::api::DurationName name = mx::api::DurationName::quarter;
    int dots = 0;
    bool isRest = false;
    bool isMeasureRest = false;
    bool isTriplet = false;
    bool tupletStart = false;
    bool tupletStop = false;
    std::vector<mx::api::BeamData> beams;
};

// How busy a measure's rhythm is.
enum class GeneratedScoreDensity
{
    held,
    moderate,
    busy
};

void generatedScoreAppend(std::vector<GeneratedScoreEvent> &events, int &tick, int ticks, mx::api::DurationName name,
                          int dots = 0, std::vector<mx::api::BeamData> beams = {}, bool isRest = false)
{
    GeneratedScoreEvent event;
    event.tick = tick;
    event.ticks = ticks;
    event.name = name;
    event.dots = dots;
    event.beams = std::move(beams);
    event.isRest = isRest;
    events.push_back(std::move(event));
    tick += ticks;
}

// Fills one beat of a simple meter (a quarter note) with a common figure.
void generatedScoreSimpleBeat(std::vector<GeneratedScoreEvent> &events, int &tick, GeneratedScoreDensity density,
                              bool allowTriplets, bool allowRests, GeneratedScoreRandom &random)
{
    using mx::api::Beam;
    using mx::api::DurationName;
    constexpr int quarter = kGeneratedScoreTicksPerQuarter;
    constexpr int eighth = quarter / 2;
    constexpr int sixteenth = quarter / 4;
    const int choice = random.below(density == GeneratedScoreDensity::busy ? 7 : 4);
    if (allowRests && random.percent(density == GeneratedScoreDensity::busy ? 5 : 12))
    {
        generatedScoreAppend(events, tick, quarter, DurationName::quarter, 0, {}, true);
        return;
    }
    switch (choice)
    {
    case 0:
        generatedScoreAppend(events, tick, quarter, DurationName::quarter);
        break;
    case 1:
    case 4:
        generatedScoreAppend(events, tick, eighth, DurationName::eighth, 0, {Beam::begin});
        generatedScoreAppend(events, tick, eighth, DurationName::eighth, 0, {Beam::end});
        break;
    case 2:
        if (allowRests && density != GeneratedScoreDensity::busy)
        {
            generatedScoreAppend(events, tick, eighth, DurationName::eighth, 0, {}, true);
            generatedScoreAppend(events, tick, eighth, DurationName::eighth);
        }
        else
        {
            generatedScoreAppend(events, tick, eighth + sixteenth, DurationName::eighth, 1, {Beam::begin});
            generatedScoreAppend(events, tick, sixteenth, DurationName::dur16th, 0, {Beam::end, Beam::backwardBroken});
        }
        break;
    case 3:
        generatedScoreAppend(events, tick, eighth + sixteenth, DurationName::eighth, 1, {Beam::begin});
        generatedScoreAppend(events, tick, sixteenth, DurationName::dur16th, 0, {Beam::end, Beam::backwardBroken});
        break;
    case 5:
        generatedScoreAppend(events, tick, sixteenth, DurationName::dur16th, 0, {Beam::begin, Beam::begin});
        generatedScoreAppend(events, tick, sixteenth, DurationName::dur16th, 0, {Beam::extend, Beam::extend});
        generatedScoreAppend(events, tick, sixteenth, DurationName::dur16th, 0, {Beam::extend, Beam::extend});
        generatedScoreAppend(events, tick, sixteenth, DurationName::dur16th, 0, {Beam::end, Beam::end});
        break;
    default:
        if (allowTriplets)
        {
            constexpr int tripletEighth = quarter / 3;
            const std::size_t first = events.size();
            generatedScoreAppend(events, tick, tripletEighth, DurationName::eighth, 0, {Beam::begin});
            generatedScoreAppend(events, tick, tripletEighth, DurationName::eighth, 0, {Beam::extend});
            generatedScoreAppend(events, tick, tripletEighth, DurationName::eighth, 0, {Beam::end});
            for (std::size_t index = first; index < events.size(); ++index)
            {
                events[index].isTriplet = true;
            }
            events[first].tupletStart = true;
            events.back().tupletStop = true;
        }
        else
        {
            generatedScoreAppend(events, tick, eighth, DurationName::eighth, 0, {Beam::begin});
            generatedScoreAppend(events, tick, sixteenth, DurationName::dur16th, 0, {Beam::extend, Beam::begin});
            generatedScoreAppend(events, tick, sixteenth, DurationName::dur16th, 0, {Beam::end, Beam::end});
        }
        break;
    }
}

// Fills one beat of a compound meter (a dotted quarter note).
void generatedScoreCompoundBeat(std::vector<GeneratedScoreEvent> &events, int &tick, GeneratedScoreDensity density,
                                bool allowRests, GeneratedScoreRandom &random)
{
    using mx::api::Beam;
    using mx::api::DurationName;
    constexpr int quarter = kGeneratedScoreTicksPerQuarter;
    constexpr int eighth = quarter / 2;
    constexpr int sixteenth = quarter / 4;
    if (allowRests && random.percent(10))
    {
        generatedScoreAppend(events, tick, quarter + eighth, DurationName::quarter, 1, {}, true);
        return;
    }
    const int choice = random.below(density == GeneratedScoreDensity::busy ? 4 : 3);
    switch (choice)
    {
    case 0:
        generatedScoreAppend(events, tick, quarter + eighth, DurationName::quarter, 1);
        break;
    case 1:
        generatedScoreAppend(events, tick, quarter, DurationName::quarter);
        generatedScoreAppend(events, tick, eighth, DurationName::eighth);
        break;
    case 2:
        generatedScoreAppend(events, tick, eighth, DurationName::eighth, 0, {Beam::begin});
        generatedScoreAppend(events, tick, eighth, DurationName::eighth, 0, {Beam::extend});
        generatedScoreAppend(events, tick, eighth, DurationName::eighth, 0, {Beam::end});
        break;
    default:
        generatedScoreAppend(events, tick, sixteenth, DurationName::dur16th, 0, {Beam::begin, Beam::begin});
        generatedScoreAppend(events, tick, sixteenth, DurationName::dur16th, 0, {Beam::extend, Beam::end});
        generatedScoreAppend(events, tick, eighth, DurationName::eighth, 0, {Beam::extend});
        generatedScoreAppend(events, tick, sixteenth, DurationName::dur16th, 0, {Beam::extend, Beam::begin});
        generatedScoreAppend(events, tick, sixteenth, DurationName::dur16th, 0, {Beam::end, Beam::end});
        break;
    }
}

// A note that lasts the given number of ticks, when one note can.
bool generatedScoreHeldNote(int ticks, mx::api::DurationName &name, int &dots)
{
    using mx::api::DurationName;
    constexpr int quarter = kGeneratedScoreTicksPerQuarter;

    struct Value
    {
        int ticks;
        DurationName name;
        int dots;
    };

    constexpr Value values[] = {
        {quarter * 6, DurationName::whole, 1},       {quarter * 4, DurationName::whole, 0},
        {quarter * 3, DurationName::half, 1},        {quarter * 2, DurationName::half, 0},
        {quarter * 3 / 2, DurationName::quarter, 1}, {quarter, DurationName::quarter, 0},
    };
    for (const Value &value : values)
    {
        if (value.ticks == ticks)
        {
            name = value.name;
            dots = value.dots;
            return true;
        }
    }
    return false;
}

// The rhythm of one voice for one measure.
std::vector<GeneratedScoreEvent> generatedScoreRhythm(const GeneratedScoreMeter &meter, GeneratedScoreDensity density,
                                                      bool allowTriplets, bool allowRests, GeneratedScoreRandom &random)
{
    using mx::api::DurationName;
    std::vector<GeneratedScoreEvent> events;
    int tick = 0;
    int beat = 0;
    while (beat < meter.beatCount)
    {
        const int beatsLeft = meter.beatCount - beat;
        if (density == GeneratedScoreDensity::held ||
            (density == GeneratedScoreDensity::moderate && random.percent(30)))
        {
            // The longest note that fits: up to the whole measure when held,
            // up to two beats otherwise. One beat always fits.
            int span = density == GeneratedScoreDensity::held ? beatsLeft : std::min(beatsLeft, 2);
            DurationName name = DurationName::quarter;
            int dots = 0;
            while (span > 1 && !generatedScoreHeldNote(span * meter.beatTicks, name, dots))
            {
                --span;
            }
            if (generatedScoreHeldNote(span * meter.beatTicks, name, dots))
            {
                generatedScoreAppend(events, tick, span * meter.beatTicks, name, dots);
                beat += span;
                continue;
            }
        }
        if (meter.compound)
        {
            generatedScoreCompoundBeat(events, tick, density, allowRests, random);
        }
        else if (density == GeneratedScoreDensity::moderate && beatsLeft >= 2 && random.percent(20))
        {
            // A dotted quarter and an eighth across two beats.
            generatedScoreAppend(events, tick, kGeneratedScoreTicksPerQuarter * 3 / 2, DurationName::quarter, 1);
            generatedScoreAppend(events, tick, kGeneratedScoreTicksPerQuarter / 2, DurationName::eighth);
            beat += 2;
            continue;
        }
        else
        {
            generatedScoreSimpleBeat(events, tick, density, allowTriplets, allowRests, random);
        }
        ++beat;
    }
    return events;
}

std::vector<GeneratedScoreEvent> generatedScoreMeasureRest(const GeneratedScoreMeter &meter)
{
    GeneratedScoreEvent rest;
    rest.ticks = meter.measureTicks;
    rest.name = mx::api::DurationName::whole;
    rest.isRest = true;
    rest.isMeasureRest = true;
    return {rest};
}

// The alteration a key signature gives a step: 1 for sharp, -1 for flat.
int generatedScoreKeyAlter(int step, int fifths)
{
    constexpr int sharpOrder[] = {3, 0, 4, 1, 5, 2, 6}; // F C G D A E B
    constexpr int flatOrder[] = {6, 2, 5, 1, 4, 0, 3};  // B E A D G C F
    for (int index = 0; index < fifths && index < 7; ++index)
    {
        if (sharpOrder[index] == step)
        {
            return 1;
        }
    }
    for (int index = 0; index < -fifths && index < 7; ++index)
    {
        if (flatOrder[index] == step)
        {
            return -1;
        }
    }
    return 0;
}

int generatedScoreWrittenFifths(const GeneratedScoreInstrument &instrument, const GeneratedScoreSection &section)
{
    return std::clamp(section.fifths + instrument.keyShift, -7, 7);
}

// What one voice remembers from one measure to the next.
struct GeneratedScoreVoiceState
{
    int pitch = 0;

    // The pitches of the voice's last note or chord, and how many entries it
    // has at the end of the voice's notes, so the next measure can tie to it.
    std::vector<int> lastPitches;
    int lastNoteCount = 0;

    bool slurOpen = false;
    int slurNotesLeft = 0;

    int lyricIndex = 0;
    bool upBow = false;
};

// One voice on one staff of one part, as it is being built.
struct GeneratedScoreVoiceContext
{
    const GeneratedScoreInstrument *instrument = nullptr;
    GeneratedScoreRole role = GeneratedScoreRole::melody;
    int low = 0;
    int high = 0;
    int fifths = 0;
    int voiceIndex = 0;
    bool isFinalMeasure = false;
    bool allowsTie = false;
    bool isPizzicato = false;
    int articulation = 0;
    bool tremolo = false;
};

int generatedScoreNextPitch(GeneratedScoreVoiceState &state, int low, int high, int largestStep,
                            GeneratedScoreRandom &random)
{
    if (state.pitch < low || state.pitch > high)
    {
        state.pitch = (low + high) / 2;
    }
    int pitch = state.pitch + random.below(largestStep * 2 + 1) - largestStep;
    if (pitch < low)
    {
        pitch = low + (low - pitch);
    }
    if (pitch > high)
    {
        pitch = high - (pitch - high);
    }
    state.pitch = std::clamp(pitch, low, high);
    return state.pitch;
}

// The pitches of one event of a voice, lowest first.
std::vector<int> generatedScorePitches(const GeneratedScoreVoiceContext &context, GeneratedScoreVoiceState &state,
                                       const GeneratedScoreEvent &event, int eventIndex, GeneratedScoreRandom &random)
{
    switch (context.role)
    {
    case GeneratedScoreRole::snare:
        return {context.low};
    case GeneratedScoreRole::timpani: {
        // The tonic and the dominant below it.
        const int tonic = context.low + 3;
        return {random.percent(50) ? tonic : tonic - 3};
    }
    case GeneratedScoreRole::harp:
        if (context.voiceIndex == 0)
        {
            // Rising broken chords, starting again on each beat.
            const int root = (eventIndex % 4 == 0)
                                 ? generatedScoreNextPitch(state, context.low, context.high - 6, 2, random)
                                 : state.pitch;
            return {std::min(root + (eventIndex % 4) * 2, context.high)};
        }
        [[fallthrough]];
    case GeneratedScoreRole::piano:
        if (context.voiceIndex == 2)
        {
            // The left hand: a bass note with a fifth or a full chord above it.
            const int root = generatedScoreNextPitch(state, context.low, context.high - 4, 2, random);
            if (event.ticks >= kGeneratedScoreTicksPerQuarter && random.percent(60))
            {
                return {root, root + 2, root + 4};
            }
            return {root, root + 4};
        }
        if (context.voiceIndex == 1)
        {
            // The lower voice of the right hand moves slowly.
            const int pitch = generatedScoreNextPitch(state, context.low, context.low + 7, 1, random);
            return {pitch};
        }
        return {generatedScoreNextPitch(state, context.low + 4, context.high, 2, random)};
    case GeneratedScoreRole::sustain: {
        const int pitch = generatedScoreNextPitch(state, context.low, context.high, 2, random);
        if (context.instrument->family == GeneratedScoreFamily::strings && !context.isPizzicato &&
            event.ticks >= kGeneratedScoreTicksPerQuarter * 2 && pitch + 2 <= context.high && random.percent(40))
        {
            return {pitch, pitch + 2};
        }
        return {pitch};
    }
    case GeneratedScoreRole::bass:
        return {generatedScoreNextPitch(state, context.low, context.high, 4, random)};
    case GeneratedScoreRole::melody:
    case GeneratedScoreRole::voice:
        break;
    }
    return {generatedScoreNextPitch(state, context.low, context.high, 2, random)};
}

mx::api::NoteData generatedScoreNote(const GeneratedScoreEvent &event)
{
    mx::api::NoteData note;
    note.tickTimePosition = event.tick;
    note.durationData.durationName = event.name;
    note.durationData.durationDots = event.dots;
    note.durationData.durationTimeTicks = event.ticks;
    if (event.isTriplet)
    {
        note.durationData.timeModificationActualNotes = 3;
        note.durationData.timeModificationNormalNotes = 2;
    }
    return note;
}

void generatedScoreSetPitch(mx::api::NoteData &note, int diatonic, int fifths)
{
    const int step = diatonic % 7;
    note.pitchData.step = static_cast<mx::api::Step>(step);
    note.pitchData.octave = diatonic / 7;
    note.pitchData.alter = generatedScoreKeyAlter(step, fifths);
}

void generatedScoreAddMark(mx::api::NoteData &note, mx::api::MarkType markType)
{
    mx::api::MarkData mark{markType};
    mark.tickTimePosition = note.tickTimePosition;
    note.noteAttachmentData.marks.push_back(mark);
}

// The articulation, bowing or ornament on the first note of a chord, chosen
// from the measure's character and the instrument.
void generatedScoreAddMarks(mx::api::NoteData &note, const GeneratedScoreVoiceContext &context,
                            GeneratedScoreVoiceState &state, const GeneratedScoreEvent &event,
                            GeneratedScoreRandom &random)
{
    using mx::api::MarkType;
    const GeneratedScoreFamily family = context.instrument->family;
    if (context.isFinalMeasure)
    {
        generatedScoreAddMark(note, MarkType::fermata);
        return;
    }
    if (context.tremolo && event.ticks >= kGeneratedScoreTicksPerQuarter * 2)
    {
        // Strings play measured sixteenths; drums roll. Three slashes are more
        // usual for a roll, but changing the count would change the score that
        // is measured.
        generatedScoreAddMark(note, family == GeneratedScoreFamily::strings ? MarkType::tremoloSingleTwo
                                                                            : MarkType::tremoloSingleFour);
    }
    switch (context.articulation)
    {
    case 1:
        generatedScoreAddMark(note, MarkType::staccato);
        break;
    case 2:
        generatedScoreAddMark(note, MarkType::accent);
        break;
    case 3:
        generatedScoreAddMark(note, MarkType::tenuto);
        break;
    case 4:
        generatedScoreAddMark(note,
                              family == GeneratedScoreFamily::brass ? MarkType::strongAccent : MarkType::staccatissimo);
        break;
    case 5:
        generatedScoreAddMark(note, MarkType::detachedLegato);
        break;
    default:
        break;
    }
    if (family == GeneratedScoreFamily::strings && !context.isPizzicato && random.percent(30))
    {
        generatedScoreAddMark(note, state.upBow ? MarkType::upBow : MarkType::downBow);
        state.upBow = !state.upBow;
    }
    if ((context.role == GeneratedScoreRole::melody || context.role == GeneratedScoreRole::voice) &&
        family != GeneratedScoreFamily::strings)
    {
        if (event.ticks >= kGeneratedScoreTicksPerQuarter * 2 && random.percent(20))
        {
            generatedScoreAddMark(note, MarkType::trillMark);
        }
        else if (event.ticks == kGeneratedScoreTicksPerQuarter && random.percent(4))
        {
            generatedScoreAddMark(note, random.percent(50) ? MarkType::mordent : MarkType::turn);
        }
    }
    if (family == GeneratedScoreFamily::woodwind && event.tick == 0 && random.percent(3))
    {
        generatedScoreAddMark(note, MarkType::breathMark);
    }
}

mx::api::LyricData generatedScoreLyric(GeneratedScoreVoiceState &state)
{
    const std::string_view text = kGeneratedScoreLyrics[state.lyricIndex % kGeneratedScoreLyricCount];
    const bool previousContinues =
        state.lyricIndex > 0 &&
        std::string_view{kGeneratedScoreLyrics[(state.lyricIndex - 1) % kGeneratedScoreLyricCount]}.back() == '-';
    ++state.lyricIndex;
    const bool continues = text.back() == '-';
    mx::api::LyricData lyric;
    lyric.text = std::string{continues ? text.substr(0, text.size() - 1) : text};
    lyric.verseNumber = "1";
    if (previousContinues)
    {
        lyric.syllabic = continues ? mx::api::LyricSyllabic::middle : mx::api::LyricSyllabic::end;
    }
    else
    {
        lyric.syllabic = continues ? mx::api::LyricSyllabic::begin : mx::api::LyricSyllabic::single;
    }
    return lyric;
}

// Turns one measure of rhythm into the notes of one voice. previousNotes is
// the same voice in the measure before, if there is one, so that a tie
// across the barline can be started there.
mx::api::VoiceData generatedScoreVoice(const std::vector<GeneratedScoreEvent> &events,
                                       const GeneratedScoreVoiceContext &context, GeneratedScoreVoiceState &state,
                                       mx::api::VoiceData *previousNotes, GeneratedScoreRandom &random)
{
    using mx::api::CurveStart;
    using mx::api::CurveStop;
    using mx::api::CurveType;
    using mx::api::NoteData;
    mx::api::VoiceData voice;
    const bool slurs = !context.isPizzicato &&
                       (context.role == GeneratedScoreRole::melody || context.role == GeneratedScoreRole::voice ||
                        context.role == GeneratedScoreRole::sustain ||
                        (context.role == GeneratedScoreRole::piano && context.voiceIndex == 0));
    const bool graceNotes =
        context.role == GeneratedScoreRole::melody && context.instrument->family == GeneratedScoreFamily::woodwind;
    const bool unpitched = context.role == GeneratedScoreRole::snare;

    for (std::size_t eventIndex = 0; eventIndex < events.size(); ++eventIndex)
    {
        const GeneratedScoreEvent &event = events[eventIndex];
        const bool isLastEvent = eventIndex + 1 == events.size();
        if (event.isRest)
        {
            NoteData rest = generatedScoreNote(event);
            rest.isRest = true;
            rest.isMeasureRest = event.isMeasureRest ? mx::api::Bool::yes : mx::api::Bool::unspecified;
            voice.notes.push_back(std::move(rest));
            continue;
        }

        // Tie the first note to the last note of the measure before, now and then.
        const bool tied = eventIndex == 0 && context.allowsTie && !event.isTriplet && previousNotes != nullptr &&
                          !state.lastPitches.empty() && !unpitched && random.percent(25);
        std::vector<int> pitches =
            tied ? state.lastPitches
                 : generatedScorePitches(context, state, event, static_cast<int>(eventIndex), random);
        if (tied)
        {
            auto &previous = previousNotes->notes;
            for (std::size_t index = previous.size() - static_cast<std::size_t>(state.lastNoteCount);
                 index < previous.size(); ++index)
            {
                previous[index].isTieStart = true;
                for (auto &lyric : previous[index].lyrics)
                {
                    if (lyric.syllabic == mx::api::LyricSyllabic::single ||
                        lyric.syllabic == mx::api::LyricSyllabic::end)
                    {
                        lyric.hasExtend = true;
                    }
                }
            }
        }

        if (graceNotes && !tied && !event.isTriplet && event.tick % kGeneratedScoreTicksPerQuarter == 0 &&
            random.percent(4))
        {
            NoteData grace;
            grace.isGrace = true;
            grace.graceSlash = mx::api::Bool::yes;
            grace.tickTimePosition = event.tick;
            grace.durationData.durationName = mx::api::DurationName::eighth;
            grace.durationData.durationTimeTicks = 0;
            generatedScoreSetPitch(grace, std::min(pitches.back() + 1, context.high), context.fifths);
            voice.notes.push_back(std::move(grace));
        }

        const std::size_t first = voice.notes.size();
        for (std::size_t pitchIndex = 0; pitchIndex < pitches.size(); ++pitchIndex)
        {
            NoteData note = generatedScoreNote(event);
            note.isChord = pitches.size() > 1;
            note.isTieStop = tied;
            if (unpitched)
            {
                note.isUnpitched = true;
                note.isDisplayStepOctaveSpecified = true;
                note.pitchData.step = static_cast<mx::api::Step>(pitches[pitchIndex] % 7);
                note.pitchData.octave = pitches[pitchIndex] / 7;
            }
            else
            {
                generatedScoreSetPitch(note, pitches[pitchIndex], context.fifths);
            }
            if (context.role == GeneratedScoreRole::piano && context.voiceIndex < 2)
            {
                note.stem = context.voiceIndex == 0 ? mx::api::Stem::up : mx::api::Stem::down;
            }
            if (context.role == GeneratedScoreRole::harp && pitches.size() > 1)
            {
                generatedScoreAddMark(note, mx::api::MarkType::arpeggiate);
            }
            voice.notes.push_back(std::move(note));
        }

        NoteData &lead = voice.notes[first];
        lead.beams = event.beams;
        if (!tied && !isLastEvent && !unpitched &&
            (context.role == GeneratedScoreRole::melody || context.role == GeneratedScoreRole::voice) &&
            random.percent(5))
        {
            // A chromatic note, with its accidental shown.
            lead.pitchData.alter += lead.pitchData.alter < 1 ? 1 : -1;
            lead.pitchData.showAccidental();
        }
        if (event.tupletStart)
        {
            mx::api::TupletStart start;
            start.actualNumber = 3;
            start.actualDurationName = event.name;
            start.actualDots = 0;
            start.normalNumber = 2;
            start.normalDurationName = event.name;
            start.normalDots = 0;
            start.bracket = mx::api::Bool::no;
            lead.noteAttachmentData.tupletStarts.push_back(start);
        }
        if (event.tupletStop)
        {
            lead.noteAttachmentData.tupletStops.push_back(mx::api::TupletStop{});
        }
        if (!tied)
        {
            generatedScoreAddMarks(lead, context, state, event, random);
        }
        if (context.role == GeneratedScoreRole::voice && !tied)
        {
            lead.lyrics.push_back(generatedScoreLyric(state));
        }

        // Slurs run over a few notes, sometimes across the barline. The last
        // measure closes any slur that is still open.
        if (slurs)
        {
            if (state.slurOpen)
            {
                --state.slurNotesLeft;
                if (state.slurNotesLeft <= 0 || (context.isFinalMeasure && isLastEvent))
                {
                    lead.noteAttachmentData.curveStops.push_back(CurveStop{CurveType::slur});
                    state.slurOpen = false;
                }
            }
            else if (!context.isFinalMeasure && random.percent(30))
            {
                lead.noteAttachmentData.curveStarts.push_back(CurveStart{CurveType::slur});
                state.slurOpen = true;
                state.slurNotesLeft = 2 + random.below(6);
            }
        }
        if (isLastEvent && context.isFinalMeasure && state.slurOpen)
        {
            lead.noteAttachmentData.curveStops.push_back(CurveStop{CurveType::slur});
            state.slurOpen = false;
        }

        state.lastPitches = pitches;
        state.lastNoteCount = static_cast<int>(pitches.size());
    }

    // A rest or a triplet at the end of the measure cannot be tied from.
    if (events.empty() || events.back().isRest || events.back().isTriplet)
    {
        state.lastPitches.clear();
        state.lastNoteCount = 0;
    }
    return voice;
}

// Closes a slur on the last note of a voice whose final measure ended with a
// rest, so that every slur has both ends.
void generatedScoreCloseSlur(mx::api::VoiceData &voice, GeneratedScoreVoiceState &state)
{
    if (!state.slurOpen)
    {
        return;
    }
    for (auto note = voice.notes.rbegin(); note != voice.notes.rend(); ++note)
    {
        if (!note->isRest && !note->isGrace && !note->isChord)
        {
            note->noteAttachmentData.curveStops.push_back(mx::api::CurveStop{mx::api::CurveType::slur});
            state.slurOpen = false;
            return;
        }
        if (!note->isRest && !note->isGrace && note->isChord)
        {
            // Find the first note of this chord.
            auto chordStart = note;
            while (std::next(chordStart) != voice.notes.rend() && std::next(chordStart)->isChord &&
                   std::next(chordStart)->tickTimePosition == note->tickTimePosition && !std::next(chordStart)->isGrace)
            {
                ++chordStart;
            }
            chordStart->noteAttachmentData.curveStops.push_back(mx::api::CurveStop{mx::api::CurveType::slur});
            state.slurOpen = false;
            return;
        }
    }
}

mx::api::DirectionData generatedScoreDirection(int tick, mx::api::Placement placement, mx::api::DirectionChoice choice)
{
    mx::api::DirectionData direction;
    direction.tickTimePosition = tick;
    direction.placement = placement;
    direction.directionTypes.push_back(std::move(choice));
    return direction;
}

mx::api::DirectionChoice generatedScoreWords(const char *text)
{
    mx::api::WordsData words;
    words.text = text;
    return mx::api::DirectionChoice{std::vector<mx::api::WordsChoice>{mx::api::WordsChoice{words}}};
}

mx::api::ClefData generatedScoreClef(GeneratedScoreClef clef)
{
    mx::api::ClefData data;
    data.isOctaveChangeSpecified = false;
    switch (clef)
    {
    case GeneratedScoreClef::treble:
        data.setTreble();
        break;
    case GeneratedScoreClef::bass:
        data.setBass();
        break;
    case GeneratedScoreClef::alto:
        data.setAlto();
        break;
    case GeneratedScoreClef::tenor:
        data.setTenor();
        break;
    case GeneratedScoreClef::percussion:
        data.symbol = mx::api::ClefSymbol::percussion;
        data.isLineSpecified = false;
        break;
    }
    return data;
}

GeneratedScoreDensity generatedScoreDensity(GeneratedScoreRole role, const GeneratedScoreSection &section,
                                            GeneratedScoreRandom &random)
{
    const int roll = random.below(100) + section.energy * 25;
    switch (role)
    {
    case GeneratedScoreRole::sustain:
    case GeneratedScoreRole::timpani:
        return roll < 75 ? GeneratedScoreDensity::held : GeneratedScoreDensity::moderate;
    case GeneratedScoreRole::bass:
        return roll < 35 ? GeneratedScoreDensity::held : GeneratedScoreDensity::moderate;
    case GeneratedScoreRole::snare:
        return roll < 40 ? GeneratedScoreDensity::moderate : GeneratedScoreDensity::busy;
    case GeneratedScoreRole::voice:
        return roll < 50 ? GeneratedScoreDensity::held : GeneratedScoreDensity::moderate;
    case GeneratedScoreRole::melody:
    case GeneratedScoreRole::harp:
    case GeneratedScoreRole::piano:
        break;
    }
    return roll < 30 ? GeneratedScoreDensity::moderate : GeneratedScoreDensity::busy;
}

// How often an instrument sits out a whole measure.
int generatedScoreRestChance(GeneratedScoreRole role)
{
    switch (role)
    {
    case GeneratedScoreRole::timpani:
    case GeneratedScoreRole::snare:
        return 40;
    case GeneratedScoreRole::voice:
        return 20;
    case GeneratedScoreRole::sustain:
        return 12;
    case GeneratedScoreRole::melody:
    case GeneratedScoreRole::bass:
        return 8;
    case GeneratedScoreRole::harp:
    case GeneratedScoreRole::piano:
        break;
    }
    return 5;
}

// The final measure: one held note or chord with a fermata.
std::vector<GeneratedScoreEvent> generatedScoreFinalRhythm(const GeneratedScoreMeter &meter)
{
    GeneratedScoreEvent event;
    event.ticks = meter.measureTicks;
    if (!generatedScoreHeldNote(meter.measureTicks, event.name, event.dots))
    {
        // A measure that one note cannot fill, such as 5/4, ends with a held
        // first beat and rests.
        std::vector<GeneratedScoreEvent> events;
        int tick = 0;
        generatedScoreAppend(events, tick, kGeneratedScoreTicksPerQuarter * 2, mx::api::DurationName::half);
        while (tick < meter.measureTicks)
        {
            generatedScoreAppend(events, tick, kGeneratedScoreTicksPerQuarter, mx::api::DurationName::quarter, 0, {},
                                 true);
        }
        return events;
    }
    return {event};
}

// The directions of one staff in one measure: dynamics, hairpins, tempo,
// rehearsal letters, words and pedal marks.
std::vector<mx::api::DirectionData> generatedScoreDirections(const GeneratedScoreInstrument &instrument, int staffIndex,
                                                             int measureIndex, int measureCount,
                                                             const GeneratedScoreMeter &meter,
                                                             GeneratedScoreRandom &random)
{
    using mx::api::DirectionChoice;
    using mx::api::Placement;
    std::vector<mx::api::DirectionData> directions;
    const GeneratedScoreSection &section = generatedScoreSection(measureIndex);
    const int sectionMeasure = measureIndex % kGeneratedScoreSectionLength;
    const int sectionIndex = measureIndex / kGeneratedScoreSectionLength;
    const Placement dynamicsPlacement =
        instrument.role == GeneratedScoreRole::voice ? Placement::above : Placement::below;
    const int lastBeat = meter.measureTicks - meter.beatTicks;

    if (staffIndex == 0)
    {
        if (instrument.marksSections && sectionMeasure == 0)
        {
            if (sectionIndex > 0)
            {
                mx::api::RehearsalData rehearsal;
                rehearsal.text = std::string(1, static_cast<char>('A' + (sectionIndex - 1) % 26));
                rehearsal.enclosure = mx::api::Enclosure::square;
                directions.push_back(generatedScoreDirection(0, Placement::above, DirectionChoice{rehearsal}));
            }
            mx::api::BeatsPerMinute perMinute;
            perMinute.durationName = section.tempoUnit;
            perMinute.dots = section.tempoUnitDots;
            perMinute.beatsPerMinute = std::to_string(section.tempoUnitsPerMinute);
            mx::api::TempoData tempo;
            tempo.choice = mx::api::TempoChoice{perMinute};
            mx::api::DirectionData direction =
                generatedScoreDirection(0, Placement::above, generatedScoreWords(section.tempoText));
            direction.directionTypes.push_back(DirectionChoice{tempo});
            direction.isSoundDataSpecified = true;
            direction.soundData.tempo = section.quartersPerMinute;
            directions.push_back(std::move(direction));
        }

        if (sectionMeasure == 0)
        {
            directions.push_back(
                generatedScoreDirection(0, dynamicsPlacement, DirectionChoice{mx::api::MarkData{section.dynamic}}));
            if (instrument.role == GeneratedScoreRole::melody || instrument.role == GeneratedScoreRole::voice)
            {
                directions.push_back(
                    generatedScoreDirection(0, Placement::above, generatedScoreWords(section.character)));
            }
        }

        if (instrument.family == GeneratedScoreFamily::strings && sectionMeasure == 0)
        {
            const bool wasPizzicato = measureIndex > 0 && generatedScoreSection(measureIndex - 1).stringsPizzicato;
            if (section.stringsPizzicato != wasPizzicato)
            {
                mx::api::DirectionData direction = generatedScoreDirection(
                    0, Placement::above, generatedScoreWords(section.stringsPizzicato ? "pizz." : "arco"));
                direction.isSoundDataSpecified = true;
                direction.soundData.pizzicato = section.stringsPizzicato ? mx::api::Bool::yes : mx::api::Bool::no;
                directions.push_back(std::move(direction));
            }
        }

        // Each four-measure phrase swells or fades over its second and third
        // measures and lands on a new dynamic in its fourth.
        const int phraseMeasure = measureIndex % 4;
        const bool crescendo = (measureIndex / 4) % 2 == 0;
        if (phraseMeasure == 1 && measureIndex + 1 < measureCount)
        {
            mx::api::WedgeStart start;
            start.wedgeType = crescendo ? mx::api::WedgeType::crescendo : mx::api::WedgeType::diminuendo;
            directions.push_back(generatedScoreDirection(0, dynamicsPlacement, DirectionChoice{start}));
        }
        if (phraseMeasure == 2 && measureIndex > 0)
        {
            directions.push_back(
                generatedScoreDirection(lastBeat, dynamicsPlacement, DirectionChoice{mx::api::WedgeStop{}}));
        }
        if (phraseMeasure == 3 && sectionMeasure != 0)
        {
            constexpr mx::api::StandardDynamic louder[] = {mx::api::StandardDynamic::f, mx::api::StandardDynamic::ff,
                                                           mx::api::StandardDynamic::sfz, mx::api::StandardDynamic::fp};
            constexpr mx::api::StandardDynamic softer[] = {mx::api::StandardDynamic::p, mx::api::StandardDynamic::pp,
                                                           mx::api::StandardDynamic::mp, mx::api::StandardDynamic::ppp};
            const mx::api::StandardDynamic dynamic = crescendo ? louder[random.below(4)] : softer[random.below(4)];
            directions.push_back(
                generatedScoreDirection(0, dynamicsPlacement, DirectionChoice{mx::api::MarkData{dynamic}}));
        }
    }

    // The piano's right hand plays an octave higher than written for the
    // first two measures of each calm section.
    if (instrument.role == GeneratedScoreRole::piano && staffIndex == 0 && section.energy == 0)
    {
        if (sectionMeasure == 0 && measureIndex + 1 < measureCount)
        {
            mx::api::OttavaStart start;
            start.ottavaType = mx::api::OttavaType::o8va;
            directions.push_back(generatedScoreDirection(0, Placement::above, DirectionChoice{start}));
        }
        if (sectionMeasure == 1)
        {
            mx::api::OttavaStop stop;
            stop.spannerStop.tickTimePosition = lastBeat;
            directions.push_back(generatedScoreDirection(lastBeat, Placement::above, DirectionChoice{stop}));
        }
    }

    // The sustain pedal goes down at the start of each piano measure and comes
    // up on its last beat.
    if (instrument.role == GeneratedScoreRole::piano && staffIndex == 1)
    {
        mx::api::PedalLineData down{mx::api::PedalLineKind::start};
        down.sign = mx::api::Bool::yes;
        directions.push_back(generatedScoreDirection(0, Placement::below, DirectionChoice{down}));
        mx::api::PedalLineData up{mx::api::PedalLineKind::stop};
        up.tickTimePosition = lastBeat;
        up.sign = mx::api::Bool::yes;
        directions.push_back(generatedScoreDirection(lastBeat, Placement::below, DirectionChoice{up}));
    }

    std::stable_sort(directions.begin(), directions.end(),
                     [](const mx::api::DirectionData &left, const mx::api::DirectionData &right) {
                         return left.tickTimePosition < right.tickTimePosition;
                     });
    return directions;
}

// The clef a staff uses in a measure.
GeneratedScoreClef generatedScoreStaffClef(const GeneratedScoreInstrument &instrument, int staffIndex, int measureIndex)
{
    if (instrument.role == GeneratedScoreRole::piano || instrument.role == GeneratedScoreRole::harp)
    {
        return staffIndex == 0 ? GeneratedScoreClef::treble : GeneratedScoreClef::bass;
    }
    if (instrument.usesTenorClef && (measureIndex / kGeneratedScoreSectionLength) % 3 == 2)
    {
        return GeneratedScoreClef::tenor;
    }
    return instrument.clef;
}

mx::api::PartData generatedScorePart(int partIndex, const GeneratedScoreParameters &parameters)
{
    using namespace mx::api;
    const GeneratedScoreInstrument &instrument = kGeneratedScoreOrchestra[partIndex % kGeneratedScoreOrchestraSize];
    const int orchestra = partIndex / kGeneratedScoreOrchestraSize;
    const std::string suffix = orchestra == 0 ? std::string{} : " (" + std::to_string(orchestra + 1) + ")";
    GeneratedScoreRandom random{0x6D78626E63680000ULL + static_cast<std::uint64_t>(partIndex)};

    PartData part;
    part.uniqueId = "P" + std::to_string(partIndex + 1);
    part.name = instrument.name + suffix;
    part.abbreviation = instrument.abbreviation + suffix;
    part.instrumentData.uniqueId = part.uniqueId + "-I1";
    part.instrumentData.name = instrument.name;
    part.instrumentData.soundID = instrument.sound;
    const bool drums = instrument.role == GeneratedScoreRole::snare;
    // MIDI channel 10 is for drums, so the other parts share the other 15.
    part.instrumentData.midiData.channel = drums ? 10 : (partIndex % 15) + 1 + ((partIndex % 15) >= 9 ? 1 : 0);
    part.instrumentData.midiData.program = instrument.midiProgram;
    if (drums)
    {
        part.instrumentData.midiData.unpitched = 39;
    }
    part.instrumentData.midiData.volume = 80;
    part.instrumentData.midiData.isVolumeSpecified = true;
    part.instrumentData.midiData.pan = (partIndex % 9) * 10 - 40;
    part.instrumentData.midiData.isPanSpecified = true;
    if (instrument.chromatic != 0)
    {
        part.transposition = TransposeData{instrument.chromatic, instrument.diatonic};
    }

    const int staffCount =
        (instrument.role == GeneratedScoreRole::piano || instrument.role == GeneratedScoreRole::harp) ? 2 : 1;

    // Voice states by staff: the piano has two voices on its upper staff.
    std::vector<GeneratedScoreVoiceState> states(3);
    std::vector<GeneratedScoreClef> clefs(static_cast<std::size_t>(staffCount), GeneratedScoreClef::treble);

    for (int measureIndex = 0; measureIndex < parameters.measures; ++measureIndex)
    {
        const GeneratedScoreSection &section = generatedScoreSection(measureIndex);
        const GeneratedScoreMeter meter = generatedScoreMeter(section);
        const int sectionMeasure = measureIndex % kGeneratedScoreSectionLength;
        const bool sectionStart = sectionMeasure == 0;
        const bool sectionEnd = sectionMeasure == kGeneratedScoreSectionLength - 1;
        const bool finalMeasure = measureIndex == parameters.measures - 1;
        const int fifths = generatedScoreWrittenFifths(instrument, section);

        MeasureData measure;
        measure.timeSignature = TimeChoice{TimeSignatureData{section.beats, section.beatType, section.symbol}};
        measure.timeSignature.isImplicit = !sectionStart;
        if (sectionStart)
        {
            KeyData key;
            key.fifths = fifths;
            key.mode = section.mode;
            if (drums)
            {
                key.printObject = Bool::no;
            }
            measure.keys.push_back(key);
        }
        if (section.repeated && sectionStart)
        {
            BarlineData barline;
            barline.barlineType = BarlineType::heavyLight;
            barline.location = HorizontalAlignment::left;
            barline.repeat = true;
            barline.repeatDirection = RepeatDirection::forward;
            measure.barlines.push_back(barline);
        }
        if (finalMeasure || sectionEnd)
        {
            BarlineData barline;
            barline.tickTimePosition = TICK_TIME_INFINITY;
            barline.location = HorizontalAlignment::right;
            barline.barlineType = finalMeasure ? BarlineType::lightHeavy : BarlineType::lightLight;
            if (section.repeated)
            {
                barline.barlineType = BarlineType::lightHeavy;
                barline.repeat = true;
                barline.repeatDirection = RepeatDirection::backward;
            }
            measure.barlines.push_back(barline);
        }

        // Choices that hold for the whole measure.
        const int articulation = random.percent(50) ? 0 : 1 + random.below(5);
        const bool pizzicato = instrument.family == GeneratedScoreFamily::strings && section.stringsPizzicato;
        const bool tremolo =
            (instrument.family == GeneratedScoreFamily::strings && section.energy == 2 && !pizzicato) ||
            instrument.role == GeneratedScoreRole::timpani || instrument.role == GeneratedScoreRole::snare;

        for (int staffIndex = 0; staffIndex < staffCount; ++staffIndex)
        {
            StaffData staff;
            const GeneratedScoreClef clef = generatedScoreStaffClef(instrument, staffIndex, measureIndex);
            if (measureIndex == 0 || clef != clefs[static_cast<std::size_t>(staffIndex)])
            {
                staff.clefs.push_back(generatedScoreClef(clef));
                clefs[static_cast<std::size_t>(staffIndex)] = clef;
            }
            staff.directions =
                generatedScoreDirections(instrument, staffIndex, measureIndex, parameters.measures, meter, random);

            const int voiceCount = (instrument.role == GeneratedScoreRole::piano && staffIndex == 0) ? 2 : 1;
            for (int voiceIndex = 0; voiceIndex < voiceCount; ++voiceIndex)
            {
                // The state index: 0 and 1 are the upper staff's voices, 2 is the lower staff.
                const int stateIndex = staffIndex == 0 ? voiceIndex : 2;
                GeneratedScoreVoiceState &state = states[static_cast<std::size_t>(stateIndex)];

                GeneratedScoreVoiceContext context;
                context.instrument = &instrument;
                context.role = instrument.role;
                context.voiceIndex = stateIndex;
                context.fifths = fifths;
                context.isFinalMeasure = finalMeasure;
                // A tie into a new section could join two different pitches,
                // because the key changes there.
                context.allowsTie = !sectionStart;
                context.isPizzicato = pizzicato;
                context.articulation = articulation;
                context.tremolo = tremolo;
                context.low = instrument.low;
                context.high = instrument.high;
                if (clef == GeneratedScoreClef::tenor)
                {
                    context.low += 4;
                    context.high += 4;
                }
                if (staffIndex == 1)
                {
                    context.low = 12;
                    context.high = 28;
                }

                std::vector<GeneratedScoreEvent> events;
                if (finalMeasure)
                {
                    events = generatedScoreFinalRhythm(meter);
                }
                else if (stateIndex == 1)
                {
                    // The piano's lower right-hand voice holds its notes.
                    events = generatedScoreRhythm(meter, GeneratedScoreDensity::held, false, false, random);
                }
                else if (stateIndex == 2)
                {
                    // The harp's left hand holds chords; the piano's moves more.
                    const GeneratedScoreDensity density = instrument.role == GeneratedScoreRole::harp
                                                              ? GeneratedScoreDensity::held
                                                              : GeneratedScoreDensity::moderate;
                    events = generatedScoreRhythm(meter, density, false, false, random);
                }
                else if (random.percent(generatedScoreRestChance(instrument.role)))
                {
                    events = generatedScoreMeasureRest(meter);
                }
                else if (instrument.role == GeneratedScoreRole::harp)
                {
                    // Four sixteenth notes to a beat, or six in 6/8.
                    int tick = 0;
                    const int perBeat = meter.compound ? 6 : 4;
                    for (int beat = 0; beat < meter.beatCount; ++beat)
                    {
                        for (int index = 0; index < perBeat; ++index)
                        {
                            std::vector<BeamData> beams;
                            const Beam level = index == 0             ? Beam::begin
                                               : index + 1 == perBeat ? Beam::end
                                                                      : Beam::extend;
                            beams = {level, level};
                            generatedScoreAppend(events, tick, kGeneratedScoreTicksPerQuarter / 4,
                                                 DurationName::dur16th, 0, beams);
                        }
                    }
                }
                else
                {
                    const GeneratedScoreDensity density = generatedScoreDensity(instrument.role, section, random);
                    const bool triplets = instrument.role != GeneratedScoreRole::voice;
                    events = generatedScoreRhythm(meter, density, triplets, true, random);
                }

                MeasureData *previous = part.measures.empty() ? nullptr : &part.measures.back();
                VoiceData *previousVoice = nullptr;
                if (previous != nullptr && static_cast<int>(previous->staves.size()) > staffIndex)
                {
                    auto &voices = previous->staves[static_cast<std::size_t>(staffIndex)].voices;
                    const auto found = voices.find(voiceIndex);
                    if (found != voices.end())
                    {
                        previousVoice = &found->second;
                    }
                }
                VoiceData voice = generatedScoreVoice(events, context, state, previousVoice, random);
                if (finalMeasure)
                {
                    generatedScoreCloseSlur(voice, state);
                }
                staff.voices[voiceIndex] = std::move(voice);
            }
            measure.staves.push_back(std::move(staff));
        }
        part.measures.push_back(std::move(measure));
    }
    return part;
}

mx::api::ScoreData makeGeneratedScore(const GeneratedScoreParameters &parameters)
{
    using namespace mx::api;
    ScoreData score;
    score.workTitle = "Generated Symphony";
    score.workNumber = "Op. 1";
    score.movementTitle = "I.";
    score.composer = "mxbench";
    score.copyright = "No rights reserved";
    score.ticksPerQuarter = kGeneratedScoreTicksPerQuarter;
    score.encoding.software.push_back("mxbench");
    // Keeps mx's version out of the file, so the same parameters give the
    // same text in every build of mx.
    score.encoding.writeMxVersion = false;

    for (int partIndex = 0; partIndex < parameters.parts; ++partIndex)
    {
        score.parts.push_back(generatedScorePart(partIndex, parameters));
    }

    for (int orchestra = 0; orchestra * kGeneratedScoreOrchestraSize < parameters.parts; ++orchestra)
    {
        const int offset = orchestra * kGeneratedScoreOrchestraSize;
        for (const GeneratedScoreGroup &group : kGeneratedScoreGroups)
        {
            const int first = offset + group.first;
            const int last = std::min(offset + group.last, parameters.parts - 1);
            if (first > last)
            {
                continue;
            }
            PartGroupData partGroup;
            partGroup.firstPartIndex = first;
            partGroup.lastPartIndex = last;
            partGroup.bracketType = group.bracket;
            partGroup.groupBarline = GroupBarline::yes;
            partGroup.number = static_cast<int>(score.partGroups.size()) + 1;
            score.partGroups.push_back(partGroup);
        }
    }

    // A full orchestra fills a page with one system, so each page starts a
    // new system of four measures.
    for (int measureIndex = 0; measureIndex < parameters.measures; measureIndex += 4)
    {
        SystemData system;
        system.firstMeasureIndex = measureIndex;
        score.systems.push_back(system);
        PageData page;
        page.firstMeasureIndex = measureIndex;
        score.pages.push_back(page);
    }
    return score;
}

std::string generatedScoreName(const GeneratedScoreParameters &parameters)
{
    return std::string{kGeneratedScorePrefix} + "parts=" + std::to_string(parameters.parts) +
           ",measures=" + std::to_string(parameters.measures);
}

std::uint64_t generatedScoreHash(std::string_view text)
{
    // Both numbers come from the definition of 64-bit FNV-1a, which calls them
    // the offset basis and the FNV prime. Any other values would give a
    // different hash. The first is where every hash starts. The second was
    // chosen by the authors of FNV because multiplying by it mixes bits well.
    constexpr std::uint64_t offsetBasis = 0xcbf29ce484222325ULL;
    constexpr std::uint64_t prime = 0x100000001b3ULL;

    std::uint64_t hash = offsetBasis;
    for (const char c : text)
    {
        // Combine the next byte with the lowest 8 bits of the hash, using
        // exclusive or. The cast makes the byte a number from 0 to 255. Without
        // it, a byte above 127 is negative where char is signed, and would
        // change the other 56 bits too.
        hash ^= static_cast<unsigned char>(c);

        // Spread the effect of that byte to the higher bits. This also makes the
        // order of the bytes matter. The result is often too big for 64 bits,
        // and the part that does not fit is dropped, which is intended.
        hash *= prime;
    }
    return hash;
}

bool isGeneratedScoreName(std::string_view name)
{
    return name.substr(0, kGeneratedScorePrefix.size()) == kGeneratedScorePrefix;
}

std::optional<GeneratedScoreParameters> parseGeneratedScoreName(std::string_view name)
{
    if (!isGeneratedScoreName(name))
    {
        return std::nullopt;
    }
    return parseGeneratedScoreParameters(name.substr(kGeneratedScorePrefix.size()), GeneratedScoreParameters{});
}

std::optional<std::string> canonicalGeneratedScoreName(std::string_view name)
{
    const auto parameters = parseGeneratedScoreName(name);
    if (!parameters)
    {
        return std::nullopt;
    }
    return generatedScoreName(*parameters);
}

std::optional<GeneratedScoreParameters> parseGeneratedScoreParameters(std::string_view text,
                                                                      const GeneratedScoreParameters &base)
{
    if (text.empty())
    {
        return std::nullopt;
    }
    GeneratedScoreParameters parameters = base;
    while (!text.empty())
    {
        const std::size_t comma = text.find(',');
        const std::string_view item = text.substr(0, comma);
        if (comma == std::string_view::npos)
        {
            text = {};
        }
        else
        {
            text = text.substr(comma + 1);
            if (text.empty())
            {
                return std::nullopt;
            }
        }

        const std::size_t equals = item.find('=');
        if (equals == std::string_view::npos)
        {
            return std::nullopt;
        }
        const std::string_view key = item.substr(0, equals);
        const std::string_view digits = item.substr(equals + 1);
        int value = 0;
        const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), value);
        if (error != std::errc{} || end != digits.data() + digits.size() || value < 1)
        {
            return std::nullopt;
        }
        if (key == "parts")
        {
            parameters.parts = value;
        }
        else if (key == "measures")
        {
            parameters.measures = value;
        }
        else
        {
            return std::nullopt;
        }
    }
    return parameters;
}

} // namespace mxbench
