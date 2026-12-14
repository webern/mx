// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxbench/Steps.h"

#include "mx/core/ParseContext.h"
#include "mxbench/Callgrind.h"
#include "mxbench/InstructionCounter.h"

#include <algorithm>
#include <chrono>
#include <exception>
#include <fstream>
#include <iterator>
#include <new>
#include <utility>

namespace mxbench
{

const std::vector<StepId> &allSteps()
{
    static const std::vector<StepId> steps = {
        StepId::xmlParse,  StepId::coreRead, StepId::apiRead, StepId::apiWrite,
        StepId::coreWrite, StepId::xmlSave,  StepId::read,    StepId::write,
    };
    return steps;
}

std::string_view stepName(StepId step)
{
    switch (step)
    {
    case StepId::xmlParse:
        return "xml-parse";
    case StepId::coreRead:
        return "core-read";
    case StepId::apiRead:
        return "api-read";
    case StepId::apiWrite:
        return "api-write";
    case StepId::coreWrite:
        return "core-write";
    case StepId::xmlSave:
        return "xml-save";
    case StepId::read:
        return "read";
    case StepId::write:
        return "write";
    }
    return "unknown";
}

std::optional<StepId> stepFromName(std::string_view name)
{
    for (const StepId step : allSteps())
    {
        if (stepName(step) == name)
        {
            return step;
        }
    }
    return std::nullopt;
}

std::string_view stepStatusName(StepStatus status)
{
    switch (status)
    {
    case StepStatus::ok:
        return "ok";
    case StepStatus::failed:
        return "failed";
    case StepStatus::skipped:
        return "skipped";
    }
    return "unknown";
}

bool loadSubject(const std::string &name, const std::string &dataDir, Subject &subject, std::string &error)
{
    subject = Subject{};
    subject.name = name;
    if (isGeneratedScoreName(name))
    {
        const auto parameters = parseGeneratedScoreName(name);
        if (!parameters)
        {
            error = "'" + name + "' is not a valid generated score name; expected generated:parts=P,measures=M";
            return false;
        }
        subject.score = makeGeneratedScore(*parameters);
        auto document = mx::api::fromScore(*subject.score);
        if (!document)
        {
            subject.textError = "the generated score could not be written: " + document.error().message;
            return true;
        }
        std::ostringstream out;
        const auto written = document.value().writeToStream(out);
        if (!written)
        {
            subject.textError = "the generated score could not be written: " + written.error().message;
            return true;
        }
        subject.text = std::move(out).str();
        return true;
    }

    const std::string path = dataDir + "/" + name;
    std::ifstream in{path, std::ios::binary};
    if (!in)
    {
        error = "could not open '" + path + "'";
        return false;
    }
    subject.text.assign(std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{});
    if (in.bad())
    {
        error = "could not read '" + path + "'";
        return false;
    }
    return true;
}

// The read operation as a user writes it. The MusicXml is destroyed before
// this returns, so only the score is kept.
mx::api::Result<mx::api::ScoreData> stepsReadOperation(std::istream &in)
{
    auto document = mx::api::MusicXml::fromStream(in);
    if (!document)
    {
        return document.error();
    }
    return mx::api::getScore(document.value());
}

// The write operation as a user writes it. The MusicXml is destroyed before
// this returns, so only the text is kept.
mx::api::Result<void> stepsWriteOperation(mx::api::ScoreData score, std::ostream &out)
{
    auto document = mx::api::fromScore(std::move(score));
    if (!document)
    {
        return document.error();
    }
    return document.value().writeToStream(out);
}

PreparedStep::PreparedStep(StepId step, const Subject &subject) : m_step{step}, m_subject{&subject}
{
}

PreparedStep::PreparedStep(PreparedStep &&) noexcept = default;
PreparedStep &PreparedStep::operator=(PreparedStep &&) noexcept = default;
PreparedStep::~PreparedStep() = default;

StepId PreparedStep::step() const
{
    return m_step;
}

const Subject &PreparedStep::subject() const
{
    return *m_subject;
}

StepStatus PreparedStep::status() const
{
    return m_status;
}

const std::string &PreparedStep::error() const
{
    return m_error;
}

// Each case builds the input by running the steps before it, the same way
// they run when measured. A failure there skips this step.
PreparedStep PreparedStep::prepare(StepId step, const Subject &subject)
{
    PreparedStep prepared{step, subject};
    const auto skip = [&prepared](StepId because, const std::string &reason) {
        prepared.m_status = StepStatus::skipped;
        prepared.m_error = std::string{stepName(because)} + " failed: " + reason;
    };

    try
    {
        const bool needsText = !(subject.score && (step == StepId::apiWrite || step == StepId::write));
        if (needsText && !subject.textError.empty())
        {
            prepared.m_status = StepStatus::skipped;
            prepared.m_error = subject.textError;
            return prepared;
        }

        const auto parseTree = [&]() -> bool {
            prepared.m_xmlTree = std::make_unique<mx::xml::Document>();
            const auto loaded = prepared.m_xmlTree->loadString(subject.text);
            if (!loaded)
            {
                skip(StepId::xmlParse, loaded.description);
                return false;
            }
            return true;
        };
        const auto parseCore = [&]() -> bool {
            if (!parseTree())
            {
                return false;
            }
            auto parsed = mx::core::parse(*prepared.m_xmlTree, mx::core::ParseContext{});
            prepared.m_xmlTree.reset();
            if (!parsed)
            {
                skip(StepId::coreRead, parsed.error().message);
                return false;
            }
            prepared.m_coreDocument = std::make_unique<mx::core::Document>(std::move(parsed).value());
            return true;
        };
        const auto readMusicXml = [&]() -> bool {
            std::istringstream in{subject.text};
            auto document = mx::api::MusicXml::fromStream(in);
            if (!document)
            {
                const bool syntax = document.error().code == mx::api::ResultCode::xmlSyntaxError;
                skip(syntax ? StepId::xmlParse : StepId::coreRead, document.error().message);
                return false;
            }
            prepared.m_musicXml.emplace(std::move(document).value());
            return true;
        };
        const auto readScore = [&]() -> bool {
            if (subject.score)
            {
                prepared.m_score = *subject.score;
                return true;
            }
            if (!readMusicXml())
            {
                return false;
            }
            auto score = mx::api::getScore(*prepared.m_musicXml);
            prepared.m_musicXml.reset();
            if (!score)
            {
                skip(StepId::apiRead, score.error().message);
                return false;
            }
            prepared.m_score = std::move(score).value();
            return true;
        };

        switch (step)
        {
        case StepId::xmlParse:
        case StepId::read:
            break;
        case StepId::coreRead:
            parseTree();
            break;
        case StepId::apiRead:
            readMusicXml();
            break;
        case StepId::apiWrite:
        case StepId::write:
            readScore();
            break;
        case StepId::coreWrite:
            parseCore();
            break;
        case StepId::xmlSave:
            if (parseCore())
            {
                prepared.m_xmlTree = std::make_unique<mx::xml::Document>();
                mx::core::serialize(*prepared.m_coreDocument, *prepared.m_xmlTree);
                prepared.m_coreDocument.reset();
            }
            break;
        }
    }
    catch (const std::exception &e)
    {
        prepared.m_status = StepStatus::failed;
        prepared.m_error = std::string{"preparing the input threw: "} + e.what();
    }
    catch (...)
    {
        prepared.m_status = StepStatus::failed;
        prepared.m_error = "preparing the input threw an unknown exception";
    }
    return prepared;
}

StepInput PreparedStep::freshInput() const
{
    StepInput input;
    switch (m_step)
    {
    case StepId::apiWrite:
    case StepId::write:
        input.m_score = *m_score;
        break;
    case StepId::read:
        input.m_stream = std::make_unique<std::istringstream>(m_subject->text);
        break;
    default:
        break;
    }
    return input;
}

StepStatus PreparedStep::run(StepInput &input, StepProbe &probe, std::string &error) const
{
    // Each case calls probe.end() while its output is still alive, so the
    // output counts as retained and is destroyed outside the measurement.
    try
    {
        switch (m_step)
        {
        case StepId::xmlParse: {
            probe.begin();
            mx::xml::Document tree;
            const auto loaded = tree.loadString(m_subject->text);
            probe.end();
            if (!loaded)
            {
                error = loaded.description;
                return StepStatus::failed;
            }
            return StepStatus::ok;
        }
        case StepId::coreRead: {
            probe.begin();
            auto parsed = mx::core::parse(*m_xmlTree, mx::core::ParseContext{});
            probe.end();
            if (!parsed)
            {
                error = parsed.error().message;
                return StepStatus::failed;
            }
            return StepStatus::ok;
        }
        case StepId::apiRead: {
            probe.begin();
            auto score = mx::api::getScore(*m_musicXml);
            probe.end();
            if (!score)
            {
                error = mx::api::formatError(score.error());
                return StepStatus::failed;
            }
            return StepStatus::ok;
        }
        case StepId::apiWrite: {
            probe.begin();
            auto document = mx::api::fromScore(std::move(*input.m_score));
            probe.end();
            if (!document)
            {
                error = mx::api::formatError(document.error());
                return StepStatus::failed;
            }
            return StepStatus::ok;
        }
        case StepId::coreWrite: {
            probe.begin();
            mx::xml::Document tree;
            mx::core::serialize(*m_coreDocument, tree);
            probe.end();
            return StepStatus::ok;
        }
        case StepId::xmlSave: {
            probe.begin();
            std::ostringstream out;
            m_xmlTree->save(out, "  ");
            probe.end();
            return StepStatus::ok;
        }
        case StepId::read: {
            probe.begin();
            auto score = stepsReadOperation(*input.m_stream);
            probe.end();
            if (!score)
            {
                error = mx::api::formatError(score.error());
                return StepStatus::failed;
            }
            return StepStatus::ok;
        }
        case StepId::write: {
            probe.begin();
            std::ostringstream out;
            const auto written = stepsWriteOperation(std::move(*input.m_score), out);
            probe.end();
            if (!written)
            {
                error = mx::api::formatError(written.error());
                return StepStatus::failed;
            }
            return StepStatus::ok;
        }
        }
    }
    catch (const std::exception &e)
    {
        error = std::string{"threw: "} + e.what();
        return StepStatus::failed;
    }
    catch (...)
    {
        error = "threw an unknown exception";
        return StepStatus::failed;
    }
    error = "unknown step";
    return StepStatus::failed;
}

// Does nothing: for the warm-up run.
class StepsIdleProbe final : public StepProbe
{
  public:
    void begin() override
    {
    }

