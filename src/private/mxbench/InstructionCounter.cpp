// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxbench/InstructionCounter.h"

#include <cerrno>
#include <cstring>
#include <fstream>
#include <string>

#if defined(__linux__)
#include <linux/perf_event.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>
#elif defined(__APPLE__)
#include <array>
#include <atomic>
#include <csignal>
#include <cstddef>
#include <cstdlib>
#include <dlfcn.h>
#include <signal.h>
#include <unistd.h>
#endif

namespace mxbench
{

#if defined(__linux__)

// What read returns for the event, given the read_format set below.
struct InstructionCounterLinuxReading
{
    std::uint64_t value = 0;
    // How long the event has been enabled, and how long of that it was
    // actually on a hardware counter, in nanoseconds, since it was opened.
    std::uint64_t timeEnabled = 0;
    std::uint64_t timeRunning = 0;
};

// One perf event: user-mode instructions retired by this thread.
struct InstructionCounterPlatform
{
    int fd = -1;

    // False when start could not reset, read or enable the event, so the
    // next stop has no count to give.
    bool started = false;

    // The reading at start, whose times stop subtracts.
    InstructionCounterLinuxReading startReading;

    bool read(InstructionCounterLinuxReading &reading) const
    {
        return ::read(fd, &reading, sizeof(reading)) == static_cast<ssize_t>(sizeof(reading));
    }
};

// The value of kernel.perf_event_paranoid, or -100 when it cannot be read.
// It decides whether a user who is not root may count.
int instructionCounterParanoid()
{
    std::ifstream file{"/proc/sys/kernel/perf_event_paranoid"};
    int value = -100;
    if (!(file >> value))
    {
        return -100;
    }
    return value;
}

bool instructionCounterInContainer()
{
    return access("/.dockerenv", F_OK) == 0 || access("/run/.containerenv", F_OK) == 0;
}

// Turns perf_event_open's errno into a sentence that says what to do.
std::string instructionCounterLinuxReason(int error)
{
    const std::string what = std::string{"perf_event_open failed: "} + std::strerror(error);
    const std::string containerNote = instructionCounterInContainer()
                                          ? " Inside a container, Docker's seccomp profile also refuses it, so run "
                                            "mxbench natively."
                                          : "";
    if (error == EACCES || error == EPERM)
    {
        const int paranoid = instructionCounterParanoid();
        if (geteuid() != 0 && paranoid > 2)
        {
            return what + ". kernel.perf_event_paranoid is " + std::to_string(paranoid) +
                   ", and counting user-mode instructions needs 2 or lower. Lower it with `sudo sysctl "
                   "kernel.perf_event_paranoid=2`, or run as root with `make bench SUDO=1`." +
                   containerNote;
        }
        if (instructionCounterInContainer())
        {
            return what + ". Inside a container, Docker's seccomp profile refuses it, so run mxbench natively.";
        }
        return what + ". Something other than kernel.perf_event_paranoid refused it, such as a seccomp filter or a "
                      "security module; try running as root with `make bench SUDO=1`.";
    }
    if (error == ENOENT || error == ENODEV || error == EOPNOTSUPP)
    {
        return what +
               ". This processor does not give Linux a hardware instruction counter. Virtual machines often hide it; "
               "run on a physical machine or a VM that passes the counters through.";
    }
    if (error == ENOSYS)
    {
        return what + ". This kernel was built without perf events.";
    }
    return what + ".";
}

InstructionCounter::InstructionCounter() : m_platform{std::make_unique<InstructionCounterPlatform>()}
{
    perf_event_attr attributes;
    std::memset(&attributes, 0, sizeof(attributes));
    attributes.type = PERF_TYPE_HARDWARE;
    attributes.size = sizeof(attributes);
    attributes.config = PERF_COUNT_HW_INSTRUCTIONS;
    attributes.disabled = 1;
    attributes.exclude_kernel = 1;
    attributes.exclude_hv = 1;
    // Keep the event on a counter the whole time, so the counter is never shared
    // out with other events and the count is never an estimate. An event set up
    // this way that cannot get a counter goes into an error state instead, and
    // then reads nothing; stop checks for that, and for a running time shorter
    // than the enabled time.
    attributes.pinned = 1;
    attributes.read_format = PERF_FORMAT_TOTAL_TIME_ENABLED | PERF_FORMAT_TOTAL_TIME_RUNNING;

    // This thread (pid 0), on whichever CPU it runs (cpu -1).
    //
    // On a processor with two kinds of cores, such as Intel's performance
    // and efficiency cores, each kind has its own PMU, and a plain hardware
    // event like this one counts on one kind only. While the thread runs on
    // the other kind the event is not running, which shows up as a running
    // time shorter than the enabled time, and stop gives no count. So on
    // such a machine whether a step gets a count depends on where the
    // scheduler put the thread. mxbench does not tie the thread to one kind
    // of core itself; run it under taskset, with the CPUs of one kind, if it
    // matters.
    const long fd = syscall(SYS_perf_event_open, &attributes, 0, -1, -1, PERF_FLAG_FD_CLOEXEC);
    if (fd < 0)
    {
        m_unavailableReason = instructionCounterLinuxReason(errno);
        return;
    }
    m_platform->fd = static_cast<int>(fd);
    m_available = true;
}

InstructionCounter::~InstructionCounter()
{
    if (m_platform && m_platform->fd >= 0)
    {
        close(m_platform->fd);
    }
}

void InstructionCounter::start()
{
    if (!m_available)
    {
        return;
    }
    // RESET zeroes the count, but not the enabled and running times, so
    // they are read here and stop compares how much each of them grew.
    m_platform->started = ioctl(m_platform->fd, PERF_EVENT_IOC_RESET, 0) == 0 &&
                          m_platform->read(m_platform->startReading) &&
                          ioctl(m_platform->fd, PERF_EVENT_IOC_ENABLE, 0) == 0;
}

std::optional<std::uint64_t> InstructionCounter::stop()
{
    if (!m_available || !m_platform->started)
    {
        return std::nullopt;
    }
    m_platform->started = false;
    if (ioctl(m_platform->fd, PERF_EVENT_IOC_DISABLE, 0) != 0)
    {
        return std::nullopt;
    }
    InstructionCounterLinuxReading reading;
    if (!m_platform->read(reading))
    {
        return std::nullopt;
    }
    const InstructionCounterLinuxReading &before = m_platform->startReading;
    if (reading.timeEnabled < before.timeEnabled || reading.timeRunning < before.timeRunning ||
        reading.timeRunning - before.timeRunning < reading.timeEnabled - before.timeEnabled)
    {
        return std::nullopt;
    }
    return reading.value;
}

#elif defined(__APPLE__)

// kperf and kperfdata are private frameworks, so there is no header. These
// declarations follow how open-source users of the frameworks call them
// (for example ibireme's kpc demo). Each function returns 0 on success.
//
// kperfdata reads Apple's database of the processor's events (kpep) and
// turns event names into counter settings. kperf applies the settings and
// reads the counters.
struct InstructionCounterKpepDb;
struct InstructionCounterKpepConfig;
struct InstructionCounterKpepEvent;

using InstructionCounterKpcConfig = std::uint64_t;

using InstructionCounterKpcForceAllCountersGet = int (*)(int *);
using InstructionCounterKpcForceAllCountersSet = int (*)(int);
using InstructionCounterKpcSetCounting = int (*)(std::uint32_t);
using InstructionCounterKpcSetThreadCounting = int (*)(std::uint32_t);
using InstructionCounterKpcSetConfig = int (*)(std::uint32_t, InstructionCounterKpcConfig *);
using InstructionCounterKpcGetThreadCounters = int (*)(std::uint32_t, std::uint32_t, std::uint64_t *);
using InstructionCounterKpepDbCreate = int (*)(const char *, InstructionCounterKpepDb **);
using InstructionCounterKpepDbFree = void (*)(InstructionCounterKpepDb *);
using InstructionCounterKpepDbEvent = int (*)(InstructionCounterKpepDb *, const char *, InstructionCounterKpepEvent **);
using InstructionCounterKpepConfigCreate = int (*)(InstructionCounterKpepDb *, InstructionCounterKpepConfig **);
using InstructionCounterKpepConfigFree = void (*)(InstructionCounterKpepConfig *);
using InstructionCounterKpepConfigForceCounters = int (*)(InstructionCounterKpepConfig *);
using InstructionCounterKpepConfigAddEvent = int (*)(InstructionCounterKpepConfig *, InstructionCounterKpepEvent **,
                                                     std::uint32_t, std::uint32_t *);
using InstructionCounterKpepConfigKpcClasses = int (*)(InstructionCounterKpepConfig *, std::uint32_t *);
using InstructionCounterKpepConfigKpcCount = int (*)(InstructionCounterKpepConfig *, std::size_t *);
using InstructionCounterKpepConfigKpcMap = int (*)(InstructionCounterKpepConfig *, std::size_t *, std::size_t);
using InstructionCounterKpepConfigKpc = int (*)(InstructionCounterKpepConfig *, InstructionCounterKpcConfig *,
                                                std::size_t);

// The most counters kperf reports for one thread.
constexpr std::uint32_t kInstructionCounterMaxCounters = 32;

// kperf's class of counters whose event can be chosen.
constexpr std::uint32_t kInstructionCounterConfigurableClass = 2;

// kpep_config_add_event's flag for counting in user mode only.
constexpr std::uint32_t kInstructionCounterUserOnly = 1;

// Names of the instructions-retired event in Apple's database, tried in
// order. The first two are on counters that can be told to count user mode
// only: INST_RETIRED.ANY_P on Intel and INST_ALL on Apple silicon. The
// fixed counters, which may also count kernel instructions, come last.
constexpr std::array<const char *, 4> kInstructionCounterEventNames{
    "INST_RETIRED.ANY_P",
    "INST_ALL",
    "FIXED_INSTRUCTIONS",
    "INST_RETIRED.ANY",
};

// While mxbench holds the counters, the settings it changed are system-wide:
// they stay changed if the process ends without its destructors running,
// such as on Ctrl-C, a crash or std::exit. So, for as long as it holds them,
// it also hands them back from signal handlers and from an atexit function.
// A signal handler may only do what is async-signal-safe, so what it needs is
// kept here, in plain globals and a lock-free atomic, and it does no more
// than make the three kperf calls, which are thin wrappers over sysctl.
InstructionCounterKpcForceAllCountersSet gInstructionCounterRestoreForce = nullptr;
InstructionCounterKpcSetCounting gInstructionCounterRestoreCounting = nullptr;
InstructionCounterKpcSetThreadCounting gInstructionCounterRestoreThreadCounting = nullptr;
int gInstructionCounterRestoreForceValue = 0;

// 1 while the settings need handing back. Whoever swaps it to 0 does it, so
// it is done once.
std::atomic<int> gInstructionCounterRestoreArmed{0};
static_assert(std::atomic<int>::is_always_lock_free, "the signal handler needs a lock-free flag");

// The signals that end mxbench and can be handled: the ones a user or the
// system sends to stop it, and the ones a crash raises.
constexpr std::array<int, 9> kInstructionCounterRestoreSignals{
    SIGINT, SIGTERM, SIGHUP, SIGQUIT, SIGABRT, SIGSEGV, SIGBUS, SIGILL, SIGFPE,
};

// What each signal did before mxbench took it over.
std::array<struct sigaction, kInstructionCounterRestoreSignals.size()> gInstructionCounterPreviousActions{};
std::array<bool, kInstructionCounterRestoreSignals.size()> gInstructionCounterHandled{};

void instructionCounterRestoreSettings()
{
    if (gInstructionCounterRestoreArmed.exchange(0) == 1)
    {
        gInstructionCounterRestoreCounting(0);
        gInstructionCounterRestoreThreadCounting(0);
        gInstructionCounterRestoreForce(gInstructionCounterRestoreForceValue);
    }
}

extern "C" void instructionCounterRestoreOnSignal(int signal)
{
    instructionCounterRestoreSettings();
    // Ends the process the way the signal would have without this handler.
    // The signal is blocked while its handler runs, so it arrives as soon as
    // the handler returns.
    std::signal(signal, SIG_DFL);
    std::raise(signal);
}

extern "C" void instructionCounterRestoreAtExit()
{
    instructionCounterRestoreSettings();
}

// Call right before changing the settings. previousForce is the value to
// give kpc_force_all_ctrs_set back.
void instructionCounterArmRestore(InstructionCounterKpcForceAllCountersSet force,
                                  InstructionCounterKpcSetCounting counting,
                                  InstructionCounterKpcSetThreadCounting threadCounting, int previousForce)
{
    static const bool atExitRegistered = std::atexit(instructionCounterRestoreAtExit) == 0;
    (void)atExitRegistered;

    gInstructionCounterRestoreForce = force;
    gInstructionCounterRestoreCounting = counting;
    gInstructionCounterRestoreThreadCounting = threadCounting;
    gInstructionCounterRestoreForceValue = previousForce;
    gInstructionCounterRestoreArmed.store(1);

    struct sigaction action
    {
    };

    action.sa_handler = instructionCounterRestoreOnSignal;
    sigemptyset(&action.sa_mask);
    for (std::size_t i = 0; i < kInstructionCounterRestoreSignals.size(); ++i)
    {
        struct sigaction &previous = gInstructionCounterPreviousActions[i];
        gInstructionCounterHandled[i] = false;
        if (sigaction(kInstructionCounterRestoreSignals[i], nullptr, &previous) != 0)
        {
            continue;
        }
        // A signal that was being ignored, such as SIGHUP under nohup, stays
        // ignored.
        if (!(previous.sa_flags & SA_SIGINFO) && previous.sa_handler == SIG_IGN)
        {
            continue;
        }
        gInstructionCounterHandled[i] = sigaction(kInstructionCounterRestoreSignals[i], &action, nullptr) == 0;
    }
}

// Hands the settings back, when restore is true and they have not been
// already, and gives the signals back their previous handlers.
void instructionCounterDisarmRestore(bool restore)
{
    if (restore)
    {
        instructionCounterRestoreSettings();
    }
    else
    {
        gInstructionCounterRestoreArmed.store(0);
    }
    for (std::size_t i = 0; i < kInstructionCounterRestoreSignals.size(); ++i)
    {
        if (gInstructionCounterHandled[i])
        {
            sigaction(kInstructionCounterRestoreSignals[i], &gInstructionCounterPreviousActions[i], nullptr);
            gInstructionCounterHandled[i] = false;
        }
    }
}

struct InstructionCounterPlatform
{
    void *kperf = nullptr;
    void *kperfdata = nullptr;

