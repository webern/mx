// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// mxbench measures what mx allocates, and how long it takes, in each step of
// reading and writing MusicXML. See docs/ai/design/mxbench.md.

#include "mx/core/Version.h"
#include "mxbench/AllocationCounter.h"
#include "mxbench/GeneratedScore.h"
#include "mxbench/InstructionCounter.h"
#include "mxbench/Json.h"
#include "mxbench/Profile.h"
#include "mxbench/SelfTest.h"
#include "mxbench/Steps.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>
#include <version>

#ifndef MXBENCH_BUILD_TYPE
#define MXBENCH_BUILD_TYPE ""
#endif

namespace mxbench
{

// What mxbench exits with. A run that measured everything it could, but
// in which a file could not be loaded or a step did not succeed, exits with
// kMainExitFailures after it has printed its table and written its results,
// so a script can tell it apart from a run that could not start.
constexpr int kMainExitError = 1;
constexpr int kMainExitUsage = 2;
constexpr int kMainExitFailures = 3;

constexpr const char *kMainUsage = R"(usage: mxbench [command] [options]

commands:
  run       measure each step on each file (the default)
  list      print the steps and the files a run would measure
  profile   repeat one step on one file, for a profiler
  selftest  check the allocation counter
  help      print this message

run and list options:
  --data-dir D         where the corpus files are (default: data)
  --bench-set FILE     the list of data/-relative files to run
                       (default: src/private/mxbench/bench-set.txt)
  --file F             run only this file; a data/-relative path or a
                       generated score's name; repeatable
  --step S             run only this step; repeatable
  --repeat N           timing runs per step, for the median (default: 5)
  --generate parts=P,measures=M
                       the size of the generated score
  --no-generated       leave the generated score out
  --instructions       also count instructions, where the processor allows it
  --commit SHA         the commit to record, instead of the one mxbench was
                       built from; for builds where git did not work
  --output FILE        write the results as JSON

profile options:
  --step S --file F [--loop N] [--alloc-stacks] [--output-dir D] [--data-dir D]

-h or --help after any command prints this message.

exit status: 0 when every step on every file succeeded, 1 when the run could
not start or its results could not be written, 2 for a mistake in the
options, and 3 when a file could not be loaded or a step failed or was
skipped; the table and the results file are still written then.
)";

struct MainRunOptions
{
    std::string dataDir = "data";
    std::string benchSet = "src/private/mxbench/bench-set.txt";
    std::vector<std::string> files;
    std::vector<StepId> steps;
    int repeat = 5;
    GeneratedScoreParameters generated;
    bool includeGenerated = true;
    bool instructions = false;
    std::string commit;
    std::string output;
    bool help = false;
};

bool mainParseCount(const std::string &text, int minimum, int &out)
{
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size() || value < minimum)
    {
        return false;
    }
    out = value;
    return true;
}

// The name a file goes by in a run and its results. A generated score's
// name is written out in full (canonicalGeneratedScoreName). Returns
// nothing, with a reason in error, when a generated score's name is not
// valid.
std::optional<std::string> mainCanonicalSubjectName(const std::string &name, std::string &error)
{
    if (!isGeneratedScoreName(name))
    {
        return name;
    }
    auto canonical = canonicalGeneratedScoreName(name);
    if (!canonical)
    {
        error = "'" + name + "' is not a valid generated score name; expected generated:parts=P,measures=M";
    }
    return canonical;
}

bool mainParseRunOptions(const std::vector<std::string> &arguments, MainRunOptions &options, std::string &error)
{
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
        if (argument == "--data-dir")
        {
            if (!value(options.dataDir))
            {
                return false;
            }
        }
        else if (argument == "--bench-set")
        {
            if (!value(options.benchSet))
            {
                return false;
            }
        }
        else if (argument == "--file")
        {
            if (!value(text))
            {
                return false;
            }
            const auto name = mainCanonicalSubjectName(text, error);
            if (!name)
            {
                return false;
            }
            if (std::find(options.files.begin(), options.files.end(), *name) != options.files.end())
            {
                error = "--file names '" + *name + "' more than once";
                return false;
            }
            options.files.push_back(*name);
        }
        else if (argument == "--step")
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
            if (std::find(options.steps.begin(), options.steps.end(), *step) == options.steps.end())
            {
                options.steps.push_back(*step);
            }
        }
        else if (argument == "--repeat")
        {
            if (!value(text))
            {
                return false;
            }
            if (!mainParseCount(text, 1, options.repeat))
            {
                error = "--repeat needs a whole number of at least 1, not '" + text + "'";
                return false;
            }
        }
        else if (argument == "--generate")
        {
            if (!value(text))
            {
                return false;
            }
            const auto parameters = parseGeneratedScoreParameters(text, options.generated);
            if (!parameters)
            {
                error = "--generate needs parts=P,measures=M with whole numbers of at least 1, not '" + text + "'";
                return false;
            }
            options.generated = *parameters;
        }
        else if (argument == "--no-generated")
        {
            options.includeGenerated = false;
        }
        else if (argument == "--instructions")
        {
            options.instructions = true;
        }
        else if (argument == "--commit")
        {
            if (!value(options.commit))
            {
                return false;
            }
            if (options.commit.empty())
            {
                error = "--commit needs a value";
                return false;
            }
        }
        else if (argument == "--output")
        {
            if (!value(options.output))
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
            error = "unknown option '" + argument + "'";
            return false;
        }
    }
    return true;
}

