// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxbench/AllocationStacks.h"

#include "mxbench/AllocationCounter.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <new>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#if __has_include(<execinfo.h>) && __has_include(<dlfcn.h>) && __has_include(<cxxabi.h>)
#include <cxxabi.h>
#include <dlfcn.h>
#include <execinfo.h>
#define MXBENCH_ALLOCATION_STACKS 1
#else
#define MXBENCH_ALLOCATION_STACKS 0
#endif

#if MXBENCH_ALLOCATION_STACKS && defined(__linux__)
#include <elf.h>
#include <link.h>
#define MXBENCH_ALLOCATION_STACKS_ELF 1
#else
#define MXBENCH_ALLOCATION_STACKS_ELF 0
#endif

namespace mxbench
{

// GCC names the copies it makes of a function after the function, with a
// suffix: foo.constprop.0 is foo specialized for constant arguments,
// foo.isra.0 has its arguments simplified, foo.part.0 is a part split out
// of foo, and foo.cold is foo's rarely run code. They all count as foo.
std::string_view allocationStacksWithoutCloneSuffix(std::string_view name)
{
    constexpr std::string_view numbered[] = {".constprop.", ".isra.", ".part.", ".lto_priv.", ".cold."};
    for (;;)
    {
        if (name.size() > 5 && name.substr(name.size() - 5) == ".cold")
        {
            name.remove_suffix(5);
            continue;
        }
        std::size_t digits = 0;
        while (digits < name.size() && name[name.size() - 1 - digits] >= '0' && name[name.size() - 1 - digits] <= '9')
        {
            ++digits;
        }
        if (digits == 0)
        {
            return name;
        }
        const std::string_view rest = name.substr(0, name.size() - digits);
        const auto suffix = std::find_if(std::begin(numbered), std::end(numbered), [&](std::string_view s) {
            return rest.size() > s.size() && rest.substr(rest.size() - s.size()) == s;
        });
        if (suffix == std::end(numbered))
        {
            return name;
        }
        name = rest.substr(0, rest.size() - suffix->size());
    }
}

// Drops the return type from a demangled name. The demangled name of a
// function template's instance starts with its return type, as in
// "void std::vector<int>::push_back<int>(int&&)", and a flame graph box too
// narrow for the whole name would show only "void". The name is left as it
// is whenever its shape is not the plain one: operators whose names hold
// '<', '>' or a space, decltype, and functions that return function
// pointers. scripts/bench.py does the same for perf's names.
std::string_view allocationStacksWithoutReturnType(std::string_view name)
{
    constexpr std::string_view unclear[] = {"operator<", "operator>", "operator-", "decltype"};
    for (const std::string_view text : unclear)
    {
        if (name.find(text) != std::string_view::npos)
        {
            return name;
        }
    }
    constexpr std::string_view anonymous = "(anonymous namespace)";
    int depth = 0;
    std::size_t lastSpace = std::string_view::npos;
    for (std::size_t i = 0; i < name.size(); ++i)
    {
        const char c = name[i];
        if (c == '(' && depth == 0)
        {
            if (name.substr(i, anonymous.size()) == anonymous)
            {
                i += anonymous.size() - 1;
                continue;
            }
            // The parameter list. A space right before it means the name is
            // nested in a function pointer's declarator.
            if (lastSpace == std::string_view::npos || name[i - 1] == ' ' ||
                name.substr(0, lastSpace).find("operator") != std::string_view::npos)
            {
                return name;
            }
            return name.substr(lastSpace + 1);
        }
        if (c == '<' || c == '(' || c == '[' || c == '{')
        {
            ++depth;
        }
        else if (c == '>' || c == ')' || c == ']' || c == '}')
        {
            if (depth == 0)
            {
                return name;
            }
            --depth;
        }
        else if (c == ' ' && depth == 0)
        {
            lastSpace = i;
        }
    }
    return name;
}

std::string allocationStacksFunctionName(std::string_view symbol)
{
    const std::string mangled{allocationStacksWithoutCloneSuffix(symbol)};
#if MXBENCH_ALLOCATION_STACKS
    int status = 0;
    char *demangled = abi::__cxa_demangle(mangled.c_str(), nullptr, nullptr, &status);
    std::string name{status == 0 && demangled != nullptr ? demangled : mangled};
    std::free(demangled);
#else
    const std::string &name = mangled;
#endif
    return std::string{allocationStacksWithoutReturnType(name)};
}

#if MXBENCH_ALLOCATION_STACKS

// The deepest stack kept. A deeper one loses its frames nearest main, and is
// written under a "[truncated]" root.
constexpr int kAllocationStacksMaxFrames = 128;

// Hands out memory from std::malloc, which the allocation counter does not
// see, so the table's own memory is never counted or recorded.
template <typename T> struct AllocationStacksMallocAllocator
{
    using value_type = T;

    AllocationStacksMallocAllocator() = default;

    template <typename U> AllocationStacksMallocAllocator(const AllocationStacksMallocAllocator<U> &)
    {
    }

    T *allocate(std::size_t count)
    {
        if (void *block = std::malloc(count * sizeof(T)))
        {
            return static_cast<T *>(block);
        }
        throw std::bad_alloc{};
    }

    void deallocate(T *block, std::size_t)
    {
        std::free(block);
    }

    template <typename U> bool operator==(const AllocationStacksMallocAllocator<U> &) const
    {
        return true;
    }
};

// Return addresses, the allocating frame first.
using AllocationStacksFrames = std::vector<void *, AllocationStacksMallocAllocator<void *>>;

struct AllocationStacksTotals
{
    std::uint64_t count = 0;
    std::uint64_t bytes = 0;
};

struct AllocationStacksHash
{
    std::size_t operator()(const AllocationStacksFrames &frames) const
    {
        std::uint64_t hash = 1469598103934665603ULL;
        for (void *frame : frames)
        {
            hash ^= static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(frame));
            hash *= 1099511628211ULL;
        }
        return static_cast<std::size_t>(hash ^ (hash >> 29));
    }
};

