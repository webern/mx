cmake_minimum_required(VERSION 3.13)
project(mx CXX)

# The mx::core C++ typed model: the generated src/private/mx/core (emitted by
# `python3 -m gen gen/cpp/config.toml`, committed) + its hand-written runtime
# + the mx::xml layer that reads and writes XML text (src/private/mx/xml; it
# does not use an XML library unless MX_XML_BACKEND says so), plus the
# corert/unit test binaries.
# See AGENTS.md and docs/ai/design/xml-backend.md.

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(EXECUTABLE_OUTPUT_PATH ${CMAKE_BINARY_DIR})
set(LIBRARY_OUTPUT_PATH ${CMAKE_BINARY_DIR})

# Emscripten disables exception catching by default; mx's internal MX_THROW
# (Throw.h) needs it, so the api boundary can actually catch and convert it.
#
# Emscripten's default wasm stack is 64 KiB. mx's write path is a deep,
# unoptimized (Debug) C++ call chain -- fromScore -> ScoreWriter ->
# PartWriter -> MeasureWriter -> NoteWriter -> NotationsWriter, several of
# which carry their own sizable locals -- and it overflows that default with
# only a little headroom to spare (issue #389 hit this by adding two more
# spanner-writing loops). 1 MiB was measured to leave a comfortable margin
# for further growth in that same call chain.
if(EMSCRIPTEN)
    add_compile_options(-fexceptions)
    add_link_options(-fexceptions -sSTACK_SIZE=1048576)
endif()

# For a test program that reads files of the repository. Under Emscripten a
# program has an empty file system in memory, unless NODERAWFS gives it the files
# of the machine that runs Node. ALLOW_MEMORY_GROWTH lets it use more than the
# 16 MiB it starts with, and EXIT_RUNTIME prints what is still in the output
# buffers when it ends.
function(mx_link_for_node target)
    if(EMSCRIPTEN)
        target_link_options(${target} PRIVATE -sNODERAWFS=1 -sALLOW_MEMORY_GROWTH=1 -sEXIT_RUNTIME=1)
    endif()
endfunction()

option(MX_CORE_DEV "Build the core roundtrip (corert) test binary against the regenerated mx/core." OFF)

option(MX_API "Build the mx::api/mx::impl product library and its tests." ON)

option(MX_COVERAGE "Instrument the build for gcov coverage (GCC/Clang only)." OFF)

option(MX_BENCH "Build mxbench, the performance measurement tool (needs MX_API)." OFF)
if(MX_BENCH AND NOT MX_API)
    message(FATAL_ERROR "MX_BENCH=ON needs MX_API=ON: mxbench measures the mx library.")
endif()

# A plain set() in the project that adds mx wins over the cache variables below,
# such as set(MX_XML_BACKEND pugixml). Without this policy the first configure
# would ignore it. CMake has the policy from 3.21 on; with an older one, set these
# as cache variables.
if(POLICY CMP0126)
    cmake_policy(SET CMP0126 NEW)
endif()

# What mx reads and writes XML text with (docs/ai/design/xml-backend.md).
#   text      mx's own reader and writer. The default. They do not use an XML
#             library, so there is nothing to install and nothing to link.
#   pugixml   your own pugixml, for reading and for writing. It keeps the
#             whole document in memory as a tree, which takes several times as
#             much memory as the text. MX_PUGIXML_TARGET names its CMake
#             target, which must exist before add_subdirectory(mx). mx includes
#             "pugixml.hpp" and uses the pugi namespace.
#   custom    a reader and a writer that you wrote. MX_XML_BACKEND_HEADER is
#             the include path of a header that defines mx::xml::Reader and
#             mx::xml::Writer. They satisfy the XmlReader and XmlWriter
#             concepts (src/private/mx/xml/Concept.h).
#             MX_XML_BACKEND_TARGET is the CMake target that carries that
#             header's include directory, its sources and the XML library it
#             links.
# `vendored` is an old name of the default and means the same as `text`. Build
# trees that were configured with it keep working.
# The test binaries link mx's copy of pugixml (mxpugi) in every mode. They use
# it to look at XML, and give mx::core XML text, so they work in every mode too.
set(MX_XML_BACKEND "text" CACHE STRING
    "What mx reads and writes XML with: text (mx's own reader and writer, no XML library), pugixml (your pugixml target, see MX_PUGIXML_TARGET) or custom (your mx::xml::Reader and mx::xml::Writer, see MX_XML_BACKEND_HEADER and MX_XML_BACKEND_TARGET).")