// One data/-relative path per line. Blank lines and lines that start with
// # are skipped.
bool mainReadBenchSet(const std::string &path, std::vector<std::string> &files, std::string &error)
{
    std::ifstream in{path};
    if (!in)
    {
        error = "could not open the bench set '" + path + "'";
        return false;
    }
    std::string line;
    while (std::getline(in, line))
    {
        const auto first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos || line[first] == '#')
        {
            continue;
        }
        const auto last = line.find_last_not_of(" \t\r");
        files.push_back(line.substr(first, last - first + 1));
    }
    return true;
}

// The files a run measures: the ones named with --file, or else the bench
// set followed by the generated score. A file named twice is an error,
// because its results could not be told apart.
bool mainSubjectNames(const MainRunOptions &options, std::vector<std::string> &names, std::string &error)
{
    if (!options.files.empty())
    {
        names = options.files;
        return true;
    }
    std::vector<std::string> listed;
    if (!mainReadBenchSet(options.benchSet, listed, error))
    {
        return false;
    }
    for (const std::string &entry : listed)
    {
        const auto name = mainCanonicalSubjectName(entry, error);
        if (!name)
        {
            error = "the bench set '" + options.benchSet + "': " + error;
            return false;
        }
        if (std::find(names.begin(), names.end(), *name) != names.end())
        {
            error = "the bench set '" + options.benchSet + "' names '" + *name + "' more than once";
            return false;
        }
        names.push_back(*name);
    }
    if (options.includeGenerated)
    {
        const std::string generated = generatedScoreName(options.generated);
        if (std::find(names.begin(), names.end(), generated) != names.end())
        {
            error = "the bench set '" + options.benchSet + "' names '" + generated +
                    "', which the run adds anyway; run with --no-generated";
            return false;
        }
        names.push_back(generated);
    }
    return true;
}

std::vector<StepId> mainSelectedSteps(const MainRunOptions &options)
{
    if (options.steps.empty())
    {
        return allSteps();
    }
    // Keep the run's order, whatever order --step gave.
    std::vector<StepId> steps;
    for (const StepId step : allSteps())
    {
        if (std::find(options.steps.begin(), options.steps.end(), step) != options.steps.end())
        {
            steps.push_back(step);
        }
    }
    return steps;
}

// The compiler and standard library, which decide how many allocations the
// same code makes.
struct MainToolchain
{
    std::string compiler;
    std::string compilerVersion;
    std::string standardLibrary;
    std::string standardLibraryVersion;
};

MainToolchain mainToolchain()
{
    MainToolchain toolchain;
#if defined(__clang__)
    toolchain.compiler = "clang";
    toolchain.compilerVersion = __clang_version__;
#elif defined(__GNUC__)
    toolchain.compiler = "gcc";
    toolchain.compilerVersion = __VERSION__;
#elif defined(_MSC_VER)
    toolchain.compiler = "msvc";
    toolchain.compilerVersion = std::to_string(_MSC_FULL_VER);
#else
    toolchain.compiler = "unknown";
#endif
    // Trailing spaces in __clang_version__ do not belong in the results.
    while (!toolchain.compilerVersion.empty() && toolchain.compilerVersion.back() == ' ')
    {
        toolchain.compilerVersion.pop_back();
    }
#if defined(_LIBCPP_VERSION)
    toolchain.standardLibrary = "libc++";
    toolchain.standardLibraryVersion = std::to_string(_LIBCPP_VERSION);
#elif defined(__GLIBCXX__)
    toolchain.standardLibrary = "libstdc++";
    toolchain.standardLibraryVersion = std::to_string(__GLIBCXX__);
#elif defined(_MSVC_STL_VERSION)
    toolchain.standardLibrary = "msvc-stl";
    toolchain.standardLibraryVersion = std::to_string(_MSVC_STL_VERSION);
#else
    toolchain.standardLibrary = "unknown";
#endif
    return toolchain;
}

