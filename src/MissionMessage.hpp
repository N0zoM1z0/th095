#ifndef TH095_MISSION_MESSAGE_HPP
#define TH095_MISSION_MESSAGE_HPP

#include "inttypes.hpp"
#include <stddef.h>

namespace th095
{

// sprt/mission.msg starts with a signed count and one relative offset per entry.
struct MissionMessageHeader
{
    i32 entryCount;
    i32 entryOffsets[1]; // Offsets from the start of the file.
};

struct MissionMessageEntry
{
    u16 group;
    u16 scene;
    u8 faceAssetIndex;
    u8 unknown005[3];
    i32 scoreRequirement;
    u8 encodedText[1]; // Variable-length text starts here; it stays in the file buffer.
};

typedef char MissionMessageEntryOffsetsAt4[
    (offsetof(MissionMessageHeader, entryOffsets) == 0x04) ? 1 : -1];
typedef char MissionMessageEntryFields[
    (offsetof(MissionMessageEntry, scoreRequirement) == 0x08 &&
     offsetof(MissionMessageEntry, encodedText) == 0x0c) ? 1 : -1];

} // namespace th095

#endif