    InstructionCounterKpcForceAllCountersGet forceAllCountersGet = nullptr;
    InstructionCounterKpcForceAllCountersSet forceAllCountersSet = nullptr;
    InstructionCounterKpcSetCounting setCounting = nullptr;
    InstructionCounterKpcSetThreadCounting setThreadCounting = nullptr;
    InstructionCounterKpcSetConfig setConfig = nullptr;
    InstructionCounterKpcGetThreadCounters getThreadCounters = nullptr;
    InstructionCounterKpepDbCreate dbCreate = nullptr;
    InstructionCounterKpepDbFree dbFree = nullptr;
    InstructionCounterKpepDbEvent dbEvent = nullptr;
    InstructionCounterKpepConfigCreate configCreate = nullptr;
    InstructionCounterKpepConfigFree configFree = nullptr;
    InstructionCounterKpepConfigForceCounters configForceCounters = nullptr;
    InstructionCounterKpepConfigAddEvent configAddEvent = nullptr;
    InstructionCounterKpepConfigKpcClasses configKpcClasses = nullptr;
    InstructionCounterKpepConfigKpcCount configKpcCount = nullptr;
    InstructionCounterKpepConfigKpcMap configKpcMap = nullptr;
    InstructionCounterKpepConfigKpc configKpc = nullptr;

