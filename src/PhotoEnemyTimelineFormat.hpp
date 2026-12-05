#pragma once

#include "inttypes.hpp"

#include <stddef.h>

namespace th095
{

// On-disk ECL timeline records. Unhandled opcodes advance by recordSize.
enum PhotoEnemyTimelineOpcode
{
    TIMELINE_SPAWN_FIXED = 0,
    TIMELINE_SPAWN_FIXED_MIRRORED = 1,
    TIMELINE_SPAWN_IN_RANGE = 2,
    TIMELINE_SPAWN_ACROSS_PLAYFIELD = 3,
    TIMELINE_SPAWN_IN_RANGE_MIRRORED = 4,
    TIMELINE_SPAWN_ACROSS_PLAYFIELD_MIRRORED = 5,
    TIMELINE_REQUEST_ENEMY_SUBROUTINE = 8,
    TIMELINE_WAIT_FOR_ENEMY_INACTIVE = 10,
    TIMELINE_SPAWN_WITH_PARAMETERS = 11,
    TIMELINE_SPAWN_WITH_PARAMETERS_MIRRORED = 12,
    TIMELINE_SPAWN_FIXED_ALTERNATE = 15 // Same arguments and behavior as opcode 0.
};

struct PhotoEnemyTimelineInstruction
{
    i32 scheduledFrame; // A negative frame ends the stream.
    i16 opcode;
    u8 recordSize;      // Byte stride including this header and any payload.
    u8 unknown07;
};

typedef char PhotoEnemyTimelineInstructionLayout[
    (sizeof(PhotoEnemyTimelineInstruction) == 8 &&
     offsetof(PhotoEnemyTimelineInstruction, opcode) == 4 &&
     offsetof(PhotoEnemyTimelineInstruction, recordSize) == 6) ? 1 : -1];

struct PhotoEnemyTimelineSpawnArgs
{
    i32 subroutineId;
    f32 x;
    f32 y;
    i32 life;
    i32 itemDrop;
    i32 score;
};

struct PhotoEnemyTimelineRandomRangeArgs
{
    i32 subroutineId;
    f32 minimumX;
    f32 maximumX;
    f32 y;
    i32 life;
    i32 itemDrop;
    i32 score;
};

struct PhotoEnemyTimelineRandomWidthArgs
{
    i32 subroutineId;
    f32 y;
    i32 life;
    i32 itemDrop;
    i32 score;
};

struct PhotoEnemyTimelineExtendedSpawnArgs
{
    i32 subroutineId;
    f32 x;
    f32 y;
    i32 life;
    i32 timelineParam0;
    i32 timelineParam1;
    i32 score;
};

struct PhotoEnemyTimelineSubroutineArgs
{
    i32 enemySlot;
    i32 subroutineIndex;
};

struct PhotoEnemyTimelineWaitArgs
{
    i32 enemySlot;
};

} // namespace th095
