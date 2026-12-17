# mx build/check driver.
# ============================================================================
#
# The generated mx::core C++ model lives in src/private/mx/core/generated
# (emitted by `make gen-cpp`, committed). MX_TOOLCHAIN picks where the
# targets run:
#
#   docker (default)  Build the `mx-sdk` image once and run the same
#                     make target inside it.
#   native            Run the tools directly on this machine. The mx-sdk
#                     image sets this, and so does the macOS CI job, which has
#                     no Docker. You need the host tools a target uses.
#
# MX_RUNNING_IN_DOCKER is the old name for native mode and still works.
# Requires CMake >= 3.13.
#
# ============================================================================

ifneq ($(MX_RUNNING_IN_DOCKER),)
MX_TOOLCHAIN := native
endif
MX_TOOLCHAIN ?= docker
ifneq ($(MX_TOOLCHAIN),docker)
ifneq ($(MX_TOOLCHAIN),native)
$(error MX_TOOLCHAIN must be docker or native, not '$(MX_TOOLCHAIN)')
endif
endif

CMAKE      ?= cmake
DOCKER     ?= docker
BUILD_TYPE ?= Debug
BUILD_ROOT := build
JOBS       ?= $(shell nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)

# Tool names. Each prefers the version in the mx-sdk image and falls back to
# the plain name, so native mode works on a machine that has only the plain
# one. gcov must match the compiler: gcov-14 goes with g++-14.
CLANG_FORMAT ?= $(if $(shell command -v clang-format-18 2>/dev/null),clang-format-18,clang-format)
GCOV         ?= $(if $(shell command -v gcov-14 2>/dev/null),gcov-14,gcov)

# Coverage report output.
COV_DIR := data/testOutput/coverage

# gen-quality / gen-lint: static analysis of the gen/ generator. The floors are
# the CI gate -- a build fails below them; ratchet them upward as the generator
# improves. gen-quality scores design (size + complexity); gen-lint enforces
# genuine lint defects. QUALITY_REQS lists the analyzers at exact versions. They run from
# the Python venv at QUALITY_VENV. The mx-sdk image has its own venv and sets
# QUALITY_VENV to it. Natively, `make quality-venv` builds one under build/.
# GEN_PY is every .py under gen/ except the measurer itself.
QUALITY_VENV      ?= $(CURDIR)/$(BUILD_ROOT)/quality-venv
QUALITY_REQS      := gen/requirements-quality.txt
QUALITY_DIR       := data/testOutput/gen-quality
GEN_PY            := $(shell find gen -name '*.py' ! -name quality.py | sort)
GEN_QUALITY_FLOOR ?= 84.5
GEN_LINT_FLOOR    ?= 9.29

# deslag, a Rust CLI that lints prose (deslag.toml picks the files). fmt-check
# runs it. The version is set once, in the
# Dockerfile. The mx-sdk image installs it and sets DESLAG to it. Natively,
# `make deslag` installs it under build/ with a cargo home of its own, so it
# does not use or change the deslag or the cargo home in your home directory.
DESLAG_VERSION := $(shell sed -n 's/^ARG DESLAG_VERSION=//p' Dockerfile)
DESLAG_HOME    := $(CURDIR)/$(BUILD_ROOT)/cargo-home
DESLAG         ?= $(DESLAG_HOME)/bin/deslag

# mxbench, the performance measurement tool (docs/ai/design/mxbench.md). It
# builds in Release under build/bench/. Profiles use a separate RelWithDebInfo
# build with frame pointers, so call stacks can be walked. BASE is the ref
# bench-compare measures against, STEP and FILE pick what bench-heap,
# bench-cpu and bench-instructions profile, and SUDO=1 runs mxbench as root,
# which macOS needs for instruction counts and bench-cpu may need for perf on
# Linux. ARGS go to mxbench and COMPARE_ARGS to scripts/bench.py compare.
BENCH_DIR          := $(BUILD_ROOT)/bench
BENCH_BUILD        := $(BENCH_DIR)/release
BENCH_BIN          := $(BENCH_BUILD)/mxbench
BENCH_PROFILE_BUILD := $(BENCH_DIR)/profile-build
BENCH_PROFILE_BIN  := $(BENCH_PROFILE_BUILD)/mxbench
BENCH_PROFILE_OUT  := $(BENCH_DIR)/profile
BENCH_BASE_SRC     := $(BENCH_DIR)/base-src
BENCH_BASE_BUILD   := $(BENCH_DIR)/base
BENCH_SET          := src/private/mxbench/bench-set.txt
BENCH_RESULTS      := $(BENCH_DIR)/results.json
BENCH_BASE_RESULTS := $(BENCH_DIR)/base-results.json
BASE               ?= main
BENCH_SUDO         := $(if $(filter 1,$(SUDO)),sudo,)
BENCH_RUN_ARGS      = --data-dir $(CURDIR)/data --bench-set $(CURDIR)/$(BENCH_SET) --instructions
# mxbench exits with this when it ran but a file or a step failed. It still
# wrote its results, so bench-compare goes on to compare them.
BENCH_EXIT_FAILURES := 3
# The base build's commit, kept next to it: a different BASE starts the base
# build over (see bench-compare).
BENCH_BASE_STAMP   := $(BENCH_BASE_BUILD)/base-sha
# The commit to record in the results, overriding the one mxbench was built
# with. Only the Docker forwarding sets these, because git does not work
# inside the container (see the end of this file); natively the built-in
# commit is right. BENCH_BASE_SHA is the base commit, set together with
# BENCH_BASE_ARCHIVE.
BENCH_COMMIT       ?=
BENCH_BASE_COMMIT  ?=
BENCH_BASE_SHA     ?=
BENCH_COMMIT_ARG    = $(if $(BENCH_COMMIT),--commit '$(BENCH_COMMIT)')
BENCH_BASE_COMMIT_ARG = $(if $(BENCH_BASE_COMMIT),--commit '$(BENCH_BASE_COMMIT)')
BENCH_PROFILE_ARGS  = --step '$(STEP)' --file '$(FILE)' --data-dir $(CURDIR)/data

# AddressSanitizer and UndefinedBehaviorSanitizer, for the fuzzer and for
# core-unit-sanitize. Without the second flag, undefined behavior is only
# printed, and the program goes on and can still succeed.
SANITIZERS := -fsanitize=address,undefined -fno-sanitize-recover=all

# The fuzzer of mx's XML reader (src/private/mxtest/fuzz). FUZZ_SECONDS is
# how long `make fuzz` looks for failures. FUZZ_CXX is a Clang that has
# libFuzzer. FILE is the document that `make fuzz-replay` reads.
FUZZ_DIR     := $(BUILD_ROOT)/fuzz
FUZZ_SECONDS ?= 60
FUZZ_CXX     ?= clang++
FUZZ_FLAGS   := -std=c++20 -g -O1 -fno-omit-frame-pointer \
	$(SANITIZERS) -Isrc/private
FUZZ_SOURCES := src/private/mxtest/fuzz/mxfuzz.cpp src/private/mxpugi/mxpugi.cpp \
	src/private/mx/xml/text/TextInput.cpp src/private/mx/xml/text/TextReader.cpp
# How a document is run. The longest one is 4 KB: every construct of XML fits
# in that, short documents run faster, and a failing one fits in an issue. One
# that takes more than 10 seconds fails, since most take less than a
# millisecond. Memory leaks are not looked for, because Apple's Clang cannot
# do that, and a failure has to show on a Mac too.
FUZZ_MAX_BYTES := 4096
FUZZ_TIMEOUT   := 10
FUZZ_RUN       := $(FUZZ_DIR)/mxfuzz -max_len=$(FUZZ_MAX_BYTES) -timeout=$(FUZZ_TIMEOUT) -detect_leaks=0

# For GitHub Actions. When present, push/pull the Docker layer cache to the
# GitHub Actions cache.
ifneq ($(ACTIONS_RUNTIME_TOKEN),)
DOCKER_CACHE := --cache-from type=gha --cache-to type=gha,mode=max
endif

