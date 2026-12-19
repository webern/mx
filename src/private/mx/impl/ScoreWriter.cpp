// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/ScoreWriter.h"
#include "mx/core/OneOrMore.h"
#include "mx/core/generated/Attributes.h"
#include "mx/core/generated/AttributesChoice.h"
#include "mx/core/generated/Defaults.h"
#include "mx/core/generated/EditorialGroup.h"
#include "mx/core/generated/GroupBarline.h"
#include "mx/core/generated/GroupName.h"
#include "mx/core/generated/GroupSymbol.h"
#include "mx/core/generated/Identification.h"
#include "mx/core/generated/MusicDataChoice.h"
#include "mx/core/generated/NameDisplay.h"
#include "mx/core/generated/PartGroup.h"
#include "mx/core/generated/PartList.h"
#include "mx/core/generated/PartListChoice.h"
#include "mx/core/generated/PartwiseMeasure.h"
#include "mx/core/generated/PartwisePart.h"
#include "mx/core/generated/ScoreHeaderGroup.h"
#include "mx/core/generated/ScorePart.h"
#include "mx/core/generated/ScorePartwise.h"
#include "mx/core/generated/Semitones.h"
#include "mx/core/generated/StaffNumber.h"
#include "mx/core/generated/StartStop.h"
#include "mx/core/generated/Transpose.h"
#include "mx/core/generated/TransposeGroup.h"
#include "mx/core/generated/TypedText.h"
#include "mx/core/generated/Work.h"
#include "mx/impl/Converter.h"
#include "mx/impl/EditorialFunctions.h"
#include "mx/impl/EncodingFunctions.h"
#include "mx/impl/LayoutFunctions.h"
#include "mx/impl/NameDisplayFunctions.h"
#include "mx/impl/PageTextFunctions.h"
#include "mx/impl/PartReader.h"
#include "mx/impl/PartWriter.h"
#include "mx/impl/PositionFunctions.h"
#include "mx/impl/PrintFunctions.h"
#include "mx/impl/TimeReader.h"

