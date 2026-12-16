// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// What only the pugixml backend's writer does. XmlWriterTest covers what every
// writer has to do.

#include "cpul/cpulTestHarness.h"

#include "mx/xml/Concept.h"
#include "mx/xml/pugixml/Pugixml.h"
#include "mx/xml/pugixml/TreeWriter.h"

#include <cstddef>
#include <functional>
#include <new>
#include <sstream>
#include <string>

using mx::xml::TreeWriter;
using mx::xml::WriteOptions;

// While one of these exists, pugixml cannot allocate memory.
class TreeWriterTestOutOfMemory
{
  public:
    TreeWriterTestOutOfMemory()
        : m_allocate{mx::xml::pugixml_ns::get_memory_allocation_function()},
          m_free{mx::xml::pugixml_ns::get_memory_deallocation_function()}
    {
        mx::xml::pugixml_ns::set_memory_management_functions([](std::size_t) -> void * { return nullptr; }, m_free);
    }

    ~TreeWriterTestOutOfMemory()
    {
        mx::xml::pugixml_ns::set_memory_management_functions(m_allocate, m_free);
    }

    TreeWriterTestOutOfMemory(const TreeWriterTestOutOfMemory &) = delete;
    TreeWriterTestOutOfMemory &operator=(const TreeWriterTestOutOfMemory &) = delete;

  private:
    const mx::xml::pugixml_ns::allocation_function m_allocate;
    const mx::xml::pugixml_ns::deallocation_function m_free;
};

// True when `call` throws std::bad_alloc, in an element that is already open.
// The call is repeated up to `times` times.
inline bool treeWriterTestThrows(int times, const std::function<void(TreeWriter &)> &call)
{
    std::ostringstream out;
    TreeWriter writer{out, WriteOptions{}};
    writer.startElement("root");
    const TreeWriterTestOutOfMemory outOfMemory;
    try
    {
        for (int i = 0; i < times; ++i)
        {
            call(writer);
        }
    }
    catch (const std::bad_alloc &)
    {
        return true;
    }
    return false;
}

TEST(ThrowsWhenPugixmlIsOutOfMemory, TreeWriter)
{
    // pugixml reserves memory in pages. Small pieces still fit into the page it
    // has, so it takes many of them to run out.
    const int many = 100000;
    CHECK(treeWriterTestThrows(many, [](TreeWriter &writer) { writer.startElement("child"); }));
    CHECK(treeWriterTestThrows(many, [](TreeWriter &writer) { writer.attribute("name", ""); }));

    // A string that is longer than a page fails at once, while the element or
    // attribute that it belongs to still fits.
    const std::string tooLong(many, 'x');
    CHECK(treeWriterTestThrows(1, [&tooLong](TreeWriter &writer) { writer.startElement(tooLong.c_str()); }));
    CHECK(treeWriterTestThrows(1, [&tooLong](TreeWriter &writer) { writer.attribute(tooLong.c_str(), ""); }));
    CHECK(treeWriterTestThrows(1, [&tooLong](TreeWriter &writer) { writer.attribute("name", tooLong); }));
    CHECK(treeWriterTestThrows(1, [&tooLong](TreeWriter &writer) { writer.text(tooLong); }));
}