# Docker SDK image and volumes. Each worktree gets its own build volume, named
# with a hash of its path, so builds in two worktrees cannot clash. The
# compiler caches (ccache, Emscripten, Go) live in one cache volume that every
# worktree shares. Every worktree is mounted at /workspace, so the compile
# commands match and a cache entry from one worktree is a hit in another.
# Deleting a worktree does not lose the cache.
DOCKER_IMAGE        := mx-sdk
DOCKER_VOLUME       ?= mx-build-$(shell printf '%s' '$(CURDIR)' | md5sum 2>/dev/null | cut -c1-8 || printf '%s' '$(CURDIR)' | md5 -q | cut -c1-8)
DOCKER_CACHE_VOLUME ?= mx-cache
DOCKER_STAMP        := $(BUILD_ROOT)/.docker-image-stamp

# Prevent root-owned files on Linux.
UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Linux)
DOCKER_USER := --user $(shell id -u):$(shell id -g)
endif

# DOCKER_MOUNTS is for a target that needs one more host directory inside the
# container (see bench-compare).
DOCKER_RUN = $(DOCKER) run --rm \
	-v $(CURDIR):/workspace \
	-v $(DOCKER_VOLUME):/workspace/build \
	-v $(DOCKER_CACHE_VOLUME):/cache \
	$(DOCKER_MOUNTS) \
	-e JOBS=$(JOBS) \
	$(DOCKER_USER) \
	$(DOCKER_IMAGE)

# Targets that need the toolchain. With MX_TOOLCHAIN=docker each one is
# forwarded into the mx-sdk image (see the end of this file).
DOCKER_TARGETS := \
	test-all symbol-check backend-pugixml-test \
	api-lib api-build api-test api-examples api-roundtrip \
	api-roundtrip-discover api-roundtrip-dump api-roundtrip-classify api-wellformed api-coverage \
	wasm-lib wasm-build wasm-test \
	core-build core-roundtrip-test core-unit core-unit-sanitize core-coverage \
	gen-test audit-test gen-quality gen-lint \
	fmt fmt-check gen gen-cpp gen-go gen-c gen-schema \
	audit audit-force \
	build-go build-c test-go test-c \
	bench bench-compare bench-test bench-set bench-heap bench-cpu bench-instructions \
	cache-stats

# C++ to format. Skip the vendored pugixml (src/private/mxpugi, written by
# scripts/vendor_pugixml.py) and the cpul/Catch test harness.
FIND_CPP := find src \
	-path 'src/private/cpul' -prune -o \
	-name 'mxpugi.cpp' -prune -o \
	-name 'mxpugi.hpp' -prune -o \
	-name 'mxpugiconfig.hpp' -prune -o \
	-type f \( -name '*.cpp' -o -name '*.h' -o -name '*.hpp' \) -print

.DEFAULT_GOAL := help
.PHONY: help doctor sdk vendor-pugixml quality-venv deslag clean clean-docker check-docker docker-volume \
        clean-docker-all bench-build bench-profile-build fuzz fuzz-replay $(DOCKER_TARGETS)

help:
	@echo 'mx targets (see AGENTS.md). They run in the mx-sdk Docker image by default'
	@echo '(MX_TOOLCHAIN=docker). Set MX_TOOLCHAIN=native to run them with the host tools.'
	@echo ''
	@echo '  Everything C++ (the default deep gate, run in CI on Linux):'
	@echo '  make test-all       core-roundtrip-test + core-unit + api-test + api-roundtrip + api-wellformed.'
	@echo '  make symbol-check   Fail if libmx or libmx_core has a symbol of pugixml (CI gate).'
	@echo '  make backend-pugixml-test  Build mx to read and write through a stock pugixml (MX_XML_BACKEND=pugixml) and run the core suites (CI gate).'
	@echo ''
	@echo '  Product surface (mx::api / mx::impl):'
	@echo '  make api-lib             Build the mx static library (MX_API=ON).'
	@echo '  make api-build           Build mx + mxtest + examples + api-roundtrip binary.'
	@echo '  make api-test            Run examples + mxtest suite (api/impl/file/control).'
	@echo '  make api-examples        Build and run all three api example programs.'
	@echo '  make api-roundtrip       Run the corpus api roundtrip in regression mode (CI gate).'
	@echo '  make api-wellformed      Write every corpus file and check that it is well-formed XML (CI gate).'
	@echo '  make api-roundtrip-discover  Run discovery mode over the full corpus (manual only).'
	@echo '  make api-roundtrip-dump      Dump normalized expected/actual XML for failures.'
	@echo '  make api-roundtrip-classify  Classify dumped failures by root cause (Python).'
	@echo '  make api-coverage        Instrumented api/impl/utility build + gcovr report.'
	@echo ''
	@echo '  WebAssembly (mx::api via Emscripten, issue #386):'
	@echo '  make wasm-lib            Build the mx static library for wasm (MX_API=ON, emcmake).'
	@echo '  make wasm-build          wasm-lib plus the examples and the tests that wasm-test runs.'
	@echo '  make wasm-test           Run the examples, the mx::core unit tests and a few api round trips under Node (CI gate).'
	@echo ''
	@echo '  Core substrate (mx::core):'
	@echo '  make core-build          Build mx_core and the corert + unit test binaries.'
	@echo "  make core-roundtrip-test Run the core roundtrip suite. Filter: ARGS='[core-roundtrip] lysuite/*'"
	@echo '  make core-unit           Run the mx::core unit tests (values, shapes, rejection suite).'
	@echo '  make core-unit-sanitize  Run the same tests under AddressSanitizer and UndefinedBehaviorSanitizer (CI gate).'
	@echo '  make core-coverage       Instrumented build, corert + unit suites, gcovr -> $(COV_DIR)/.'
	@echo ''
	@echo '  Generator (gen/):'
	@echo '  make gen-test       Run the generator (parser + IR + plates + press) Python tests.'
	@echo '  make gen            Run the generator for every target (cpp/go/c/schema).'
	@echo '  make gen-cpp        Run the generator for the C++ target (src/private/mx/core/generated).'
	@echo '  make gen-go         Run the generator for the Go target.'
	@echo '  make gen-c          Run the generator for the C target.'
	@echo '  make gen-schema     Run the generator for the JSON Schema target.'
	@echo '  make gen-quality    Score gen/ design quality; fail below the floor.'
	@echo '  make gen-lint       Lint gen/ with pylint; fail below the floor.'
	@echo '  make quality-venv   Native only: build the Python venv gen-quality/gen-lint use, at $(QUALITY_VENV).'
	@echo ''
	@echo '  Feature audit (audit/):'
	@echo '  make audit          Write missing *.features.xml sidecars + rebuild data/corpus.xml.'
	@echo '  make audit-force    Rewrite every *.features.xml sidecar (use after a format change).'
	@echo '  make audit-test     Run the audit tool Python tests (incl. failure classifier).'
	@echo ''
	@echo '  Performance (mxbench, docs/ai/design/mxbench.md):'
	@echo '  make bench          Build mxbench (Release), run it on the bench set, write $(BENCH_RESULTS).'
	@echo '                      SUDO=1 runs it as root, which macOS needs to count instructions.'
	@echo '  make bench-compare BASE=<ref>  Run mxbench at <ref> (default main) and here, print the change.'
	@echo '  make bench-test     Run mxbench selftest and the scripts/bench.py tests.'
	@echo '  make bench-set      Regenerate $(BENCH_SET) from the audit sidecars.'
	@echo '  make bench-heap STEP=<step> FILE=<file>  Flame graphs of one step'"'"'s allocations.'
	@echo '  make bench-cpu STEP=<step> FILE=<file>   Profile one step under samply (macOS) or perf (Linux).'
	@echo '  make bench-instructions [STEP=<step>] [FILE=<file>]  Exact instruction counts under Callgrind.'
	@echo ''
	@echo '  Fuzzing the XML reader (always on this machine, without Docker):'
	@echo '  make fuzz [FUZZ_SECONDS=<n>]   Give made-up documents to TextReader and pugixml for <n> seconds'
	@echo '                      (default 60) and compare. FUZZ_CXX=<path> is a Clang with libFuzzer, which'
	@echo '                      Apple'"'"'s does not have. Failing documents go to $(FUZZ_DIR)/failures/.'
	@echo '  make fuzz-replay FILE=<file>   Compare the two on one document. Any GCC or Clang can do it.'
	@echo ''
	@echo '  Generated Go target:'
	@echo '  make build-go       Build Go corert tests.'
	@echo '  make test-go        Run Go corert tests.'
	@echo ''
	@echo '  Generated C target:'
	@echo '  make build-c        Build C corert test binary.'
	@echo '  make test-c         Run C corert tests.'
	@echo ''
	@echo '  Housekeeping:'
	@echo '  make doctor         Report which targets this machine can run, with Docker or natively.'
	@echo '  make deslag         Native only: install deslag $(DESLAG_VERSION) at $(DESLAG_HOME) (needs cargo). fmt-check runs it.'
	@echo '  make fmt            Format C++ under src/ with clang-format.'
	@echo '  make fmt-check      clang-format and deslag gate (checks formatting and prose; builds nothing).'
	@echo '  make sdk            Build the mx-sdk Docker toolchain image.'
	@echo '  make vendor-pugixml VERSION=x.y  Refresh src/private/mxpugi from a pugixml release (runs on the host).'
	@echo '  make clean          Remove the build/ tree and gen build artifacts.'
	@echo '  make cache-stats    Show ccache statistics (the shared cache volume in Docker mode).'
	@echo '  make clean-docker   Remove this worktree'"'"'s build volume. Keeps the image and the shared cache.'
	@echo '  make clean-docker-all  Remove the mx-sdk image, the shared cache volume, and the'
	@echo '                      build volume of EVERY worktree, not just this one. The other'
	@echo '                      worktrees still work; their next build starts cold.'