    void end() override
    {
    }
};

// Counts the allocations, and the instructions when it has a counter.
// Under Callgrind it also marks the run, with callgrindName naming the
// part of Callgrind's output that holds it.
class StepsCountingProbe final : public StepProbe
{
  public:
    StepsCountingProbe(InstructionCounter *instructionCounter, std::string callgrindName)
        : m_instructionCounter{instructionCounter}, m_callgrindName{std::move(callgrindName)}
    {
    }

    void begin() override
    {
        m_scope.emplace();
        if (m_instructionCounter)
        {
            m_instructionCounter->start();
        }
        MXBENCH_CALLGRIND_BEGIN();
    }

    void end() override
    {
        MXBENCH_CALLGRIND_END(m_callgrindName.c_str());
        if (m_instructionCounter)
        {
            m_instructions = m_instructionCounter->stop();
        }
        m_totals = m_scope->finish();
    }

    AllocationTotals totals() const
    {
        return m_totals;
    }

    std::optional<std::uint64_t> instructions() const
    {
        return m_instructions;
    }

  private:
    InstructionCounter *m_instructionCounter;
    std::string m_callgrindName;
    std::optional<AllocationScope> m_scope;
    AllocationTotals m_totals;
    std::optional<std::uint64_t> m_instructions;
};

class StepsTimingProbe final : public StepProbe
{
  public:
    void begin() override
    {
        m_start = std::chrono::steady_clock::now();
    }

