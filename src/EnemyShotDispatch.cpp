#include "AnmManager.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoBulletManagerLayout.hpp"
#include "PhotoEnemyLayout.hpp"
#include "PhotoGamePlayer.hpp"
#include "EclInstruction.hpp"
#include "ecl/EclOperands.hpp"
#include "ecl/EclShotOpcode.hpp"

namespace th095
{
namespace EclRunHigh
{
// The packed type and color each have their own resolve bit. The eight bits
// select operands in wire order; transformFlags is always read literally.
enum EclShotOperandFlag
{
    ECL_SHOT_RESOLVE_BULLET_TYPE = 1 << 0,
    ECL_SHOT_RESOLVE_COLOR = 1 << 1,
    ECL_SHOT_RESOLVE_COUNT1 = 1 << 2,
    ECL_SHOT_RESOLVE_COUNT2 = 1 << 3,
    ECL_SHOT_RESOLVE_SPEED1 = 1 << 4,
    ECL_SHOT_RESOLVE_SPEED2 = 1 << 5,
    ECL_SHOT_RESOLVE_ANGLE = 1 << 6,
    ECL_SHOT_RESOLVE_ANGLE_STEP = 1 << 7,
};

void __fastcall DispatchShotInstruction(PhotoEnemy *enemy, EclShotInstruction *instruction)
{
    PhotoBulletSpawnDescriptor *descriptor;
    EclShotOperands *args;
    i32 packed;

    args = &instruction->operands;
    descriptor = &enemy->bulletSpawnDescriptor;

    // Preserve the TH08-ancestral nested early-return source shape.
    if (enemy->minimumPlayerDistanceSquared > 0.0f)
    {
        if (((enemy->worldPosition.x - g_PhotoPlayer->playerPosition.x) *
                 (enemy->worldPosition.x - g_PhotoPlayer->playerPosition.x) +
             (enemy->worldPosition.y - g_PhotoPlayer->playerPosition.y) *
                 (enemy->worldPosition.y - g_PhotoPlayer->playerPosition.y)) <
            enemy->minimumPlayerDistanceSquared)
            return;
    }

    descriptor->position =
        enemy->worldPosition + enemy->shootOffset;

    packed = args->bulletType;
    descriptor->bulletType = (instruction->header.operandFlags & ECL_SHOT_RESOLVE_BULLET_TYPE)
        ? EclOperands::ResolveInt(enemy, packed)
        : packed;
    descriptor->aimMode = instruction->header.opcode - ECL_OPCODE_SHOOT_FAN_AIMED;
    descriptor->count1 = (instruction->header.operandFlags & ECL_SHOT_RESOLVE_COUNT1)
        ? EclOperands::ResolveInt(enemy, args->count1)
        : args->count1;
    descriptor->count2 = (instruction->header.operandFlags & ECL_SHOT_RESOLVE_COUNT2)
        ? EclOperands::ResolveInt(enemy, args->count2)
        : args->count2;
    descriptor->angle = (instruction->header.operandFlags & ECL_SHOT_RESOLVE_ANGLE)
        ? enemy->ResolveFloat(args->angle)
        : args->angle;
    descriptor->speed1 = (instruction->header.operandFlags & ECL_SHOT_RESOLVE_SPEED1)
        ? enemy->ResolveFloat(args->speed1)
        : args->speed1;
    descriptor->angleStep = (instruction->header.operandFlags & ECL_SHOT_RESOLVE_ANGLE_STEP)
        ? enemy->ResolveFloat(args->angleStep)
        : args->angleStep;
    descriptor->speed2 = (instruction->header.operandFlags & ECL_SHOT_RESOLVE_SPEED2)
        ? enemy->ResolveFloat(args->speed2)
        : args->speed2;
    descriptor->unknown1FA = 0;
    descriptor->transformFlags = args->transformFlags;
    packed = args->color;
    descriptor->color = (instruction->header.operandFlags & ECL_SHOT_RESOLVE_COLOR)
        ? EclOperands::ResolveInt(enemy, packed)
        : packed;
    g_PhotoBulletManager->SpawnBulletPattern(descriptor);
}
}
}