# --- Housekeeping -----------------------------------------------------------

# Always runs on the host, in either mode. The tool names come from this file
# so the report checks the same programs the recipes run.
doctor:
	@DOCKER='$(DOCKER)' CMAKE='$(CMAKE)' CLANG_FORMAT='$(CLANG_FORMAT)' GCOV='$(GCOV)' \
		QUALITY_VENV='$(QUALITY_VENV)' DESLAG='$(DESLAG)' sh scripts/doctor.sh

clean:
	rm -rf $(BUILD_ROOT)
	rm -rf gen/test/c/build
	rm -rf gen/test/go/build

# Re-vendor pugixml under the mxpugi namespace. Runs natively: it only needs
# python3 and network access, and it writes source files.
vendor-pugixml:
	@test -n "$(VERSION)" || { echo "usage: make vendor-pugixml VERSION=1.16"; exit 1; }
	python3 -I scripts/vendor_pugixml.py --version $(VERSION) --out src/private/mxpugi

# --- Fuzzing ----------------------------------------------------------------
#
# These two run on the host in either mode. The mx-sdk image has GCC, which
# does not have libFuzzer, and replaying a document needs only a compiler.

# libFuzzer keeps the documents that reach new code in working/ and makes the
# next ones from them. The next run goes on from there. seeds/ has the files of
# the corpus that are not longer than a document may be, to begin with. `find`
# counts their size in blocks of 512 bytes.
#
# -fork runs one process on each core, and -ignore_crashes goes on after a
# failure, so that a known failure does not hide others. The failing documents
# go to found/. fuzz_report.py runs them again, sorts them into failures/, and
# fails when there are any, also when one does not fail a second time. The exit
# status of mxfuzz cannot say that. It is the one of the last process that
# ended, so it can be 0 after another process failed. It is only used when
# nothing was found, to notice when mxfuzz does not run.
fuzz:
	rm -rf $(FUZZ_DIR)/seeds $(FUZZ_DIR)/found $(FUZZ_DIR)/failures
	mkdir -p $(FUZZ_DIR)/working $(FUZZ_DIR)/seeds $(FUZZ_DIR)/found
	$(FUZZ_CXX) $(FUZZ_FLAGS) -fsanitize=fuzzer $(FUZZ_SOURCES) -o $(FUZZ_DIR)/mxfuzz
	find data \( -name '*.xml' -o -name '*.musicxml' \) ! -name '*.features.xml' \
		-size -$(shell expr $(FUZZ_MAX_BYTES) / 512 + 1) | tar -cf - -T - | tar -xf - -C $(FUZZ_DIR)/seeds
	$(FUZZ_RUN) -fork=$(JOBS) -ignore_crashes=1 -max_total_time=$(FUZZ_SECONDS) \
		-dict=src/private/mxtest/fuzz/xml.dict -artifact_prefix=$(FUZZ_DIR)/found/ \
		$(FUZZ_DIR)/working $(FUZZ_DIR)/seeds; \
	status=$$?; \
	python3 -I scripts/fuzz_report.py collect $(FUZZ_DIR)/found $(FUZZ_DIR)/failures -- $(FUZZ_RUN) && exit $$status

fuzz-replay:
	@test -f '$(FILE)' || { echo 'usage: make fuzz-replay FILE=<the document to read>'; exit 1; }
	@mkdir -p $(FUZZ_DIR)
	$(CXX) $(FUZZ_FLAGS) -DMXFUZZ_REPLAY_SECONDS=$(FUZZ_TIMEOUT) $(FUZZ_SOURCES) -o $(FUZZ_DIR)/mxfuzz-replay
	$(FUZZ_DIR)/mxfuzz-replay '$(FILE)'

# Removes only what belongs to this worktree. The stamp goes too, so the next
# run checks the image again.
clean-docker:
	rm -f $(DOCKER_STAMP)
	@if $(DOCKER) volume inspect $(DOCKER_VOLUME) >/dev/null 2>&1; then \
	  $(DOCKER) volume rm $(DOCKER_VOLUME) >/dev/null && echo "Removed volume $(DOCKER_VOLUME)."; \
	else echo "No volume $(DOCKER_VOLUME) to remove."; fi

# Removes everything mx keeps in Docker, for all worktrees. Build volumes are
# matched by name: mx-build plus an 8-character path hash, or plain mx-build
# as CI names it. That also catches volumes left behind by deleted worktrees.
# A volume or image that is still in use is not removed; Docker prints why and
# the rest are removed anyway.
MX_BUILD_VOLUME_PATTERN := ^mx-build(-[0-9a-f]{8})?$$

clean-docker-all:
	rm -f $(DOCKER_STAMP)
	-@for v in $$($(DOCKER) volume ls -q --filter name=mx-build | grep -E '$(MX_BUILD_VOLUME_PATTERN)') \
	          $$($(DOCKER) volume ls -q --filter name=$(DOCKER_CACHE_VOLUME) | grep -Fx '$(DOCKER_CACHE_VOLUME)'); do \
	  $(DOCKER) volume rm "$$v" >/dev/null && echo "Removed volume $$v."; \
	done; true
	-@if $(DOCKER) image inspect $(DOCKER_IMAGE) >/dev/null 2>&1; then \
	  $(DOCKER) rmi $(DOCKER_IMAGE) >/dev/null && echo "Removed image $(DOCKER_IMAGE)."; \
	fi; true

check-docker:
	@command -v $(DOCKER) >/dev/null 2>&1 || \
		{ echo "Docker not found ($(DOCKER)). Install it to use the mx-sdk image:"; \
		  echo "  https://docs.docker.com/get-docker/"; \
		  echo "Or run with the host tools instead:"; \
		  echo "  MX_TOOLCHAIN=native make $(or $(MAKECMDGOALS),<target>)"; \
		  echo "'make doctor' lists which host tools each target needs."; \
		  exit 1; }

# === Toolchain targets ======================================================

ifeq ($(MX_TOOLCHAIN),native)

# ----- MX_TOOLCHAIN=native: run the tools here (also inside the container) --

