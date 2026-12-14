// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxbench/Profile.h"

#include "mxbench/AllocationCounter.h"
#include "mxbench/AllocationStacks.h"

#include <charconv>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <optional>

namespace mxbench
{

bool parseProfileOptions(const std::vector<std::string> &arguments, ProfileOptions &options, std::string &error)
{
    bool haveStep = false;
    for (std::size_t i = 0; i < arguments.size(); ++i)
    {
        const std::string &argument = arguments[i];
        const auto value = [&](std::string &out) -> bool {
            if (i + 1 >= arguments.size())
            {
                error = argument + " needs a value";
                return false;
            }
            out = arguments[++i];
            return true;
        };

        std::string text;
        if (argument == "--step")
        {
            if (!value(text))
            {
                return false;
            }
            const auto step = stepFromName(text);
            if (!step)
            {
                error = "unknown step '" + text + "'; `mxbench list` shows the steps";
                return false;
            }
            options.step = *step;
            haveStep = true;
        }
        else if (argument == "--file")
        {
            if (!value(options.file))
            {
                return false;
            }
        }
        else if (argument == "--loop")
        {
            if (!value(text))
            {
                return false;
            }
            int loop = 0;
            const auto [end, parseError] = std::from_chars(text.data(), text.data() + text.size(), loop);
            if (parseError != std::errc{} || end != text.data() + text.size() || loop < 1)
            {
                error = "--loop needs a whole number of at least 1, not '" + text + "'";
                return false;
            }
            options.loop = loop;
        }
        else if (argument == "--alloc-stacks")
        {
            options.allocStacks = true;
        }
        else if (argument == "--output-dir")
        {
            if (!value(options.outputDir))
            {
                return false;
            }
        }
        else if (argument == "--data-dir")
        {
            if (!value(options.dataDir))
            {
                return false;
            }
        }
        else if (argument == "-h" || argument == "--help")
        {
            options.help = true;
            return true;
        }
        else
        {
            error = "unknown option '" + argument + "' for profile";
            return false;
        }
    }
    if (!haveStep)
    {
        error = "profile needs --step";
        return false;
    }
    if (options.file.empty())
    {
        error = "profile needs --file";
        return false;
    }
    return true;
}

using ProfileClock = std::chrono::steady_clock;

double profileSeconds(ProfileClock::duration duration)
{
    return std::chrono::duration<double>(duration).count();
}

// Times the measured part of each run and counts its allocations. With
// stacks, it also records the allocations' call stacks, so that nothing
// outside the measured part, such as making the next input, is recorded.
class ProfileProbe final : public StepProbe
{
  public:
    explicit ProfileProbe(bool stacks) : m_stacks{stacks}
    {
    }

    void begin() override
    {
        m_scope.emplace();
        if (m_stacks)
        {
            std::string ignored;
            startAllocationStacks(ignored);
        }
        m_start = ProfileClock::now();
    }

    void end() override
    {
        m_elapsed += ProfileClock::now() - m_start;
        if (m_stacks)
        {
            stopAllocationStacks();
        }
        const AllocationTotals totals = m_scope->finish();
        m_scope.reset();
        if (!m_first)
        {
            m_first = totals;
        }
        else if (totals.allocations != m_first->allocations || totals.allocatedBytes != m_first->allocatedBytes)
        {
            m_runsDiffer = true;
        }
        m_allocations += totals.allocations;
        m_allocatedBytes += totals.allocatedBytes;
    }

    ProfileClock::duration elapsed() const
    {
        return m_elapsed;
    }

    std::uint64_t allocations() const
    {
        return m_allocations;
    }

    std::uint64_t allocatedBytes() const
    {
        return m_allocatedBytes;
    }

    // True when some run allocated differently from the first.
    bool runsDiffer() const
    {
        return m_runsDiffer;
    }

  private:
    bool m_stacks;
    std::optional<AllocationScope> m_scope;
    ProfileClock::time_point m_start;
    ProfileClock::duration m_elapsed{};
    std::optional<AllocationTotals> m_first;
    bool m_runsDiffer = false;
    std::uint64_t m_allocations = 0;
    std::uint64_t m_allocatedBytes = 0;
};

// Does nothing: for the warm-up run.
class ProfileIdleProbe final : public StepProbe
{
  public:
    void begin() override
    {
    }

