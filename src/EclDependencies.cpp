#include "AnmManager.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoEnemyEclManager.hpp"
#include "EclInstruction.hpp"
#include "ecl/EclBranchInstruction.hpp"
#include "ecl/EclContextControl.hpp"
#include "ecl/EclOperands.hpp"
#include "PhotoEnemyManagerLayout.hpp"
#include "utils.hpp"
#include "PhotoGamePlayer.hpp"
#include "ZunMath.hpp"
#include <stdlib.h>

namespace th095
{
namespace EclRunLow
{
#define DEP_READ_INT(enemy, instruction, index) \
    ((instruction)->operandFlags & (1U << (index)) \
         ? EclOperands::ResolveInt(enemy, (instruction)->operands[index].asInt) \
         : (instruction)->operands[index].asInt)
#define DEP_READ_FLOAT(enemy, instruction, index) \
    ((instruction)->operandFlags & (1U << (index)) \
         ? enemy->ResolveFloat((instruction)->operands[index].asFloat) \
         : (instruction)->operands[index].asFloat)

namespace
{
enum BoundaryMoveOperand
{
    BOUNDARY_MOVE_DURATION = 0,
    BOUNDARY_MOVE_EASING = 1,
    BOUNDARY_MOVE_SPEED = 2,
};

enum BoundaryMoveMargin
{
    BOUNDARY_MOVE_HORIZONTAL_MARGIN = 96,
    BOUNDARY_MOVE_VERTICAL_MARGIN = 48,
};

// VC7.1 emits the retail float FST but leaves the wider trig result in ST(0).
// Clang rounds a float cast. Keep the wide result so the x87 precision
// mode set by D3D8 rounds the multiply, not the trig result.
#if defined(_MSC_VER) && _MSC_VER == 1310 && !defined(__clang__)
typedef f32 BoundaryPolarTrigResult;
#else
typedef f64 BoundaryPolarTrigResult;
#endif
}

#pragma var_order(end, start)

// FUNCTION: TH095 0x00412490; TH08 0x004222B0 is the source-shape oracle.
void __fastcall StartTimedPolarDisplacement(
    PhotoEnemy *enemy, EclRawInstruction *instruction, f32 angle)
{
    // Each component resolves speed and duration again, before the timer read.
    enemy->movementInterpolationDelta.x =
        static_cast<BoundaryPolarTrigResult>(cos(static_cast<f64>(angle))) *
        DEP_READ_FLOAT(enemy, instruction, BOUNDARY_MOVE_SPEED) *
        DEP_READ_INT(enemy, instruction, BOUNDARY_MOVE_DURATION);
    enemy->movementInterpolationDelta.y =
        static_cast<BoundaryPolarTrigResult>(sin(static_cast<f64>(angle))) *
        DEP_READ_FLOAT(enemy, instruction, BOUNDARY_MOVE_SPEED) *
        DEP_READ_INT(enemy, instruction, BOUNDARY_MOVE_DURATION);
    enemy->movementInterpolationDelta.z = 0.0f;
    enemy->movementInterpolationOrigin = enemy->worldPosition;
    enemy->movementTimer =
        (enemy->movementDuration =
             DEP_READ_INT(enemy, instruction, BOUNDARY_MOVE_DURATION));
    enemy->control.movementEasing = DEP_READ_INT(enemy, instruction, BOUNDARY_MOVE_EASING);
    enemy->control.movementMode = PHOTO_ENEMY_MOVEMENT_INTERPOLATED;
}

// FUNCTION: TH095 0x00412200; TH08 0x00422020 is the source-shape oracle.
void __fastcall BeginBoundaryAwareMove(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    f32 angle;

    if (g_PhotoPlayer->playerPosition.x < enemy->position.x)
    {
        angle = AddNormalizeAngle(
            g_Rng.GetRandomF32InRange(1.5707964f) + 2.3561945f, 0.0f);
    }
    else
    {
        angle = g_Rng.GetRandomF32InRange(1.5707964f) - 0.78539819f;
    }

    if (enemy->position.x < enemy->movementBounds.lower.x + BOUNDARY_MOVE_HORIZONTAL_MARGIN)
    {
        if (angle > 1.5707964f)
            angle = 3.1415927f - angle;
        else if (angle < -1.5707964f)
            angle = -3.1415927f - angle;
    }

    if (enemy->position.x > enemy->movementBounds.upper.x - BOUNDARY_MOVE_HORIZONTAL_MARGIN)
    {
        // The nonnegative branch reflects the stored heading, not the new sample.
        if (angle < 1.5707964f && angle >= 0.0f)
            angle = 3.1415927f - enemy->movementAngle;
        else if (angle > -1.5707964f && angle <= 0.0f)
            angle = -3.1415927f - angle;
    }

    if (enemy->position.y < enemy->movementBounds.lower.y + BOUNDARY_MOVE_VERTICAL_MARGIN &&
        angle < 0.0f)
    {
        angle = -angle;
    }
    if (enemy->position.y > enemy->movementBounds.upper.y - BOUNDARY_MOVE_VERTICAL_MARGIN &&
        angle > 0.0f)
    {
        angle = -angle;
    }

    if (DEP_READ_INT(enemy, instruction, BOUNDARY_MOVE_DURATION) <= 0)
    {
        enemy->movementAngle = angle;
        enemy->speed = DEP_READ_FLOAT(enemy, instruction, BOUNDARY_MOVE_SPEED);
        enemy->control.movementMode = PHOTO_ENEMY_MOVEMENT_POLAR;
        enemy->movementDuration = 0;
        enemy->movementTimer = 0;
    }
    else
    {
        StartTimedPolarDisplacement(enemy, instruction, angle);
    }
}

// FUNCTION: TH095 0x004115A0; TH08 0x00421120 is the source-shape oracle.
void __fastcall InterpolateLinear(PhotoEnemy *enemy, EnemyEclInterpolationSlot *slot, f32 t)
{
    f32 start;
    f32 end;
    start = enemy->ResolveFloat(slot->parameters[0]);
    end = enemy->ResolveFloat(slot->parameters[1]);
    *EclOperands::ResolveFloatLValue(enemy, &slot->affectedVariable, 0, -1) =
        (end - start) * t + start;
}

// Stock VC7.1 lacks the patched TH08 var_order frontend. These scoped aliases
// map the eight real Hermite locals to target-proven identifier buckets; no
// padding or inactive storage is introduced.
#define hermiteWeight3 restartCommandProcessingLocal05
#define hermiteParameter3 averagedPanLocal12
#define hermiteWeight1 iLocal11
#define hermiteParameter2 commandCursorLocal02
#define hermiteParameter1 soundIndexLocal01
#define hermiteWeight2 jLocal00
#define hermiteWeight0 preloadBufferLocal03
#define hermiteParameter0 bufferLocal04

#pragma var_order(hermiteWeight3, hermiteParameter3, hermiteWeight1, hermiteParameter2, hermiteParameter1, hermiteWeight2, hermiteWeight0, hermiteParameter0)
// FUNCTION: TH095 0x00411600; TH08 0x00421180 is the source-shape oracle.
void __fastcall InterpolateHermite(PhotoEnemy *enemy, EnemyEclInterpolationSlot *slot, f32 t)
{
    f32 hermiteParameter0;
    f32 hermiteParameter1;
    f32 hermiteParameter2;
    f32 hermiteParameter3;
    f32 hermiteWeight0;
    f32 hermiteWeight1;
    f32 hermiteWeight2;
    f32 hermiteWeight3;
    hermiteParameter0 = enemy->ResolveFloat(slot->parameters[0]);
    hermiteParameter1 = enemy->ResolveFloat(slot->parameters[1]);
    hermiteParameter2 = enemy->ResolveFloat(slot->parameters[2]);
    hermiteParameter3 = enemy->ResolveFloat(slot->parameters[3]);
    hermiteWeight0 = (t - 1.0f) * (t - 1.0f) * (2.0f * t + 1.0f);
    hermiteWeight1 = t * t * (3.0f - 2.0f * t);
    hermiteWeight2 = (1.0f - t) * (1.0f - t) * t;
    hermiteWeight3 = (t - 1.0f) * t * t;
    *EclOperands::ResolveFloatLValue(enemy, &slot->affectedVariable, 0, -1) =
        hermiteWeight0 * hermiteParameter0 + hermiteWeight1 * hermiteParameter1 + hermiteWeight2 * hermiteParameter2 + hermiteWeight3 * hermiteParameter3;
}

#undef hermiteWeight3
#undef hermiteParameter3
#undef hermiteWeight1
#undef hermiteParameter2
#undef hermiteParameter1
#undef hermiteWeight2
#undef hermiteWeight0
#undef hermiteParameter0

// Target 0x004A4250 contains seven linear interpolation entries followed by
// the single Hermite callback.  Bind named reconstructed functions so the
// production linker, rather than hard-coded image addresses, owns relocation.
EnemyEclInterpolatorCallback g_EclInterpolatorCallbacks[8] = {
    InterpolateLinear, InterpolateLinear, InterpolateLinear, InterpolateLinear,
    InterpolateLinear, InterpolateLinear, InterpolateLinear, InterpolateHermite};

// FUNCTION: TH095 0x00411700; TH08 0x00421300 is the source-shape oracle.
void __fastcall ApplyInterpolationOperation(PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    f32 delta;
    delta = DEP_READ_FLOAT(enemy, instruction, 1) - DEP_READ_FLOAT(enemy, instruction, 2);
    *EclOperands::ResolveFloatLValue(enemy,
        reinterpret_cast<f32 *>(instruction->operands), instruction->operandFlags, 0) =
        delta * DEP_READ_FLOAT(enemy, instruction, 3) + DEP_READ_FLOAT(enemy, instruction, 2);
}

// FUNCTION: TH095 0x004117F0; TH08 0x004213F0 is the source-shape oracle.
void __fastcall InstallInterpolationSlot(PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    EnemyEclInterpolationSlot *slot;
    i32 i;
    slot = enemy->activeEclContext->interpolationSlots;
    for (i = 0; i < 8; i++, slot++)
    {
        if (slot->callback != NULL &&
            slot->affectedVariable != *reinterpret_cast<f32 *>(instruction->operands))
            continue;
        slot->timer = 0;
        slot->affectedVariable = *reinterpret_cast<f32 *>(instruction->operands);
        slot->duration = DEP_READ_INT(enemy, instruction, 1);
        slot->callbackIndex = DEP_READ_INT(enemy, instruction, 2);
        slot->easing = DEP_READ_INT(enemy, instruction, 3);
        slot->callback = g_EclInterpolatorCallbacks[slot->callbackIndex];
        slot->parameters[0] = DEP_READ_FLOAT(enemy, instruction, 4);
        slot->parameters[1] = DEP_READ_FLOAT(enemy, instruction, 5);
        slot->parameters[2] = DEP_READ_FLOAT(enemy, instruction, 6);
        slot->parameters[3] = DEP_READ_FLOAT(enemy, instruction, 7);
        break;
    }
}

// FUNCTION: TH095 0x00411A00; TH08 0x004215F0 is the source-shape oracle.
EclRawInstruction *__fastcall CompareOperands(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    switch (instruction->opcode)
    {
    case ECL_COMPARE_INT_EQUAL: if (DEP_READ_INT(enemy, instruction, 0) == DEP_READ_INT(enemy, instruction, 1)) goto compare_success; goto compare_failure;
    case ECL_COMPARE_FLOAT_EQUAL: if (DEP_READ_FLOAT(enemy, instruction, 0) == DEP_READ_FLOAT(enemy, instruction, 1)) goto compare_success; goto compare_failure;
    case ECL_COMPARE_INT_NOT_EQUAL: if (DEP_READ_INT(enemy, instruction, 0) != DEP_READ_INT(enemy, instruction, 1)) goto compare_success; goto compare_failure;
    case ECL_COMPARE_FLOAT_NOT_EQUAL: if (DEP_READ_FLOAT(enemy, instruction, 0) != DEP_READ_FLOAT(enemy, instruction, 1)) goto compare_success; goto compare_failure;
    case ECL_COMPARE_INT_LESS: if (DEP_READ_INT(enemy, instruction, 0) < DEP_READ_INT(enemy, instruction, 1)) goto compare_success; goto compare_failure;
    case ECL_COMPARE_FLOAT_LESS: if (DEP_READ_FLOAT(enemy, instruction, 0) < DEP_READ_FLOAT(enemy, instruction, 1)) goto compare_success; goto compare_failure;
    case ECL_COMPARE_INT_LESS_EQUAL: if (DEP_READ_INT(enemy, instruction, 0) <= DEP_READ_INT(enemy, instruction, 1)) goto compare_success; goto compare_failure;
    case ECL_COMPARE_FLOAT_LESS_EQUAL: if (DEP_READ_FLOAT(enemy, instruction, 0) <= DEP_READ_FLOAT(enemy, instruction, 1)) goto compare_success; goto compare_failure;
    case ECL_COMPARE_INT_GREATER: if (DEP_READ_INT(enemy, instruction, 0) > DEP_READ_INT(enemy, instruction, 1)) goto compare_success; goto compare_failure;
    case ECL_COMPARE_FLOAT_GREATER: if (DEP_READ_FLOAT(enemy, instruction, 0) > DEP_READ_FLOAT(enemy, instruction, 1)) goto compare_success; goto compare_failure;
    case ECL_COMPARE_INT_GREATER_EQUAL: if (DEP_READ_INT(enemy, instruction, 0) >= DEP_READ_INT(enemy, instruction, 1)) goto compare_success; goto compare_failure;
    case ECL_COMPARE_FLOAT_GREATER_EQUAL: if (DEP_READ_FLOAT(enemy, instruction, 0) >= DEP_READ_FLOAT(enemy, instruction, 1)) goto compare_success; goto compare_failure;
compare_success:
        enemy->activeEclContext->time =
            reinterpret_cast<const EclComparisonBranchInstruction *>(instruction)->target.time;
        return reinterpret_cast<EclRawInstruction *>(
            reinterpret_cast<u8 *>(instruction) +
            reinterpret_cast<const EclComparisonBranchInstruction *>(instruction)->target.byteOffset);
    default:
compare_failure:
        return NULL;
    }
}

// FUNCTION: TH095 0x00411F70; TH08 0x00421BD0 is the source-shape oracle.
void __fastcall CallSubOnEnemy(PhotoEnemy *enemy, EclRawInstruction *instruction, i32 rawSubId)
{
    enemy->activeEclContext->currentInstr =
        reinterpret_cast<EclRawInstruction *>(reinterpret_cast<u8 *>(instruction) + instruction->nextOffset);

    if (enemy->control.suppressEclCallStack == 0)
    {
        enemy->activeEclCallStack[enemy->activeEclCallStackDepth] =
            *enemy->activeEclContext;
    }

    g_PhotoEnemyManager->eclManager->InitializeContext(
        enemy->activeEclContext,
        static_cast<i16>(rawSubId));

    enemy->activeEclContext->scriptState.callParameters =
        g_PhotoEnemyManager->eclManager->callParameters;

    if (enemy->control.suppressEclCallStack == 0 &&
        enemy->activeEclCallStackDepth < 15)
    {
        ++enemy->activeEclCallStackDepth;
    }
}

// FUNCTION: TH095 0x00412060; TH08 0x00421CB0 is the source-shape oracle.
EclReturnDisposition __fastcall PopEclContext(PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    i32 contextIndex;

    if (enemy->control.suppressEclCallStack != 0)
        utils::DebugPrint("error : no Stack Ret\r\n");

    --enemy->activeEclCallStackDepth;
    if (enemy->activeEclCallStackDepth < 0)
    {
        contextIndex = enemy->activeEclContext->childContextSlot - 1;
        if (enemy->childEclBlocks[contextIndex] != NULL)
        {
            void *argument = enemy->childEclBlocks[contextIndex];
            free(argument);
        }
        enemy->childEclBlocks[contextIndex] = NULL;
        enemy->activeEclCallStack = &enemy->eclCallStack[0];
        enemy->activeEclContext = &enemy->mainEclContext;
        enemy->activeEclCallStackDepth = enemy->mainEclCallStackDepth;
        return ECL_RETURN_RETIRED_CHILD;
    }

    *enemy->activeEclContext =
        enemy->activeEclCallStack[enemy->activeEclCallStackDepth];
    return ECL_RETURN_RESTORED_CALLER;
}

// FUNCTION: TH095 0x00412190; TH08 0x00421DE0 is the source-shape oracle.
void __fastcall SetEnemyAnmScripts(
    PhotoEnemy *enemy, EclRawInstruction *instruction,
    i32 idleInitial, i32 moveLeft, i32 moveRight, i32 idleFromLeft,
    i32 idleFromRight, i32 special)
{
    enemy->anmScripts.idleInitial = static_cast<i16>(idleInitial);
    enemy->anmScripts.moveLeft = static_cast<i16>(moveLeft);
    enemy->anmScripts.moveRight = static_cast<i16>(moveRight);
    enemy->anmScripts.idleFromLeft = static_cast<i16>(idleFromLeft);
    enemy->anmScripts.idleFromRight = static_cast<i16>(idleFromRight);
    enemy->anmScripts.special = static_cast<i16>(special);
    enemy->anmDirection = ENEMY_ANM_DIRECTION_UNSET;
}

#undef DEP_READ_FLOAT
#undef DEP_READ_INT
}

}
