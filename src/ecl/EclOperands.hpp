#pragma once

#include "inttypes.hpp"

namespace th095
{
struct PhotoEnemy;

namespace EclOperands
{

// These selectors index the active ECL context, not its incoming call
// parameters or the manager's shared bank. Only the matching lvalue resolver
// can write each local bank.
enum EclLocalOperandSelector
{
    ECL_LOCAL_INT0 = 0x2710,
    ECL_LOCAL_INT1 = 0x2711,
    ECL_LOCAL_INT2 = 0x2712,
    ECL_LOCAL_INT3 = 0x2713,
    ECL_LOCAL_INT4 = 0x2714,
    ECL_LOCAL_INT5 = 0x2715,
    ECL_LOCAL_INT6 = 0x2716,
    ECL_LOCAL_INT7 = 0x2717,
    ECL_LOCAL_FLOAT0 = 0x2718,
    ECL_LOCAL_FLOAT1 = 0x2719,
    ECL_LOCAL_FLOAT2 = 0x271a,
    ECL_LOCAL_FLOAT3 = 0x271b,
    ECL_LOCAL_FLOAT4 = 0x271c,
    ECL_LOCAL_FLOAT5 = 0x271d,
    ECL_LOCAL_FLOAT6 = 0x271e,
    ECL_LOCAL_FLOAT7 = 0x271f,
    ECL_LOCAL_EXTRA_INT0 = 0x2724,
    ECL_LOCAL_EXTRA_INT1 = 0x2725,
    ECL_LOCAL_EXTRA_INT2 = 0x2726,
    ECL_LOCAL_EXTRA_INT3 = 0x2727,
    ECL_LOCAL_EXTRA_FLOAT0 = 0x275d,
    ECL_LOCAL_EXTRA_FLOAT1 = 0x275e,
    ECL_LOCAL_EXTRA_FLOAT2 = 0x275f,
    ECL_LOCAL_EXTRA_FLOAT3 = 0x2760,
};

enum EclCallParameterSelector
{
    ECL_CALL_PARAMETER_INT0 = 0x2734,
    ECL_CALL_PARAMETER_INT1 = 0x2735,
    ECL_CALL_PARAMETER_INT2 = 0x2736,
    ECL_CALL_PARAMETER_INT3 = 0x2737,
    ECL_CALL_PARAMETER_FLOAT0 = 0x2738,
    ECL_CALL_PARAMETER_FLOAT1 = 0x2739,
    ECL_CALL_PARAMETER_FLOAT2 = 0x273a,
    ECL_CALL_PARAMETER_FLOAT3 = 0x273b,
    ECL_MANAGER_PARAMETER_INT0 = 0x273c,
    ECL_MANAGER_PARAMETER_INT1 = 0x273d,
    ECL_MANAGER_PARAMETER_INT2 = 0x273e,
    ECL_MANAGER_PARAMETER_INT3 = 0x273f,
    ECL_MANAGER_PARAMETER_FLOAT0 = 0x2740,
    ECL_MANAGER_PARAMETER_FLOAT1 = 0x2741,
    ECL_MANAGER_PARAMETER_FLOAT2 = 0x2742,
    ECL_MANAGER_PARAMETER_FLOAT3 = 0x2743,
};

enum EclRandomOperandSelector
{
    ECL_RANDOM_U31 = 0x2720,
    ECL_RANDOM_F32 = 0x2721,
    ECL_RANDOM_I32 = 0x2722,
    ECL_RANDOM_F32_SIGNED = 0x2723,
    ECL_RANDOM_ANGLE = 0x2751, // Float resolver only.
};

// Coordinate selectors read worldPosition and write position.
enum EclEnemyMovementSelector
{
    ECL_ENEMY_POSITION_X = 0x272a,
    ECL_ENEMY_POSITION_Y = 0x272b,
    ECL_ENEMY_POSITION_Z = 0x272c,
    ECL_ENEMY_MOVEMENT_ANGLE = 0x2744,
    ECL_ENEMY_ANGULAR_VELOCITY = 0x2745,
    ECL_ENEMY_SPEED = 0x2746,
    ECL_ENEMY_ACCELERATION = 0x2747,
    ECL_ENEMY_ORBIT_RADIUS = 0x2748,
    ECL_ENEMY_INTERPOLATION_ORIGIN_X = 0x2749,
    ECL_ENEMY_INTERPOLATION_ORIGIN_Y = 0x274a,
    ECL_ENEMY_INTERPOLATION_ORIGIN_Z = 0x274b,
    ECL_ENEMY_ORBIT_ANGLE = 0x274c,
    ECL_ENEMY_ORBIT_ANGULAR_VELOCITY = 0x274d,
    ECL_ENEMY_INTERPOLATION_DELTA_X = 0x274e,
    ECL_ENEMY_INTERPOLATION_DELTA_Y = 0x274f,
    ECL_ENEMY_INTERPOLATION_DELTA_Z = 0x2750,
    // Read-only displacement published by the enemy update.
    ECL_ENEMY_POSITION_DELTA_X = 0x2754,
    ECL_ENEMY_POSITION_DELTA_Y = 0x2755,
    ECL_ENEMY_POSITION_DELTA_Z = 0x2756,
};

enum EclPlayerOperandSelector
{
    ECL_PLAYER_POSITION_X = 0x272d,
    ECL_PLAYER_POSITION_Y = 0x272e,
    ECL_PLAYER_POSITION_Z = 0x272f,
    ECL_ANGLE_TO_PLAYER = 0x2730,
    ECL_DISTANCE_TO_PLAYER = 0x2732,
    ECL_PLAYER_PHOTO_INDEX = 0x2761,
    ECL_PLAYER_PHOTOS_TAKEN = 0x2764,
    ECL_SHOT_ANGLE_TO_PLAYER = 0x2765,
};

enum EclEnemyStateSelector
{
    ECL_ENEMY_TIMER = 0x2731,
    ECL_ENEMY_LIFE = 0x2733,
    // Read-only in both value resolvers. The field's purpose is unknown.
    ECL_ENEMY_OPAQUE_INT_2C50 = 0x2752,
    ECL_ENEMY_ITEM_DROP_TYPE = 0x275b,
    ECL_ENEMY_SCORE = 0x275c,
};

enum EclPhotoTargetSelector
{
    ECL_PHOTO_TARGET_SLOT = 0x2753,
    ECL_SCHEDULED_PHOTO_INDEX0 = 0x2757,
    ECL_SCHEDULED_PHOTO_INDEX1 = 0x2758,
    ECL_SCHEDULED_PHOTO_INDEX2 = 0x2759,
    ECL_SCHEDULED_PHOTO_INDEX3 = 0x275a,
    ECL_FIRST_PHOTO_TARGET_WORLD_X = 0x2762,
    ECL_FIRST_PHOTO_TARGET_WORLD_Y = 0x2763,
};

i32 __fastcall ResolveInt(PhotoEnemy *enemy, i32 operand);
i32 *__fastcall ResolveIntLValue(PhotoEnemy *enemy, i32 *operand, u16 flags, i32 flagIndex);
f32 *__fastcall ResolveFloatLValue(PhotoEnemy *enemy, f32 *operand, u16 flags, i32 flagIndex);

} // namespace EclOperands
} // namespace th095