# Use ccache when it is installed. CMake reads these variables when it first
# configures a build tree. The mx-sdk image and the macOS CI job set them
# already, and a setting from the environment wins. CCACHE_BASEDIR lets
# worktrees at different paths share ccache entries.
ifeq ($(origin CMAKE_CXX_COMPILER_LAUNCHER),undefined)
ifneq ($(shell command -v ccache 2>/dev/null),)
export CMAKE_C_COMPILER_LAUNCHER := ccache
export CMAKE_CXX_COMPILER_LAUNCHER := ccache
endif
endif
CCACHE_BASEDIR ?= $(CURDIR)
export CCACHE_BASEDIR

# All C++ suites: the core substrate (corert + unit) and the api product
# surface (mxtest + examples + corpus round-trip + well-formed output). The
# deep gate; CI runs it on Linux. gen/go/c and the audit tool are separate (see
# their targets).
test-all: core-roundtrip-test core-unit api-test api-roundtrip api-wellformed

# The default build of mx reads and writes XML without an XML library, so that a
# consumer can link any pugixml, or none. This gate reads the archives that the api
# and core-dev builds made and fails when one of them defines or uses a symbol of
# pugixml, in its own namespace (pugi::) or in the one of the copy that the tests
# use (mxpugi::). Two things make sure that the check sees real output: each
# libmx_core.a must have mx::core:: symbols, and at least one libmx_core.a must be
# there.
#
# libmxpugi.a is only for the test binaries. It must not have a pugi::
# symbol, because a test binary can link it and a stock pugixml. `nm -g | c++filt`
# is the same on GNU and Apple toolchains. The check is for the default
# MX_XML_BACKEND=text build, which is what build/api and build/core-dev hold.
# backend-pugixml-test checks a build that uses pugixml.
SYMBOL_CHECK_ARCHIVES := \
	$(BUILD_ROOT)/api/libmx.a \
	$(BUILD_ROOT)/api/libmx_core.a \
	$(BUILD_ROOT)/api/libmxpugi.a \
	$(BUILD_ROOT)/core-dev/libmx_core.a \
	$(BUILD_ROOT)/core-dev/libmxpugi.a

symbol-check:
	@cores=0; status=0; \
	for archive in $(SYMBOL_CHECK_ARCHIVES); do \
	  [ -f "$$archive" ] || continue; \
	  case "$$archive" in */libmx_core.a) cores=$$((cores + 1));; esac; \
	  symbols=$$(nm -g "$$archive" | c++filt); \
	  forbidden='(mx)?pugi::'; \
	  case "$$archive" in */libmxpugi.a) forbidden='pugi::';; esac; \
	  leaked=$$(printf '%s\n' "$$symbols" | grep -E "(^|[^A-Za-z0-9_])$$forbidden" || true); \
	  if [ -n "$$leaked" ]; then \
	    echo "symbol-check: $$archive has symbols of pugixml:"; \
	    printf '%s\n' "$$leaked" | head -n 20; \
	    status=1; \
	    continue; \
	  fi; \
	  case "$$archive" in */libmx_core.a) \
	    if ! printf '%s\n' "$$symbols" | grep 'mx::core::' >/dev/null; then \
	      echo "symbol-check: $$archive does not have an mx::core:: symbol; the check did not see real output"; \
	      status=1; \
	      continue; \
	    fi;; \
	  esac; \
	  echo "symbol-check: $$archive: ok"; \
	done; \
	if [ "$$cores" -eq 0 ]; then \
	  echo "symbol-check: no libmx_core.a found under $(BUILD_ROOT)/api or $(BUILD_ROOT)/core-dev; build first"; exit 1; \
	fi; \
	[ "$$status" -eq 0 ] || exit 1; \
	echo "symbol-check passed: mx does not have a symbol of pugixml."

# mx against a stock pugixml (MX_XML_BACKEND=pugixml). The consumer project
# in cmake/backend-pugixml fetches pugixml 1.16 and adds mx as a
# subdirectory; mx's CMakeLists puts the binaries at the top of that build
# tree. After the core suites, nm proves that mx uses that pugixml: libmx_core.a
# must reference pugi:: and must not have an mxpugi:: symbol. The test binaries
# link mxpugi as well, which is why the archive, not the binaries, is checked.
BACKEND_PUGIXML_DIR := $(BUILD_ROOT)/backend-pugixml

backend-pugixml-test:
	$(CMAKE) -S cmake/backend-pugixml -B $(BACKEND_PUGIXML_DIR) -DCMAKE_BUILD_TYPE=$(BUILD_TYPE)
	$(CMAKE) --build $(BACKEND_PUGIXML_DIR) --parallel $(JOBS)
	$(BACKEND_PUGIXML_DIR)/mxtest-core-dev --allow-running-no-tests $(ARGS)
	$(BACKEND_PUGIXML_DIR)/mxtest-core
	@archive=$(BACKEND_PUGIXML_DIR)/libmx_core.a; \
	symbols=$$(nm -g "$$archive" | c++filt); \
	ours=$$(printf '%s\n' "$$symbols" | grep -c 'mxpugi::' || true); \
	theirs=$$(printf '%s\n' "$$symbols" | grep -cE '(^|[^A-Za-z0-9_])pugi::' || true); \
	if [ "$$ours" -ne 0 ]; then \
	  echo "backend-pugixml-test: $$archive still has $$ours mxpugi:: symbols; the pugixml backend did not take"; exit 1; \
	fi; \
	if [ "$$theirs" -eq 0 ]; then \
	  echo "backend-pugixml-test: $$archive does not reference a pugi:: symbol; the pugixml backend did not take"; exit 1; \
	fi; \
	echo "backend-pugixml-test passed: $$archive references $$theirs pugi:: symbols and 0 mxpugi:: symbols."

api-lib:
	$(CMAKE) -S . -B $(BUILD_ROOT)/api -DCMAKE_BUILD_TYPE=$(BUILD_TYPE) -DMX_API=on
	$(CMAKE) --build $(BUILD_ROOT)/api --target mx --parallel $(JOBS)

api-build: api-lib
	$(CMAKE) --build $(BUILD_ROOT)/api --parallel $(JOBS)

api-test: api-examples
	$(BUILD_ROOT)/api/mxtest $(ARGS)

api-examples: api-build
	$(BUILD_ROOT)/api/mxread
	$(BUILD_ROOT)/api/mxwrite $(BUILD_ROOT)/api/example.musicxml
	$(BUILD_ROOT)/api/mxhide
	@echo 'api-examples: all three examples ran successfully.'

# Corpus api roundtrip -- regression mode (CI gate): every file in the
# baseline must pass; exit non-zero if any fails.
api-roundtrip: api-build
	$(BUILD_ROOT)/api/mxtest-api-roundtrip regression \
		$(CURDIR)/data \
		$(CURDIR)/src/private/mxtest/api/roundtrip-baseline.txt

# Write every corpus file, from the document that was read and from its
# ScoreData, and check the written files with a strict XML parser (CI gate). The
# other suites read the output back with pugixml, which accepts some documents
# that are not XML.
api-wellformed: api-build
	rm -rf $(BUILD_ROOT)/api/written
	$(BUILD_ROOT)/api/mxtest-api-roundtrip write $(CURDIR)/data $(CURDIR)/$(BUILD_ROOT)/api/written
	python3 -I scripts/check_wellformed.py $(BUILD_ROOT)/api/written

# Discovery mode: walk the full corpus and report pass/fail.
# Never a CI gate; use to grow the baseline list (manual commits only).
api-roundtrip-discover: api-build
	$(BUILD_ROOT)/api/mxtest-api-roundtrip discovery $(CURDIR)/data

# Dump normalized expected/actual XML for every failing api round-trip.
# Output goes to build/api/roundtrip-dump/ (build dir, already gitignored).
# Feeds the classifier: make api-roundtrip-dump && make api-roundtrip-classify
api-roundtrip-dump: api-build
	rm -rf $(BUILD_ROOT)/api/roundtrip-dump
	mkdir -p $(BUILD_ROOT)/api/roundtrip-dump
	$(BUILD_ROOT)/api/mxtest-api-roundtrip discovery $(CURDIR)/data \
		--dump $(CURDIR)/$(BUILD_ROOT)/api/roundtrip-dump

