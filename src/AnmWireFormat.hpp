#ifndef TH095_ANM_WIRE_FORMAT_HPP
#define TH095_ANM_WIRE_FORMAT_HPP

#include "inttypes.hpp"
#include <stddef.h>

namespace th095
{

enum AnmOpcode
{
    ANM_OP_END = -1,
    ANM_OP_NOP = 0,
    ANM_OP_DELETE = 1,
    ANM_OP_STATIC = 2,
    ANM_OP_SPRITE = 3,
    ANM_OP_JUMP = 4,
    ANM_OP_JUMP_DEC = 5,
    ANM_OP_I_SET = 6,
    ANM_OP_F_SET = 7,
    ANM_OP_I_ADD = 8,
    ANM_OP_F_ADD = 9,
    ANM_OP_I_SUB = 10,
    ANM_OP_F_SUB = 11,
    ANM_OP_I_MUL = 12,
    ANM_OP_F_MUL = 13,
    ANM_OP_I_DIV = 14,
    ANM_OP_F_DIV = 15,
    ANM_OP_I_MOD = 16,
    ANM_OP_F_MOD = 17,
    ANM_OP_I_SET_ADD = 18,
    ANM_OP_F_SET_ADD = 19,
    ANM_OP_I_SET_SUB = 20,
    ANM_OP_F_SET_SUB = 21,
    ANM_OP_I_SET_MUL = 22,
    ANM_OP_F_SET_MUL = 23,
    ANM_OP_I_SET_DIV = 24,
    ANM_OP_F_SET_DIV = 25,
    ANM_OP_I_SET_MOD = 26,
    ANM_OP_F_SET_MOD = 27,
    ANM_OP_I_JUMP_EQ = 28,
    ANM_OP_F_JUMP_EQ = 29,
    ANM_OP_I_JUMP_NE = 30,
    ANM_OP_F_JUMP_NE = 31,
    ANM_OP_I_JUMP_LT = 32,
    ANM_OP_F_JUMP_LT = 33,
    ANM_OP_I_JUMP_LE = 34,
    ANM_OP_F_JUMP_LE = 35,
    ANM_OP_I_JUMP_GT = 36,
    ANM_OP_F_JUMP_GT = 37,
    ANM_OP_I_JUMP_GE = 38,
    ANM_OP_F_JUMP_GE = 39,
    ANM_OP_I_SET_RANDOM = 40,
    ANM_OP_F_SET_RANDOM = 41,
    ANM_OP_F_SIN = 42,
    ANM_OP_F_COS = 43,
    ANM_OP_F_TAN = 44,
    ANM_OP_F_ACOS = 45,
    ANM_OP_F_ATAN = 46,
    ANM_OP_NORMALIZE_ANGLE = 47,
    ANM_OP_POSITION = 48,
    ANM_OP_ROTATION = 49,
    ANM_OP_SCALE = 50,
    ANM_OP_ALPHA1 = 51,
    ANM_OP_COLOR1 = 52,
    ANM_OP_ANGULAR_VELOCITY = 53,
    ANM_OP_SCALE_GROWTH = 54,
    ANM_OP_ALPHA1_TIME_LINEAR = 55,
    ANM_OP_POSITION_TIME = 56,
    ANM_OP_COLOR1_TIME = 57,
    ANM_OP_ALPHA1_TIME = 58,
    ANM_OP_ROTATION_TIME = 59,
    ANM_OP_SCALE_TIME = 60,
    ANM_OP_FLIP_X = 61,
    ANM_OP_FLIP_Y = 62,
    ANM_OP_STOP = 63,
    ANM_OP_INTERRUPT_LABEL = 64,
    ANM_OP_ALIGNMENT = 65,
    ANM_OP_BLEND_MODE = 66,
    ANM_OP_RENDER_MODE = 67,
    ANM_OP_DRAW_LAYER = 68,
    ANM_OP_STOP_HIDE = 69,
    ANM_OP_U_SCROLL = 70,
    ANM_OP_V_SCROLL = 71,
    ANM_OP_VISIBLE = 72,
    ANM_OP_Z_WRITE = 73,
    ANM_OP_FLAG13 = 74,
    ANM_OP_WAIT = 75,
    ANM_OP_COLOR2 = 76,
    ANM_OP_ALPHA2 = 77,
    ANM_OP_COLOR2_TIME = 78,
    ANM_OP_ALPHA2_TIME = 79,
    ANM_OP_USE_SECONDARY_COLOR = 80,
    ANM_OP_RETURN = 81,
    ANM_OP_ROTATE_WITH_BULLET_ANGLE = 82,
    ANM_OP_COMMIT_POSITION = 83,
    ANM_OP_ALLOC_VERTICES = 84,
    ANM_OP_BYPASS_PHOTO_GAME_SUPPRESSION = 85,
    ANM_OP_UNIT_SPEED = 86,
    ANM_OP_ALTERNATE_RNG = 87
};

enum AnmVariable
{
    ANM_VAR_I0 = 10000,
    ANM_VAR_I1 = 10001,
    ANM_VAR_I2 = 10002,
    ANM_VAR_I3 = 10003,
    ANM_VAR_F0 = 10004,
    ANM_VAR_F1 = 10005,
    ANM_VAR_F2 = 10006,
    ANM_VAR_F3 = 10007,
    ANM_VAR_IC0 = 10008,
    ANM_VAR_IC1 = 10009,
    ANM_VAR_RANDOM_ANGLE = 10010,
    ANM_VAR_RANDOM = 10011,
    ANM_VAR_RANDOM_SIGNED = 10012,
    ANM_VAR_POSITION_X = 10013,
    ANM_VAR_POSITION_Y = 10014,
    ANM_VAR_POSITION_Z = 10015
};

// A view of the script header and argument lanes. The record advances by
// instructionSize, not by sizeof this view.
struct AnmRawInstr
{
    i16 opcode;
    u16 instructionSize;
    i16 time;
    u16 varMask;
    union
    {
        i32 intArgs[10];
        f32 floatArgs[10];
        u16 shortArgs[20];
        u8 byteArgs[40];
    };
};

typedef char AnmRawInstrHeaderLayout[
    (sizeof(((AnmRawInstr *)0)->opcode) == 2 &&
     offsetof(AnmRawInstr, instructionSize) == 2 &&
     offsetof(AnmRawInstr, time) == 4 &&
     offsetof(AnmRawInstr, varMask) == 6 &&
     offsetof(AnmRawInstr, intArgs) == 8) ? 1 : -1];

// ANM version 4 entry. Offsets are measured from the beginning of this record.
struct AnmFileEntryV4
{
    i32 numSprites;
    i32 numScripts;
    u32 textureIdx;
    i32 width;
    i32 height;
    u32 format;
    u32 colorKey;
    u32 nameOffset;
    u32 spriteIdxOffset;
    u32 mipmapNameOffset;
    u32 version;
    u32 priority;
    u32 textureOffset;
    u8 hasData;
    u8 padding035[3];
    u32 nextOffset;
    u32 serializedReserved03c;
};

// Each entry's sprite offset table points to these rectangles. The preloader
// takes their order from the table, not from the stored sprite ID.
struct AnmRawSprite
{
    u32 id;
    f32 x;
    f32 y;
    f32 width;
    f32 height;
};

// The THTX pixel data starts immediately after this header.
struct AnmTextureHeader
{
    char magic[4];
    u16 serializedReserved004;
    i16 format;
    i16 width;
    i16 height;
    u16 serializedReserved00c;
    u16 serializedReserved00e;
};

typedef char AnmFileEntryV4TextureAt30[
    (offsetof(AnmFileEntryV4, textureOffset) == 0x30) ? 1 : -1];
typedef char AnmFileEntryV4NextAt38[(offsetof(AnmFileEntryV4, nextOffset) == 0x38) ? 1 : -1];
typedef char AnmFileEntryV4SizeIs40[(sizeof(AnmFileEntryV4) == 0x40) ? 1 : -1];
typedef char AnmRawSpriteLayout[
    (sizeof(AnmRawSprite) == 0x14 &&
     offsetof(AnmRawSprite, x) == 0x04 &&
     offsetof(AnmRawSprite, height) == 0x10) ? 1 : -1];
typedef char AnmTextureHeaderSizeIs10[(sizeof(AnmTextureHeader) == 0x10) ? 1 : -1];

} // namespace th095

#endif
