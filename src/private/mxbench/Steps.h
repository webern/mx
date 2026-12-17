// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// The steps and operations mxbench measures. A step is one translation
// between two neighboring representations of a score:
//
//   read:   MusicXML text  ->  open reader  ->  mx::core::Document  ->  mx::api::ScoreData
//   write:  mx::api::ScoreData  ->  mx::core::Document  ->  MusicXML text
//
// An operation is a public api call made of several steps: a read or a
// write. Each step's input is prepared without measuring it, then the step
// runs on a fresh copy of it, as many times as the caller wants.

#pragma once

#include "mx/api/MusicXml.h"
#include "mx/api/ScoreData.h"
#include "mx/core/Cursor.h"
#include "mx/core/generated/Document.h"
#include "mx/xml/Backend.h"
#include "mxbench/AllocationCounter.h"
#include "mxbench/GeneratedScore.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace mxbench
{

class InstructionCounter;

enum class StepId
{
    // text in memory to a reader on the root: mx::xml::Reader::openString. With
    // the pugixml reader this builds the XML tree.
    xmlParse,
    // an open mx::core::Cursor to mx::core::Document: mx::core::parse
    coreRead,
    // MusicXml to ScoreData: getScore
    apiRead,
    // ScoreData to MusicXml: fromScore, with the score moved in
    apiWrite,
    // mx::core::Document to text in memory: mx::core::serialize
    coreWrite,
    // text in memory to ScoreData: MusicXml::fromStream, then getScore
    read,
    // ScoreData to text in memory: fromScore, then writeToStream
    write,
};

// Every step and operation, in the order a run measures them.
const std::vector<StepId> &allSteps();

// The name used on the command line and in results, such as "xml-parse".
std::string_view stepName(StepId step);

std::optional<StepId> stepFromName(std::string_view name);

// What mxbench measures: a file from the corpus or a generated score.
struct Subject
{
    // The data/-relative path, or the generated score's name.
    std::string name;

    // The MusicXML text. For a generated score it is written from score
    // without being measured.
    std::string text;

    // Only for a generated score: the score that the write steps start from.
    std::optional<mx::api::ScoreData> score;

    // Only for a generated score: why its text could not be written, which
    // leaves text empty and skips the read steps.
    std::string textError;
};

// Reads a corpus file from dataDir, or builds a generated score when name is
// a generated score's name. Returns false, with a reason in error, when the
// file cannot be read or the name is not valid.
bool loadSubject(const std::string &name, const std::string &dataDir, Subject &subject, std::string &error);

// Told right before and right after the measured work of one run of a step,
// so a caller can start and stop its counters and clocks there. Preparing
// the input and destroying the output happen outside.
class StepProbe
{
  public:
    virtual ~StepProbe() = default;
    virtual void begin() = 0;
    virtual void end() = 0;
};

enum class StepStatus
{
    ok,
    failed,
    skipped,
};

std::string_view stepStatusName(StepStatus status);

// The part of a step's input that one run consumes or changes, so each run
// needs its own copy. Made by PreparedStep::freshInput.
class StepInput
{
  private:
    friend class PreparedStep;
    std::optional<mx::api::ScoreData> m_score;
    std::unique_ptr<std::istringstream> m_stream;
    std::unique_ptr<mx::core::Cursor> m_cursor;
};

// A step with its input ready. Prepare it once, then run it as often as
// needed, each time on a fresh input made outside the measurement.
class PreparedStep
{
  public:
    // Builds the step's input from the subject, without measuring. The
    // subject must outlive the prepared step. When an earlier step that the
    // input comes from fails, the result has the status skipped.
    static PreparedStep prepare(StepId step, const Subject &subject);

    PreparedStep(PreparedStep &&) noexcept;
    PreparedStep &operator=(PreparedStep &&) noexcept;
    ~PreparedStep();

    StepId step() const;

    // What the step runs on.
    const Subject &subject() const;

    // ok when the input is ready. Otherwise skipped or failed, and error
    // says why.
    StepStatus status() const;
    const std::string &error() const;

    // A fresh copy of what one run consumes. Precondition: status() is ok.
    StepInput freshInput() const;

    // Runs the step once, calling probe.begin() and probe.end() around the
    // measured work. The output is destroyed after probe.end(). Returns ok,
    // or failed with the reason in error. Precondition: status() is ok.
    StepStatus run(StepInput &input, StepProbe &probe, std::string &error) const;

  private:
    explicit PreparedStep(StepId step, const Subject &subject);

    StepId m_step;
    const Subject *m_subject;
    StepStatus m_status = StepStatus::ok;
    std::string m_error;

    std::unique_ptr<mx::core::Document> m_coreDocument;
    std::optional<mx::api::MusicXml> m_musicXml;
    std::optional<mx::api::ScoreData> m_score;
};

// What one step measured on one subject.
struct StepMeasurement
{
    StepStatus status = StepStatus::ok;
    std::string error;

    // From the one counted run.
    AllocationTotals allocations;

    // From the counted run, when instructions were counted.
    std::optional<std::uint64_t> instructions;

    // The median of the timing runs.
    std::optional<std::uint64_t> wallNanoseconds;
};

// Runs a prepared step once to warm up, once counted, then repeat times for
// the median wall time. Instructions are counted on the counted run when
// instructionCounter is given and available.
StepMeasurement measureStep(const PreparedStep &prepared, int repeat, InstructionCounter *instructionCounter);

} // namespace mxbench
