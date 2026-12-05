// TH095 low opcode handlers. RunEcl includes the case labels in its
// shared switch so the handlers use one frame and one jump table.
#ifndef TH095_ECL_RUN_LOW_DECLARATIONS
#define TH095_ECL_RUN_LOW_DECLARATIONS

#include "EclOperands.hpp"
#include "../PhotoEnemyLayout.hpp"
#include "SoundPlayer.hpp"

#include <math.h>

namespace th095
{

struct PhotoEnemy;

namespace EclHelpers
{
void __fastcall ConfigurePolarMotion(
    PhotoEnemy *enemy, EclRawInstruction *instruction);
void __fastcall ConfigureRelativeMotion(
    PhotoEnemy *enemy, EclRawInstruction *instruction);
}

namespace EclRunLow
{

// Values stored in the signed 16-bit instruction opcode field.
enum EclControlFlowOpcode
{
    ECL_OPCODE_TERMINATE = 1,
    ECL_OPCODE_SET_SECONDARY_TIME = 2,
    ECL_OPCODE_NOP = 3,
    ECL_OPCODE_JUMP = 4,
    ECL_OPCODE_DECREMENT_AND_JUMP_IF_POSITIVE = 5,
    ECL_OPCODE_CALL = 52,
    ECL_OPCODE_RETURN = 53,
};

// These are script values, not new storage for the signed 16-bit wire opcode.
// Compound operations read operand 0; three-operand operations read 1 and 2.
enum EclArithmeticOpcode
{
    ECL_OPCODE_SET_INT = 6,
    ECL_OPCODE_SET_FLOAT = 7,
    ECL_OPCODE_SET_INT_RANDOM_SIGN = 8,
    ECL_OPCODE_SET_FLOAT_RANDOM_SIGN = 9,
    ECL_OPCODE_INT_ADD_ASSIGN = 10,
    ECL_OPCODE_INT_SUBTRACT_ASSIGN = 11,
    ECL_OPCODE_INT_MULTIPLY_ASSIGN = 12,
    ECL_OPCODE_INT_DIVIDE_ASSIGN = 13,
    ECL_OPCODE_INT_REMAINDER_ASSIGN = 14,
    ECL_OPCODE_FLOAT_ADD_ASSIGN = 15,
    ECL_OPCODE_FLOAT_SUBTRACT_ASSIGN = 16,
    ECL_OPCODE_FLOAT_MULTIPLY_ASSIGN = 17,
    ECL_OPCODE_FLOAT_DIVIDE_ASSIGN = 18,
    ECL_OPCODE_FLOAT_REMAINDER_ASSIGN = 19,
    ECL_OPCODE_INT_ADD = 20,
    ECL_OPCODE_INT_SUBTRACT = 21,
    ECL_OPCODE_INT_MULTIPLY = 22,
    ECL_OPCODE_INT_DIVIDE = 23,
    ECL_OPCODE_INT_REMAINDER = 24,
    ECL_OPCODE_FLOAT_ADD = 25,
    ECL_OPCODE_FLOAT_SUBTRACT = 26,
    ECL_OPCODE_FLOAT_MULTIPLY = 27,
    ECL_OPCODE_FLOAT_DIVIDE = 28,
    ECL_OPCODE_FLOAT_REMAINDER = 29,
    ECL_OPCODE_INT_INCREMENT = 30,
    ECL_OPCODE_INT_DECREMENT = 31,
    ECL_OPCODE_FLOAT_SINE = 32,
    ECL_OPCODE_FLOAT_COSINE = 33,
    ECL_OPCODE_POINT_ANGLE = 34,
    ECL_OPCODE_NORMALIZE_ANGLE = 37,
    ECL_OPCODE_POLAR_TO_CARTESIAN = 38,
    ECL_OPCODE_POINT_DISTANCE = 39,
    ECL_OPCODE_POLAR_TO_CARTESIAN_Y_THEN_X = 136,
    ECL_OPCODE_RANDOM_ANGLE_BY_HORIZONTAL_REGION = 137,
};

enum EclInterpolationOpcode
{
    ECL_OPCODE_INTERPOLATE_VALUE = 35,
    ECL_OPCODE_INSTALL_INTERPOLATION = 36,
};

// ECL interpolation slots store a full signed word. Values other than 1–6
// leave progress unmodified; this is not the compact enemy movement field.
enum EclInterpolationEasing
{
    ECL_INTERPOLATION_LINEAR = 0,
    ECL_INTERPOLATION_IN_QUADRATIC = 1,
    ECL_INTERPOLATION_IN_CUBIC = 2,
    ECL_INTERPOLATION_IN_QUARTIC = 3,
    ECL_INTERPOLATION_OUT_QUADRATIC = 4,
    ECL_INTERPOLATION_OUT_CUBIC = 5,
    ECL_INTERPOLATION_OUT_QUARTIC = 6,
};

// Both banks use the same six enemy script slots. Only the resource
// selected by alternateAnmBank differs.
enum EclEnemyAnmOpcode
{
    ECL_OPCODE_PLAY_PRIMARY_ANM = 54,
    ECL_OPCODE_SET_PRIMARY_ANM_SEQUENCE = 55,
    ECL_OPCODE_SET_PRIMARY_ANM_SCRIPTS = 56,
    ECL_OPCODE_PLAY_ALTERNATE_ANM = 58,
    ECL_OPCODE_SET_ALTERNATE_ANM_SEQUENCE = 59,
    ECL_OPCODE_SET_ALTERNATE_ANM_SCRIPTS = 60,
    ECL_OPCODE_PLAY_SPECIAL_ANM = 62,
};

// These commands publish the compact enemy's movement state. The per-frame
// movement update consumes the selected mode separately from the clamp flag.
enum EclEnemyMovementOpcode
{
    ECL_OPCODE_SET_POSITION = 63,
    ECL_OPCODE_INTERPOLATE_TO_WORLD_POINT = 64,
    ECL_OPCODE_SET_POLAR_MOTION = 65,
    ECL_OPCODE_MOVE_IN_DIRECTION = 66,
    ECL_OPCODE_MOVE_WITH_BOUNDARY_BIASED_ANGLE = 67,
    ECL_OPCODE_SET_AIMED_ANGLE_AND_SPEED = 68,
    ECL_OPCODE_MOVE_IN_DIRECTION_AIM_IF_UNTIMED = 69,
    ECL_OPCODE_SET_ANGULAR_VELOCITY = 70,
    ECL_OPCODE_SET_ACCELERATION = 71,
    ECL_OPCODE_ORBIT_AROUND_POINT = 72,
    ECL_OPCODE_ORBIT_AROUND_CURRENT_POSITION = 73,
    ECL_OPCODE_UPDATE_ORBIT_VELOCITIES = 74,
    ECL_OPCODE_SET_MOVEMENT_BOUNDS = 75,
    ECL_OPCODE_DISABLE_MOVEMENT_BOUNDS = 76,
};

enum EclEnemyInteractionOpcode
{
    ECL_OPCODE_SET_HITBOX_XY = 77,
    ECL_OPCODE_SET_SECONDARY_XY_SIZE = 78,
    ECL_OPCODE_SET_INTERACTION_FLAGS = 79,
    ECL_OPCODE_APPLY_INTERACTION_MASK = 80,
    ECL_OPCODE_CLEAR_INTERACTION_MASK = 81,
    ECL_OPCODE_SET_MINIMUM_SHOT_DISTANCE = 82,
};

// Opcodes 79–81 use the same operand mask. An asserted bit can either set
// or clear its destination field, depending on the field's polarity.
enum EclEnemyControlOperand
{
    ECL_ENEMY_CONTROL_BIT_0 = 1,
    ECL_ENEMY_CONTROL_DISABLE_COLLISION = 2,
    ECL_ENEMY_CONTROL_BIT_2 = 4,
    ECL_ENEMY_CONTROL_HIDE_DRAW_GROUP = 8,
    ECL_ENEMY_CONTROL_SKIP_OFFSCREEN_CHECK = 0x10,
    ECL_ENEMY_CONTROL_BIT_5 = 0x20,
};

void __fastcall ApplyInterpolationOperation(
    PhotoEnemy *enemy, EclRawInstruction *instruction);
void __fastcall InstallInterpolationSlot(
    PhotoEnemy *enemy, EclRawInstruction *instruction);
void __fastcall CallSubOnEnemy(PhotoEnemy *enemy,
                               EclRawInstruction *instruction, i32 rawSubId);
i32 __fastcall PopEclContext(PhotoEnemy *enemy,
                             EclRawInstruction *instruction);
void __fastcall SetEnemyAnmScripts(
    PhotoEnemy *enemy, EclRawInstruction *instruction,
    i32 idleInitial, i32 moveLeft, i32 moveRight, i32 idleFromLeft,
    i32 idleFromRight, i32 special);

// The target helper at 0x00412200 receives the enemy in ECX and
// the current instruction in EDX.
void __fastcall BeginBoundaryAwareMove(
    PhotoEnemy *enemy, EclRawInstruction *instruction);

EclRawInstruction *__fastcall CompareOperands(
    PhotoEnemy *enemy, EclRawInstruction *instruction);

} // namespace EclRunLow
} // namespace th095