using AllocationStacksTable = std::unordered_map<
    AllocationStacksFrames, AllocationStacksTotals, AllocationStacksHash, std::equal_to<AllocationStacksFrames>,
    AllocationStacksMallocAllocator<std::pair<const AllocationStacksFrames, AllocationStacksTotals>>>;

// Made on first use and never destroyed, so it is still there for an
// allocation made while static objects are being destroyed.
AllocationStacksTable &allocationStacksTable()
{
    static AllocationStacksTable *table = new (std::malloc(sizeof(AllocationStacksTable))) AllocationStacksTable{};
    return *table;
}

std::mutex gAllocationStacksMutex;

// Reused for every lookup, so that finding a stack already in the table
// does not allocate.
thread_local AllocationStacksFrames tAllocationStacksLookup;

// The observer. It runs inside the counter's operator new, with the
// counter paused for this thread.
void allocationStacksObserve(std::size_t size)
{
    void *frames[kAllocationStacksMaxFrames];
    const int depth = ::backtrace(frames, kAllocationStacksMaxFrames);
    if (depth <= 0)
    {
        return;
    }
    try
    {
        AllocationStacksFrames &lookup = tAllocationStacksLookup;
        lookup.assign(frames, frames + depth);
        const std::lock_guard<std::mutex> lock{gAllocationStacksMutex};
        AllocationStacksTotals &totals = allocationStacksTable()[lookup];
        ++totals.count;
        totals.bytes += size;
    }
    catch (...)
    {
        // Out of memory for the table. The allocation goes unrecorded, and
        // the totals in the folded files come out short of the counter's.
    }
}

// The counter's and the recorder's own functions, which sit between the
// code that allocated and backtrace.
bool allocationStacksIsRecorderFrame(std::string_view name)
{
    constexpr std::string_view prefixes[] = {
        "mxbench::counted",
        "mxbench::allocationStacks",
        "operator new",
    };
    for (const std::string_view prefix : prefixes)
    {
        if (name.substr(0, prefix.size()) == prefix)
        {
            return true;
        }
    }
    return false;
}

