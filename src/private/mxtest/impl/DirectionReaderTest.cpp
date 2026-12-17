// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mxtest/control/CompileControl.h"
#ifdef MX_COMPILE_IMPL_TESTS

#include "cpul/cpulTestHarness.h"
#include "mx/api/OttavaData.h"
#include "mx/api/SpannerNumber.h"
#include "mx/core/OneOrMore.h"
#include "mx/core/generated/Direction.h"
#include "mx/core/generated/DirectionType.h"
#include "mx/core/generated/DirectionTypeChoice.h"
#include "mx/core/generated/NumberLevel.h"
#include "mx/core/generated/OctaveShift.h"
#include "mx/core/generated/Pedal.h"
#include "mx/core/generated/PedalType.h"
#include "mx/core/generated/PositiveInteger.h"
#include "mx/core/generated/UpDownStopContinue.h"
#include "mx/core/generated/YesNo.h"
#include "mx/impl/DirectionReader.h"

#include <memory>

using namespace mx;
using namespace mx::impl;

TEST(ottavaStart15ma, DirectionReader)
{
    const int tickTimePosition = 150;
    core::Direction dir{};
    core::OctaveShift oct{};
    oct.setType(core::UpDownStopContinue::down());
    oct.setSize(core::PositiveInteger{15});
    core::DirectionType dirType{};
    dirType.setChoice(core::DirectionTypeChoice::octaveShift(oct));
    dir.setDirectionType(core::OneOrMore<core::DirectionType>{dirType});
    MeasureCursor cursor{1, 100};
    cursor.tickTimePosition = tickTimePosition;
    DirectionReader reader{dir, cursor};
    auto directionData = reader.getDirectionData();
    CHECK_EQUAL(1, directionData.directionTypes.size());
    CHECK(directionData.directionTypes.front().isOttavaStart());
    const auto ottavaStart = directionData.directionTypes.front().ottavaStart();
    CHECK_EQUAL(tickTimePosition, ottavaStart.spannerStart.tickTimePosition);
    CHECK(api::OttavaType::o15ma == ottavaStart.ottavaType);
}

T_END

TEST(ottavaStart22maAnd22mb, DirectionReader)
{
    core::OctaveShift up{};
    up.setType(core::UpDownStopContinue::down());
    up.setSize(core::PositiveInteger{22});
    core::DirectionType upType{};
    upType.setChoice(core::DirectionTypeChoice::octaveShift(up));

    core::OctaveShift down{};
    down.setType(core::UpDownStopContinue::up());
    down.setSize(core::PositiveInteger{22});
    core::DirectionType downType{};
    downType.setChoice(core::DirectionTypeChoice::octaveShift(down));

    core::Direction direction{};
    direction.setDirectionType(core::OneOrMore<core::DirectionType>{upType});
    direction.addDirectionType(downType);

    MeasureCursor cursor{1, 100};
    DirectionReader reader{direction, cursor};
    const auto directionData = reader.getDirectionData();

    REQUIRE(directionData.directionTypes.size() == 2);
    REQUIRE(directionData.directionTypes.front().isOttavaStart());
    REQUIRE(directionData.directionTypes.back().isOttavaStart());
    CHECK(api::OttavaType::o22ma == directionData.directionTypes.front().ottavaStart().ottavaType);
    CHECK(api::OttavaType::o22mb == directionData.directionTypes.back().ottavaStart().ottavaType);
}

T_END

TEST(ottavaStart8vaAnd8vb, DirectionReader)
{
    const int tickTimePosition = 199;

    // add an 8vb start
    core::OctaveShift oct1{};
    oct1.setType(core::UpDownStopContinue::up());
    oct1.setSize(core::PositiveInteger{8});
    core::DirectionType dirType1{};
    dirType1.setChoice(core::DirectionTypeChoice::octaveShift(oct1));

    // add a phantom "continue" which should be ignored by our code
    core::OctaveShift oct2{};
    oct2.setType(core::UpDownStopContinue::continue_());
    core::DirectionType dirType2{};
    dirType2.setChoice(core::DirectionTypeChoice::octaveShift(oct2));

    // add an 8va but rely on the default 'size'
    core::OctaveShift oct3{};
    oct3.setType(core::UpDownStopContinue::down());
    oct3.setNumber(core::NumberLevel{3});
    core::DirectionType dirType3{};
    dirType3.setChoice(core::DirectionTypeChoice::octaveShift(oct3));

    core::Direction dir{};
    dir.setDirectionType(core::OneOrMore<core::DirectionType>{dirType1});
    dir.addDirectionType(dirType2);
    dir.addDirectionType(dirType3);

    MeasureCursor cursor{1, 111};
    cursor.tickTimePosition = tickTimePosition;
    DirectionReader reader{dir, cursor};
    auto directionData = reader.getDirectionData();

    CHECK_EQUAL(2, directionData.directionTypes.size());
    CHECK(directionData.directionTypes.front().isOttavaStart());
    auto ottavaStart = directionData.directionTypes.front().ottavaStart();

    CHECK_EQUAL(tickTimePosition, ottavaStart.spannerStart.tickTimePosition);
    CHECK(api::OttavaType::o8vb == ottavaStart.ottavaType);
    CHECK(ottavaStart.spannerStart.number.isUnspecified());

    CHECK(directionData.directionTypes.at(1).isOttavaStart());
    ottavaStart = directionData.directionTypes.at(1).ottavaStart();
    CHECK_EQUAL(tickTimePosition, ottavaStart.spannerStart.tickTimePosition);
    CHECK(api::OttavaType::o8va == ottavaStart.ottavaType);
    CHECK(api::SpannerNumber(3) == ottavaStart.spannerStart.number);
}