    void end() override
    {
        m_nanoseconds = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - m_start).count());
    }

    std::uint64_t nanoseconds() const
    {
        return m_nanoseconds;
    }

  private:
    std::chrono::steady_clock::time_point m_start;
    std::uint64_t m_nanoseconds = 0;
};

StepMeasurement measureStep(const PreparedStep &prepared, int repeat, InstructionCounter *instructionCounter)
{
    StepMeasurement measurement;
    measurement.status = prepared.status();
    if (prepared.status() != StepStatus::ok)
    {
        measurement.error = prepared.error();
        return measurement;
    }

    // The first run pays for one-time setup, such as static initialization,
    // so it is not counted.
    {
        StepInput input = prepared.freshInput();
        StepsIdleProbe probe;
        measurement.status = prepared.run(input, probe, measurement.error);
        if (measurement.status != StepStatus::ok)
        {
            return measurement;
        }
    }

    {
        StepInput input = prepared.freshInput();
        const bool countInstructions = instructionCounter && instructionCounter->available();
        StepsCountingProbe probe{countInstructions ? instructionCounter : nullptr,
                                 prepared.subject().name + ' ' + std::string{stepName(prepared.step())}};
        measurement.status = prepared.run(input, probe, measurement.error);
        if (measurement.status != StepStatus::ok)
        {
            return measurement;
        }
        measurement.allocations = probe.totals();
        measurement.instructions = probe.instructions();
    }

    std::vector<std::uint64_t> times;
    for (int i = 0; i < repeat; ++i)
    {
        StepInput input = prepared.freshInput();
        StepsTimingProbe probe;
        measurement.status = prepared.run(input, probe, measurement.error);
        if (measurement.status != StepStatus::ok)
        {
            return measurement;
        }
        times.push_back(probe.nanoseconds());
    }
    if (!times.empty())
    {
        std::sort(times.begin(), times.end());
        const std::size_t middle = times.size() / 2;
        measurement.wallNanoseconds = times.size() % 2 == 1 ? times[middle] : (times[middle - 1] + times[middle]) / 2;
    }
    return measurement;
}

} // namespace mxbench