# Classify api round-trip failures by root cause.
# Reads the dump produced by api-roundtrip-dump; writes build/api/classified.json.
# Fast (pure Python); kept separate from the slow dump step so classification
# logic can be re-run without re-dumping. Pass DUMP_DIR=path to override.
DUMP_DIR ?= $(BUILD_ROOT)/api/roundtrip-dump
api-roundtrip-classify:
	python3 -m audit classify $(DUMP_DIR) \
		--data $(CURDIR)/data \
		--out $(BUILD_ROOT)/api/classified.json

# Instrumented api coverage: build mx+mxtest with --coverage, run all
# suites, produce gcovr report for src/private/mx/{api,impl,utility}/.
api-coverage:
	@echo "=== build (api, instrumented) ==="
	$(CMAKE) -S . -B $(BUILD_ROOT)/cov-api \
		-DCMAKE_BUILD_TYPE=$(BUILD_TYPE) \
		-DCMAKE_C_COMPILER_LAUNCHER= \
		-DCMAKE_CXX_COMPILER_LAUNCHER= \
		-DMX_API=on \
		-DMX_COVERAGE=on
	$(CMAKE) --build $(BUILD_ROOT)/cov-api --parallel $(JOBS)
	@echo "=== run mxtest + corpus roundtrip ==="
	$(BUILD_ROOT)/cov-api/mxtest
	$(BUILD_ROOT)/cov-api/mxtest-api-roundtrip regression \
		$(CURDIR)/data \
		$(CURDIR)/src/private/mxtest/api/roundtrip-baseline.txt
	@echo "=== gcovr report (src/private/mx/{api,impl,utility}/) ==="
	@mkdir -p $(COV_DIR)/api
	gcovr --root . \
		--gcov-executable '$(GCOV)' \
		--filter 'src/private/mx/api/' \
		--filter 'src/private/mx/impl/' \
		--filter 'src/private/mx/utility/' \
		--print-summary \
		--txt $(COV_DIR)/api/coverage.txt \
		--xml $(COV_DIR)/api/coverage.xml \
		--html-self-contained --html $(COV_DIR)/api/index.html \
		$(BUILD_ROOT)/cov-api | tee $(COV_DIR)/api/summary.txt
	@echo "=== api-coverage written to $(COV_DIR)/api/ ==="

# wasm: mx::api built for Emscripten. ccache wraps emcc via the ambient
# CMAKE_*_COMPILER_LAUNCHER env (Dockerfile), same as every other job.
wasm-lib:
	emcmake $(CMAKE) -S . -B $(BUILD_ROOT)/wasm \
		-DCMAKE_BUILD_TYPE=$(BUILD_TYPE) \
		-DMX_API=on
	emmake $(CMAKE) --build $(BUILD_ROOT)/wasm --target mx --parallel $(JOBS)

wasm-build: wasm-lib
	emmake $(CMAKE) --build $(BUILD_ROOT)/wasm --target mxread mxwrite mxhide mxtest-core mxtest-api-roundtrip --parallel $(JOBS)

# Runs mxread/mxwrite/mxhide under Node, exercising mx::api, not just a compile.
# mxwrite's output path is bare -- Emscripten's MEMFS starts empty, no build/wasm/ dir.
#
# The tests are the ones most likely to find what only goes wrong here, where a
# pointer has 4 bytes. mxtest-core has the mx::core unit tests, with those of the
# storage that manages memory by hand (src/private/mx/core/Pack.h). Then mx::api
# reads and writes a few files. The other suites only run natively, to keep CI
# quick.
wasm-test: wasm-build
	node $(BUILD_ROOT)/wasm/mxread.js
	node $(BUILD_ROOT)/wasm/mxwrite.js example.musicxml
	node $(BUILD_ROOT)/wasm/mxhide.js
	node $(BUILD_ROOT)/wasm/mxtest-core.js
	node $(BUILD_ROOT)/wasm/mxtest-api-roundtrip.js regression $(CURDIR)/data \
		$(CURDIR)/src/private/mxtest/api/wasm-files.txt
	@echo 'wasm-test: the examples and the tests ran successfully under Node (wasm).'

core-build:
	$(CMAKE) -S . -B $(BUILD_ROOT)/core-dev -DCMAKE_BUILD_TYPE=$(BUILD_TYPE) -DMX_CORE_DEV=on
	$(CMAKE) --build $(BUILD_ROOT)/core-dev --parallel $(JOBS)

core-roundtrip-test: core-build
	$(BUILD_ROOT)/core-dev/mxtest-core-dev --allow-running-no-tests $(ARGS)

core-unit: core-build
	$(BUILD_ROOT)/core-dev/mxtest-core $(ARGS)

# The sanitizers stop the tests at a memory error or at undefined behavior that
# would otherwise go unnoticed. On Linux, leaks count as errors too. Only the
# unit tests are built, which keeps this short.
core-unit-sanitize:
	$(CMAKE) -S . -B $(BUILD_ROOT)/core-sanitize -DCMAKE_BUILD_TYPE=$(BUILD_TYPE) -DMX_API=off -DMX_CORE_DEV=on \
		-DCMAKE_CXX_FLAGS='-fno-omit-frame-pointer $(SANITIZERS)'
	$(CMAKE) --build $(BUILD_ROOT)/core-sanitize --target mxtest-core --parallel $(JOBS)
	$(BUILD_ROOT)/core-sanitize/mxtest-core $(ARGS)

# Instrumented core coverage: build with --coverage (off ccache so the
# notes/data stay exact), run the corert AND unit suites, then gcovr. The
# report lands in $(COV_DIR) on the bind-mounted workspace. Filtered to
# src/private/mx/core/ -- the generated model and its runtime.
core-coverage:
	@echo "=== build (core, instrumented) ==="
	$(CMAKE) -S . -B $(BUILD_ROOT)/cov-core-dev \
		-DCMAKE_BUILD_TYPE=$(BUILD_TYPE) \
		-DCMAKE_C_COMPILER_LAUNCHER= \
		-DCMAKE_CXX_COMPILER_LAUNCHER= \
		-DMX_CORE_DEV=on \
		-DMX_COVERAGE=on
	$(CMAKE) --build $(BUILD_ROOT)/cov-core-dev --parallel $(JOBS)
	@echo "=== run corert + unit suites ==="
	$(BUILD_ROOT)/cov-core-dev/mxtest-core-dev --allow-running-no-tests $(ARGS)
	$(BUILD_ROOT)/cov-core-dev/mxtest-core
	@echo "=== gcovr report (src/private/mx/core/) ==="
	@mkdir -p $(COV_DIR)
	gcovr --root . \
		--gcov-executable '$(GCOV)' \
		--filter 'src/private/mx/core/' \
		--print-summary \
		--txt $(COV_DIR)/coverage.txt \
		--xml $(COV_DIR)/coverage.xml \
		--html-self-contained --html $(COV_DIR)/index.html \
		$(BUILD_ROOT)/cov-core-dev | tee $(COV_DIR)/summary.txt
	@echo "=== coverage written to $(COV_DIR)/ ==="

gen-test:
	python3 -m unittest discover -s gen/tests -t . $(ARGS)

# Audit tool Python tests (feature-audit + the round-trip failure classifier).
audit-test:
	python3 -m unittest discover -s audit/tests -t . $(ARGS)

# The venv for gen-quality and gen-lint. The stamp records which requirements
# file it was built from, so it is rebuilt only when that file changes.
QUALITY_VENV_STAMP := $(QUALITY_VENV)/.mx-requirements-stamp

quality-venv: $(QUALITY_VENV_STAMP)

$(QUALITY_VENV_STAMP): $(QUALITY_REQS)
	python3 -m venv $(QUALITY_VENV)
	$(QUALITY_VENV)/bin/pip install --quiet --disable-pip-version-check -r $(QUALITY_REQS)
	@touch $@

# gen-quality and gen-lint do not build the venv themselves. That would mean a
# network install in the middle of a check. They stop with a hint instead.
CHECK_QUALITY_VENV = @test -x $(QUALITY_VENV)/bin/python || \
	{ echo "No Python venv at $(QUALITY_VENV). Run: make quality-venv"; exit 1; }