// The commit to record: the one given with --commit, or else the one the
// build found with git.
std::string mainCommit(const MainRunOptions &options)
{
    return options.commit.empty() ? std::string{mx::core::gitSha} : options.commit;
}

std::string mainBuildType()
{
    const std::string buildType = MXBENCH_BUILD_TYPE;
    return buildType.empty() ? "unspecified" : buildType;
}

// 1234567 as "1,234,567".
std::string mainGrouped(std::uint64_t value)
{
    std::string digits = std::to_string(value);
    for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3)
    {
        digits.insert(static_cast<std::size_t>(i), ",");
    }
    return digits;
}

// Bytes with a decimal unit, such as "1.41 GB".
std::string mainBytes(double bytes)
{
    const char *units[] = {"B", "kB", "MB", "GB", "TB"};
    const bool negative = bytes < 0;
    double size = negative ? -bytes : bytes;
    int unit = 0;
    while (size >= 1000.0 && unit < 4)
    {
        size /= 1000.0;
        ++unit;
    }
    char text[32];
    std::snprintf(text, sizeof text, unit == 0 ? "%s%.0f %s" : "%s%.2f %s", negative ? "-" : "", size, units[unit]);
    return text;
}

std::string mainMilliseconds(std::uint64_t nanoseconds)
{
    char text[32];
    std::snprintf(text, sizeof text, "%.3f ms", static_cast<double>(nanoseconds) / 1e6);
    return text;
}

std::string mainPadRight(const std::string &text, std::size_t width)
{
    return text.size() >= width ? text : text + std::string(width - text.size(), ' ');
}

std::string mainPadLeft(const std::string &text, std::size_t width)
{
    return text.size() >= width ? text : std::string(width - text.size(), ' ') + text;
}

template <typename Number> std::string mainJsonNumber(const std::optional<Number> &value)
{
    return value ? std::to_string(*value) : std::string{"null"};
}

// One file and step of a run.
struct MainRecord
{
    std::string file;
    std::uint64_t bytes = 0;
    StepId step = StepId::coreRead;
    StepMeasurement measurement;
};

class MainTable
{
  public:
    explicit MainTable(std::size_t fileWidth) : m_fileWidth{std::max<std::size_t>(fileWidth, 4)}
    {
    }

    void printHeader() const
    {
        std::cout << mainPadRight("file", m_fileWidth) << "  " << mainPadRight("step", 10) << "  "
                  << mainPadRight("status", 7) << mainPadLeft("allocs", 13) << mainPadLeft("allocated", 13)
                  << mainPadLeft("peak live", 13) << mainPadLeft("retained", 13) << mainPadLeft("wall", 14)
                  << mainPadLeft("instructions", 17) << '\n';
    }

    void printRecord(const MainRecord &record) const
    {
        const StepMeasurement &m = record.measurement;
        std::cout << mainPadRight(record.file, m_fileWidth) << "  "
                  << mainPadRight(std::string{stepName(record.step)}, 10) << "  "
                  << mainPadRight(std::string{stepStatusName(m.status)}, 7);
        if (m.status == StepStatus::ok)
        {
            std::cout << mainPadLeft(mainGrouped(m.allocations.allocations), 13)
                      << mainPadLeft(mainBytes(static_cast<double>(m.allocations.allocatedBytes)), 13)
                      << mainPadLeft(mainBytes(static_cast<double>(m.allocations.peakLiveBytes)), 13)
                      << mainPadLeft(mainBytes(static_cast<double>(m.allocations.retainedBytes)), 13)
                      << mainPadLeft(m.wallNanoseconds ? mainMilliseconds(*m.wallNanoseconds) : "-", 14)
                      << mainPadLeft(m.instructions ? mainGrouped(*m.instructions) : "-", 17);
        }
        else
        {
            std::cout << "  " << m.error;
        }
        std::cout << std::endl;
    }

  private:
    std::size_t m_fileWidth;
};