namespace mx
{
namespace impl
{
ScoreWriter::ScoreWriter(api::ScoreData inScoreData, DiagnosticsContext diagnostics)
    : myScoreData{std::move(inScoreData)}, myDiagnostics{diagnostics}, mySpannerResolver{}, myPrintLayouts{}, myMutex{},
      myPackContext{}, myOutScorePartwise{}
{
    myScoreData.sort();
    myPrintLayouts = PrintLayouts{myScoreData, myDiagnostics};

    // Resolve after sort() so the resolved spanner object addresses are the
    // ones the measure/note writers will visit.
    int partIndex = 0;
    for (const auto &part : myScoreData.parts)
    {
        mySpannerResolver.resolvePart(part, partIndex, myDiagnostics);
        ++partIndex;
    }
}

BuiltScore ScoreWriter::buildScore() const
{
    std::lock_guard<std::mutex> lock{myMutex};
    // A score from an earlier call keeps the arena that it was built in.
    myPackContext = core::PackContext{};
    myOutScorePartwise = core::ScorePartwise{myPackContext};

    switch (this->myScoreData.musicXmlVersion)
    {
    case api::MusicXmlVersion::unspecified: {
        myOutScorePartwise.setVersion(std::nullopt);
    }
    break;

    // ThreePointZero also represents parsed "4.0" documents (see ScoreReader). The "3.0"
    // written here only reaches the getCoreDocument escape hatch -- writeTo*() writes
    // version="4.0" in the XML it produces (serializeForWriting in MusicXml.cpp).
    case api::MusicXmlVersion::ThreePointZero: {
        myOutScorePartwise.setVersion(std::string{"3.0"});
    }
    break;

    default: {
        myOutScorePartwise.setVersion(std::nullopt);
    }
    break;
    }

    core::ScoreHeaderGroup header{myPackContext};

    if (!myScoreData.workTitle.empty() || !myScoreData.workNumber.empty())
    {
        core::Work work{myPackContext};
        if (!myScoreData.workTitle.empty())
        {
            work.setWorkTitle(myScoreData.workTitle);
        }
        if (!myScoreData.workNumber.empty())
        {
            work.setWorkNumber(myScoreData.workNumber);
        }
        header.setWork(std::move(work));
    }

    if (!myScoreData.movementTitle.empty())
    {
        header.setMovementTitle(myScoreData.movementTitle);
    }

    if (!myScoreData.movementNumber.empty())
    {
        header.setMovementNumber(myScoreData.movementNumber);
    }

    core::Identification identification{myPackContext};
    bool hasIdentification = false;

    if (!myScoreData.composer.empty())
    {
        core::TypedText composer{myPackContext};
        composer.setType(std::string{"composer"});
        composer.setValue(myScoreData.composer);
        identification.addCreator(std::move(composer));
        hasIdentification = true;
    }

    if (!myScoreData.lyricist.empty())
    {
        core::TypedText lyricist{myPackContext};
        lyricist.setType(std::string{"lyricist"});
        lyricist.setValue(myScoreData.lyricist);
        identification.addCreator(std::move(lyricist));
        hasIdentification = true;
    }

    if (!myScoreData.arranger.empty())
    {
        core::TypedText arranger{myPackContext};
        arranger.setType(std::string{"arranger"});
        arranger.setValue(myScoreData.arranger);
        identification.addCreator(std::move(arranger));
        hasIdentification = true;
    }

    if (!myScoreData.publisher.empty())
    {
        core::TypedText publisher{myPackContext};
        publisher.setType(std::string{"publisher"});
        publisher.setValue(myScoreData.publisher);
        identification.addCreator(std::move(publisher));
        hasIdentification = true;
    }

    for (const auto &entry : myScoreData.additionalCreators)
    {
        core::TypedText creator{myPackContext};
        creator.setType(entry.type);
        creator.setValue(entry.name);
        identification.addCreator(std::move(creator));
        hasIdentification = true;
    }

    if (!myScoreData.copyright.empty())
    {
        core::TypedText copyright{myPackContext};
        copyright.setType(myScoreData.copyrightType);
        copyright.setValue(myScoreData.copyright);
        identification.addRights(std::move(copyright));
        hasIdentification = true;
    }

    for (const auto &entry : myScoreData.additionalRights)
    {
        core::TypedText rights{myPackContext};
        rights.setType(entry.type);
        rights.setValue(entry.text);
        identification.addRights(std::move(rights));
        hasIdentification = true;
    }

    if (myScoreData.source.has_value())
    {
        identification.setSource(myScoreData.source);
        hasIdentification = true;
    }

    if (hasIdentification)
    {
        header.setIdentification(std::move(identification));
    }

    createEncoding(myScoreData.encoding, header, myDiagnostics, myPackContext);
    addDefaultsData(myScoreData.defaults, header, myDiagnostics, myPackContext);

    // <for-part> is only allowed in a concert score, so a score that uses one is written as a
    // concert score even when concertScore is not set.
    bool isConcertScore = myScoreData.concertScore;
    for (size_t p = 0; !isConcertScore && p < myScoreData.parts.size(); ++p)
    {
        const auto &measures = myScoreData.parts[p].measures;
        for (size_t m = 0; !isConcertScore && m < measures.size(); ++m)
        {
            if (!measures[m].forParts.empty())
            {
                isConcertScore = true;
                api::Location location;
                location.partIndex = static_cast<int>(p);
                location.measureIndex = static_cast<int>(m);
                myDiagnostics.report(api::Severity::info, api::DiagnosticCode::valueAdjusted, std::move(location),
                                     "a for-part is only allowed in a concert score, so the score is written as a "
                                     "concert score");
            }
        }
    }

    if (isConcertScore)
    {
        auto defaults = header.defaults().value_or(core::Defaults{myPackContext});
        defaults.setConcertScore(true);
        header.setDefaults(std::move(defaults));
    }
    createCredits(myScoreData, header, myDiagnostics, myPackContext);

    using PartPair = std::pair<core::ScorePart, core::PartwisePart>;
    using PartPairs = std::vector<PartPair>;

    // A part group is written as a start before its first part and a stop after its last part.
    const auto isPartInScore = [this](int index) {
        return index >= 0 && index < static_cast<int>(myScoreData.parts.size());
    };
    for (const auto &group : myScoreData.partGroups)
    {
        if (!isPartInScore(group.firstPartIndex) || !isPartInScore(group.lastPartIndex))
        {
            myDiagnostics.report(api::Severity::error, api::DiagnosticCode::droppedData, api::Location{},
                                 "part-group from part index " + std::to_string(group.firstPartIndex) +
                                     " to part index " + std::to_string(group.lastPartIndex) +
                                     " refers to a part the score does not have; it is not written whole");
        }
    }

    int partIndex = 0;
    PartPairs partPairs;
    for (const auto &partData : myScoreData.parts)
    {
        PartWriter partWriter{partData, partIndex, myScoreData.ticksPerQuarter, *this};
        partPairs.emplace_back(std::make_pair(partWriter.getScorePart(), partWriter.getPartwisePart()));
        ++partIndex;
    }

    // A concert score may only use <transpose> for octave transpositions. Checking the <transpose>
    // elements as written covers every way the api produces one, and the octaves have already
    // been moved into <octave-change>.
    if (isConcertScore)
    {
        for (size_t p = 0; p < partPairs.size(); ++p)
        {
            const auto measures = partPairs[p].second.measure();
            for (size_t m = 0; m < measures.size(); ++m)
            {
                for (const auto &mdc : measures[m].musicData())
                {
                    if (!mdc.isAttributes() || !mdc.asAttributes().choice().isTranspose())
                    {
                        continue;
                    }
                    for (const auto &transpose : mdc.asAttributes().choice().asTranspose())
                    {
                        const auto &group = transpose.transpose();
                        if (group.chromatic().value().value() == 0.0 && group.diatonic().value_or(0) == 0)
                        {
                            continue;
                        }
                        api::Location location;
                        location.partIndex = static_cast<int>(p);
                        location.measureIndex = static_cast<int>(m);
                        if (transpose.number().has_value())
                        {
                            location.staffIndex = transpose.number()->value() - 1;
                        }
                        myDiagnostics.report(api::Severity::warning, api::DiagnosticCode::specConflict,
                                             std::move(location),
                                             "a concert score contains a transpose that changes more than the "
                                             "octave, which MusicXML does not allow; the output was not changed");
                    }
                }
            }
        }
    }

    myOutScorePartwise.setScoreHeader(std::move(header));

    partIndex = 0;
    for (auto &partPair : partPairs)
    {
        addScorePart(partIndex, std::move(partPair.first));
        myOutScorePartwise.addPart(std::move(partPair.second));
        ++partIndex;
    }

    // The members of a braced list are made in their order, so the score is moved out before the
    // context that it was built with.
    return BuiltScore{std::move(myOutScorePartwise), std::move(myPackContext)};
}

const api::PartData &ScoreWriter::getPart(int inPartIndex) const
{
    return getScoreData().parts.at(inPartIndex);
}

void ScoreWriter::addScorePart(int partIndex, core::ScorePart scorePart) const
{
    core::ScoreHeaderGroup header = myOutScorePartwise.scoreHeader();
    core::PartList partList = header.partList();

    auto reverseStopsCompare = [&](api::PartGroupData &a, api::PartGroupData &b) { return a.number > b.number; };

    if (partIndex == 0)
    {
        if (partGroupStartExists(partIndex))
        {
            const auto grps = findPartGroupsByStartIndex(partIndex);

            for (const auto &g : grps)
            {
                partList.addPartGroup(makePartGroupStart(g));
            }
        }
        partList.setScorePart(std::move(scorePart));

        if (partGroupStopExists(partIndex))
        {
            auto grps = findPartGroupsByStopIndex(partIndex);
            std::sort(grps.begin(), grps.end(), reverseStopsCompare);

            for (const auto &g : grps)
            {
                partList.addChoice(core::PartListChoice::partGroup(makePartGroupStop(g)));
            }
        }
    }
    else
    {
        if (partGroupStartExists(partIndex))
        {
            const auto grps = findPartGroupsByStartIndex(partIndex);

            for (const auto &g : grps)
            {
                partList.addChoice(core::PartListChoice::partGroup(makePartGroupStart(g)));
            }
        }
        partList.addChoice(core::PartListChoice::scorePart(std::move(scorePart)));

        if (partGroupStopExists(partIndex))
        {
            auto grps = findPartGroupsByStopIndex(partIndex);
            std::sort(grps.begin(), grps.end(), reverseStopsCompare);

            for (const auto &g : grps)
            {
                partList.addChoice(core::PartListChoice::partGroup(makePartGroupStop(g)));
            }
        }
    }

    header.setPartList(std::move(partList));
    myOutScorePartwise.setScoreHeader(std::move(header));
}

bool ScoreWriter::partGroupStartExists(int partIndex) const
{
    for (const auto &g : myScoreData.partGroups)
    {
        if (g.firstPartIndex == partIndex)
        {
            return true;
        }
    }
    return false;
}

bool ScoreWriter::partGroupStopExists(int partIndex) const
{
    for (const auto &g : myScoreData.partGroups)
    {
        if (g.lastPartIndex == partIndex)
        {
            return true;
        }
    }
    return false;
}

std::vector<api::PartGroupData> ScoreWriter::findPartGroupsByStartIndex(int partIndex) const
{
    std::vector<api::PartGroupData> outGroups;
    for (const auto &g : myScoreData.partGroups)
    {
        if (g.firstPartIndex == partIndex)
        {
            outGroups.push_back(g);
        }
    }
    return outGroups;
}

std::vector<api::PartGroupData> ScoreWriter::findPartGroupsByStopIndex(int partIndex) const
{
    std::vector<api::PartGroupData> outGroups;
    for (const auto &g : myScoreData.partGroups)
    {
        if (g.lastPartIndex == partIndex)
        {
            outGroups.push_back(g);
        }
    }
    return outGroups;
}

core::PartGroup ScoreWriter::makePartGroupStart(const api::PartGroupData &apiGrp) const
{
    core::PartGroup mxGrp{myPackContext};
    mxGrp.setType(core::StartStop::start());

    if (apiGrp.number >= 0)
    {
        mxGrp.setNumber(std::to_string(apiGrp.number));
    }

    if (apiGrp.name.size() > 0)
    {
        core::GroupName groupName{myPackContext};
        groupName.setValue(apiGrp.name);
        mxGrp.setGroupName(std::move(groupName));
    }

    if (apiGrp.displayName.has_value())
    {
        mxGrp.setGroupNameDisplay(
            makeNameDisplay(*apiGrp.displayName, myDiagnostics, partLocation(apiGrp.firstPartIndex), myPackContext));
    }

    if (apiGrp.abbreviation.size() > 0)
    {
        core::GroupName groupAbbreviation{myPackContext};
        groupAbbreviation.setValue(apiGrp.abbreviation);
        mxGrp.setGroupAbbreviation(std::move(groupAbbreviation));
    }

    if (apiGrp.displayAbbreviation.has_value())
    {
        mxGrp.setGroupAbbreviationDisplay(makeNameDisplay(*apiGrp.displayAbbreviation, myDiagnostics,
                                                          partLocation(apiGrp.firstPartIndex), myPackContext));
    }

    Converter converter;
    if (apiGrp.bracketType != api::BracketType::unspecified)
    {
        const auto symbolValue = converter.convert(apiGrp.bracketType);
        core::GroupSymbol groupSymbol{myPackContext};
        groupSymbol.setValue(symbolValue);

        // <group-symbol> has the position attributes but not placement, halign or valign, so
        // setAttributesFromPositionData skips those members. Say so rather than drop them quietly.
        setAttributesFromPositionData(apiGrp.bracketPositionData, groupSymbol);
        if (apiGrp.bracketPositionData.placement != api::Placement::unspecified ||
            apiGrp.bracketPositionData.horizontalAlignment != api::HorizontalAlignment::unspecified ||
            apiGrp.bracketPositionData.verticalAlignment != api::VerticalAlignment::unspecified)
        {
            myDiagnostics.report(
                api::Severity::error, api::DiagnosticCode::droppedData, api::Location{},
                "a part group symbol's placement and alignment are not written; a group symbol has neither attribute");
        }

        if (apiGrp.bracketColor.has_value())
        {
            setAttributesFromColorData(*apiGrp.bracketColor, groupSymbol);
        }

        mxGrp.setGroupSymbol(std::move(groupSymbol));
    }

    // group-barline is only written when the source modeled one; the api no
    // longer fabricates a constant "yes" (see issue #219).
    if (apiGrp.groupBarline != api::GroupBarline::unspecified)
    {
        core::GroupBarline groupBarline{myPackContext};
        groupBarline.setValue(converter.convert(apiGrp.groupBarline));
        mxGrp.setGroupBarline(std::move(groupBarline));
    }

    auto groupEditorial = mxGrp.editorial();
    impl::setEditorial(apiGrp.level, apiGrp.footnote, groupEditorial);
    mxGrp.setEditorial(std::move(groupEditorial));

    return mxGrp;
}

core::PartGroup ScoreWriter::makePartGroupStop(const api::PartGroupData &apiGrp) const
{
    core::PartGroup mxGrp{myPackContext};
    mxGrp.setType(core::StartStop::stop());
    if (apiGrp.number >= 0)
    {
        mxGrp.setNumber(std::to_string(apiGrp.number));
    }
    return mxGrp;
}

PrintLayout ScoreWriter::getPartLayout(api::MeasureIndex inMeasureIndex, int inPartIndex) const
{
    return myPrintLayouts.find(inMeasureIndex, inPartIndex);
}
} // namespace impl
} // namespace mx