# cargo uses the machine's Rust toolchain, but CARGO_HOME keeps its registry
# cache and the installed binary under build/. The stamp is named with the
# version, so a rerun skips the install and a new version installs again.
DESLAG_STAMP := $(DESLAG_HOME)/.mx-deslag-$(DESLAG_VERSION)

deslag: $(DESLAG_STAMP)

$(DESLAG_STAMP):
	@test -n '$(DESLAG_VERSION)' || { echo 'No ARG DESLAG_VERSION= line found in the Dockerfile.'; exit 1; }
	@command -v cargo >/dev/null 2>&1 || \
		{ echo "deslag is installed with cargo, which was not found. See https://rustup.rs"; exit 1; }
	CARGO_HOME='$(DESLAG_HOME)' cargo install deslag --version $(DESLAG_VERSION) --locked --root '$(DESLAG_HOME)'
	@rm -f $(DESLAG_HOME)/.mx-deslag-*
	@touch $@

cache-stats:
	@if command -v ccache >/dev/null 2>&1; then ccache -s; \
	else echo "ccache is not installed."; fi

# Static analysis of the gen/ generator. quality.py measures and writes the
# report tree to the workspace mount; the floor check below is the gate.
gen-quality:
	$(CHECK_QUALITY_VENV)
	@$(QUALITY_VENV)/bin/python gen/quality.py --floor $(GEN_QUALITY_FLOOR)
	@score=$$(python3 -c "import json; print(json.load(open('$(QUALITY_DIR)/score.json'))['composite'])"); \
	 if awk "BEGIN{exit !($$score < $(GEN_QUALITY_FLOOR))}"; then \
	   echo "ERROR: gen-quality $$score is below floor $(GEN_QUALITY_FLOOR)"; exit 1; \
	 else echo "=== gen-quality OK: $$score >= floor $(GEN_QUALITY_FLOOR) ==="; fi

# pylint as a binary gate (model-A ratchet). --exit-zero so the parsed rating,
# not pylint's message-category exit bitmask, decides pass/fail.
gen-lint:
	$(CHECK_QUALITY_VENV)
	@out=$$($(QUALITY_VENV)/bin/pylint --rcfile=gen/.pylintrc --exit-zero $(GEN_PY) 2>&1); \
	 echo "$$out"; \
	 rating=$$(echo "$$out" | sed -n 's/.*rated at \([0-9.]*\)\/10.*/\1/p'); \
	 if [ -z "$$rating" ]; then echo "ERROR: gen-lint could not parse a pylint rating"; exit 1; fi; \
	 if awk "BEGIN{exit !($$rating < $(GEN_LINT_FLOOR))}"; then \
	   echo "ERROR: gen-lint rating $$rating is below floor $(GEN_LINT_FLOOR)"; exit 1; \
	 else echo "=== gen-lint OK: $$rating >= floor $(GEN_LINT_FLOOR) ==="; fi

fmt:
	@$(FIND_CPP) | xargs -r $(CLANG_FORMAT) -i
	@echo "Formatted C++ under src/."

fmt-check:
	@$(FIND_CPP) | xargs -r $(CLANG_FORMAT) --dry-run --Werror
	@test -x '$(DESLAG)' || { echo "No deslag at $(DESLAG). Run: make deslag"; exit 1; }
	@'$(DESLAG)' check
	@echo "fmt-check passed."

gen: gen-cpp gen-go gen-c gen-schema

gen-cpp:
	python3 -m gen gen/cpp/config.toml

gen-go:
	python3 -m gen gen/test/go/config.toml

gen-c:
	python3 -m gen gen/test/c/config.toml

gen-schema:
	python3 -m gen gen/schema/config.toml

# Feature audit: inventory which MusicXML features the corpus uses, for comparing
# against mx::api support. See audit/README.md.
audit:
	python3 -m audit all

audit-force:
	python3 -m audit all --force

build-go:
	cd gen/test/go && MX_REPO_ROOT=$(CURDIR) go test -c -o build/corert-test ./corert/

test-go:
	cd gen/test/go && MX_REPO_ROOT=$(CURDIR) go test -count=1 -v ./corert/ $(ARGS)

build-c:
	$(CMAKE) -S gen/test/c -B gen/test/c/build \
		-DCMAKE_BUILD_TYPE=$(BUILD_TYPE) \
		-DMX_REPO_ROOT=$(CURDIR)
	$(CMAKE) --build gen/test/c/build --parallel $(JOBS)

test-c: build-c
	gen/test/c/build/corert-c

# --- mxbench ------------------------------------------------------------------

bench-build:
	$(CMAKE) -S . -B $(BENCH_BUILD) -DCMAKE_BUILD_TYPE=Release -DMX_API=on -DMX_BENCH=on
	$(CMAKE) --build $(BENCH_BUILD) --target mxbench --parallel $(JOBS)

# The results file belongs to root after a sudo run; hand it back, also
# when mxbench reports failures.
bench: bench-build
	@mkdir -p $(BENCH_DIR)
	$(BENCH_SUDO) $(BENCH_BIN) run $(BENCH_RUN_ARGS) $(BENCH_COMMIT_ARG) --output $(BENCH_RESULTS) $(ARGS); \
	rc=$$?; \
	if [ -n '$(BENCH_SUDO)' ] && [ -e $(BENCH_RESULTS) ]; then sudo chown $$(id -u):$$(id -g) $(BENCH_RESULTS); fi; \
	exit $$rc

# Both builds run on this working tree's data/ and bench set, so a change to
# the set does not show up as a change in performance. The base source is a
# git worktree, or, when the Docker forwarding hands one over, an archive of
# the base commit (git cannot follow a worktree's link inside the container).
#
# The base build directory stays between runs, so make has to see that the
# base source changed. git checkout writes the files it changes with the
# current time. tar would set them to the commit's time, which can be older
# than the build's objects, so it is told not to (-m). On top of that, the
# build directory is wiped whenever the base commit is not the one it was
# built from.
#
# A run whose files or steps fail still writes its results, so the
# comparison is printed, with the failures listed apart; bench-compare then
# fails at the end.
bench-compare: bench-build
	@mkdir -p $(BENCH_DIR)
	@if [ -n '$(BENCH_BASE_ARCHIVE)' ]; then \
	  sha='$(BENCH_BASE_SHA)'; \
	  [ -n "$$sha" ] || { echo 'bench-compare: BENCH_BASE_ARCHIVE needs BENCH_BASE_SHA'; exit 1; }; \
	  rm -rf $(BENCH_BASE_SRC) && mkdir -p $(BENCH_BASE_SRC) && tar -xmf '$(BENCH_BASE_ARCHIVE)' -C $(BENCH_BASE_SRC) || exit 1; \
	else \
	  sha=$$(git rev-parse --verify '$(BASE)^{commit}') || exit 1; \
	  if git -C $(BENCH_BASE_SRC) rev-parse --is-inside-work-tree >/dev/null 2>&1 && \
	     [ "$$(git -C $(BENCH_BASE_SRC) rev-parse --show-toplevel)" = "$(CURDIR)/$(BENCH_BASE_SRC)" ]; then \
	    git -C $(BENCH_BASE_SRC) checkout --quiet --detach --force "$$sha" || exit 1; \
	  else \
	    rm -rf $(BENCH_BASE_SRC); git worktree prune; \
	    git worktree add --detach --force $(BENCH_BASE_SRC) "$$sha" || exit 1; \
	  fi; \
	fi; \
	echo "bench-compare: base $(BASE) is $$sha"; \
	if [ "$$(cat $(BENCH_BASE_STAMP) 2>/dev/null)" != "$$sha" ]; then rm -rf $(BENCH_BASE_BUILD); fi; \
	mkdir -p $(BENCH_BASE_BUILD) && printf '%s\n' "$$sha" > $(BENCH_BASE_STAMP)
	@test -f $(BENCH_BASE_SRC)/src/private/mxbench/main.cpp || \
		{ echo "bench-compare: $(BASE) does not contain mxbench; choose a BASE that has it"; exit 1; }
	$(CMAKE) -S $(BENCH_BASE_SRC) -B $(BENCH_BASE_BUILD) -DCMAKE_BUILD_TYPE=Release -DMX_API=on -DMX_BENCH=on
	$(CMAKE) --build $(BENCH_BASE_BUILD) --target mxbench --parallel $(JOBS)
	@failed=0; \
	bench_run() { \
	  echo "$$*"; "$$@"; rc=$$?; \
	  if [ $$rc = $(BENCH_EXIT_FAILURES) ]; then failed=1; elif [ $$rc != 0 ]; then exit $$rc; fi; \
	}; \
	bench_run $(BENCH_SUDO) $(BENCH_BASE_BUILD)/mxbench run $(BENCH_RUN_ARGS) $(BENCH_BASE_COMMIT_ARG) \
	  --output $(BENCH_BASE_RESULTS) $(ARGS); \
	bench_run $(BENCH_SUDO) $(BENCH_BIN) run $(BENCH_RUN_ARGS) $(BENCH_COMMIT_ARG) --output $(BENCH_RESULTS) $(ARGS); \
	if [ -n '$(BENCH_SUDO)' ]; then sudo chown $$(id -u):$$(id -g) $(BENCH_BASE_RESULTS) $(BENCH_RESULTS); fi; \
	echo 'python3 -I scripts/bench.py compare $(BENCH_BASE_RESULTS) $(BENCH_RESULTS) $(COMPARE_ARGS)'; \
	python3 -I scripts/bench.py compare $(BENCH_BASE_RESULTS) $(BENCH_RESULTS) $(COMPARE_ARGS) || exit $$?; \
	if [ $$failed = 1 ]; then \
	  echo 'bench-compare: files or steps failed in at least one run; see "not compared" above'; exit 1; \
	fi