set_property(CACHE MX_XML_BACKEND PROPERTY STRINGS text pugixml custom)
set(MX_PUGIXML_TARGET "pugixml" CACHE STRING
    "MX_XML_BACKEND=pugixml: the CMake target of your pugixml (upstream pugixml's CMake defines `pugixml`).")
set(MX_XML_BACKEND_HEADER "" CACHE STRING
    "MX_XML_BACKEND=custom: the include path of the header that defines mx::xml::Reader and mx::xml::Writer, as it appears inside the quotes of an #include, e.g. myapp/MxXmlBackend.h.")
set(MX_XML_BACKEND_TARGET "" CACHE STRING
    "MX_XML_BACKEND=custom: the CMake target that provides that header's include directory, its sources and the XML library.")

if(MX_XML_BACKEND STREQUAL "vendored")
    # Only this run uses the new name. The cache keeps the old one, so an older
    # commit of mx can still configure the same build tree.
    message(STATUS "${PROJECT_NAME}: MX_XML_BACKEND=vendored is an old name for text")
    set(MX_XML_BACKEND "text")
endif()

if(MX_XML_BACKEND STREQUAL "text")
    # Nothing to check.
elseif(MX_XML_BACKEND STREQUAL "pugixml")
    if(NOT TARGET "${MX_PUGIXML_TARGET}")
        message(FATAL_ERROR
            "MX_XML_BACKEND=pugixml needs a CMake target for your pugixml, and "
            "MX_PUGIXML_TARGET=\"${MX_PUGIXML_TARGET}\" is not a target. Create it "
            "before add_subdirectory(mx), with FetchContent, find_package(pugixml) "
            "or add_subdirectory on a pugixml checkout, or set MX_PUGIXML_TARGET "
            "to the name of the target you have.")
    endif()
elseif(MX_XML_BACKEND STREQUAL "custom")
    if(NOT MX_XML_BACKEND_HEADER OR NOT MX_XML_BACKEND_TARGET)
        message(FATAL_ERROR
            "MX_XML_BACKEND=custom needs both MX_XML_BACKEND_HEADER (the include "
            "path of the header that defines mx::xml::Reader and mx::xml::Writer) and "
            "MX_XML_BACKEND_TARGET (the CMake target that carries it). "
            "MX_XML_BACKEND_HEADER=\"${MX_XML_BACKEND_HEADER}\" "
            "MX_XML_BACKEND_TARGET=\"${MX_XML_BACKEND_TARGET}\"")
    endif()
    if(NOT TARGET "${MX_XML_BACKEND_TARGET}")
        message(FATAL_ERROR
            "MX_XML_BACKEND=custom: MX_XML_BACKEND_TARGET=\"${MX_XML_BACKEND_TARGET}\" "
            "is not a CMake target. Create it before add_subdirectory(mx).")
    endif()
else()
    message(FATAL_ERROR
        "MX_XML_BACKEND=\"${MX_XML_BACKEND}\" is not one of: text, pugixml, custom.")
endif()
message(STATUS "${PROJECT_NAME}: MX_XML_BACKEND=${MX_XML_BACKEND}")

# Coverage instrumentation. add_compile_options/add_link_options affect every
# target created after this point, so a core-dev + coverage configure only
# instruments the core-dev TUs; nothing else is compiled in that mode. gcovr
# then filters the report to src/private/mx/core/.
if(MX_COVERAGE)
    if(MSVC)
        message(FATAL_ERROR "MX_COVERAGE is not supported with MSVC")
    endif()
    message(STATUS "${PROJECT_NAME}: MX_COVERAGE=ON: building with --coverage")
    add_compile_options(--coverage -O0 -g)
    add_link_options(--coverage)
endif()