    void end() override
    {
    }
};

int runProfile(const ProfileOptions &options)
{
    const std::string step{stepName(options.step)};
    Subject subject;
    std::string error;
    if (!loadSubject(options.file, options.dataDir, subject, error))
    {
        std::cerr << "mxbench profile: " << error << '\n';
        return 1;
    }
    const PreparedStep prepared = PreparedStep::prepare(options.step, subject);
    if (prepared.status() != StepStatus::ok)
    {
        std::cerr << "mxbench profile: " << step << " on " << options.file << " is "
                  << stepStatusName(prepared.status()) << ": " << prepared.error() << '\n';
        return 1;
    }

    if (options.allocStacks)
    {
        if (!startAllocationStacks(error))
        {
            std::cerr << "mxbench profile: " << error << '\n';
            return 1;
        }
        stopAllocationStacks();
    }

    // The first run pays for one-time setup, as in `mxbench run`, so the
    // loop's counts match a run's.
    {
        StepInput input = prepared.freshInput();
        ProfileIdleProbe probe;
        if (prepared.run(input, probe, error) != StepStatus::ok)
        {
            std::cerr << "mxbench profile: " << step << " on " << options.file << " failed: " << error << '\n';
            return 1;
        }
    }

    // Each run consumes its input, so each gets a fresh copy, made between
    // runs. Making all of them before the loop would hold loop copies of a
    // large score at once. Copying is not the step, so its share of the
    // loop's time is reported: it is how much of a CPU profile is noise.
    ProfileProbe probe{options.allocStacks};
    ProfileClock::duration inputTime{};
    const auto loopStart = ProfileClock::now();
    for (int i = 0; i < options.loop; ++i)
    {
        const auto inputStart = ProfileClock::now();
        StepInput input = prepared.freshInput();
        inputTime += ProfileClock::now() - inputStart;
        if (prepared.run(input, probe, error) != StepStatus::ok)
        {
            std::cerr << "mxbench profile: " << step << " on " << options.file << " failed: " << error << '\n';
            return 1;
        }
    }
    const auto loopTime = ProfileClock::now() - loopStart;

    const double loopSeconds = profileSeconds(loopTime);
    const auto share = [loopSeconds](ProfileClock::duration part) {
        return loopSeconds > 0 ? 100.0 * profileSeconds(part) / loopSeconds : 0.0;
    };
    const auto rest = loopTime - probe.elapsed() - inputTime;
    std::cout << std::fixed << std::setprecision(3);
    std::cout << "profile: " << step << " on " << options.file << ", " << options.loop << " run(s) in " << loopSeconds
              << " s\n";
    std::cout << std::setprecision(1);
    std::cout << "  the step:                    " << profileSeconds(probe.elapsed()) << " s ("
              << share(probe.elapsed()) << "%)\n";
    std::cout << "  making fresh inputs:         " << profileSeconds(inputTime) << " s (" << share(inputTime) << "%)\n";
    std::cout << "  destroying outputs and rest: " << profileSeconds(rest) << " s (" << share(rest) << "%)\n";
    if (options.allocStacks)
    {
        std::cout << "  (recording stacks slows the step; these times are not the step's own)\n";
    }
    std::cout << "  allocations: " << probe.allocations() / static_cast<std::uint64_t>(options.loop) << " per run, "
              << probe.allocations() << " in all\n";
    std::cout << "  allocated bytes: " << probe.allocatedBytes() / static_cast<std::uint64_t>(options.loop)
              << " per run, " << probe.allocatedBytes() << " in all\n";
    if (probe.runsDiffer())
    {
        std::cout << "  note: the runs did not all allocate the same, so per-run numbers are averages\n";
    }

    if (options.allocStacks)
    {
        std::error_code directoryError;
        std::filesystem::create_directories(options.outputDir, directoryError);
        if (directoryError)
        {
            std::cerr << "mxbench profile: could not create '" << options.outputDir << "': " << directoryError.message()
                      << '\n';
            return 1;
        }
        const std::string countPath = options.outputDir + "/heap-count.folded";
        const std::string bytesPath = options.outputDir + "/heap-bytes.folded";
        if (!writeAllocationStacks(countPath, bytesPath, error))
        {
            std::cerr << "mxbench profile: " << error << '\n';
            return 1;
        }
        std::cout << "wrote " << countPath << " and " << bytesPath << '\n';
    }
    return 0;
}

} // namespace mxbench
