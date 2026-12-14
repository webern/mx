// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxbench/Profile.h"

#include <charconv>
#include <iostream>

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

int runProfile(const ProfileOptions &)
{
    std::cerr << "mxbench profile: not implemented yet\n";
    return 2;
}

} // namespace mxbench