set(PRIVATE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/private")
set(PUBLIC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/include")

# mxpugi: pugixml for the test binaries. It is not a part of mx. The tests look
# at XML with it, and compare mx's own reader and writer with it. It is vendored
# at src/private/mxpugi by scripts/vendor_pugixml.py, which renames its namespace
# from `pugi` to `mxpugi`, so that a test binary can link a stock pugixml as
# well. That happens with MX_XML_BACKEND=pugixml.
# It is left out of `all`, so it is only compiled when a test binary needs it.
add_library(mxpugi STATIC EXCLUDE_FROM_ALL ${PRIVATE_DIR}/mxpugi/mxpugi.cpp)
target_include_directories(mxpugi PUBLIC ${PRIVATE_DIR})

# mx_core: the generated C++ typed model plus its hand-written runtime
# (src/private/mx/core) and the mx::xml seam (src/private/mx/xml). The generated
# per-type sources live in src/private/mx/core/generated/ (their own directory,
# so generator-owned code is recognizable at a glance) and arrive via
# sources.cmake (emitted by `python3 -m gen gen/cpp/config.toml`).
set(MX_CORE_RUNTIME_SOURCES
    ${PRIVATE_DIR}/mx/core/Attribution.cpp
    ${PRIVATE_DIR}/mx/core/Attribution.h
    ${PRIVATE_DIR}/mx/core/AttributeSet.h
    ${PRIVATE_DIR}/mx/core/AttributeSlots.cpp
    ${PRIVATE_DIR}/mx/core/AttributeSlots.h
    ${PRIVATE_DIR}/mx/core/Box.h
    ${PRIVATE_DIR}/mx/core/BoxedOptional.h
    ${PRIVATE_DIR}/mx/core/CompactString.cpp
    ${PRIVATE_DIR}/mx/core/CompactString.h
    ${PRIVATE_DIR}/mx/core/Cursor.cpp
    ${PRIVATE_DIR}/mx/core/Cursor.h
    ${PRIVATE_DIR}/mx/core/Decimal.cpp
    ${PRIVATE_DIR}/mx/core/Decimal.h
    ${PRIVATE_DIR}/mx/core/Diagnostic.h
    ${PRIVATE_DIR}/mx/core/Emitter.cpp
    ${PRIVATE_DIR}/mx/core/Emitter.h
    ${PRIVATE_DIR}/mx/core/Error.h
    ${PRIVATE_DIR}/mx/core/IdIntegrity.cpp
    ${PRIVATE_DIR}/mx/core/IdIntegrity.h
    ${PRIVATE_DIR}/mx/core/Language.cpp
    ${PRIVATE_DIR}/mx/core/Language.h
    ${PRIVATE_DIR}/mx/core/Lexical.cpp
    ${PRIVATE_DIR}/mx/core/Lexical.h
    ${PRIVATE_DIR}/mx/core/NameToken.cpp
    ${PRIVATE_DIR}/mx/core/NameToken.h
    ${PRIVATE_DIR}/mx/core/OneOrMore.h
    ${PRIVATE_DIR}/mx/core/OptRef.h
    ${PRIVATE_DIR}/mx/core/Pack.cpp
    ${PRIVATE_DIR}/mx/core/Pack.h
    ${PRIVATE_DIR}/mx/core/PackChoice.h
    ${PRIVATE_DIR}/mx/core/ParseContext.cpp
    ${PRIVATE_DIR}/mx/core/ParseContext.h
    ${PRIVATE_DIR}/mx/core/Result.h
    ${PRIVATE_DIR}/mx/core/SerializeOptions.h
    ${PRIVATE_DIR}/mx/core/Token.cpp
    ${PRIVATE_DIR}/mx/core/Token.h
    ${PRIVATE_DIR}/mx/core/Xml.cpp
    ${PRIVATE_DIR}/mx/core/Xml.h
    ${PRIVATE_DIR}/mx/xml/Backend.h
    ${PRIVATE_DIR}/mx/xml/Concept.h
    ${PRIVATE_DIR}/mx/xml/text/Backend.h
    ${PRIVATE_DIR}/mx/xml/text/TextInput.cpp
    ${PRIVATE_DIR}/mx/xml/text/TextInput.h
    ${PRIVATE_DIR}/mx/xml/text/TextReader.cpp
    ${PRIVATE_DIR}/mx/xml/text/TextReader.h
    ${PRIVATE_DIR}/mx/xml/text/TextWriter.cpp
    ${PRIVATE_DIR}/mx/xml/text/TextWriter.h
    ${PRIVATE_DIR}/mx/xml/text/Utf8.h)
if(MX_XML_BACKEND STREQUAL "pugixml")
    list(APPEND MX_CORE_RUNTIME_SOURCES
        ${PRIVATE_DIR}/mx/xml/pugixml/Backend.h
        ${PRIVATE_DIR}/mx/xml/pugixml/Pugixml.h
        ${PRIVATE_DIR}/mx/xml/pugixml/TreeReader.cpp
        ${PRIVATE_DIR}/mx/xml/pugixml/TreeReader.h
        ${PRIVATE_DIR}/mx/xml/pugixml/TreeWriter.cpp
        ${PRIVATE_DIR}/mx/xml/pugixml/TreeWriter.h)
endif()
set(MX_CORE_GENERATED_SOURCES "")
include(${PRIVATE_DIR}/mx/core/generated/sources.cmake OPTIONAL)

# mx::core::gitSha, captured at BUILD time. A configure-time capture would go
# stale the moment HEAD moved, because an IDE rebuild (Xcode/Ninja/Make) never
# re-runs CMake. So the capture is a build step baked into the project: it
# re-checks git every build and rewrites the TU only when the value changed.
# See cmake/GitSha.cmake. mx_core depends on the target so the file exists
# before it compiles; GENERATED lets CMake accept a path that the first
# configure has not produced yet.
find_package(Git QUIET)
set(MX_GIT_SHA_CPP "${CMAKE_BINARY_DIR}/generated/GitSha.cpp")
add_custom_target(mx_git_sha ALL
    BYPRODUCTS "${MX_GIT_SHA_CPP}"
    COMMAND "${CMAKE_COMMAND}"
        -DGIT_EXECUTABLE=${GIT_EXECUTABLE}
        -DMX_GIT_SHA_SRC_DIR=${CMAKE_CURRENT_SOURCE_DIR}
        -DMX_GIT_SHA_TEMPLATE=${PRIVATE_DIR}/mx/core/Version.cpp.in
        -DMX_GIT_SHA_OUT=${MX_GIT_SHA_CPP}
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/GitSha.cmake"
    COMMENT "Capturing MX git SHA"
    VERBATIM)
set_source_files_properties("${MX_GIT_SHA_CPP}" PROPERTIES GENERATED TRUE)

add_library(mx_core STATIC
    ${MX_CORE_RUNTIME_SOURCES} ${MX_CORE_GENERATED_SOURCES} ${MX_GIT_SHA_CPP})
add_dependencies(mx_core mx_git_sha)
target_include_directories(mx_core PUBLIC ${PRIVATE_DIR})
target_compile_features(mx_core PUBLIC cxx_std_20)

# The backend chosen above. Nothing is needed for `text`. The link and the
# definitions are PUBLIC because mx::core's headers include mx/xml/Backend.h, so
# everything that compiles against mx_core (the mx library, the tests, a
# consumer) has to see the same backend.
if(MX_XML_BACKEND STREQUAL "pugixml")
    target_link_libraries(mx_core PUBLIC ${MX_PUGIXML_TARGET})
    target_compile_definitions(mx_core PUBLIC
        "MX_XML_BACKEND_HEADER=\"mx/xml/pugixml/Backend.h\""
        MX_XML_PUGI_NAMESPACE=pugi
        "MX_XML_PUGI_HEADER=\"pugixml.hpp\"")
elseif(MX_XML_BACKEND STREQUAL "custom")
    target_link_libraries(mx_core PUBLIC ${MX_XML_BACKEND_TARGET})
    target_compile_definitions(mx_core PUBLIC
        "MX_XML_BACKEND_HEADER=\"${MX_XML_BACKEND_HEADER}\"")
endif()

# TreeWriterTest.cpp and XmlWriterParityTest.cpp test the writer of the pugixml
# backend. mx_core only has that writer with MX_XML_BACKEND=pugixml. In the other
# modes the test binaries compile it themselves, against mxpugi.
set(SRC_MXTEST_TREE_WRITER "")
if(NOT MX_XML_BACKEND STREQUAL "pugixml")
    set(SRC_MXTEST_TREE_WRITER
        ${PRIVATE_DIR}/mx/xml/pugixml/TreeWriter.cpp
        ${PRIVATE_DIR}/mx/xml/pugixml/TreeWriter.h)
endif()

# mx_core unit tests (clamping, factories, structural value shapes,
# grammar-shape tests). Only built once the generator has emitted (the
# tests exercise generated types).
if(MX_CORE_GENERATED_SOURCES)
    file(GLOB_RECURSE SRC_MXTEST_CORE ${PRIVATE_DIR}/mxtest/core/*.cpp ${PRIVATE_DIR}/mxtest/core/*.h)
    file(GLOB_RECURSE SRC_CPUL_CORE ${PRIVATE_DIR}/cpul/*.cpp ${PRIVATE_DIR}/cpul/*.h)
    add_executable(mxtest-core ${SRC_MXTEST_CORE} ${SRC_MXTEST_TREE_WRITER} ${SRC_CPUL_CORE})
    target_include_directories(mxtest-core PRIVATE ${PRIVATE_DIR})
    target_link_libraries(mxtest-core mx_core mxpugi)
    mx_link_for_node(mxtest-core)
endif()

if(MX_CORE_DEV)

    # corert: round-trips each data/ file through mx::core and compares
    # against a normalized, fixup-adjusted form of the input. The harness
    # does its own DOM work with mxpugi (linked here on purpose, whatever
    # MX_XML_BACKEND says) and hands mx::core XML text, the way a consumer
    # with a different XML backend would. A few chosen files run once more
    # from their bytes on disk.
    # Fixer applies .fixup.xml sidecars; cpul is the Catch test runner
    # (main); the import/ helpers normalize whitespace, decimals,
    # comma-separated-text spacing, and attribute order.
    file(GLOB_RECURSE SRC_CORERT ${PRIVATE_DIR}/mxtest/corert/*.cpp ${PRIVATE_DIR}/mxtest/corert/*.h)
    file(GLOB_RECURSE SRC_CPUL   ${PRIVATE_DIR}/cpul/*.cpp ${PRIVATE_DIR}/cpul/*.h)
    set(SRC_CORERT_HELPERS
        ${PRIVATE_DIR}/mxtest/import/Normalize.cpp
        ${PRIVATE_DIR}/mxtest/import/Normalize.h
        ${PRIVATE_DIR}/mxtest/import/DecimalFields.h
        ${PRIVATE_DIR}/mxtest/import/CommaSeparatedFields.h)

    # PathRoot.h hands the corert file walker the repo root at configure time.
    file(WRITE ${PRIVATE_DIR}/mxtest/file/PathRoot.h
"// Auto-generated by CMake.
#pragma once
#ifndef MX_REPO_ROOT_PATH
#define MX_REPO_ROOT_PATH \"${CMAKE_CURRENT_SOURCE_DIR}\"
#endif
")

    find_package(Threads)
    add_executable(mxtest-core-dev
        ${SRC_CORERT} ${SRC_CORERT_HELPERS} ${SRC_CPUL})
    target_include_directories(mxtest-core-dev PRIVATE ${PRIVATE_DIR})
    target_link_libraries(mxtest-core-dev mx_core mxpugi ${CMAKE_THREAD_LIBS_INIT})

endif()


if(MX_API)

    message(STATUS "${PROJECT_NAME}: MX_API=ON: building mx::api/mx::impl")

    # PathRoot.h hands the api-test file walker the repo root at configure time.
    file(WRITE ${PRIVATE_DIR}/mxtest/file/PathRoot.h
"// Auto-generated by CMake.
#pragma once
#ifndef MX_REPO_ROOT_PATH
#define MX_REPO_ROOT_PATH \"${CMAKE_CURRENT_SOURCE_DIR}\"
#endif
")

    file(GLOB_RECURSE HEADERS_MX_API ${PUBLIC_DIR}/mx/api/*.h)
    file(GLOB_RECURSE SRC_MX_API ${PRIVATE_DIR}/mx/api/*.cpp ${PRIVATE_DIR}/mx/api/*.h)
    file(GLOB_RECURSE SRC_MX_IMPL ${PRIVATE_DIR}/mx/impl/*.cpp ${PRIVATE_DIR}/mx/impl/*.h)
    file(GLOB_RECURSE SRC_MX_UTILITY ${PRIVATE_DIR}/mx/utility/*.cpp ${PRIVATE_DIR}/mx/utility/*.h)

    add_library(mx STATIC ${HEADERS_MX_API} ${SRC_MX_API} ${SRC_MX_IMPL} ${SRC_MX_UTILITY})
    target_include_directories(mx PRIVATE ${PRIVATE_DIR})
    target_include_directories(mx PUBLIC $<BUILD_INTERFACE:${PUBLIC_DIR}>)
    target_link_libraries(mx PUBLIC mx_core)

    # The api/impl suites plus the harness infrastructure they depend on
    # (file, control, and the api import harness).
    file(GLOB_RECURSE SRC_MXTEST_API ${PRIVATE_DIR}/mxtest/api/*.cpp ${PRIVATE_DIR}/mxtest/api/*.h)
    # CorpusRoundtripMain.cpp has its own main(); it is a separate binary.
    list(FILTER SRC_MXTEST_API EXCLUDE REGEX "/mxtest/api/CorpusRoundtripMain\\.cpp")
    file(GLOB_RECURSE SRC_MXTEST_CONTROL ${PRIVATE_DIR}/mxtest/control/*.cpp ${PRIVATE_DIR}/mxtest/control/*.h)
    file(GLOB_RECURSE SRC_MXTEST_FILE ${PRIVATE_DIR}/mxtest/file/*.cpp ${PRIVATE_DIR}/mxtest/file/*.h)
    file(GLOB_RECURSE SRC_MXTEST_IMPL ${PRIVATE_DIR}/mxtest/impl/*.cpp ${PRIVATE_DIR}/mxtest/impl/*.h)
    file(GLOB_RECURSE SRC_MXTEST_IMPORT ${PRIVATE_DIR}/mxtest/import/*.cpp ${PRIVATE_DIR}/mxtest/import/*.h)
    file(GLOB_RECURSE SRC_MXTEST_XMLREAD ${PRIVATE_DIR}/mxtest/xmlread/*.cpp ${PRIVATE_DIR}/mxtest/xmlread/*.h)
    file(GLOB_RECURSE SRC_CPUL_API ${PRIVATE_DIR}/cpul/*.cpp ${PRIVATE_DIR}/cpul/*.h)
    # The round-trip comparison pieces that the unit tests exercise directly.
    # mxtest/apiroundtrip holds normalizations that only the mx::api round-trip harness uses; the
    # core round-trip does not.
    set(SRC_MXTEST_COMPARE
        ${PRIVATE_DIR}/mxtest/corert/Compare.cpp
        ${PRIVATE_DIR}/mxtest/corert/Compare.h
        ${PRIVATE_DIR}/mxtest/apiroundtrip/MovablePlacement.cpp
        ${PRIVATE_DIR}/mxtest/apiroundtrip/MovablePlacement.h
        ${PRIVATE_DIR}/mxtest/apiroundtrip/Divisions.cpp
        ${PRIVATE_DIR}/mxtest/apiroundtrip/Divisions.h
        ${PRIVATE_DIR}/mxtest/apiroundtrip/NotationsOrder.cpp
        ${PRIVATE_DIR}/mxtest/apiroundtrip/NotationsOrder.h
        ${PRIVATE_DIR}/mxtest/apiroundtrip/StaffLayoutNumber.cpp
        ${PRIVATE_DIR}/mxtest/apiroundtrip/StaffLayoutNumber.h
        ${PRIVATE_DIR}/mxtest/apiroundtrip/SystemBreaks.cpp
        ${PRIVATE_DIR}/mxtest/apiroundtrip/SystemBreaks.h)
    # mxbench's generated score. WriteBytesTest.cpp checks what mx writes for it, so that CI does
    # too: CI does not build mxbench.
    set(SRC_MXTEST_GENERATED_SCORE
        ${PRIVATE_DIR}/mxbench/GeneratedScore.cpp
        ${PRIVATE_DIR}/mxbench/GeneratedScore.h)

    find_package(Threads)
    add_executable(mxtest
        ${SRC_MXTEST_API}
        ${SRC_MXTEST_CONTROL}
        ${SRC_MXTEST_FILE}
        ${SRC_MXTEST_IMPL}
        ${SRC_MXTEST_IMPORT}
        ${SRC_MXTEST_XMLREAD}
        ${SRC_MXTEST_COMPARE}
        ${SRC_MXTEST_GENERATED_SCORE}
        ${SRC_MXTEST_TREE_WRITER}
        ${SRC_CPUL_API})
    target_include_directories(mxtest PRIVATE ${PRIVATE_DIR})
    target_link_libraries(mxtest mx mxpugi ${CMAKE_THREAD_LIBS_INIT})

    # api-only example programs.
    add_executable(mxread ${PRIVATE_DIR}/mx/examples/Read.cpp)
    add_executable(mxwrite ${PRIVATE_DIR}/mx/examples/Write.cpp)
    add_executable(mxhide ${PRIVATE_DIR}/mx/examples/Hide.cpp)
    add_executable(mxiteratenotesandtiming ${PRIVATE_DIR}/mx/examples/IterateNotesAndTiming.cpp)
    target_link_libraries(mxread mx ${CMAKE_THREAD_LIBS_INIT})
    target_link_libraries(mxwrite mx ${CMAKE_THREAD_LIBS_INIT})
    target_link_libraries(mxhide mx ${CMAKE_THREAD_LIBS_INIT})
    target_link_libraries(mxiteratenotesandtiming mx ${CMAKE_THREAD_LIBS_INIT})

    # Corpus api roundtrip harness.
    # Regression mode (CI): mxtest-api-roundtrip regression <dataRoot> <baselineFile>
    # Discovery mode (manual): mxtest-api-roundtrip discovery <dataRoot>
    # Write mode (CI): mxtest-api-roundtrip write <dataRoot> <outDir>
    add_executable(mxtest-api-roundtrip
        ${PRIVATE_DIR}/mxtest/api/CorpusRoundtripMain.cpp
        ${PRIVATE_DIR}/mxtest/apiroundtrip/MovablePlacement.cpp
        ${PRIVATE_DIR}/mxtest/apiroundtrip/MovablePlacement.h
        ${PRIVATE_DIR}/mxtest/apiroundtrip/Divisions.cpp
        ${PRIVATE_DIR}/mxtest/apiroundtrip/Divisions.h
        ${PRIVATE_DIR}/mxtest/apiroundtrip/NotationsOrder.cpp
        ${PRIVATE_DIR}/mxtest/apiroundtrip/NotationsOrder.h
        ${PRIVATE_DIR}/mxtest/apiroundtrip/StaffLayoutNumber.cpp
        ${PRIVATE_DIR}/mxtest/apiroundtrip/StaffLayoutNumber.h
        ${PRIVATE_DIR}/mxtest/apiroundtrip/SystemBreaks.cpp
        ${PRIVATE_DIR}/mxtest/apiroundtrip/SystemBreaks.h
        ${PRIVATE_DIR}/mxtest/corert/Compare.cpp
        ${PRIVATE_DIR}/mxtest/corert/Compare.h
        ${PRIVATE_DIR}/mxtest/corert/Fixer.cpp
        ${PRIVATE_DIR}/mxtest/corert/Fixer.h
        ${PRIVATE_DIR}/mxtest/import/Normalize.cpp
        ${PRIVATE_DIR}/mxtest/import/Normalize.h
        ${PRIVATE_DIR}/mxtest/import/DecimalFields.h
        ${PRIVATE_DIR}/mxtest/import/CommaSeparatedFields.h)
    target_include_directories(mxtest-api-roundtrip PRIVATE ${PRIVATE_DIR})
    target_link_libraries(mxtest-api-roundtrip mx mxpugi ${CMAKE_THREAD_LIBS_INIT})
    mx_link_for_node(mxtest-api-roundtrip)

endif()


# mxbench: measures what each step of reading and writing allocates, and how
# long it takes (docs/ai/design/mxbench.md). It replaces the global operator
# new and delete in its own executable, so the mx library is not changed.
# ENABLE_EXPORTS links with -rdynamic on Linux, so that dladdr can still name
# mxbench's exported functions in allocation stacks when the binary is
# stripped. An unstripped binary's names come from its own symbol table.
if(MX_BENCH)
    message(STATUS "${PROJECT_NAME}: MX_BENCH=ON: building mxbench")
    file(GLOB SRC_MXBENCH ${PRIVATE_DIR}/mxbench/*.cpp ${PRIVATE_DIR}/mxbench/*.h)
    add_executable(mxbench ${SRC_MXBENCH})
    target_include_directories(mxbench PRIVATE ${PRIVATE_DIR})
    target_compile_definitions(mxbench PRIVATE
        "MXBENCH_XML_BACKEND=\"${MX_XML_BACKEND}\""
        "MXBENCH_BUILD_TYPE=\"$<CONFIG>\"")
    target_link_libraries(mxbench mx ${CMAKE_DL_LIBS})
    set_target_properties(mxbench PROPERTIES ENABLE_EXPORTS ON)
endif()