bool mainWriteResults(const std::string &path, const MainRunOptions &options, bool xmlBackendCounted,
                      bool instructionsCounted, const std::vector<MainRecord> &records, std::string &error)
{
    const MainToolchain toolchain = mainToolchain();
    std::ofstream out{path, std::ios::binary | std::ios::trunc};
    if (!out)
    {
        error = "could not open '" + path + "' for writing";
        return false;
    }
    out << "{\n";
    out << "  \"format\": 1,\n";
    out << "  \"commit\": " << jsonString(mainCommit(options)) << ",\n";
    out << "  \"toolchain\": {\n";
    out << "    \"compiler\": " << jsonString(toolchain.compiler) << ",\n";
    out << "    \"compilerVersion\": " << jsonString(toolchain.compilerVersion) << ",\n";
    out << "    \"standardLibrary\": " << jsonString(toolchain.standardLibrary) << ",\n";
    out << "    \"standardLibraryVersion\": " << jsonString(toolchain.standardLibraryVersion) << "\n";
    out << "  },\n";
    out << "  \"buildType\": " << jsonString(mainBuildType()) << ",\n";
    out << "  \"xmlBackend\": " << jsonString(xmlBackendName()) << ",\n";
    // bench.py compares this key between two runs. It means the XML backend's
    // allocations, and has the name that older results files have.
    out << "  \"xmlTreeCounted\": " << (xmlBackendCounted ? "true" : "false") << ",\n";
    out << "  \"instructionsCounted\": " << (instructionsCounted ? "true" : "false") << ",\n";
    out << "  \"repeat\": " << options.repeat << ",\n";
    out << "  \"results\": [";
    for (std::size_t i = 0; i < records.size(); ++i)
    {
        const MainRecord &record = records[i];
        const StepMeasurement &m = record.measurement;
        const bool ok = m.status == StepStatus::ok;
        const auto metric = [ok](auto value) { return ok ? std::to_string(value) : std::string{"null"}; };
        out << (i == 0 ? "\n" : ",\n");
        out << "    {\"file\": " << jsonString(record.file) << ", \"bytes\": " << record.bytes
            << ", \"step\": " << jsonString(std::string{stepName(record.step)})
            << ", \"status\": " << jsonString(std::string{stepStatusName(m.status)})
            << ", \"error\": " << (ok ? std::string{"null"} : jsonString(m.error))
            << ", \"allocations\": " << metric(m.allocations.allocations)
            << ", \"allocatedBytes\": " << metric(m.allocations.allocatedBytes)
            << ", \"peakLiveBytes\": " << metric(m.allocations.peakLiveBytes)
            << ", \"retainedBytes\": " << metric(m.allocations.retainedBytes)
            << ", \"wallNanoseconds\": " << mainJsonNumber(ok ? m.wallNanoseconds : std::nullopt)
            << ", \"instructions\": " << mainJsonNumber(ok ? m.instructions : std::nullopt) << "}";
    }
    out << "\n  ]\n}\n";
    out.close();
    if (!out)
    {
        error = "could not write '" + path + "'";
        return false;
    }
    return true;
}

int mainList(const MainRunOptions &options)
{
    std::vector<std::string> names;
    std::string error;
    if (!mainSubjectNames(options, names, error))
    {
        std::cerr << "mxbench: " << error << '\n';
        return kMainExitError;
    }
    std::cout << "steps:\n";
    for (const StepId step : mainSelectedSteps(options))
    {
        std::cout << "  " << stepName(step) << '\n';
    }
    std::cout << "files:\n";
    for (const std::string &name : names)
    {
        std::cout << "  " << name << '\n';
    }
    return 0;
}

