// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/NoteFunctions.h"
#include "mx/api/MarkData.h"
#include "mx/api/SpannerData.h"
#include "mx/core/generated/EditorialVoiceGroup.h"
#include "mx/core/generated/Instrument.h"
#include "mx/core/generated/NonNegativeDecimal.h"
#include "mx/core/generated/Notations.h"
#include "mx/core/generated/NotationsChoice.h"
#include "mx/core/generated/Note.h"
#include "mx/core/generated/SmuflGlyphName.h"
#include "mx/core/generated/Stem.h"
#include "mx/core/generated/Tied.h"
#include "mx/core/generated/TiedType.h"
#include "mx/impl/AccidentalMarkFunctions.h"
#include "mx/impl/ArpeggiateFunctions.h"
#include "mx/impl/ArticulationsFunctions.h"
#include "mx/impl/CurveFunctions.h"
#include "mx/impl/DynamicsReader.h"
#include "mx/impl/EditorialFunctions.h"
#include "mx/impl/FermataFunctions.h"
#include "mx/impl/GlissandoFunctions.h"
#include "mx/impl/IdFunctions.h"
#include "mx/impl/MarkDataFunctions.h"
#include "mx/impl/NonArpeggiateFunctions.h"
#include "mx/impl/NoteReader.h"
#include "mx/impl/OrnamentsFunctions.h"
#include "mx/impl/PositionFunctions.h"
#include "mx/impl/PrintFunctions.h"
#include "mx/impl/TechnicalFunctions.h"
#include "mx/impl/TimeReader.h"
#include "mx/impl/TupletReader.h"
#include "mx/utility/Throw.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>

