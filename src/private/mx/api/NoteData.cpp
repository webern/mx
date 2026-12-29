// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/api/NoteData.h"

namespace mx
{
namespace api
{
NoteData::NoteData()
    : isRest{false}, isMeasureRest{Bool::unspecified}, isUnpitched{false}, isDisplayStepOctaveSpecified{false},
      isChord{false}, isTieStart{false}, isTieStop{false}, tieLetRing{}, incomingPartialTie{}, outgoingPartialTie{},
      isGrace{false}, graceSlash{Bool::unspecified}, graceStealTimePrevious{}, graceStealTimeFollowing{},
      graceMakeTimeTicks{}, isCue{false}, notehead{Notehead::normal}, noteheadFilled{Bool::unspecified},
      noteheadSmufl{}, noteheadParentheses{Bool::unspecified}, noteheadColor{}, pitchData{}, accidentalSmufl{},
      velocityStart{}, velocityStop{}, instruments{}, userRequestedVoiceNumber{VALUE_UNSPECIFIED},
      writeStaffNumber{Bool::unspecified}, stem{Stem::unspecified}, tickTimePosition{0}, durationData{}, beams{},
      positionData{}, printData{}, printLeger{Bool::unspecified}, noteAttachmentData{}, lyrics{}, level{}, footnote{},
      id{}
{
}
} // namespace api
} // namespace mx
