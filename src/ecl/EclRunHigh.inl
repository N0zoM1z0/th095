#pragma once

#include "../PhotoStraightLaserArgs.hpp"
#include "../PhotoRotatingLaserArgs.hpp"
#include "EclShotOpcode.hpp"

// Helpers and lexical operand access for the TH095 high handlers.
namespace th095
{
namespace EclRunHigh
{

void __fastcall DispatchShotInstruction(
    PhotoEnemyView *enemy, EclShotInstruction *instruction);

enum EclEnemyPopulationOpcode
{
    ECL_OPCODE_SPAWN_ENEMY_AT_SELF = 83,
    ECL_OPCODE_SPAWN_ENEMY_AT_OFFSET = 84,
    ECL_OPCODE_RESET_NON_PHOTO_TARGETS = 85,
};

enum EclProjectileOpcode
{
    ECL_OPCODE_SPAWN_PREPARED_BULLET_PATTERN = 99,
    ECL_OPCODE_SET_SHOT_OFFSET_XY = 100,
    ECL_OPCODE_SET_BULLET_TRANSFORM = 101,
    ECL_OPCODE_DESPAWN_BULLETS_AND_LASERS = 102,
    ECL_OPCODE_SET_BULLET_PATTERN_SOUNDS = 103,
};

enum EclPhotoCardOpcode
{
    ECL_OPCODE_BEGIN_PHOTO_CARD_SESSION = 104,
    ECL_OPCODE_FINISH_PHOTO_CARD_SESSION = 105,
};

const i16 ECL_OPCODE_PLAY_POSITIONED_SOUND = 106;

enum EclRegisteredSubroutineOpcode
{
    ECL_OPCODE_CALL_REGISTERED_SUBROUTINE = 107,
    ECL_OPCODE_SET_SUBROUTINE_SLOT = 108,
};

enum EclPhotoTargetOpcode
{
    ECL_OPCODE_SET_PHOTO_TARGET_SLOT = 109,
    ECL_OPCODE_SET_CAPTURE_SUBROUTINE = 112,
    ECL_OPCODE_SET_COMPLETION_COUNTDOWN = 114,
    ECL_OPCODE_SCHEDULE_CALL_AT_PHOTO_INDEX = 115,
};

enum EclEnemyPhaseOpcode
{
    ECL_OPCODE_SET_ALL_LIFE_VALUES = 113,
    ECL_OPCODE_STORE_PAIR_AND_RESET_ECL_TIMER = 116,
    ECL_OPCODE_COPY_CAPTURE_ID_AND_RESET_ECL_TIMER = 128,
    ECL_OPCODE_SET_PHASE_STARTING_LIFE = 139,
};

enum EclContextOpcode
{
    ECL_OPCODE_REPLACE_CHILD_CONTEXT = 117,
    ECL_OPCODE_CALL_EXTENDED_CALLBACK = 118,
    ECL_OPCODE_SET_PER_FRAME_CALLBACK = 119,
    ECL_OPCODE_ADD_SCRIPT_TIME = 121,
    ECL_OPCODE_SET_CALL_STACK_SUPPRESSION = 126,
};

// These writes are known, but no consumer establishes the bits' roles.
enum EclOpaqueControlOpcode
{
    ECL_OPCODE_SET_ENEMY_CONTROL_BIT_23 = 120,
    ECL_OPCODE_SET_ENEMY_CONTROL_BIT_28 = 138,
    ECL_OPCODE_SET_SECONDARY_CONTROL_BIT_5 = 140,
};

enum EclEnemyVisualOpcode
{
    ECL_OPCODE_QUEUE_ENEMY_VM_INTERRUPT = 124,
    ECL_OPCODE_SET_DRAW_GROUP_2_AND_CONTROL_BIT_7 = 130,
    ECL_OPCODE_CONFIGURE_ENEMY_TRAIL = 131,
    ECL_OPCODE_SET_ENEMY_DRAW_GROUP = 132,
    ECL_OPCODE_SET_ENEMY_TIMER_4CAC = 133,
    ECL_OPCODE_SET_ENEMY_VM_ROTATION_Z = 135,
};

enum EclPhotoProgressOpcode
{
    ECL_OPCODE_SET_PHOTO_LIMIT = 141,
    ECL_OPCODE_SIGNAL_PLAYER_DEATH_TRANSITION_COMPLETE = 142,
    ECL_OPCODE_SET_PHOTO_MARKER_PULSE = 143,
    ECL_OPCODE_SPAWN_PHOTO_PULSE = 144,
    ECL_OPCODE_SET_PHOTO_SCORE_MULTIPLIER = 149,
};

enum EclLaserOpcode
{
    ECL_OPCODE_SPAWN_STRAIGHT_LASER = 145,
    ECL_OPCODE_SPAWN_STRAIGHT_LASER_AIMED = 146,
    ECL_OPCODE_SPAWN_ROTATING_LASER = 147,
    ECL_OPCODE_SPAWN_ROTATING_LASER_AIMED = 148,
    ECL_OPCODE_SPAWN_EXTENDING_ROTATING_LASER = 153,
    ECL_OPCODE_SPAWN_EXTENDING_ROTATING_LASER_AIMED = 154,
    ECL_OPCODE_SPAWN_MOVING_ROTATING_LASER = 155,
    ECL_OPCODE_SPAWN_MOVING_ROTATING_LASER_AIMED = 156,
    ECL_OPCODE_SPAWN_MOVING_ROTATING_LASER_FAST_EXTENSION = 157,
};

enum EclWorldVmOpcode
{
    ECL_OPCODE_SPAWN_ENEMY_VM_AT_WORLD = 150,
    ECL_OPCODE_STORE_ENEMY_WORLD_VM_HANDLE = 151,
    ECL_OPCODE_INTERRUPT_STORED_ENEMY_VM = 152,
    ECL_OPCODE_SET_ATTACHED_VM_FOLLOW_FROZEN = 158,
};

struct SpawnAtOffsetOperands
{
    i32 subroutineId; // Raw even when operand flag 0 is set.
    Float3 offset;
};
C_ASSERT(sizeof(SpawnAtOffsetOperands) == 0x10);

// The two effect packets have distinct profile-independent owners.  Do not
// merge their overlapping prefixes: PhotoStraightLaserSpawnArgs is 0x28 and
// PhotoRotatingLaserSpawnArgs is 0x48.

template <typename Camera>
inline void AssignPhotoCameraLimit(Camera *camera, i32 value)
{
    camera->photoLimit = value;
}

// Opcode 152 queues a signed 16-bit interrupt. VC7 allocates the operand
// temporary differently when the inline receiver takes an i32 parameter.
inline void SetVmInterrupt(AnmVm *vm, i16 interrupt)
{
    vm->pendingInterrupt = interrupt;
}

// The target's inlined allocation wrapper keeps its size parameter addressable,
// so VC7.1 materializes it in RunEcl's shared temporary region before malloc.
inline void *Th095Alloc(size_t size)
{
    return malloc(*reinterpret_cast<volatile size_t *>(&size));
}

inline i32 Th095PreserveI32(i32 value)
{
    return *reinterpret_cast<volatile i32 *>(&value);
}

inline void AddTimerValue(ZunTimer *timer, i32 value)
{
    timer->Add(static_cast<f32>(value));
}

inline void SetTimerValue(ZunTimer *timer, i32 value)
{
    *timer = value;
}

inline void DecrementTimer(ZunTimer *timer, i32 value)
{
    timer->Add(static_cast<f32>(-value));
}

// These expressions expand inside RunEcl to preserve operand order and
// the compiler's temporary allocation for indirect reads and writes.
#define ECL_RAW_INT(index) (instruction->operands[(index)].asInt)

#define ECL_READ_INT(index) \
    ((instruction->operandFlags & (1U << (index))) \
         ? EclOperands::ResolveInt(enemy, ECL_RAW_INT(index)) \
         : ECL_RAW_INT(index))

#define ECL_READ_FLOAT_BITS(index) \
    ((instruction->operandFlags & (1U << (index))) \
         ? TH095_ECL_RESOLVE_FLOAT(enemy, instruction->operands[(index)]) \
         : instruction->operands[(index)].asFloat)

#define ECL_WRITE_FLOAT(index) \
    EclOperands::ResolveFloatLValue( \
        enemy, &instruction->operands[(index)].asFloat, instruction->operandFlags, (index))

#define TH095_ECL_ASSIGN_FLOAT(field, index) ((field) = ECL_READ_FLOAT_BITS(index))

} // namespace EclRunHigh
} // namespace th095