#endif // TH095_ECL_RUN_LOW_DECLARATIONS

#if !defined(TH095_ECL_RUN_DECLARATIONS_ONLY)

#if !defined(TH095_ECL_RUN_LOW_BODY) || !defined(TH095_ECL_RUN_SHARED_SWITCH)
#error EclRunLow.inl opcode body must be included inside PhotoEclManager::RunEcl
#endif

#define RawInt(insn, index) \
    ((insn)->operands[(index)].asInt)
#define RawFloat(insn, index) \
    ((insn)->operands[(index)].asFloat)
#define ReadInt(owner, insn, index) \
    (((insn)->operandFlags & (1U << (index))) \
         ? EclOperands::ResolveInt(owner, RawInt((insn), (index))) \
         : RawInt((insn), (index)))
#define ReadFloat(index) \
    ((instruction->operandFlags & (1U << (index))) \
         ? enemy->ResolveFloat(instruction->operands[(index)].asFloat) \
         : instruction->operands[(index)].asFloat)
#define WriteInt(owner, insn, index) \
    EclOperands::ResolveIntLValue(owner, &RawInt((insn), (index)), \
                                  (insn)->operandFlags, (index))
#define WriteFloat(owner, insn, index) \
    EclOperands::ResolveFloatLValue(owner, &RawFloat((insn), (index)), \
                                    (insn)->operandFlags, (index))
    f32 angle;
    f32 magnitude;
    f32 lhsFloat;
    f32 rhsFloat;

    case ECL_OPCODE_TERMINATE:
        return ZUN_ERROR;

    case ECL_OPCODE_SET_SECONDARY_TIME:
        context->secondaryTime = ReadInt(enemy, instruction, 0);
        break;

    case ECL_OPCODE_NOP:
        break; // dispatch-table entry is the ordinary advance path

    case ECL_OPCODE_DECREMENT_AND_JUMP_IF_POSITIVE:
        --*WriteInt(enemy, instruction, 2);
        if (ReadInt(enemy, instruction, 2) <= 0)
            goto low_advance_instruction;
        // A positive counter takes the same raw time and byte displacement as JUMP.

    case ECL_OPCODE_JUMP:
        context->time =
            reinterpret_cast<const EclJumpInstruction *>(instruction)->target.time;
        instruction = reinterpret_cast<EclRawInstruction *>(
            reinterpret_cast<u8 *>(instruction) +
            reinterpret_cast<const EclJumpInstruction *>(instruction)->target.byteOffset);
        goto low_redispatch_instruction;

    case ECL_OPCODE_SET_INT:
        *WriteInt(enemy, instruction, 0) = ReadInt(enemy, instruction, 1);
        break;
    case ECL_OPCODE_SET_FLOAT:
        *WriteFloat(enemy, instruction, 0) = ReadFloat(1);
        break;
    case ECL_OPCODE_SET_INT_RANDOM_SIGN:
        *WriteInt(enemy, instruction, 0) =
            (g_Rng.GetRandomU16() & 1U ? 1 : -1) * ReadInt(enemy, instruction, 1);
        break;
    case ECL_OPCODE_SET_FLOAT_RANDOM_SIGN:
        *WriteFloat(enemy, instruction, 0) =
            (g_Rng.GetRandomU16() & 1U ? 1.0f : -1.0f) *
            ReadFloat(1);
        break;

    case ECL_OPCODE_INT_ADD_ASSIGN:
        *WriteInt(enemy, instruction, 0) += ReadInt(enemy, instruction, 1);
        break;
    case ECL_OPCODE_FLOAT_ADD_ASSIGN:
        *WriteFloat(enemy, instruction, 0) += ReadFloat(1);
        break;
    case ECL_OPCODE_INT_SUBTRACT_ASSIGN:
        *WriteInt(enemy, instruction, 0) -= ReadInt(enemy, instruction, 1);
        break;
    case ECL_OPCODE_FLOAT_SUBTRACT_ASSIGN:
        *WriteFloat(enemy, instruction, 0) -= ReadFloat(1);
        break;
    case ECL_OPCODE_INT_MULTIPLY_ASSIGN:
        *WriteInt(enemy, instruction, 0) *= ReadInt(enemy, instruction, 1);
        break;
    case ECL_OPCODE_FLOAT_MULTIPLY_ASSIGN:
        *WriteFloat(enemy, instruction, 0) *= ReadFloat(1);
        break;
    case ECL_OPCODE_INT_DIVIDE_ASSIGN:
        *WriteInt(enemy, instruction, 0) /= ReadInt(enemy, instruction, 1);
        break;
    case ECL_OPCODE_FLOAT_DIVIDE_ASSIGN:
        *WriteFloat(enemy, instruction, 0) /= ReadFloat(1);
        break;
    case ECL_OPCODE_INT_REMAINDER_ASSIGN:
        *WriteInt(enemy, instruction, 0) %= ReadInt(enemy, instruction, 1);
        break;
    case ECL_OPCODE_FLOAT_REMAINDER_ASSIGN:
        *WriteFloat(enemy, instruction, 0) =
            fmodf(ReadFloat(0),
                  ReadFloat(1));
        break;

    case ECL_OPCODE_INT_ADD:
        *WriteInt(enemy, instruction, 0) = ReadInt(enemy, instruction, 1) + ReadInt(enemy, instruction, 2);
        break;
    case ECL_OPCODE_FLOAT_ADD:
        *WriteFloat(enemy, instruction, 0) = ReadFloat(1) + ReadFloat(2);
        break;
    case ECL_OPCODE_INT_SUBTRACT:
        *WriteInt(enemy, instruction, 0) = ReadInt(enemy, instruction, 1) - ReadInt(enemy, instruction, 2);
        break;
    case ECL_OPCODE_FLOAT_SUBTRACT:
        *WriteFloat(enemy, instruction, 0) = ReadFloat(1) - ReadFloat(2);
        break;
    case ECL_OPCODE_INT_MULTIPLY:
        *WriteInt(enemy, instruction, 0) = ReadInt(enemy, instruction, 1) * ReadInt(enemy, instruction, 2);
        break;
    case ECL_OPCODE_FLOAT_MULTIPLY:
        *WriteFloat(enemy, instruction, 0) = ReadFloat(1) * ReadFloat(2);
        break;
    case ECL_OPCODE_INT_DIVIDE:
        *WriteInt(enemy, instruction, 0) = ReadInt(enemy, instruction, 1) / ReadInt(enemy, instruction, 2);
        break;
    case ECL_OPCODE_FLOAT_DIVIDE:
        *WriteFloat(enemy, instruction, 0) = ReadFloat(1) / ReadFloat(2);
        break;
    case ECL_OPCODE_INT_REMAINDER:
        *WriteInt(enemy, instruction, 0) = ReadInt(enemy, instruction, 1) % ReadInt(enemy, instruction, 2);
        break;
    case ECL_OPCODE_FLOAT_REMAINDER:
        *WriteFloat(enemy, instruction, 0) =
            fmodf(ReadFloat(1),
                  ReadFloat(2));
        break;
    case ECL_OPCODE_INT_INCREMENT:
        ++*WriteInt(enemy, instruction, 0);
        break;
    case ECL_OPCODE_INT_DECREMENT:
        --*WriteInt(enemy, instruction, 0);
        break;
    case ECL_OPCODE_FLOAT_SINE:
        *WriteFloat(enemy, instruction, 0) = sinf(ReadFloat(1));
        break;
    case ECL_OPCODE_FLOAT_COSINE:
        *WriteFloat(enemy, instruction, 0) = cosf(ReadFloat(1));
        break;
    case ECL_OPCODE_POINT_ANGLE:
        *WriteFloat(enemy, instruction, 0) = atan2f(ReadFloat(4) - ReadFloat(2),
                  ReadFloat(3) - ReadFloat(1));
        break;

    case ECL_OPCODE_NORMALIZE_ANGLE:
        *WriteFloat(enemy, instruction, 0) =
            AddNormalizeAngle(ReadFloat(0), 0.0f);
        break;

    case ECL_OPCODE_INTERPOLATE_VALUE:
        ApplyInterpolationOperation(enemy, instruction);
        break;

    case ECL_OPCODE_INSTALL_INTERPOLATION:
        InstallInterpolationSlot(enemy, instruction);
        break;

    case ECL_OPCODE_POLAR_TO_CARTESIAN:
        rhsFloat = AddNormalizeAngle(ReadFloat(2), 0.0f);
        magnitude = ReadFloat(3);
        *WriteFloat(enemy, instruction, 0) = cosf(rhsFloat) * magnitude;
        *WriteFloat(enemy, instruction, 1) = sinf(rhsFloat) * magnitude;
        break;

    case ECL_OPCODE_POINT_DISTANCE:
        angle = ReadFloat(1) - ReadFloat(3);
        lhsFloat = ReadFloat(2) - ReadFloat(4);
        *WriteFloat(enemy, instruction, 0) =
            sqrtf(angle * angle + lhsFloat * lhsFloat);
        break;

    // 0x004215F0 comparison order is ==, !=, <, <=, >, >=, with integer
    // and float variants interleaved.  Successful branches use raw operands
    // 2 and 3 for the replacement time and signed bytecode displacement.
    case ECL_COMPARE_INT_EQUAL:
    case ECL_COMPARE_FLOAT_EQUAL:
    case ECL_COMPARE_INT_NOT_EQUAL:
    case ECL_COMPARE_FLOAT_NOT_EQUAL:
    case ECL_COMPARE_INT_LESS:
    case ECL_COMPARE_FLOAT_LESS:
    case ECL_COMPARE_INT_LESS_EQUAL:
    case ECL_COMPARE_FLOAT_LESS_EQUAL:
    case ECL_COMPARE_INT_GREATER:
    case ECL_COMPARE_FLOAT_GREATER:
    case ECL_COMPARE_INT_GREATER_EQUAL:
    case ECL_COMPARE_FLOAT_GREATER_EQUAL:
    {
        EclRawInstruction *branch = CompareOperands(
            enemy, instruction);
        if (branch)
        {
            instruction = branch;
            goto low_redispatch_instruction;
        }
        break;
    }

    case ECL_OPCODE_CALL:
        CallSubOnEnemy(enemy, instruction, RawInt(instruction, 0));
        goto restart_context;

    case ECL_OPCODE_RETURN:
        if (!PopEclContext(enemy, instruction))
            goto restart_context;
        // An exhausted child stack is retired instead of restoring a caller.
        goto low_select_next_context;

    case ECL_OPCODE_PLAY_PRIMARY_ANM:
        g_PhotoEnemyManager->enemyAnm->SetAndExecuteScriptIdx(
            &enemy->vm, ReadInt(enemy, instruction, 0));
        enemy->control.alternateAnmBank = 0;
        break;
    case ECL_OPCODE_SET_PRIMARY_ANM_SEQUENCE:
        lhsInt = ReadInt(enemy, instruction, 0);
        SetEnemyAnmScripts(enemy, instruction, lhsInt, lhsInt + 1,
                           lhsInt + 2, lhsInt + 3, lhsInt + 4, lhsInt + 5);
        enemy->control.alternateAnmBank = 0;
        break;
    case ECL_OPCODE_SET_PRIMARY_ANM_SCRIPTS:
        SetEnemyAnmScripts(enemy, instruction,
                           ReadInt(enemy, instruction, 0),
                           ReadInt(enemy, instruction, 1),
                           ReadInt(enemy, instruction, 2),
                           ReadInt(enemy, instruction, 3),
                           ReadInt(enemy, instruction, 4),
                           ReadInt(enemy, instruction, 5));
        enemy->control.alternateAnmBank = 0;
        break;
    case ECL_OPCODE_PLAY_ALTERNATE_ANM:
        g_PhotoEnemyManager->unknown4dfc->SetAndExecuteScriptIdx(
            &enemy->vm, ReadInt(enemy, instruction, 0));
        enemy->control.alternateAnmBank = 1;
        break;
    case ECL_OPCODE_SET_ALTERNATE_ANM_SEQUENCE:
        lhsInt = ReadInt(enemy, instruction, 0);
        SetEnemyAnmScripts(enemy, instruction, lhsInt, lhsInt + 1,
                           lhsInt + 2, lhsInt + 3, lhsInt + 4, lhsInt + 5);
        enemy->control.alternateAnmBank = 1;
        break;
    case ECL_OPCODE_SET_ALTERNATE_ANM_SCRIPTS:
        SetEnemyAnmScripts(enemy, instruction,
                           ReadInt(enemy, instruction, 0),
                           ReadInt(enemy, instruction, 1),
                           ReadInt(enemy, instruction, 2),
                           ReadInt(enemy, instruction, 3),
                           ReadInt(enemy, instruction, 4),
                           ReadInt(enemy, instruction, 5));
        enemy->control.alternateAnmBank = 1;
        break;
    case ECL_OPCODE_PLAY_SPECIAL_ANM:
        if (!enemy->control.alternateAnmBank)
        {
            g_PhotoEnemyManager->enemyAnm
                ->SetAndExecuteScriptIdx(
                &enemy->vm,
                enemy->anmScripts.special);
        }
        else
        {
            g_PhotoEnemyManager->unknown4dfc
                ->SetAndExecuteScriptIdx(
                &enemy->vm,
                enemy->anmScripts.special);
        }
        break;

    case ECL_OPCODE_SET_POSITION:
        enemy->position.x = ReadFloat(0);
        enemy->position.y = ReadFloat(1);
        enemy->position.z = 0.0f;
        enemy->ClampPosition();
        break;
    case ECL_OPCODE_INTERPOLATE_TO_WORLD_POINT:
        EclHelpers::ConfigureRelativeMotion(enemy, instruction);
        break;
    case ECL_OPCODE_SET_POLAR_MOTION:
        enemy->movementAngle = AddNormalizeAngle(ReadFloat(0), 0.0f);
        enemy->speed = ReadFloat(1);
        enemy->control.movementMode = PHOTO_ENEMY_MOVEMENT_POLAR;
        enemy->movementDuration = 0;
        enemy->movementTimer = 0;
        break;
    case ECL_OPCODE_MOVE_IN_DIRECTION:
        if (ReadInt(enemy, instruction, 0) <= 0)
        {
            enemy->movementAngle = AddNormalizeAngle(ReadFloat(2), 0.0f);
            enemy->speed = ReadFloat(3);
            enemy->control.movementMode = PHOTO_ENEMY_MOVEMENT_POLAR;
            enemy->movementDuration = 0;
            enemy->movementTimer = 0;
        }
        else
        {
            EclHelpers::ConfigurePolarMotion(enemy, instruction);
        }
        break;
    case ECL_OPCODE_MOVE_WITH_BOUNDARY_BIASED_ANGLE:
        BeginBoundaryAwareMove(enemy, instruction);
        break;
    case ECL_OPCODE_SET_AIMED_ANGLE_AND_SPEED:
        // Change the aim without restarting the active movement mode.
        enemy->movementAngle =
            AddNormalizeAngle(
                ReadFloat(0),
                g_PhotoPlayer->AngleFromPoint(
                    &enemy->position));
        enemy->speed = ReadFloat(1);
        break;
    case ECL_OPCODE_MOVE_IN_DIRECTION_AIM_IF_UNTIMED:
        if (ReadInt(enemy, instruction, 0) <= 0)
        {
            enemy->movementAngle =
                AddNormalizeAngle(
                    ReadFloat(2),
                    g_PhotoPlayer->AngleFromPoint(
                        &enemy->position));
            enemy->speed = ReadFloat(3);
            enemy->control.movementMode = PHOTO_ENEMY_MOVEMENT_POLAR;
            // Only this untimed path aims at the player; it also resolves the
            // duration again rather than reusing the value from the branch.
            enemy->movementTimer =
                (enemy->movementDuration = ReadInt(enemy, instruction, 0));
        }
        else
        {
            EclHelpers::ConfigurePolarMotion(enemy, instruction);
        }
        break;

    case ECL_OPCODE_SET_ANGULAR_VELOCITY:
        enemy->angularVelocity = ReadFloat(0);
        enemy->control.movementMode = PHOTO_ENEMY_MOVEMENT_POLAR;
        break;
    case ECL_OPCODE_SET_ACCELERATION:
        enemy->acceleration = ReadFloat(0);
        enemy->control.movementMode = PHOTO_ENEMY_MOVEMENT_POLAR;
        break;
    case ECL_OPCODE_ORBIT_AROUND_POINT:
        enemy->movementTimer =
            (enemy->movementDuration = ReadInt(enemy, instruction, 0));
        enemy->movementInterpolationOrigin.x = ReadFloat(1);
        enemy->movementInterpolationOrigin.y = ReadFloat(2);
        enemy->orbitAngle = ReadFloat(3);
        enemy->orbitAngularVelocity = ReadFloat(4);
        enemy->orbitRadius = ReadFloat(5);
        enemy->radialVelocity = ReadFloat(6);
        enemy->control.movementMode = PHOTO_ENEMY_MOVEMENT_ORBIT;
        break;
    case ECL_OPCODE_ORBIT_AROUND_CURRENT_POSITION:
        enemy->movementTimer =
            (enemy->movementDuration = ReadInt(enemy, instruction, 0));
        enemy->movementInterpolationOrigin = enemy->position;
        enemy->orbitAngle = ReadFloat(1);
        enemy->orbitAngularVelocity = ReadFloat(2);
        enemy->orbitRadius = 0.0f;
        enemy->radialVelocity = ReadFloat(3);
        enemy->control.movementMode = PHOTO_ENEMY_MOVEMENT_ORBIT;
        break;
    case ECL_OPCODE_UPDATE_ORBIT_VELOCITIES:
        enemy->movementTimer =
            (enemy->movementDuration = ReadInt(enemy, instruction, 0));
        enemy->orbitAngularVelocity = ReadFloat(1);
        enemy->radialVelocity = ReadFloat(2);
        enemy->control.movementMode = PHOTO_ENEMY_MOVEMENT_ORBIT;
        break;
    case ECL_OPCODE_SET_MOVEMENT_BOUNDS:
        enemy->movementBounds.lower.x = ReadFloat(0);
        enemy->movementBounds.lower.y = ReadFloat(1);
        enemy->movementBounds.upper.x = ReadFloat(2);
        enemy->movementBounds.upper.y = ReadFloat(3);
        enemy->control.clampToMovementBounds = 1;
        break;
    case ECL_OPCODE_DISABLE_MOVEMENT_BOUNDS:
        enemy->control.clampToMovementBounds = 0;
        break;
    case ECL_OPCODE_SET_HITBOX_XY:
        enemy->collisionSize.x = ReadFloat(0);
        enemy->collisionSize.y = ReadFloat(1);
        break;
    case ECL_OPCODE_SET_SECONDARY_XY_SIZE:
        enemy->secondaryHitboxDimensions.x = ReadFloat(0);
        enemy->secondaryHitboxDimensions.y = ReadFloat(1);
        break;

    case ECL_OPCODE_SET_INTERACTION_FLAGS:
        lhsInt = ReadInt(enemy, instruction, 0);
        enemy->control.unknown006 = (lhsInt & ECL_ENEMY_CONTROL_BIT_0) == 0;
        enemy->control.collidable =
            (lhsInt & ECL_ENEMY_CONTROL_DISABLE_COLLISION) == 0;
        enemy->control.unknown003 = (lhsInt & ECL_ENEMY_CONTROL_BIT_2) == 0;
        enemy->control.hiddenFromDrawGroups =
            (lhsInt & ECL_ENEMY_CONTROL_HIDE_DRAW_GROUP) != 0;
        enemy->control.skipOffscreenCheck =
            (lhsInt & ECL_ENEMY_CONTROL_SKIP_OFFSCREEN_CHECK) != 0;
        enemy->secondaryControl.unknown003 =
            (lhsInt & ECL_ENEMY_CONTROL_BIT_5) != 0;
        break;

    case ECL_OPCODE_APPLY_INTERACTION_MASK:
        lhsInt = ReadInt(enemy, instruction, 0);
        if (lhsInt & ECL_ENEMY_CONTROL_BIT_0)
            enemy->control.unknown006 = 0;
        if (lhsInt & ECL_ENEMY_CONTROL_DISABLE_COLLISION)
            enemy->control.collidable = 0;
        if (lhsInt & ECL_ENEMY_CONTROL_BIT_2)
            enemy->control.unknown003 = 0;
        if (lhsInt & ECL_ENEMY_CONTROL_HIDE_DRAW_GROUP)
            enemy->control.hiddenFromDrawGroups = 1;
        if (lhsInt & ECL_ENEMY_CONTROL_SKIP_OFFSCREEN_CHECK)
            enemy->control.skipOffscreenCheck = 1;
        if (lhsInt & ECL_ENEMY_CONTROL_BIT_5)
            enemy->secondaryControl.unknown003 = 1;
        break;

    case ECL_OPCODE_CLEAR_INTERACTION_MASK:
        lhsInt = ReadInt(enemy, instruction, 0);
        if (lhsInt & ECL_ENEMY_CONTROL_BIT_0)
            enemy->control.unknown006 = 1;
        if (lhsInt & ECL_ENEMY_CONTROL_DISABLE_COLLISION)
            enemy->control.collidable = 1;
        if (lhsInt & ECL_ENEMY_CONTROL_BIT_2)
            enemy->control.unknown003 = 1;
        if (lhsInt & ECL_ENEMY_CONTROL_HIDE_DRAW_GROUP)
            enemy->control.hiddenFromDrawGroups = 0;
        if (lhsInt & ECL_ENEMY_CONTROL_SKIP_OFFSCREEN_CHECK)
            enemy->control.skipOffscreenCheck = 0;
        if (lhsInt & ECL_ENEMY_CONTROL_BIT_5)
            enemy->secondaryControl.unknown003 = 0;
        break;



#undef WriteFloat
#undef WriteInt
#undef ReadFloat
#undef ReadInt
#undef RawFloat
#undef RawInt

#endif // !TH095_ECL_RUN_DECLARATIONS_ONLY
