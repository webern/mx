// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/OrnamentsFunctions.h"
#include "mx/core/generated/AccidentalMark.h"
#include "mx/core/generated/Mordent.h"
#include "mx/core/generated/Ornaments.h"
#include "mx/core/generated/OrnamentsGroup.h"
#include "mx/core/generated/OrnamentsGroupChoice.h"
#include "mx/core/generated/SmuflGlyphName.h"
#include "mx/core/generated/Tremolo.h"
#include "mx/core/generated/TremoloMarks.h"
#include "mx/core/generated/TremoloType.h"
#include "mx/impl/AccidentalMarkFunctions.h"
#include "mx/impl/MarkDataFunctions.h"
#include "mx/impl/WavyLineFunctions.h"

namespace mx
{
namespace impl
{
void ornamentsFunctionsParseMordentSpecificAttributes(const core::Mordent &m, api::MarkData &outMark)
{
    Converter converter;

    if (m.long_().has_value())
    {
        outMark.hasMordentLong = true;
        outMark.mordentLong = converter.convert(*m.long_());
    }

    if (m.approach().has_value())
    {
        outMark.hasMordentApproach = true;
        outMark.mordentApproach = converter.convert(*m.approach());
    }

    if (m.departure().has_value())
    {
        outMark.hasMordentDeparture = true;
        outMark.mordentDeparture = converter.convert(*m.departure());
    }
}

// A trill, a turn of any kind, a shake, a mordent, an inverted mordent, a schleifer or a haydn. A
// tremolo and an other-ornament already carry their own payload, and a wavy line is not a mark.
bool ornamentsFunctionsCanOwnAccidentals(core::OrnamentsGroupChoice::Kind kind)
{
    switch (kind)
    {
    case core::OrnamentsGroupChoice::Kind::trillMark:
    case core::OrnamentsGroupChoice::Kind::turn:
    case core::OrnamentsGroupChoice::Kind::delayedTurn:
    case core::OrnamentsGroupChoice::Kind::invertedTurn:
    case core::OrnamentsGroupChoice::Kind::delayedInvertedTurn:
    case core::OrnamentsGroupChoice::Kind::verticalTurn:
    case core::OrnamentsGroupChoice::Kind::invertedVerticalTurn:
    case core::OrnamentsGroupChoice::Kind::shake:
    case core::OrnamentsGroupChoice::Kind::mordent:
    case core::OrnamentsGroupChoice::Kind::invertedMordent:
    case core::OrnamentsGroupChoice::Kind::schleifer:
    case core::OrnamentsGroupChoice::Kind::haydn:
        return true;
    default:
        return false;
    }
}

// Names an ornament that cannot hold accidentals, for diagnostics.
std::string ornamentsFunctionsHostName(core::OrnamentsGroupChoice::Kind kind)
{
    switch (kind)
    {
    case core::OrnamentsGroupChoice::Kind::tremolo:
        return "a tremolo";
    case core::OrnamentsGroupChoice::Kind::otherOrnament:
        return "an other-ornament";
    case core::OrnamentsGroupChoice::Kind::wavyLine:
        return "a wavy-line";
    default:
        return "an ornament";
    }
}

OrnamentsFunctions::OrnamentsFunctions(const core::Ornaments &inOrnaments, const MeasureCursor &inCursor,
                                       DiagnosticsContext diagnostics)
    : myOrnaments{inOrnaments}, myCursor{inCursor}, myDiagnostics{diagnostics}
{
}

void OrnamentsFunctions::parseOrnaments(api::NoteAttachmentData &outAttachments) const
{
    // Accidentals that cannot belong to the ornament before them are added after every ornament
    // of this <ornaments> element, as standalone accidental marks.
    std::vector<api::MarkData> standaloneAccidentals;

    for (const auto &group : myOrnaments.group())
    {
        const auto &choiceObj = group.choice();

        // A wavy line is a start/continue/stop spanner, not a mark -- it goes to its own vectors
        // rather than through the markType-based path below.
        if (choiceObj.kind() == core::OrnamentsGroupChoice::Kind::wavyLine)
        {
            parseWavyLine(choiceObj.asWavyLine(), outAttachments);
            parseStandaloneAccidentals(group, standaloneAccidentals);
            continue;
        }

        Converter converter;
        const auto markType = converter.convertOrnament(choiceObj.kind());
        auto markData = api::MarkData{};
        markData.markType = markType;
        parseOrnament(choiceObj, markData);
        markData.tickTimePosition = myCursor.tickTimePosition;

        if (ornamentsFunctionsCanOwnAccidentals(choiceObj.kind()))
        {
            markData.choice = parseOwnedAccidentals(group);
        }
        else
        {
            parseStandaloneAccidentals(group, standaloneAccidentals);
        }

        if (markData.markType != api::MarkType::unknownOrnament)
        {
            outAttachments.marks.emplace_back(std::move(markData));
        }
    }

    for (auto &accidental : standaloneAccidentals)
    {
        outAttachments.marks.emplace_back(std::move(accidental));
    }
}

api::OrnamentMarkData OrnamentsFunctions::parseOwnedAccidentals(const core::OrnamentsGroup &group) const
{
    api::OrnamentMarkData payload;
    for (const auto &am : group.accidentalMark())
    {
        AccidentalMarkFunctions funcs{am, myCursor};
        auto accidental = funcs.parseOrnamentAccidental();
        if (accidental.accidental == api::Accidental::none || accidental.accidental == api::Accidental::other)
        {
            auto location = measureLocation(myCursor);
            location.staffIndex = myCursor.staffIndex;
            myDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, std::move(location),
                                 "an ornament's accidental-mark \"" + std::string{am.value().toString()} +
                                     "\" is not supported and is not read");
            continue;
        }
        payload.accidentals.emplace_back(std::move(accidental));
    }
    return payload;
}

// MusicXML lets an accidental follow a tremolo, an other-ornament or a wavy line, but none of
// these hold accidentals in the api, so the accidental is read as a standalone accidental mark.
void OrnamentsFunctions::parseStandaloneAccidentals(const core::OrnamentsGroup &group,
                                                    std::vector<api::MarkData> &outMarks) const
{
    for (const auto &am : group.accidentalMark())
    {
        AccidentalMarkFunctions funcs{am, myCursor};
        outMarks.emplace_back(funcs.parseAccidentalMark());
        auto location = measureLocation(myCursor);
        location.staffIndex = myCursor.staffIndex;
        myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted, std::move(location),
                             "an accidental-mark after " + ornamentsFunctionsHostName(group.choice().kind()) +
                                 " is read as a standalone accidental mark");
    }
}