std::string allocationStacksModuleName(const char *path)
{
    if (path == nullptr)
    {
        return "[unknown]";
    }
    const char *slash = std::strrchr(path, '/');
    return slash ? slash + 1 : path;
}

// The main executable's functions, read from its own symbol table. On
// Linux, dladdr only sees the symbols exported for dynamic linking, which
// leaves out every function with internal linkage and every copy of a
// function the compiler specialized. The full table in the executable has
// them all, unless the executable was stripped.
struct AllocationStacksExecutable
{
    struct Function
    {
        // Addresses as linked, before the executable was loaded.
        std::uintptr_t start = 0;
        std::uintptr_t end = 0;
        // Where the mangled name starts in names.
        std::size_t name = 0;
    };

    // What the loader added to the linked addresses.
    std::uintptr_t loadBias = 0;
    // The loaded address ranges, so an address can be checked as belonging
    // to the executable before it is looked up.
    std::vector<std::pair<std::uintptr_t, std::uintptr_t>> loaded;
    // Sorted by start, one per start address.
    std::vector<Function> functions;
    // The symbol table's names, each ending with a zero byte.
    std::string names;
};

#if MXBENCH_ALLOCATION_STACKS_ELF

// dl_iterate_phdr reports the main executable first.
int allocationStacksFindExecutable(dl_phdr_info *info, std::size_t, void *data)
{
    auto &executable = *static_cast<AllocationStacksExecutable *>(data);
    executable.loadBias = info->dlpi_addr;
    for (ElfW(Half) i = 0; i < info->dlpi_phnum; ++i)
    {
        const ElfW(Phdr) &segment = info->dlpi_phdr[i];
        if (segment.p_type == PT_LOAD)
        {
            const std::uintptr_t start = info->dlpi_addr + segment.p_vaddr;
            executable.loaded.emplace_back(start, start + segment.p_memsz);
        }
    }
    return 1;
}

bool allocationStacksReadAt(std::ifstream &file, std::uint64_t offset, void *into, std::uint64_t size)
{
    file.seekg(static_cast<std::streamoff>(offset));
    file.read(static_cast<char *>(into), static_cast<std::streamsize>(size));
    return static_cast<bool>(file);
}

