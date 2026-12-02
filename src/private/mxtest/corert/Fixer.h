// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mxpugi/mxpugi.hpp"

#include <string>
#include <vector>

namespace mxtest
{
namespace corert
{

// One substitution rule deserialized from a `<replace>` child in a
// `.fixup.xml` sidecar. A rule matches when both `name` and `value` are
// exact-equal to the node being visited.
struct Fixup
{
    enum class Type
    {
        Element,
        Attribute,
    };

    Type type = Type::Element;
    std::string name;
    std::string value;
    std::string replacementValue;
};

// One removal rule deserialized from a `<remove>` child in a `.fixup.xml`
// sidecar: delete every child element `name` of each `parent` element that
// also has a child named `whenChild`. mx skips such elements on import
// (`[import.skip-elements]`), so the expected side must drop them too.
struct Removal
{
    std::string name;
    std::string parent;
    std::string whenChild;
};

// Loads a `.fixup.xml` sidecar (if any) for a given input file and applies
// its substitution and removal rules to the *expected* document before the round-trip
// comparison (see data/README.md). mx clamps out-of-bounds values on
// import; the sidecar patches the expected tree to match the clamped
// output. Operations other than `<replace>` and `<remove>` are skipped, not errors, so a
// sidecar written for a richer harness leaves this one green.
class Fixer
{
  public:
    explicit Fixer(const std::string &inputFilePath);

    bool hasFixups() const
    {
        return !myFixups.empty() || !myRemovals.empty();
    }

    void applyToExpected(mxpugi::xml_document &expected) const;

  private:
    std::vector<Fixup> myFixups;
    std::vector<Removal> myRemovals;
};

} // namespace corert
} // namespace mxtest