    // Set once the counters are configured, so the destructor knows to
    // hand them back.
    bool counting = false;
    int previousForceAllCounters = 0;

    // Where the event's count sits in what kpc_get_thread_counters returns.
    std::size_t counterIndex = 0;
    std::uint64_t startCount = 0;

    // False when start could not read the counter, so the next stop has no
    // count to give.
    bool started = false;

    ~InstructionCounterPlatform()
    {
        if (counting)
        {
            instructionCounterDisarmRestore(true);
        }
        if (kperf)
        {
            dlclose(kperf);
        }
        if (kperfdata)
        {
            dlclose(kperfdata);
        }
    }

    // Reads this thread's count of the configured event.
    bool read(std::uint64_t &count) const
    {
        std::array<std::uint64_t, kInstructionCounterMaxCounters> counters{};
        if (getThreadCounters(0, kInstructionCounterMaxCounters, counters.data()) != 0)
        {
            return false;
        }
        count = counters[counterIndex];
        return true;
    }
};

template <typename Function>
bool instructionCounterLoad(void *library, const char *name, Function &function, std::string &reason)
{
    function = reinterpret_cast<Function>(dlsym(library, name));
    if (!function)
    {
        reason = std::string{"the kperf frameworks do not have "} + name +
                 " on this version of macOS, so instructions cannot be counted";
        return false;
    }
    return true;
}

// Loads the frameworks and their functions. Returns false with a reason
// when something is missing.
bool instructionCounterLoadAll(InstructionCounterPlatform &p, std::string &reason)
{
    p.kperf = dlopen("/System/Library/PrivateFrameworks/kperf.framework/kperf", RTLD_LAZY | RTLD_LOCAL);
    p.kperfdata = dlopen("/System/Library/PrivateFrameworks/kperfdata.framework/kperfdata", RTLD_LAZY | RTLD_LOCAL);
    if (!p.kperf || !p.kperfdata)
    {
        reason = "the kperf and kperfdata frameworks could not be loaded, so instructions cannot be counted on this "
                 "version of macOS";
        return false;
    }
    return instructionCounterLoad(p.kperf, "kpc_force_all_ctrs_get", p.forceAllCountersGet, reason) &&
           instructionCounterLoad(p.kperf, "kpc_force_all_ctrs_set", p.forceAllCountersSet, reason) &&
           instructionCounterLoad(p.kperf, "kpc_set_counting", p.setCounting, reason) &&
           instructionCounterLoad(p.kperf, "kpc_set_thread_counting", p.setThreadCounting, reason) &&
           instructionCounterLoad(p.kperf, "kpc_set_config", p.setConfig, reason) &&
           instructionCounterLoad(p.kperf, "kpc_get_thread_counters", p.getThreadCounters, reason) &&
           instructionCounterLoad(p.kperfdata, "kpep_db_create", p.dbCreate, reason) &&
           instructionCounterLoad(p.kperfdata, "kpep_db_free", p.dbFree, reason) &&
           instructionCounterLoad(p.kperfdata, "kpep_db_event", p.dbEvent, reason) &&
           instructionCounterLoad(p.kperfdata, "kpep_config_create", p.configCreate, reason) &&
           instructionCounterLoad(p.kperfdata, "kpep_config_free", p.configFree, reason) &&
           instructionCounterLoad(p.kperfdata, "kpep_config_force_counters", p.configForceCounters, reason) &&
           instructionCounterLoad(p.kperfdata, "kpep_config_add_event", p.configAddEvent, reason) &&
           instructionCounterLoad(p.kperfdata, "kpep_config_kpc_classes", p.configKpcClasses, reason) &&
           instructionCounterLoad(p.kperfdata, "kpep_config_kpc_count", p.configKpcCount, reason) &&
           instructionCounterLoad(p.kperfdata, "kpep_config_kpc_map", p.configKpcMap, reason) &&
           instructionCounterLoad(p.kperfdata, "kpep_config_kpc", p.configKpc, reason);
}

std::string instructionCounterFailed(const char *function, int result)
{
    return std::string{"the kperf framework's "} + function + " failed (" + std::to_string(result) +
           "), so instructions cannot be counted";
}

// The counter settings for the instructions event: which classes of
// counters to turn on, their configuration registers, and which counter
// holds the count. Made from Apple's event database, without root.
struct InstructionCounterSettings
{
    std::uint32_t classes = 0;
    std::size_t registerCount = 0;
    std::array<InstructionCounterKpcConfig, kInstructionCounterMaxCounters> registers{};
    std::size_t counterIndex = 0;
};

bool instructionCounterSettings(InstructionCounterPlatform &p, InstructionCounterSettings &settings,
                                std::string &reason)
{
    InstructionCounterKpepDb *db = nullptr;
    int result = p.dbCreate(nullptr, &db);
    if (result != 0 || !db)
    {
        reason = "macOS has no event database for this processor (kpep_db_create failed with " +
                 std::to_string(result) + "), so instructions cannot be counted";
        return false;
    }

    InstructionCounterKpepConfig *config = nullptr;
    result = p.configCreate(db, &config);
    if (result != 0 || !config)
    {
        reason = instructionCounterFailed("kpep_config_create", result);
        p.dbFree(db);
        return false;
    }

    bool ok = false;
    InstructionCounterKpepEvent *event = nullptr;
    for (const char *name : kInstructionCounterEventNames)
    {
        if (p.dbEvent(db, name, &event) == 0 && event)
        {
            break;
        }
        event = nullptr;
    }
    std::array<std::size_t, kInstructionCounterMaxCounters> map{};
    if (!event)
    {
        reason = "macOS's event database for this processor has no instructions-retired event that mxbench knows";
    }
    else if ((result = p.configForceCounters(config)) != 0)
    {
        reason = instructionCounterFailed("kpep_config_force_counters", result);
    }
    else if ((result = p.configAddEvent(config, &event, kInstructionCounterUserOnly, nullptr)) != 0)
    {
        reason = instructionCounterFailed("kpep_config_add_event", result);
    }
    else if ((result = p.configKpcClasses(config, &settings.classes)) != 0)
    {
        reason = instructionCounterFailed("kpep_config_kpc_classes", result);
    }
    else if ((result = p.configKpcCount(config, &settings.registerCount)) != 0)
    {
        reason = instructionCounterFailed("kpep_config_kpc_count", result);
    }
    else if (settings.registerCount > kInstructionCounterMaxCounters)
    {
        reason = "the kperf framework asked for more counters than mxbench expects, so instructions cannot be counted";
    }
    else if ((result = p.configKpcMap(config, map.data(), sizeof(map))) != 0)
    {
        reason = instructionCounterFailed("kpep_config_kpc_map", result);
    }
    else if ((result = p.configKpc(config, settings.registers.data(), sizeof(settings.registers))) != 0)
    {
        reason = instructionCounterFailed("kpep_config_kpc", result);
    }
    else if (map[0] >= kInstructionCounterMaxCounters)
    {
        reason = "the kperf framework put the count where mxbench cannot read it, so instructions cannot be counted";
    }
    else
    {
        settings.counterIndex = map[0];
        ok = true;
    }

    p.configFree(config);
    p.dbFree(db);
    return ok;
}

InstructionCounter::InstructionCounter() : m_platform{std::make_unique<InstructionCounterPlatform>()}
{
    InstructionCounterPlatform &p = *m_platform;
    InstructionCounterSettings settings;
    if (!instructionCounterLoadAll(p, m_unavailableReason) ||
        !instructionCounterSettings(p, settings, m_unavailableReason))
    {
        return;
    }

    // Everything above works without root. kperf refuses the rest to other
    // users.
    if (geteuid() != 0)
    {
        m_unavailableReason = "counting instructions on macOS needs root, because the kperf framework refuses other "
                              "users. Run `make bench SUDO=1`.";
        return;
    }

    int result = p.forceAllCountersGet(&p.previousForceAllCounters);
    if (result != 0)
    {
        m_unavailableReason = instructionCounterFailed("kpc_force_all_ctrs_get", result);
        return;
    }
    // Takes all counters from the operating system, which keeps some for
    // itself on Apple silicon. The destructor gives them back, and so do the
    // signal handlers and the atexit function if the process ends first.
    instructionCounterArmRestore(p.forceAllCountersSet, p.setCounting, p.setThreadCounting, p.previousForceAllCounters);
    result = p.forceAllCountersSet(1);
    if (result != 0)
    {
        instructionCounterDisarmRestore(false);
        m_unavailableReason = instructionCounterFailed("kpc_force_all_ctrs_set", result);
        return;
    }
    p.counting = true;
    if ((settings.classes & kInstructionCounterConfigurableClass) != 0 && settings.registerCount > 0)
    {
        result = p.setConfig(settings.classes, settings.registers.data());
        if (result != 0)
        {
            m_unavailableReason = instructionCounterFailed("kpc_set_config", result);
            return;
        }
    }
    result = p.setCounting(settings.classes);
    if (result != 0)
    {
        m_unavailableReason = instructionCounterFailed("kpc_set_counting", result);
        return;
    }
    result = p.setThreadCounting(settings.classes);
    if (result != 0)
    {
        m_unavailableReason = instructionCounterFailed("kpc_set_thread_counting", result);
        return;
    }
    p.counterIndex = settings.counterIndex;

    std::uint64_t probe = 0;
    if (!p.read(probe))
    {
        m_unavailableReason = "the kperf framework's kpc_get_thread_counters failed, so instructions cannot be counted";
        return;
    }
    m_available = true;
}

InstructionCounter::~InstructionCounter() = default;

void InstructionCounter::start()
{
    m_platform->started = m_available && m_platform->read(m_platform->startCount);
}

std::optional<std::uint64_t> InstructionCounter::stop()
{
    const bool started = m_platform->started;
    m_platform->started = false;
    std::uint64_t count = 0;
    if (!started || !m_platform->read(count) || count < m_platform->startCount)
    {
        return std::nullopt;
    }
    return count - m_platform->startCount;
}

#else

struct InstructionCounterPlatform
{
};

InstructionCounter::InstructionCounter() : m_unavailableReason{"mxbench counts instructions only on Linux and macOS"}
{
}

InstructionCounter::~InstructionCounter() = default;

void InstructionCounter::start()
{
}

std::optional<std::uint64_t> InstructionCounter::stop()
{
    return std::nullopt;
}

#endif

bool InstructionCounter::available() const
{
    return m_available;
}

const std::string &InstructionCounter::unavailableReason() const
{
    return m_unavailableReason;
}

} // namespace mxbench