// Reads the function symbols of /proc/self/exe. Leaves functions empty
// when the file cannot be read or has no symbol table, and then every
// lookup falls back to dladdr.
AllocationStacksExecutable allocationStacksReadExecutable()
{
    AllocationStacksExecutable executable;
    ::dl_iterate_phdr(allocationStacksFindExecutable, &executable);

    std::ifstream file{"/proc/self/exe", std::ios::binary};
    Elf64_Ehdr header{};
    if (!allocationStacksReadAt(file, 0, &header, sizeof(header)) ||
        std::memcmp(header.e_ident, ELFMAG, SELFMAG) != 0 || header.e_ident[EI_CLASS] != ELFCLASS64 ||
        header.e_shentsize != sizeof(Elf64_Shdr) || header.e_shoff == 0)
    {
        return executable;
    }
    // With very many sections, the count is kept in the first section
    // header.
    std::uint64_t sectionCount = header.e_shnum;
    if (sectionCount == 0)
    {
        Elf64_Shdr first{};
        if (!allocationStacksReadAt(file, header.e_shoff, &first, sizeof(first)))
        {
            return executable;
        }
        sectionCount = first.sh_size;
    }
    std::vector<Elf64_Shdr> sections(sectionCount);
    if (!allocationStacksReadAt(file, header.e_shoff, sections.data(), sectionCount * sizeof(Elf64_Shdr)))
    {
        return executable;
    }
    const auto symbolTable = std::find_if(sections.begin(), sections.end(),
                                          [](const Elf64_Shdr &section) { return section.sh_type == SHT_SYMTAB; });
    if (symbolTable == sections.end() || symbolTable->sh_link >= sections.size() ||
        symbolTable->sh_entsize != sizeof(Elf64_Sym))
    {
        return executable;
    }
    const Elf64_Shdr &stringTable = sections[symbolTable->sh_link];
    std::vector<Elf64_Sym> symbols(symbolTable->sh_size / sizeof(Elf64_Sym));
    executable.names.resize(stringTable.sh_size);
    if (!allocationStacksReadAt(file, symbolTable->sh_offset, symbols.data(), symbols.size() * sizeof(Elf64_Sym)) ||
        !allocationStacksReadAt(file, stringTable.sh_offset, executable.names.data(), executable.names.size()))
    {
        executable.names.clear();
        return executable;
    }
    // A zero byte at the end, so that a name cut short by a damaged table
    // still ends.
    executable.names.push_back('\0');

    // Global symbols sort ahead of local ones at the same address, so an
    // alias keeps its public name.
    std::vector<std::pair<AllocationStacksExecutable::Function, bool>> found;
    for (const Elf64_Sym &symbol : symbols)
    {
        if (ELF64_ST_TYPE(symbol.st_info) != STT_FUNC || symbol.st_shndx == SHN_UNDEF || symbol.st_value == 0 ||
            symbol.st_size == 0 || symbol.st_name >= executable.names.size())
        {
            continue;
        }
        found.push_back({{symbol.st_value, symbol.st_value + symbol.st_size, symbol.st_name},
                         ELF64_ST_BIND(symbol.st_info) == STB_LOCAL});
    }
    std::sort(found.begin(), found.end(), [](const auto &a, const auto &b) {
        return a.first.start != b.first.start ? a.first.start < b.first.start : a.second < b.second;
    });
    for (const auto &[function, local] : found)
    {
        if (executable.functions.empty() || executable.functions.back().start != function.start)
        {
            executable.functions.push_back(function);
        }
    }
    return executable;
}

// The mangled name of the executable's function that contains address, or
// nullptr when the address is not in the executable or not in a function
// it knows.
const char *allocationStacksExecutableFunction(const AllocationStacksExecutable &executable, std::uintptr_t address)
{
    const bool loaded = std::any_of(executable.loaded.begin(), executable.loaded.end(), [&](const auto &range) {
        return address >= range.first && address < range.second;
    });
    if (!loaded)
    {
        return nullptr;
    }
    const std::uintptr_t linked = address - executable.loadBias;
    auto after = std::upper_bound(executable.functions.begin(), executable.functions.end(), linked,
                                  [](std::uintptr_t value, const auto &function) { return value < function.start; });
    if (after == executable.functions.begin())
    {
        return nullptr;
    }
    const AllocationStacksExecutable::Function &function = *(after - 1);
    if (linked >= function.end)
    {
        return nullptr;
    }
    return executable.names.data() + function.name;
}

#else

AllocationStacksExecutable allocationStacksReadExecutable()
{
    return {};
}

const char *allocationStacksExecutableFunction(const AllocationStacksExecutable &, std::uintptr_t)
{
    return nullptr;
}

#endif

// The name of the function that contains a return address. Symbols only
// name functions that exist in the binary, so a function the compiler
// inlined shows up as the function it was inlined into. That is what runs,
// though, and the profile build keeps frame pointers, so the stacks are
// whole. A function without a symbol gets its module and offset, which stay
// the same from run to run, unlike its address.
std::string allocationStacksSymbolize(const AllocationStacksExecutable &executable, void *returnAddress)
{
    // A return address points after the call, which can be the first
    // instruction of the next function. One byte back is inside the call.
    const auto address = reinterpret_cast<std::uintptr_t>(returnAddress) - 1;
    std::string name;
    if (const char *symbol = allocationStacksExecutableFunction(executable, address))
    {
        name = allocationStacksFunctionName(symbol);
    }
    else
    {
        Dl_info info{};
        if (::dladdr(reinterpret_cast<void *>(address), &info) == 0)
        {
            return "[unknown]";
        }
        if (info.dli_sname != nullptr)
        {
            name = allocationStacksFunctionName(info.dli_sname);
        }
        else
        {
            char offset[32];
            const auto base = reinterpret_cast<std::uintptr_t>(info.dli_fbase);
            std::snprintf(offset, sizeof(offset), "+0x%llx", static_cast<unsigned long long>(address - base));
            name = allocationStacksModuleName(info.dli_fname) + offset;
        }
    }
    // Folded stacks separate frames with ';' and lines with newlines.
    for (char &c : name)
    {
        if (c == ';')
        {
            c = ',';
        }
        else if (c == '\n' || c == '\r')
        {
            c = ' ';
        }
    }
    return name;
}