namespace mx
{
namespace impl
{
NoteFunctions::NoteFunctions(const core::Note &inMxNote, const MeasureCursor &inCursor, DiagnosticsContext diagnostics)
    : myNote{inMxNote}, myCursor{inCursor}, myDiagnostics{diagnostics}, myOutNoteData{}
{
}

api::NoteData NoteFunctions::parseNote() const
{
    // lock it because we have the function marked as const
    // but we are writing to a mutable NoteData (for convenience)
    std::lock_guard<std::mutex> guard{myMutex};
    myOutNoteData = api::NoteData{};
    myPartialTieElements.clear();
    impl::NoteReader reader{myNote};

    if (reader.getIsRest())
    {
        myOutNoteData.isRest = true;
        if (reader.getMeasureRest().has_value())
        {
            myOutNoteData.isMeasureRest = Converter{}.convert(*reader.getMeasureRest());
        }
    }

    myOutNoteData.isUnpitched = reader.getIsUnpitched();
    myOutNoteData.isDisplayStepOctaveSpecified = reader.getIsDisplayStepOctaveSpecified();
    myOutNoteData.isChord = reader.getIsChord();

    myOutNoteData.isGrace = reader.getIsGrace();
    myOutNoteData.isCue = reader.getIsCue();

    auto converter = Converter{};
    if (reader.getIsGraceSlashSpecified())
    {
        myOutNoteData.graceSlash = converter.convert(reader.getGraceSlash());
    }
    myOutNoteData.graceStealTimePrevious = reader.getGraceStealTimePrevious();
    myOutNoteData.graceStealTimeFollowing = reader.getGraceStealTimeFollowing();
    if (const auto makeTime = reader.getGraceMakeTime())
    {
        myOutNoteData.graceMakeTimeTicks = myCursor.convertDurationToGlobalTickScale(*makeTime);
    }
    myOutNoteData.pitchData.step = converter.convert(reader.getStep());
    myOutNoteData.pitchData.alter = reader.getAlter();
    myOutNoteData.pitchData.cents = reader.getCents();

    myOutNoteData.pitchData.accidental = api::Accidental::none;

    if (reader.getHasAccidental())
    {
        myOutNoteData.pitchData.accidental = converter.convert(reader.getAccidental());
        myOutNoteData.pitchData.isAccidentalParenthetical = reader.getIsAccidentalParenthetical();
        myOutNoteData.pitchData.isAccidentalCautionary = reader.getIsAccidentalCautionary();
        myOutNoteData.pitchData.isAccidentalEditorial = reader.getIsAccidentalEditorial();
        myOutNoteData.pitchData.isAccidentalBracketed = reader.getIsAccidentalBracketed();
        myOutNoteData.accidentalSmufl = reader.getAccidentalSmufl();
    }

    myOutNoteData.pitchData.octave = reader.getOctave();

    if (myNote.dynamics().has_value())
    {
        myOutNoteData.velocityStart = myNote.dynamics()->value().value();
    }

    if (myNote.endDynamics().has_value())
    {
        myOutNoteData.velocityStop = myNote.endDynamics()->value().value();
    }

    for (const auto &instrument : myNote.instrument())
    {
        myOutNoteData.instruments.push_back(instrument.id().toString());
    }

    myOutNoteData.userRequestedVoiceNumber = reader.getVoiceNumber();

    // Auto rule (see NoteData::writeStaffNumber): <staff> is included on a multi-staff part and
    // omitted on a single-staff part. Record an override only when the source diverges from that
    // rule, so the common case stays unspecified.
    const bool staffAutoIncludes = myCursor.getNumStaves() > 1;
    if (reader.getIsStaffSpecified() && !staffAutoIncludes)
    {
        myOutNoteData.writeStaffNumber = api::Bool::yes;
    }
    else if (!reader.getIsStaffSpecified() && staffAutoIncludes)
    {
        myOutNoteData.writeStaffNumber = api::Bool::no;
    }

    myOutNoteData.notehead = converter.convert(reader.getNoteheadValue());

    if (reader.getNoteheadFilled().has_value())
    {
        myOutNoteData.noteheadFilled = converter.convert(*reader.getNoteheadFilled());
    }

    myOutNoteData.noteheadSmufl = reader.getNoteheadSmufl();

    if (reader.getNoteheadParentheses().has_value())
    {
        myOutNoteData.noteheadParentheses = converter.convert(*reader.getNoteheadParentheses());
    }

    myOutNoteData.noteheadColor = reader.getNoteheadColor();

    if (reader.getIsDurationTypeSpecified())
    {
        myOutNoteData.durationData.durationName = converter.convert(reader.getDurationType());
        myOutNoteData.durationData.isDurationNameSpecified = true;
    }
    else
    {
        myOutNoteData.durationData.durationName = deriveNoteTypeFromDurationValue(reader);
        myOutNoteData.durationData.isDurationNameSpecified = false;
    }

    myOutNoteData.durationData.durationDots = reader.getNumDots();
    myOutNoteData.durationData.durationTimeTicks = myCursor.convertDurationToGlobalTickScale(reader.getDurationValue());
    myOutNoteData.tickTimePosition = myCursor.tickTimePosition;

    for (const auto &coreBeam : reader.getBeams())
    {
        api::BeamData beam{converter.convert(coreBeam.value())};
        beam.id = getId(coreBeam);
        myOutNoteData.beams.push_back(std::move(beam));
    }

    myOutNoteData.durationData.timeModificationActualNotes = reader.getTimeModificationActualNotes();
    myOutNoteData.durationData.timeModificationNormalNotes = reader.getTimeModificationNormalNotes();

    // An absent <normal-type> maps to unspecified rather than to the reader's derived default,
    // so the writer can tell the difference and does not invent the element on output (#428).
    if (reader.getIsTimeModificationNormalTypeSpecified())
    {
        myOutNoteData.durationData.timeModificationNormalType =
            converter.convert(reader.getTimeModificationNormalType());
        myOutNoteData.durationData.timeModificationNormalTypeDots = reader.getTimeModificationNormalTypeDots();
    }
    else
    {
        myOutNoteData.durationData.timeModificationNormalType = api::DurationName::unspecified;
        myOutNoteData.durationData.timeModificationNormalTypeDots = 0;
    }
    findPartialTies(reader);
    parseNotations();
    myOutNoteData.positionData = impl::getPositionData(myNote);
    myOutNoteData.printData = impl::getPrintData(myNote);
    if (myNote.printLeger().has_value())
    {
        myOutNoteData.printLeger = converter.convert(*myNote.printLeger());
    }

    if (reader.getIsStemSpecified())
    {
        myOutNoteData.stem = converter.convert(reader.getStem());
        myOutNoteData.stemPositionData = impl::getPositionData(*myNote.stem());
    }
    // The <tie> that says which side a partial tie is drawn on belongs to the partial tie, not to
    // an ordinary tie.
    myOutNoteData.isTieStart = reader.getIsTieStart() && !myOutNoteData.outgoingPartialTie.has_value();
    myOutNoteData.isTieStop = reader.getIsTieStop() && !myOutNoteData.incomingPartialTie.has_value();
    myOutNoteData.lyrics = reader.getLyrics();

    myOutNoteData.level = impl::getLevel(myNote.editorialVoice());
    myOutNoteData.footnote = impl::getFootnote(myNote.editorialVoice());
    myOutNoteData.positionData = impl::getPositionData(myNote);
    myOutNoteData.id = impl::getId(myNote);

    return myOutNoteData;
}

// TODO - make this work even if notes are dotted and if they are tupleted
api::DurationName NoteFunctions::deriveNoteTypeFromDurationValue(const NoteReader &reader) const
{
    const double durationValue = reader.getDurationValue();
    const double ticksPerQuarter = static_cast<double>(myCursor.getGlobalTicksPerQuarter());

    if (api::areSame(durationValue, api::DUR_QUARTERS_VALUE_QUARTER * ticksPerQuarter))
    {
        return api::DurationName::quarter;
    }

    if (api::areSame(durationValue, api::DUR_QUARTERS_VALUE_HALF * ticksPerQuarter))
    {
        return api::DurationName::half;
    }

    if (api::areSame(durationValue, api::DUR_QUARTERS_VALUE_WHOLE * ticksPerQuarter))
    {
        return api::DurationName::whole;
    }

    if (api::areSame(durationValue, api::DUR_QUARTERS_VALUE_EIGHTH * ticksPerQuarter))
    {
        return api::DurationName::eighth;
    }

    if (api::areSame(durationValue, api::DUR_QUARTERS_VALUE_16TH * ticksPerQuarter))
    {
        return api::DurationName::dur16th;
    }

    if (api::areSame(durationValue, api::DUR_QUARTERS_VALUE_32ND * ticksPerQuarter))
    {
        return api::DurationName::dur32nd;
    }

    if (api::areSame(durationValue, api::DUR_QUARTERS_VALUE_64TH * ticksPerQuarter))
    {
        return api::DurationName::dur64th;
    }

    if (api::areSame(durationValue, api::DUR_QUARTERS_VALUE_128TH * ticksPerQuarter))
    {
        return api::DurationName::dur128th;
    }

    if (api::areSame(durationValue, api::DUR_QUARTERS_VALUE_512TH * ticksPerQuarter))
    {
        return api::DurationName::dur512th;
    }

    if (api::areSame(durationValue, api::DUR_QUARTERS_VALUE_1024TH * ticksPerQuarter))
    {
        return api::DurationName::dur1024th;
    }

    return api::DurationName::unspecified;
}

// True when two <tied> elements, a start directly followed by a stop, can be one partial tie: both
// hold only what api::PartialTie holds, and they agree on it.
static bool noteFunctionsIsPartialTiePair(const core::Tied &inStart, const core::Tied &inStop)
{
    return inStart.type() == core::TiedType::start() && inStop.type() == core::TiedType::stop() &&
           isPartialTieShaped(inStart) && isPartialTieShaped(inStop) &&
           parsePartialTie(inStart) == parsePartialTie(inStop);
}

// MusicXML draws a partial tie (see api::PartialTie) as a <tied type="start"> followed by a
// <tied type="stop"> on one note. The pair alone does not say which side the tie is on, and the
// same pair is also how let-ring ties were written before MusicXML had a let-ring type. The
// note's <tie> element decides: a <tie type="stop"> that no ordinary <tied type="stop"> accounts
// for means the tie arrives from the left, and an unaccounted <tie type="start"> means it leaves
// to the right. A pair is read as a partial tie only when the <tie> elements settle the side;
// otherwise the elements are left for parseNotations to read as curves. Cue notes cannot carry
// <tie>, so their pairs are always left as curves.
void NoteFunctions::findPartialTies(const NoteReader &reader) const
{
    if (reader.getIsCue())
    {
        return;
    }

    std::vector<const core::Tied *> tieds;
    for (const auto &notations : myNote.notations())
    {
        for (const auto &notationsChoice : notations.choice())
        {
            if (notationsChoice.kind() == core::NotationsChoice::Kind::tied &&
                notationsChoice.asTied().type() != core::TiedType::letRing())
            {
                tieds.push_back(&notationsChoice.asTied());
            }
        }
    }

    std::vector<std::size_t> pairs;
    int ordinaryStarts = 0;
    int ordinaryStops = 0;
    for (std::size_t i = 0; i < tieds.size(); ++i)
    {
        if (i + 1 < tieds.size() && noteFunctionsIsPartialTiePair(*tieds.at(i), *tieds.at(i + 1)))
        {
            pairs.push_back(i);
            ++i;
            continue;
        }
        if (tieds.at(i)->type() == core::TiedType::start())
        {
            ++ordinaryStarts;
        }
        else if (tieds.at(i)->type() == core::TiedType::stop())
        {
            ++ordinaryStops;
        }
    }

    const bool isIncomingFree = reader.getIsTieStop() && ordinaryStops == 0;
    const bool isOutgoingFree = reader.getIsTieStart() && ordinaryStarts == 0;

    const auto take = [&](std::size_t inPairIndex, std::optional<api::PartialTie> &outTie) {
        outTie = parsePartialTie(*tieds.at(inPairIndex));
        myPartialTieElements.push_back(tieds.at(inPairIndex));
        myPartialTieElements.push_back(tieds.at(inPairIndex + 1));
    };

    if (pairs.size() == 1 && isIncomingFree != isOutgoingFree)
    {
        take(pairs.front(), isIncomingFree ? myOutNoteData.incomingPartialTie : myOutNoteData.outgoingPartialTie);
    }
    else if (pairs.size() == 2 && isIncomingFree && isOutgoingFree)
    {
        take(pairs.at(0), myOutNoteData.incomingPartialTie);
        take(pairs.at(1), myOutNoteData.outgoingPartialTie);
    }
}

void NoteFunctions::parseNotations() const
{
    for (const auto &notations : myNote.notations())
    {
        for (const auto &notationsChoice : notations.choice())
        {
            const auto choice = notationsChoice.kind();

            switch (choice)
            {
            case core::NotationsChoice::Kind::tied: {
                const auto &tied = notationsChoice.asTied();
                if (std::find(myPartialTieElements.cbegin(), myPartialTieElements.cend(), &tied) !=
                    myPartialTieElements.cend())
                {
                    break;
                }
                parseCurve(tied, myOutNoteData, myCursor, myDiagnostics);
                break;
            }
            case core::NotationsChoice::Kind::slur: {
                parseCurve(notationsChoice.asSlur(), myOutNoteData, myCursor, myDiagnostics);
                break;
            }
            case core::NotationsChoice::Kind::tuplet: {
                TupletReader reader{notationsChoice.asTuplet(), myCursor, myNote, myDiagnostics};
                reader.parseTuplet(myOutNoteData.noteAttachmentData.tupletStarts,
                                   myOutNoteData.noteAttachmentData.tupletStops);
                break;
            }
            case core::NotationsChoice::Kind::slide: {
                parseGlissandoOrSlide(notationsChoice.asSlide(), myOutNoteData.noteAttachmentData);
                break;
            }
            case core::NotationsChoice::Kind::glissando: {
                parseGlissandoOrSlide(notationsChoice.asGlissando(), myOutNoteData.noteAttachmentData);
                break;
            }
            case core::NotationsChoice::Kind::ornaments: {
                OrnamentsFunctions funcs{notationsChoice.asOrnaments(), myCursor, myDiagnostics};
                funcs.parseOrnaments(myOutNoteData.noteAttachmentData);
                break;
            }
            case core::NotationsChoice::Kind::technical: {
                TechnicalFunctions funcs{notationsChoice.asTechnical().choice(), myCursor};
                funcs.parseTechnical(myOutNoteData.noteAttachmentData);
                break;
            }
            case core::NotationsChoice::Kind::articulations: {
                ArticulationsFunctions funcs{notationsChoice.asArticulations().choice(), myCursor};
                funcs.parseArticulations(myOutNoteData.noteAttachmentData.marks);
                break;
            }
            case core::NotationsChoice::Kind::dynamics: {
                DynamicsReader funcs{notationsChoice.asDynamics(), myCursor};
                funcs.parseDynamics(myOutNoteData.noteAttachmentData.marks);
                break;
            }
            case core::NotationsChoice::Kind::fermata: {
                FermataFunctions funcs{notationsChoice.asFermata(), myCursor};
                myOutNoteData.noteAttachmentData.marks.emplace_back(funcs.parseFermata());
                break;
            }
            case core::NotationsChoice::Kind::arpeggiate: {
                ArpeggiateFunctions funcs{notationsChoice.asArpeggiate(), myCursor};
                myOutNoteData.noteAttachmentData.marks.emplace_back(funcs.parseArpeggiate());
                break;
            }
            case core::NotationsChoice::Kind::nonArpeggiate: {
                NonArpeggiateFunctions funcs{notationsChoice.asNonArpeggiate(), myCursor};
                myOutNoteData.noteAttachmentData.marks.emplace_back(funcs.parseNonArpeggiate());
                break;
            }
            case core::NotationsChoice::Kind::accidentalMark: {
                AccidentalMarkFunctions funcs{notationsChoice.asAccidentalMark(), myCursor};
                myOutNoteData.noteAttachmentData.marks.emplace_back(funcs.parseAccidentalMark());
                break;
            }
            case core::NotationsChoice::Kind::otherNotation: {
                const auto &other = notationsChoice.asOtherNotation();
                api::MarkData mark{api::MarkType::otherNotation};
                mark.tickTimePosition = myCursor.tickTimePosition;
                mark.name = other.value();
                parseMarkDataAttributes(other, mark);

                api::OtherNotationMarkData payload;
                Converter converter;
                payload.type = converter.convert(other.type());
                if (other.number().has_value())
                {
                    payload.number = other.number()->value();
                }
                if (other.smufl().has_value())
                {
                    payload.smufl = other.smufl()->toString();
                }
                payload.id = getId(other);
                mark.choice = std::move(payload);
                myOutNoteData.noteAttachmentData.marks.emplace_back(std::move(mark));
                break;
            }
            default:
                break;
            }
        }
    }
}
} // namespace impl
} // namespace mx
