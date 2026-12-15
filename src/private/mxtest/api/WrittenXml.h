// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#pragma once

#include "mxpugi/mxpugi.hpp"

#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace mxtest
{
// Answers questions about the elements of a MusicXML document that mx wrote. It parses the document,
// so a test that uses it does not depend on indentation, on the order of attributes, or on whether an
// empty element is written as <x /> or <x/>. WriteBytesTest.cpp checks those.
class WrittenXml
{
  public:
    using Attributes = std::map<std::string, std::string>;

    // Throws when xml cannot be parsed, so that a check that an element is absent cannot pass
    // because there is no document.
    explicit WrittenXml(const std::string &xml)
    {
        // Whitespace that is the whole content of an element is kept, because then it is text. Other
        // whitespace between tags is indentation.
        const unsigned int options = mxpugi::parse_default | mxpugi::parse_ws_pcdata_single;
        const auto result = myDocument.load_buffer(xml.data(), xml.size(), options);
        if (!result)
        {
            throw std::runtime_error{std::string{"WrittenXml: the document does not parse: "} + result.description()};
        }
        collect(myDocument);
    }

    // The number of elements that have this name and exactly these attributes, and that do not have
    // text or child elements.
    int countEmpty(const std::string &name, const Attributes &attributes = {}) const
    {
        int count = 0;
        for (const auto &element : myElements)
        {
            if (matches(element, name, attributes) && isEmpty(element))
            {
                ++count;
            }
        }
        return count;
    }

    // Where the first element that countEmpty would count stands among all of the elements of the
    // document, in the order of their start tags.
    std::optional<size_t> findEmpty(const std::string &name, const Attributes &attributes = {}) const
    {
        for (size_t i = 0; i < myElements.size(); ++i)
        {
            if (matches(myElements[i], name, attributes) && isEmpty(myElements[i]))
            {
                return i;
            }
        }
        return std::nullopt;
    }

    // Like findEmpty, for the first element with this name and exactly these attributes, whatever it
    // contains.
    std::optional<size_t> find(const std::string &name, const Attributes &attributes = {}) const
    {
        for (size_t i = 0; i < myElements.size(); ++i)
        {
            if (matches(myElements[i], name, attributes))
            {
                return i;
            }
        }
        return std::nullopt;
    }

    // Like findEmpty, for the first element with this name and exactly these attributes whose only
    // content is this text.
    std::optional<size_t> findWithText(const std::string &name, const Attributes &attributes,
                                       const std::string &text) const
    {
        for (size_t i = 0; i < myElements.size(); ++i)
        {
            const auto child = myElements[i].first_child();
            if (matches(myElements[i], name, attributes) && child && child == myElements[i].last_child() &&
                child.type() == mxpugi::node_pcdata && child.value() == text)
            {
                return i;
            }
        }
        return std::nullopt;
    }

    // True when the document has one element with this name, and its only content is one element named
    // childName that is empty and does not have attributes.
    bool holdsOnlyOneEmpty(const std::string &name, const std::string &childName) const
    {
        std::vector<mxpugi::xml_node> found;
        for (const auto &element : myElements)
        {
            if (element.name() == name)
            {
                found.push_back(element);
            }
        }
        if (found.size() != 1)
        {
            return false;
        }
        const auto child = found.front().first_child();
        return child && child == found.front().last_child() && matches(child, childName, {}) && isEmpty(child);
    }

  private:
    mxpugi::xml_document myDocument;
    std::vector<mxpugi::xml_node> myElements;

    void collect(const mxpugi::xml_node &parent)
    {
        for (const auto &child : parent.children())
        {
            if (child.type() == mxpugi::node_element)
            {
                myElements.push_back(child);
                collect(child);
            }
        }
    }

    static bool matches(const mxpugi::xml_node &element, const std::string &name, const Attributes &attributes)
    {
        if (element.name() != name)
        {
            return false;
        }
        // The count is compared too, because the map keeps only one of two attributes with the same
        // name.
        Attributes actual;
        size_t count = 0;
        for (const auto &attribute : element.attributes())
        {
            actual.emplace(attribute.name(), attribute.value());
            ++count;
        }
        return count == attributes.size() && actual == attributes;
    }

    static bool isEmpty(const mxpugi::xml_node &element)
    {
        return !element.first_child();
    }
};
} // namespace mxtest