bool allocationStacksWriteFile(const std::string &path, const std::map<std::string, AllocationStacksTotals> &stacks,
                               bool bytes, std::string &error)
{
    std::ofstream out{path, std::ios::binary};
    for (const auto &[stack, totals] : stacks)
    {
        out << stack << ' ' << (bytes ? totals.bytes : totals.count) << '\n';
    }
    out.flush();
    if (!out)
    {
        error = "could not write '" + path + "'";
        return false;
    }
    return true;
}

bool startAllocationStacks(std::string &)
{
    // glibc's backtrace loads libgcc_s the first time it is called, and
    // that allocates. Called here first, outside any measurement, so the
    // first recorded allocation does not pay for it.
    static const bool warmedUp = [] {
        void *frames[1];
        ::backtrace(frames, 1);
        return true;
    }();
    (void)warmedUp;
    setAllocationObserver(allocationStacksObserve);
    return true;
}

void stopAllocationStacks()
{
    setAllocationObserver(nullptr);
}

bool writeAllocationStacks(const std::string &countPath, const std::string &bytesPath, std::string &error)
{
    // Writing allocates, and nothing here is part of what was measured.
    UncountedAllocations uncounted;

    AllocationStacksTable table;
    {
        const std::lock_guard<std::mutex> lock{gAllocationStacksMutex};
        table.swap(allocationStacksTable());
    }

    // Many stacks share frames, so each address is looked up once. Stacks
    // that differ only by call sites within the same functions come out
    // the same once symbolized, and are added together.
    const AllocationStacksExecutable executable = allocationStacksReadExecutable();
    std::unordered_map<void *, std::string> names;
    std::map<std::string, AllocationStacksTotals> folded;
    std::vector<std::string_view> frames;
    for (const auto &[addresses, totals] : table)
    {
        frames.clear();
        for (void *address : addresses)
        {
            auto found = names.find(address);
            if (found == names.end())
            {
                found = names.emplace(address, allocationStacksSymbolize(executable, address)).first;
            }
            frames.push_back(found->second);
        }

        std::size_t leaf = 0;
        while (leaf < frames.size() && allocationStacksIsRecorderFrame(frames[leaf]))
        {
            ++leaf;
        }
        std::size_t root = frames.size();
        for (std::size_t i = leaf; i < frames.size(); ++i)
        {
            if (frames[i] == "main")
            {
                root = i + 1;
                break;
            }
        }
        const bool truncated = root == frames.size() && addresses.size() == kAllocationStacksMaxFrames;

        std::string line = truncated ? "[truncated]" : "";
        for (std::size_t i = root; i > leaf; --i)
        {
            if (!line.empty())
            {
                line += ';';
            }
            line += frames[i - 1];
        }
        if (line.empty())
        {
            line = "[unknown]";
        }
        AllocationStacksTotals &sum = folded[line];
        sum.count += totals.count;
        sum.bytes += totals.bytes;
    }

    return allocationStacksWriteFile(countPath, folded, false, error) &&
           allocationStacksWriteFile(bytesPath, folded, true, error);
}

#else

bool startAllocationStacks(std::string &error)
{
    error = "allocation stacks need backtrace, dladdr and __cxa_demangle, which this platform does not have";
    return false;
}

void stopAllocationStacks()
{
}

bool writeAllocationStacks(const std::string &, const std::string &, std::string &error)
{
    error = "allocation stacks are not supported on this platform";
    return false;
}

#endif

} // namespace mxbench