bench-test: bench-build
	$(BENCH_BIN) selftest
	python3 -B -m unittest discover -s scripts/tests $(ARGS)

bench-set:
	python3 -m audit bench-set

bench-profile-build:
	$(CMAKE) -S . -B $(BENCH_PROFILE_BUILD) -DCMAKE_BUILD_TYPE=RelWithDebInfo -DMX_API=on -DMX_BENCH=on \
		-DCMAKE_CXX_FLAGS=-fno-omit-frame-pointer
	$(CMAKE) --build $(BENCH_PROFILE_BUILD) --target mxbench --parallel $(JOBS)

BENCH_NEED_STEP_FILE = @test -n '$(STEP)' -a -n '$(FILE)' || \
	{ echo 'usage: make $@ STEP=<step> FILE=<data/-relative path or generated:parts=P,measures=M>'; exit 1; }

# Allocation counts are the same on every run, so one run of the step is
# enough for its stacks; ARGS='--loop N' overrides it.
bench-heap: bench-profile-build
	$(BENCH_NEED_STEP_FILE)
	@mkdir -p $(BENCH_PROFILE_OUT)
	$(BENCH_PROFILE_BIN) profile $(BENCH_PROFILE_ARGS) --loop 1 --alloc-stacks --output-dir $(BENCH_PROFILE_OUT) $(ARGS)
	python3 -I scripts/bench.py flame $(BENCH_PROFILE_OUT)/heap-count.folded $(BENCH_PROFILE_OUT)/heap-count.svg \
		--title 'allocations by count: $(STEP) on $(FILE)' --unit allocations
	python3 -I scripts/bench.py flame $(BENCH_PROFILE_OUT)/heap-bytes.folded $(BENCH_PROFILE_OUT)/heap-bytes.svg \
		--title 'allocations by bytes: $(STEP) on $(FILE)' --unit bytes
	@echo 'wrote $(BENCH_PROFILE_OUT)/heap-count.folded and heap-count.svg'
	@echo 'wrote $(BENCH_PROFILE_OUT)/heap-bytes.folded and heap-bytes.svg'

# samply saves the profile under the output directory, then serves it to the
# Firefox Profiler in the browser; `samply load` opens it again later. perf
# walks the stacks by frame pointers, which the profile build keeps. Where the
# machine does not have hardware counters, as in most virtual machines, perf
# falls back to a timer on its own. perf script runs with --no-inline: naming
# inlined frames takes minutes, and without them the CPU profile shows inlined
# functions as their callers, as the allocation stacks do. When
# kernel.perf_event_paranoid does not let users record, SUDO=1 runs perf record
# as root.
bench-cpu: bench-profile-build
	$(BENCH_NEED_STEP_FILE)
	@mkdir -p $(BENCH_PROFILE_OUT)
	@if [ "$$(uname -s)" = Darwin ]; then \
	  command -v samply >/dev/null 2>&1 || \
	    { echo 'bench-cpu needs samply: cargo install --locked samply (or see https://github.com/mstange/samply)'; exit 1; }; \
	  samply record --output $(BENCH_PROFILE_OUT)/cpu.samply.json -- \
	    $(BENCH_PROFILE_BIN) profile $(BENCH_PROFILE_ARGS) $(ARGS) && \
	  echo 'wrote $(BENCH_PROFILE_OUT)/cpu.samply.json; open it again with: samply load $(BENCH_PROFILE_OUT)/cpu.samply.json'; \
	else \
	  command -v perf >/dev/null 2>&1 || \
	    { echo 'bench-cpu needs perf: install linux-perf (Debian) or linux-tools-$$(uname -r) (Ubuntu)'; exit 1; }; \
	  $(BENCH_SUDO) perf record -g -o $(BENCH_PROFILE_OUT)/perf.data -- \
	    $(BENCH_PROFILE_BIN) profile $(BENCH_PROFILE_ARGS) $(ARGS) || \
	    { echo 'bench-cpu: perf record failed; if perf could not open its events, run with SUDO=1' \
	      'or let users record: sudo sysctl kernel.perf_event_paranoid=2'; exit 1; }; \
	  if [ -n '$(BENCH_SUDO)' ]; then sudo chown $$(id -u):$$(id -g) $(BENCH_PROFILE_OUT)/perf.data; fi; \
	  perf script --no-inline -i $(BENCH_PROFILE_OUT)/perf.data | \
	    python3 -I scripts/bench.py fold-perf > $(BENCH_PROFILE_OUT)/cpu.folded && \
	  python3 -I scripts/bench.py flame $(BENCH_PROFILE_OUT)/cpu.folded $(BENCH_PROFILE_OUT)/cpu.svg \
	    --title 'CPU samples: $(STEP) on $(FILE)' --unit samples && \
	  echo 'wrote $(BENCH_PROFILE_OUT)/cpu.folded and cpu.svg'; \
	fi

# Callgrind runs mxbench about 50 times slower than it runs natively, so this
# measures one file (FILE is required) and, when STEP is given, one step. The
# Callgrind macros in mxbench (Callgrind.h) turn instrumentation on for the
# counted run of each step only. Each counted run becomes one part of
# Callgrind's output, callgrind.out.<n>, described by its file and step, with
# a text summary from callgrind_annotate next to it in callgrind.out.<n>.txt.
BENCH_CALLGRIND_OUT := $(BENCH_PROFILE_OUT)/callgrind
bench-instructions: bench-profile-build
	@test -n '$(FILE)' || \
		{ echo 'usage: make $@ FILE=<data/-relative path or generated:parts=P,measures=M> [STEP=<step>]'; exit 1; }
	@command -v valgrind >/dev/null 2>&1 || \
		{ echo 'bench-instructions needs valgrind; on macOS run it through mx-sdk (MX_TOOLCHAIN=docker)'; exit 1; }
	@rm -rf $(BENCH_CALLGRIND_OUT) && mkdir -p $(BENCH_CALLGRIND_OUT)
	valgrind --tool=callgrind --instr-atstart=no --dump-instr=yes \
		--callgrind-out-file=$(BENCH_CALLGRIND_OUT)/callgrind.out \
		$(BENCH_PROFILE_BIN) run --data-dir $(CURDIR)/data --repeat 1 \
		--file '$(FILE)' $(if $(STEP),--step '$(STEP)') $(ARGS)
	@n=1; while [ -f $(BENCH_CALLGRIND_OUT)/callgrind.out.$$n ]; do \
	  part=$(BENCH_CALLGRIND_OUT)/callgrind.out.$$n; \
	  callgrind_annotate --auto=no $$part > $$part.txt || exit 1; \
	  printf '%s  %s: %s instructions\n' "$$part" \
	    "$$(sed -n 's/^desc: Trigger: Client Request: //p' $$part)" "$$(sed -n 's/^summary: //p' $$part)"; \
	  n=$$((n + 1)); \
	done; \
	if [ $$n = 1 ]; then \
	  echo 'bench-instructions: Callgrind counted nothing. mxbench was built without valgrind/callgrind.h;'; \
	  echo 'install valgrind, then rebuild with: rm -rf $(BENCH_PROFILE_BUILD) && make $@'; exit 1; \
	fi
	@echo 'open the parts in KCachegrind or QCachegrind; the .txt files are their summaries'