int mainRun(const MainRunOptions &options, bool xmlBackendCounted)
{
    std::vector<std::string> names;
    std::string error;
    if (!mainSubjectNames(options, names, error))
    {
        std::cerr << "mxbench: " << error << '\n';
        return kMainExitError;
    }
    const std::vector<StepId> steps = mainSelectedSteps(options);

    std::unique_ptr<InstructionCounter> instructionCounter;
    if (options.instructions)
    {
        instructionCounter = std::make_unique<InstructionCounter>();
        if (!instructionCounter->available())
        {
            std::cout << "instructions are not counted: " << instructionCounter->unavailableReason() << '\n';
        }
    }
    const bool instructionsCounted = instructionCounter && instructionCounter->available();
    if (!xmlBackendCounted)
    {
        std::cout << "the XML backend's allocations are not counted if they do not use operator new: the backend is "
                  << xmlBackendName() << '\n';
    }

    const MainToolchain toolchain = mainToolchain();
    std::cout << "toolchain: " << toolchain.compiler << ' ' << toolchain.compilerVersion << ", "
              << toolchain.standardLibrary << ' ' << toolchain.standardLibraryVersion << ", " << mainBuildType() << ", "
              << xmlBackendName() << " XML backend, commit " << mainCommit(options) << "\n\n";

    std::size_t fileWidth = 0;
    for (const std::string &name : names)
    {
        fileWidth = std::max(fileWidth, name.size());
    }
    const MainTable table{fileWidth};
    table.printHeader();

    std::vector<MainRecord> records;
    // What went wrong, one line each, for the summary on stderr.
    std::vector<std::string> problems;
    int skipped = 0;
    for (const std::string &name : names)
    {
        Subject subject;
        std::string loadError;
        const bool loaded = loadSubject(name, options.dataDir, subject, loadError);
        if (!loaded)
        {
            problems.push_back(name + ": " + loadError);
        }
        for (const StepId step : steps)
        {
            MainRecord record;
            record.file = name;
            record.bytes = subject.text.size();
            record.step = step;
            if (!loaded)
            {
                record.measurement.status = StepStatus::failed;
                record.measurement.error = loadError;
            }
            else
            {
                const PreparedStep prepared = PreparedStep::prepare(step, subject);
                record.measurement = measureStep(prepared, options.repeat, instructionCounter.get());
            }
            if (loaded && record.measurement.status == StepStatus::failed)
            {
                problems.push_back(name + " " + std::string{stepName(step)} + ": " + record.measurement.error);
            }
            else if (record.measurement.status == StepStatus::skipped)
            {
                ++skipped;
            }
            table.printRecord(record);
            records.push_back(std::move(record));
        }
    }

    if (!options.output.empty())
    {
        if (!mainWriteResults(options.output, options, xmlBackendCounted, instructionsCounted, records, error))
        {
            std::cerr << "mxbench: " << error << '\n';
            return kMainExitError;
        }
        std::cout << "\nwrote " << options.output << '\n';
    }

    // A skipped step follows from a failure, which is listed, except when
    // the step that failed was not selected; then the skip is all there is.
    if (problems.empty() && skipped == 0)
    {
        return 0;
    }
    std::cout.flush();
    std::cerr << "\nmxbench: not everything was measured:\n";
    for (const std::string &problem : problems)
    {
        std::cerr << "  " << problem << '\n';
    }
    if (skipped > 0)
    {
        std::cerr << "  " << skipped << " step(s) skipped because a step they need failed; the table says which\n";
    }
    return kMainExitFailures;
}

int mainDispatch(int argc, char **argv)
{
    // Before anything reads or writes XML, so that every block pugixml frees
    // was allocated through the counter.
    const bool xmlBackendCounted = installXmlBackendCounting();

    std::vector<std::string> arguments{argv + 1, argv + argc};
    // An argument that starts with '-' is an option of the default command.
    std::string command = "run";
    if (!arguments.empty() && arguments.front().rfind("-", 0) != 0)
    {
        command = arguments.front();
        arguments.erase(arguments.begin());
    }

    std::string error;
    if (command == "help")
    {
        std::cout << kMainUsage;
        return 0;
    }
    if (command == "selftest")
    {
        if (arguments.size() == 1 && (arguments.front() == "-h" || arguments.front() == "--help"))
        {
            std::cout << kMainUsage;
            return 0;
        }
        if (!arguments.empty())
        {
            std::cerr << "mxbench: selftest takes no options\n";
            return kMainExitUsage;
        }
        return runSelfTest();
    }
    if (command == "profile")
    {
        ProfileOptions profileOptions;
        if (!parseProfileOptions(arguments, profileOptions, error))
        {
            std::cerr << "mxbench: " << error << "\n\n" << kMainUsage;
            return kMainExitUsage;
        }
        if (profileOptions.help)
        {
            std::cout << kMainUsage;
            return 0;
        }
        return runProfile(profileOptions);
    }
    if (command == "run" || command == "list")
    {
        MainRunOptions options;
        if (!mainParseRunOptions(arguments, options, error))
        {
            std::cerr << "mxbench: " << error << "\n\n" << kMainUsage;
            return kMainExitUsage;
        }
        if (options.help)
        {
            std::cout << kMainUsage;
            return 0;
        }
        return command == "run" ? mainRun(options, xmlBackendCounted) : mainList(options);
    }
    std::cerr << "mxbench: unknown command '" << command << "'\n\n" << kMainUsage;
    return kMainExitUsage;
}

} // namespace mxbench

int main(int argc, char **argv)
{
    try
    {
        return mxbench::mainDispatch(argc, argv);
    }
    catch (const std::exception &e)
    {
        std::cerr << "mxbench: " << e.what() << '\n';
    }
    catch (...)
    {
        std::cerr << "mxbench: unknown exception\n";
    }
    return 1;
}