void OrnamentsFunctions::parseOrnament(const core::OrnamentsGroupChoice &choiceObj, api::MarkData &outMark) const
{
    switch (choiceObj.kind())
    {
    case core::OrnamentsGroupChoice::Kind::trillMark: {
        outMark.name = "trill-mark";
        parseMarkDataAttributes(choiceObj.asTrillMark(), outMark);
        break;
    }
    case core::OrnamentsGroupChoice::Kind::turn: {
        outMark.name = "turn";
        parseMarkDataAttributes(choiceObj.asTurn(), outMark);
        break;
    }
    case core::OrnamentsGroupChoice::Kind::delayedTurn: {
        outMark.name = "delayed-turn";
        parseMarkDataAttributes(choiceObj.asDelayedTurn(), outMark);
        break;
    }
    case core::OrnamentsGroupChoice::Kind::invertedTurn: {
        outMark.name = "inverted-turn";
        parseMarkDataAttributes(choiceObj.asInvertedTurn(), outMark);
        break;
    }
    case core::OrnamentsGroupChoice::Kind::delayedInvertedTurn: {
        outMark.name = "delayed-inverted-turn";
        parseMarkDataAttributes(choiceObj.asDelayedInvertedTurn(), outMark);
        break;
    }
    case core::OrnamentsGroupChoice::Kind::verticalTurn: {
        outMark.name = "vertical-turn";
        parseMarkDataAttributes(choiceObj.asVerticalTurn(), outMark);
        break;
    }
    case core::OrnamentsGroupChoice::Kind::invertedVerticalTurn: {
        outMark.name = "inverted-vertical-turn";
        parseMarkDataAttributes(choiceObj.asInvertedVerticalTurn(), outMark);
        break;
    }
    case core::OrnamentsGroupChoice::Kind::shake: {
        outMark.name = "shake";
        parseMarkDataAttributes(choiceObj.asShake(), outMark);
        break;
    }
    case core::OrnamentsGroupChoice::Kind::mordent: {
        outMark.name = "mordent";
        const auto &m = choiceObj.asMordent();
        parseMarkDataAttributes(m, outMark);
        ornamentsFunctionsParseMordentSpecificAttributes(m, outMark);
        break;
    }
    case core::OrnamentsGroupChoice::Kind::invertedMordent: {
        outMark.name = "inverted-mordent";
        const auto &m = choiceObj.asInvertedMordent();
        parseMarkDataAttributes(m, outMark);
        ornamentsFunctionsParseMordentSpecificAttributes(m, outMark);
        break;
    }
    case core::OrnamentsGroupChoice::Kind::schleifer: {
        outMark.name = "schleifer";
        parseMarkDataAttributes(choiceObj.asSchleifer(), outMark);
        break;
    }
    case core::OrnamentsGroupChoice::Kind::tremolo: {
        const auto &tremolo = choiceObj.asTremolo();
        const auto type = tremolo.type().value_or(core::TremoloType::single()).tag();
        outMark.name = "tremolo";
        parseMarkDataAttributes(tremolo, outMark);

        api::TremoloMarkData tremoloData;

        if (tremolo.smufl().has_value())
        {
            tremoloData.smufl = tremolo.smufl()->value();
        }

        if (type == core::TremoloType::Tag::start || type == core::TremoloType::Tag::stop)
        {
            outMark.markType =
                (type == core::TremoloType::Tag::start) ? api::MarkType::tremoloStart : api::MarkType::tremoloStop;
            tremoloData.tremoloMarks = tremolo.value().value();
            outMark.choice = tremoloData;
            break;
        }

        if (type == core::TremoloType::Tag::unmeasured)
        {
            // An unmeasured tremolo has no slash count; MusicXML fixes its element text at 0.
            outMark.markType = api::MarkType::tremoloUnmeasured;
            outMark.choice = tremoloData;
            break;
        }

        if (tremoloData.smufl.has_value())
        {
            outMark.choice = tremoloData;
        }

        switch (tremolo.value().value())
        {
        case 1:
            outMark.markType = api::MarkType::tremoloSingleOne;
            break;
        case 2:
            outMark.markType = api::MarkType::tremoloSingleTwo;
            break;
        case 3:
            outMark.markType = api::MarkType::tremoloSingleThree;
            break;
        case 4:
            outMark.markType = api::MarkType::tremoloSingleFour;
            break;
        case 5:
            outMark.markType = api::MarkType::tremoloSingleFive;
            break;
        case 6:
            outMark.markType = api::MarkType::tremoloSingleSix;
            break;
        case 7:
            outMark.markType = api::MarkType::tremoloSingleSeven;
            break;
        case 8:
            outMark.markType = api::MarkType::tremoloSingleEight;
            break;
        default: {
            // MusicXML allows a one-note tremolo with a count of 0, but it would not draw any
            // slashes and there is no MarkType for it. Use three slashes, the customary number,
            // and report the change. An unmeasured tremolo also has a count of 0, but it has
            // type="unmeasured" and is handled above.
            outMark.markType = api::MarkType::tremoloSingleThree;
            auto location = measureLocation(myCursor);
            location.staffIndex = myCursor.staffIndex;
            myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::valueAdjusted, std::move(location),
                                 "tremolo with " + std::to_string(tremolo.value().value()) +
                                     " marks is not supported; using 3");
            break;
        }
        }

        break;
    }
    case core::OrnamentsGroupChoice::Kind::haydn: {
        outMark.name = "haydn";
        parseMarkDataAttributes(choiceObj.asHaydn(), outMark);
        break;
    }
    case core::OrnamentsGroupChoice::Kind::otherOrnament: {
        const auto &oa = choiceObj.asOtherOrnament();
        parseMarkDataAttributes(oa, outMark);
        const auto &value = oa.value();
        api::OtherMarkData payload;
        if (oa.smufl().has_value())
        {
            payload.smufl = oa.smufl()->toString();
        }
        outMark.choice = std::move(payload);

        if (value.empty())
        {
            outMark.name = "other-ornament";
        }
        else
        {
            outMark.name = value;
        }

        break;
    }
    default:
        break;
    }
}
} // namespace impl
} // namespace mx