T_END

TEST(ottavaStop, DirectionReader)
{
    const int tickTimePosition = 150;
    core::OctaveShift oct{};
    oct.setType(core::UpDownStopContinue::stop());
    oct.setSize(core::PositiveInteger{15});
    core::DirectionType dirType{};
    dirType.setChoice(core::DirectionTypeChoice::octaveShift(oct));
    core::Direction dir{};
    dir.setDirectionType(core::OneOrMore<core::DirectionType>{dirType});
    MeasureCursor cursor{1, 100};
    cursor.tickTimePosition = tickTimePosition;
    DirectionReader reader{dir, cursor};
    auto directionData = reader.getDirectionData();
    CHECK_EQUAL(1, directionData.directionTypes.size());
    CHECK(directionData.directionTypes.front().isOttavaStop());
    const auto ottavaStop = directionData.directionTypes.front().ottavaStop();
    CHECK_EQUAL(tickTimePosition, ottavaStop.spannerStop.tickTimePosition);
    CHECK(ottavaStop.spannerStop.number.isUnspecified());
    CHECK(api::Bool::yes == ottavaStop.writeSize);
}

T_END

// A source stop without a size attribute records that absence, so the same spelling is written
// back. The size itself is not read: it belongs to the start (see api/OttavaData.h).
TEST(ottavaStopWithoutSize, DirectionReader)
{
    core::OctaveShift oct{};
    oct.setType(core::UpDownStopContinue::stop());
    core::DirectionType dirType{};
    dirType.setChoice(core::DirectionTypeChoice::octaveShift(oct));
    core::Direction dir{};
    dir.setDirectionType(core::OneOrMore<core::DirectionType>{dirType});
    MeasureCursor cursor{1, 100};
    DirectionReader reader{dir, cursor};
    const auto directionData = reader.getDirectionData();
    REQUIRE(directionData.directionTypes.size() == 1);
    REQUIRE(directionData.directionTypes.front().isOttavaStop());
    CHECK(api::Bool::no == directionData.directionTypes.front().ottavaStop().writeSize);
}

T_END

// A pedal line's number is what tells two lines held down at once apart, so the reader has to
// keep it (#411).
TEST(pedalLineNumber, DirectionReader)
{
    core::Pedal pedal{};
    pedal.setType(core::PedalType::start());
    pedal.setLine(core::YesNo::yes());
    pedal.setNumber(core::NumberLevel{2});
    core::DirectionType dirType{};
    dirType.setChoice(core::DirectionTypeChoice::pedal(pedal));
    core::Direction dir{};
    dir.setDirectionType(core::OneOrMore<core::DirectionType>{dirType});
    MeasureCursor cursor{1, 100};
    cursor.tickTimePosition = 150;
    DirectionReader reader{dir, cursor};
    const auto directionData = reader.getDirectionData();
    REQUIRE(directionData.directionTypes.size() == 1);
    REQUIRE(directionData.directionTypes.front().isPedal());
    const auto pedalData = directionData.directionTypes.front().pedal();
    CHECK(pedalData.kind == api::PedalLineKind::start);
    CHECK(api::SpannerNumber(2) == pedalData.number);
}

T_END

// A lone pedal line needs no number, so its absence reads as unspecified rather than as a level.
TEST(pedalLineWithoutNumber, DirectionReader)
{
    core::Pedal pedal{};
    pedal.setType(core::PedalType::stop());
    pedal.setLine(core::YesNo::yes());
    core::DirectionType dirType{};
    dirType.setChoice(core::DirectionTypeChoice::pedal(pedal));
    core::Direction dir{};
    dir.setDirectionType(core::OneOrMore<core::DirectionType>{dirType});
    MeasureCursor cursor{1, 100};
    DirectionReader reader{dir, cursor};
    const auto directionData = reader.getDirectionData();
    REQUIRE(directionData.directionTypes.size() == 1);
    REQUIRE(directionData.directionTypes.front().isPedal());
    CHECK(directionData.directionTypes.front().pedal().number.isUnspecified());
}

T_END

#endif
