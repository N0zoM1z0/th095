#pragma once

namespace th095
{
namespace EclRunHigh
{

// Serialized opcodes 86–94 correspond in order to the nine BulletInf aim
// modes. The shot dispatcher subtracts the first opcode to get the mode.
enum EclShotOpcode
{
    ECL_OPCODE_SHOOT_FAN_AIMED = 86,
    ECL_OPCODE_SHOOT_FAN = 87,
    ECL_OPCODE_SHOOT_CIRCLE_AIMED = 88,
    ECL_OPCODE_SHOOT_CIRCLE = 89,
    ECL_OPCODE_SHOOT_OFFSET_CIRCLE_AIMED = 90,
    ECL_OPCODE_SHOOT_OFFSET_CIRCLE = 91,
    ECL_OPCODE_SHOOT_RANDOM_ANGLE = 92,
    ECL_OPCODE_SHOOT_RANDOM_SPEED = 93,
    ECL_OPCODE_SHOOT_RANDOM = 94,
    ECL_OPCODE_SET_SHOT_INTERVAL = 95,
    ECL_OPCODE_SET_SHOT_INTERVAL_RANDOM_PHASE = 96,
    ECL_OPCODE_ENABLE_SHOT_DEFERRAL = 97,
    ECL_OPCODE_DISABLE_SHOT_DEFERRAL = 98,
};

} // namespace EclRunHigh
} // namespace th095
