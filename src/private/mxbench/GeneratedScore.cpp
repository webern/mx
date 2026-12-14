// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxbench/GeneratedScore.h"

#include <charconv>

namespace mxbench
{

constexpr std::string_view kGeneratedScorePrefix = "generated:";

// For now a plain score: every part has one staff and one voice of quarter
// notes walking up a scale.
mx::api::ScoreData makeGeneratedScore(const GeneratedScoreParameters &parameters)
{
    using namespace mx::api;
    constexpr int ticksPerQuarter = 4;
    constexpr Step scaleSteps[] = {Step::c, Step::d, Step::e, Step::f, Step::g, Step::a, Step::b};

    ScoreData score;
    score.workTitle = "Generated Score";
    score.ticksPerQuarter = ticksPerQuarter;

    for (int partIndex = 0; partIndex < parameters.parts; ++partIndex)
    {
        PartData part;
        part.uniqueId = "P" + std::to_string(partIndex + 1);
        part.name = "Part " + std::to_string(partIndex + 1);

        for (int measureIndex = 0; measureIndex < parameters.measures; ++measureIndex)
        {
            MeasureData measure;
            if (measureIndex == 0)
            {
                measure.timeSignature = TimeChoice(TimeSignatureData{"4", "4"});
                measure.timeSignature.isImplicit = false;
            }

            StaffData staff;
            if (measureIndex == 0)
            {
                ClefData clef;
                clef.setTreble();
                staff.clefs.push_back(clef);
            }

            VoiceData voice;
            for (int beat = 0; beat < 4; ++beat)
            {
                NoteData note;
                const int scaleIndex = (measureIndex * 4 + beat + partIndex) % 7;
                note.pitchData.step = scaleSteps[scaleIndex];
                note.pitchData.octave = 4;
                note.durationData.durationName = DurationName::quarter;
                note.durationData.durationTimeTicks = ticksPerQuarter;
                note.tickTimePosition = beat * ticksPerQuarter;
                voice.notes.push_back(note);
            }
            staff.voices[0] = std::move(voice);
            measure.staves.push_back(std::move(staff));
            part.measures.push_back(std::move(measure));
        }
        score.parts.push_back(std::move(part));
    }
    return score;
}

std::string generatedScoreName(const GeneratedScoreParameters &parameters)
{
    return std::string{kGeneratedScorePrefix} + "parts=" + std::to_string(parameters.parts) +
           ",measures=" + std::to_string(parameters.measures);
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