else

# ----- MX_TOOLCHAIN=docker: build the image, then docker run ----------------

# clean-docker-all in another worktree can delete the image while this
# worktree's stamp stays behind. Treat a missing image as a stale stamp.
ifneq ($(wildcard $(DOCKER_STAMP)),)
ifneq ($(shell command -v $(DOCKER) 2>/dev/null),)
ifeq ($(shell $(DOCKER) image inspect $(DOCKER_IMAGE) >/dev/null 2>&1 && echo found),)
$(shell rm -f $(DOCKER_STAMP))
endif
endif
endif

$(DOCKER_STAMP): Dockerfile $(QUALITY_REQS) | check-docker
	@mkdir -p $(BUILD_ROOT)
	$(DOCKER) buildx build $(DOCKER_CACHE) --load -t $(DOCKER_IMAGE) . \
		|| $(DOCKER) build -t $(DOCKER_IMAGE) .
	@touch $@

sdk: $(DOCKER_STAMP)

# The image has its own venv (see Dockerfile).
quality-venv:
	@echo 'quality-venv is for MX_TOOLCHAIN=native. The mx-sdk image has its own venv.'

deslag:
	@echo 'deslag is for MX_TOOLCHAIN=native. The mx-sdk image has its own deslag.'

docker-volume: | check-docker
	@for v in $(DOCKER_VOLUME) $(DOCKER_CACHE_VOLUME); do \
	  $(DOCKER) volume inspect $$v >/dev/null 2>&1 || $(DOCKER) volume create $$v >/dev/null; \
	done

# Forward each toolchain target into the container, which runs the same make
# target there. A target that needs extra host-side steps, before or after the
# container run, sets them in DOCKER_BEFORE or DOCKER_AFTER below.
# DOCKER_AFTER runs only when the container run succeeds; DOCKER_ALWAYS runs
# either way, and the target then fails if the container run did.
DOCKER_ALWAYS_THEN = $(if $(DOCKER_ALWAYS),; status=$$?; $(DOCKER_ALWAYS); exit $$status)
$(DOCKER_TARGETS): $(DOCKER_STAMP) docker-volume
	$(DOCKER_BEFORE)
	$(DOCKER_RUN) make $@ BUILD_TYPE=$(BUILD_TYPE) ARGS='$(ARGS)' $(DOCKER_MAKE_VARS)$(DOCKER_ALWAYS_THEN)
	$(DOCKER_AFTER)

# The build volume is not visible from the host, so copy results out of it.
api-roundtrip-dump: DOCKER_AFTER = rm -rf $(BUILD_ROOT)/api/roundtrip-dump && \
	mkdir -p $(BUILD_ROOT)/api/roundtrip-dump && \
	$(DOCKER) run --rm -v $(DOCKER_VOLUME):/vol:ro -v $(CURDIR)/$(BUILD_ROOT)/api/roundtrip-dump:/out \
		alpine sh -c 'cp -a /vol/api/roundtrip-dump/. /out/'

api-roundtrip-classify: DOCKER_AFTER = mkdir -p $(BUILD_ROOT)/api && \
	$(DOCKER) run --rm -v $(DOCKER_VOLUME):/vol:ro -v $(CURDIR)/$(BUILD_ROOT)/api:/out \
		alpine cp /vol/api/classified.json /out/classified.json

# Reports land on the workspace mount; clear old ones first.
api-coverage: DOCKER_BEFORE = @rm -rf $(COV_DIR)/api
api-coverage: DOCKER_AFTER = @echo "API coverage written to $(COV_DIR)/api/ (open $(COV_DIR)/api/index.html)"

core-coverage: DOCKER_BEFORE = @rm -rf $(COV_DIR)
core-coverage: DOCKER_AFTER = @echo "Coverage written to $(COV_DIR)/ (open $(COV_DIR)/index.html)"

gen-quality: DOCKER_BEFORE = @rm -rf $(QUALITY_DIR)

# mxbench writes under build/bench/, which lives in the build volume, so its
# results and profiles are copied out to the same place on the host. Each one
# replaces the host's copy, so that a file an earlier run left, such as a
# Callgrind part, does not sit among the new ones. They are copied out also
# when the run fails, since mxbench writes its results even when a file or a
# step fails.
BENCH_COPY_OUT = mkdir -p $(BENCH_DIR) && \
	$(DOCKER) run --rm -v $(DOCKER_VOLUME):/vol:ro -v $(CURDIR)/$(BENCH_DIR):/out \
		alpine sh -c 'for f in results.json base-results.json profile; do \
		  if [ -e /vol/bench/$$f ]; then rm -rf /out/$$f && cp -a /vol/bench/$$f /out/ || exit 1; fi; done'

bench bench-compare bench-heap bench-cpu bench-instructions: DOCKER_ALWAYS = $(BENCH_COPY_OUT)
bench-heap bench-cpu bench-instructions: DOCKER_MAKE_VARS = STEP='$(STEP)' FILE='$(FILE)'

# sudo means nothing inside the container, and the container cannot count
# instructions anyway (Docker's seccomp profile refuses perf_event_open).
ifeq ($(SUDO),1)
ifneq ($(filter bench bench-compare bench-cpu,$(MAKECMDGOALS)),)
$(error SUDO=1 runs mxbench as root on this machine, so it needs MX_TOOLCHAIN=native)
endif
endif

# git does not work inside the container (it cannot follow a worktree's link
# to its repository), so the commit mxbench records is worked out here, the
# way cmake/GitSha.cmake does it, and handed in.
BENCH_HOST_COMMIT = $(shell git rev-parse --short=12 HEAD 2>/dev/null)$(if $(shell git status --porcelain 2>/dev/null),-dirty)
bench: DOCKER_MAKE_VARS = BENCH_COMMIT='$(BENCH_HOST_COMMIT)'

# For the same reason, the base commit goes in as an archive made on the host,
# with its sha.
BENCH_ARCHIVE_DIR := $(BUILD_ROOT)/bench-archive
BENCH_HOST_BASE_SHA = $(shell git rev-parse --verify --quiet '$(BASE)^{commit}')
bench-compare: DOCKER_BEFORE = mkdir -p $(BENCH_ARCHIVE_DIR) && \
	git archive --format=tar -o $(BENCH_ARCHIVE_DIR)/base.tar "$$(git rev-parse --verify '$(BASE)^{commit}')"
bench-compare: DOCKER_MOUNTS = -v $(CURDIR)/$(BENCH_ARCHIVE_DIR):/bench-archive:ro
bench-compare: DOCKER_MAKE_VARS = BASE='$(BASE)' BENCH_BASE_ARCHIVE=/bench-archive/base.tar \
	BENCH_BASE_SHA='$(BENCH_HOST_BASE_SHA)' BENCH_BASE_COMMIT='$(shell git rev-parse --short=12 --verify --quiet '$(BASE)^{commit}')' \
	BENCH_COMMIT='$(BENCH_HOST_COMMIT)' COMPARE_ARGS='$(COMPARE_ARGS)'

endif
