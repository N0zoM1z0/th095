#ifndef TH095_ANM_MANAGER_HPP
#define TH095_ANM_MANAGER_HPP

#include "Main.hpp"
#include "AnmQuadVertex.hpp"
#include "AnmDrawPath.hpp"
#include "AnmBlendMode.hpp"
#include "AnmAlignment.hpp"
#include "AnmVmId.hpp"
#include "Rng.hpp"
#include "ZunResult.hpp"
#include "ZunTimer.hpp"
#include "ZunMath.hpp"
#include <d3dx8.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace th095
{
struct AnmVmId;

enum AnmInterp
{
    ANM_INTERP_POSITION = 0,
    ANM_INTERP_COLOR1 = 1,
    ANM_INTERP_ALPHA1 = 2,
    ANM_INTERP_ROTATION = 3,
    ANM_INTERP_SCALE = 4,
    ANM_INTERP_COLOR2 = 5,
    ANM_INTERP_ALPHA2 = 6,
    ANM_INTERP_COUNT = 7
};

enum AnmInterpMode
{
    ANM_INTERP_LINEAR = 0,
    ANM_INTERP_EASE_IN = 1,
    ANM_INTERP_EASE_IN_CUBIC = 2,
    ANM_INTERP_EASE_IN_QUARTIC = 3,
    ANM_INTERP_EASE_OUT = 4,
    ANM_INTERP_EASE_OUT_CUBIC = 5,
    ANM_INTERP_EASE_OUT_QUARTIC = 6
};

enum AnmVmDrawMode
{
    ANM_VM_DRAW_MODE_AXIS_ALIGNED_ROUNDED = 0,
    ANM_VM_DRAW_MODE_2D = 1,
    ANM_VM_DRAW_MODE_AXIS_ALIGNED_SUBPIXEL = 2,
    ANM_VM_DRAW_MODE_2D_VARIANT_3 = 3,
    ANM_VM_DRAW_MODE_CAMERA_FACING_QUAD = 4,
    ANM_VM_DRAW_MODE_PROJECTED_3D_QUAD = 5,
    ANM_VM_DRAW_MODE_CAMERA_FACING_PHOTO_BLEND = 6,
    ANM_VM_DRAW_MODE_PROJECTED_3D_PHOTO_BLEND = 7,
    ANM_VM_DRAW_MODE_DIRECT_3D = 8,
    ANM_VM_DRAW_MODE_GENERATED_VERTEX_STRIP = 9,
    ANM_VM_DRAW_MODE_PULSING_RADIAL_TRAIL = 10
};

enum { ANM_VM_DRAW_LAYER_COUNT = 9 };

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
    ANM_OP_FLAG27 = 82,
    ANM_OP_COMMIT_POSITION = 83,
    ANM_OP_ALLOC_VERTICES = 84,
    ANM_OP_FLAG28 = 85,
    ANM_OP_UNIT_SPEED = 86,
    ANM_OP_ALTERNATE_RNG = 87
};

struct PulsingRadialTrailData
{
    AnmVertex vertices[33];
    f32 radii[33];
    f32 radialVelocities[33];
    Float2 uvVelocity;
    u32 unknown4ac;
};

typedef char PulsingRadialTrailDataSizeIs4B0[
    (sizeof(PulsingRadialTrailData) == 0x4b0) ? 1 : -1];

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

struct AnmLoadedSprite
{
    i32 anmIdx;
    IDirect3DTexture8 *texture;
    Float2 startPixelInclusive;
    Float2 endPixelInclusive;
    f32 height;
    f32 width;
    Float2 uvStart;
    union
    {
        Float2 uvEnd;
        struct
        {
            f32 uvEndX;
            f32 uvEndY;
        };
    };
    f32 heightPx;
    f32 widthPx;
    Float2 scaleFactor;
    u32 unknown40;
};

typedef char AnmLoadedSpriteSizeIs44[(sizeof(AnmLoadedSprite) == 0x44) ? 1 : -1];

struct AnmTextureEntry;

struct AnmLoaded
{
    i32 anmIdx;
    void *rawData;
    i32 totalEntries;
    AnmLoadedSprite *sprites;
    AnmRawInstr **scripts;
    AnmTextureEntry *textures;
    i32 postloadEntryNumber;

    void LoadSprite(i32 spriteIdx, AnmLoadedSprite *loadedSprite);
    ZunResult SetSprite(struct AnmVm *vm, i32 spriteIdx);
    AnmVmIdStorage CreateVm(i32 scriptIndex, i32 drawLayer);
    void InitializeVm(struct AnmVm *vm, i32 scriptIndex);
    AnmVmIdStorage CreateVmAtScreen(i32 scriptIndex, const Float3 *position);
    AnmVmIdStorage CreateVmAtWorld(i32 scriptIndex, const Float3 *position);
    void SetAndExecuteScript(struct AnmVm *vm, AnmRawInstr *beginningOfScript);

    void SetAndExecuteScriptIdx(struct AnmVm *vm, i32 scriptIndex);
};

typedef char AnmLoadedSizeIs1C[(sizeof(AnmLoaded) == 0x1c) ? 1 : -1];

enum AnmVariable
{
    ANM_VAR_I0 = 10000,
    ANM_VAR_I1,
    ANM_VAR_I2,
    ANM_VAR_I3,
    ANM_VAR_F0,
    ANM_VAR_F1,
    ANM_VAR_F2,
    ANM_VAR_F3,
    ANM_VAR_IC0,
    ANM_VAR_IC1,
    ANM_VAR_RANDOM_ANGLE,
    ANM_VAR_RANDOM,
    ANM_VAR_RANDOM_SIGNED,
    ANM_VAR_POSITION_X,
    ANM_VAR_POSITION_Y,
    ANM_VAR_POSITION_Z
};

#pragma pack(push, 4)
struct AnmVmBase
{
    void SetBlendModeAdditive()
    {
        this->blendMode = ANM_BLEND_ADDITIVE;
    }

    AnmVm *next;                    // +0x000
    AnmVm *nextInDrawLayer;         // +0x004
    AnmVm *previous;                // +0x008
    u32 drawLayer;                  // +0x00c
    AnmVmIdStorage id;              // +0x010
    void *ownedRenderData;          // +0x014
    Float3 rotation;                // +0x018
    Float3 angleVel;                // +0x024
    Float2 scale;                   // +0x030
    Float2 scaleGrowth;             // +0x038
    union
    {
        Float2 spriteSize;          // +0x040
        struct
        {
            f32 spriteWidth;
            f32 spriteHeight;
        };
    };
    Float2 uvScrollPos;             // +0x048
    ZunTimer currentTimeInScript;   // +0x050
    ZunTimer waitTimer;             // +0x05c
    ZunTimer interpCurrentTimers[ANM_INTERP_COUNT]; // +0x068
    ZunTimer interpEndTimers[ANM_INTERP_COUNT];     // +0x0bc
    u8 interpModes[ANM_INTERP_COUNT];              // +0x110
    u8 unknown117;
    i32 intVar0;                    // +0x118
    i32 intVar1;                    // +0x11c
    i32 intVar2;                    // +0x120
    i32 intVar3;                    // +0x124
    f32 floatVar0;                  // +0x128
    f32 floatVar1;                  // +0x12c
    f32 floatVar2;                  // +0x130
    f32 floatVar3;                  // +0x134
    i32 counterVar0;                // +0x138
    i32 counterVar1;                // +0x13c
    Float2 uvScrollVel;             // +0x140
    Float3 position;                // +0x148
    Float3 positionOffset;          // +0x154
    D3DXMATRIX matrix1;             // +0x160
    D3DXMATRIX matrix2;             // +0x1a0
    D3DXMATRIX matrix3;             // +0x1e0
    ZunColor color1;                // +0x220
    ZunColor color2;                // +0x224
    union
    {
        u16 flags;
        u32 flagsWord;              // +0x228
        struct
        {
            u32 visible : 1;
            u32 drawEnabled : 1;
            u32 updateRotation : 1;
            u32 updateScale : 1;
            u32 blendMode : 2; // AnmBlendMode, physical bits 4..5.
            u32 unknownFlags6 : 2;
            u32 useAlternatePosition : 1;
            u32 flip : 2;
            u32 zWriteDisabled : 1;
            u32 stopped : 1;
            u32 flag13 : 1;
            u32 unknownFlag14 : 1;
            u32 useSecondaryColor : 1;
            u32 unknownFlag16 : 1;
            u32 scriptDisabled : 1;
            u32 alignmentX : 2; // AnmAlignment, physical bits 18..19.
            u32 alignmentY : 2; // AnmAlignment, physical bits 20..21.
            u32 renderModeBits : 4;
            u32 pendingDeletion : 1;
            u32 rotateWithBulletAngle : 1;
            u32 bypassPhotoGameSuppression : 1;
            u32 useUnitSpeed : 1;
            u32 useAlternateRng : 1;
            u32 unknownFlag31 : 1;
        };
    };
    i16 type;                       // +0x22c
    i16 pendingInterrupt;           // +0x22e
    AnmLoaded *anmFile;             // +0x230
    i16 activeSpriteIndex;          // +0x234
    i16 anmFileIndex;               // +0x236
    i16 baseSpriteIndex;            // +0x238
    i16 scriptIndex;                // +0x23a
    AnmRawInstr *beginningOfScript; // +0x23c
    AnmRawInstr *currentInstruction;// +0x240
    AnmLoadedSprite *loadedSprite;  // +0x244

};

typedef char AnmVmBaseSizeIs248[(sizeof(AnmVmBase) == 0x248) ? 1 : -1];

struct AnmVm : AnmVmBase
{
    // VC7.1 keeps a distinct allocation-owner phase for the three scalar
    // CreateVm new-expressions.  Keeping it on the class allocator preserves
    // the native operator-new/EH path while restoring the target stack homes.
    static __forceinline void *operator new(size_t size)
    {
        u8 compilerStorage[0x14];
        return ::operator new(size);
    }

    ZunTimer interruptReturnTime;   // +0x248
    AnmRawInstr *interruptReturnInstruction; // +0x254
    Float3 positionInitial;         // +0x258
    Float3 positionFinal;           // +0x264
    Float3 rotationInitial;         // +0x270
    Float3 rotationFinal;           // +0x27c
    Float2 scaleInitial;            // +0x288
    Float2 scaleFinal;              // +0x290
    ZunColor color1Initial;         // +0x298
    ZunColor color1Final;           // +0x29c
    ZunColor color2Initial;         // +0x2a0
    ZunColor color2Final;           // +0x2a4
    ZunResult (__fastcall *positionCallback)(AnmVm *); // +0x2a8
    ZunResult (__fastcall *drawCallback)(AnmVm *); // +0x2ac
    Float3 alternatePosition;       // +0x2b0
    i32 timeOfLastSpriteSet;        // +0x2bc
    union
    {
        u8 unknown2c0[0x0c];
        struct
        {
            u8 glyphWidth;
            u8 glyphHeight;
            u8 unknownGlyph2c2[0x0a];
        };
    };

    AnmVm()
    {
        memset(this, 0, sizeof(AnmVm));
        this->activeSpriteIndex = -1;
    }

    ~AnmVm()
    {
        if (this->ownedRenderData != NULL)
        {
            void *ownedRenderData = this->ownedRenderData;
            free(ownedRenderData);
        }
    }

    void Initialize();
    void Draw();
    // Configures the RGB channel; alpha has its own timer and endpoints.
    void SetColor1Interpolation(i32 duration, u8 mode, u32 initial, u32 final);
    ZunResult InitializePulsingRadialTrail();

    void SetInterrupt(i32 interrupt)
    {
        this->pendingInterrupt = (i16)interrupt;
    }

    f32 GetFloatVar(f32 varId);
    i32 GetIntVar(i32 varId);
    f32 *GetFloatVarPtr(f32 *varPtr, u16 varMask, u32 variableNumber);
    i32 *GetIntVarPtr(i32 *varPtr, u16 varMask, u32 variableNumber);
};
#pragma pack(pop)

typedef char AnmVmIntVar0At118[(offsetof(AnmVm, intVar0) == 0x118) ? 1 : -1];
typedef char AnmVmPositionAt148[(offsetof(AnmVm, position) == 0x148) ? 1 : -1];
typedef char AnmVmMatrix1At160[(offsetof(AnmVm, matrix1) == 0x160) ? 1 : -1];
typedef char AnmVmColor1At220[(offsetof(AnmVm, color1) == 0x220) ? 1 : -1];
typedef char AnmVmFlagsAt228[(offsetof(AnmVm, flagsWord) == 0x228) ? 1 : -1];
typedef char AnmVmAnmFileAt230[(offsetof(AnmVm, anmFile) == 0x230) ? 1 : -1];
typedef char AnmVmCurrentInstructionAt240[(offsetof(AnmVm, currentInstruction) == 0x240) ? 1 : -1];
typedef char AnmVmLoadedSpriteAt244[(offsetof(AnmVm, loadedSprite) == 0x244) ? 1 : -1];
typedef char AnmVmColor1InterpolationEndpoints[
    (offsetof(AnmVm, color1Initial) == 0x298 &&
     offsetof(AnmVm, color1Final) == 0x29c) ? 1 : -1];
typedef char AnmVmSizeIs2CC[(sizeof(AnmVm) == 0x2cc) ? 1 : -1];
typedef char AnmVmNextAt0[(offsetof(AnmVm, next) == 0x0) ? 1 : -1];
typedef char AnmVmNextInDrawLayerAt4[
    (offsetof(AnmVm, nextInDrawLayer) == 0x4) ? 1 : -1];
typedef char AnmVmPreviousAt8[(offsetof(AnmVm, previous) == 0x8) ? 1 : -1];
typedef char AnmVmDrawLayerAtC[(offsetof(AnmVm, drawLayer) == 0xc) ? 1 : -1];
typedef char AnmVmIdAt10[(offsetof(AnmVm, id) == 0x10) ? 1 : -1];

inline void AnmLoaded::SetAndExecuteScriptIdx(
    AnmVm *vm, i32 scriptIndex)
{
    vm->anmFile = this;
    vm->scriptIndex = scriptIndex;
    this->SetAndExecuteScript(vm, this->scripts[scriptIndex]);
}

ZunResult __fastcall UpdatePulsingRadialTrail(AnmVm *vm);
ZunResult __fastcall DrawPulsingRadialTrail(AnmVm *vm);

struct VertexTex1Xyzrhw
{
    f32 x;
    f32 y;
    f32 z;
    f32 w;
    f32 u;
    f32 v;
};

struct AnmFileEntryV4;

struct AnmTextureEntry
{
    IDirect3DTexture8 *texture;
    u8 *rawData;         // Owned external-file buffer, if present.
    i32 sourceByteCount; // Set by preload or upload; upload leaves rawData alone.
    i32 bytesPerPixel;   // Stride of one pixel in the selected texture format.

    void Clear();
};

typedef char AnmTextureEntryLayout[
    (sizeof(AnmTextureEntry) == 0x10 &&
     offsetof(AnmTextureEntry, rawData) == 0x04 &&
     offsetof(AnmTextureEntry, sourceByteCount) == 0x08 &&
     offsetof(AnmTextureEntry, bytesPerPixel) == 0x0c) ? 1 : -1];

// The verified TH095 manager embeds thirteen preload slots beginning at
// +0x2c.  Earlier exact units described this region through a TU-local view;
// giving the storage its real owner lets those implementations and all
// production callers share one AnmManager ABI.
struct AnmPreloadSlot
{
    AnmLoaded loaded;
    i32 releasePending;
    char path[0x100];
};

typedef char AnmPreloadSlotSizeIs120[
    (sizeof(AnmPreloadSlot) == 0x120) ? 1 : -1];
typedef char AnmPreloadSlotFields[
    (offsetof(AnmPreloadSlot, loaded) == 0 &&
     offsetof(AnmPreloadSlot, releasePending) == 0x1c &&
     offsetof(AnmPreloadSlot, path) == 0x20) ? 1 : -1];

enum AnmScriptResult
{
    ANM_SCRIPT_INCOMPLETE = 0, // Includes scripts paused by scriptDisabled.
    ANM_SCRIPT_FINISHED = 1,
};

struct AnmManager
{
    union
    {
        u8 unknown000[8];
        struct
        {
            ZunColor color;
            i32 useMixColor;
        };
    };
    i32 captureSurfaceIdx;                  // +0x000008
    i32 captureAnmIdx;                      // +0x00000c
    i32 scriptsStartedThisFrame;            // +0x000010
    i32 scriptsExecutedThisFrame;           // +0x000014
    i32 renderStateChangesThisFrame;        // +0x000018
    i32 flushesThisFrame;                   // +0x00001c
    Float2 screenShakeOffset; // +0x20: applied viewport shake, consumed by DrawInner.
    i32 vmsProcessedThisFrame;      // +0x28
    AnmPreloadSlot slots[13];                // +0x00002c
    D3DXMATRIX cachedWorldMatrix;             // +0x000ecc
    AnmVm primaryVm;                         // +0x000f0c
    u8 unknown11d8[4];
    IDirect3DSurface8 *surfaces[32];         // +0x0011dc
    IDirect3DSurface8 *surfaceRestoreCopies[32]; // +0x00125c
    u8 *deferredSurfaceData[32];             // +0x0012dc
    i32 deferredSurfaceDataSizes[32];        // +0x00135c
    D3DXIMAGE_INFO surfaceInfo[32];           // +0x0013dc
    u32 currentTextureFactor;                // +0x00175c
    IDirect3DTexture8 *currentTexture;       // +0x001760
    u8 cachedBlendMode;                     // +0x001764
    u8 currentColorOp;                       // +0x001765
    u8 cachedDrawPath;                       // +0x001766: AnmDrawPath hint.
    u8 disableZWrite;                        // +0x001767
    u8 cameraMode;                           // +0x001768: legacy name; no consumer established.
    u8 unknown1769[3];
    const AnmLoadedSprite *cachedTextureMatrixSprite; // +0x00176c: Draw3D texture-matrix key.
    IDirect3DVertexBuffer8 *quadVertexBuffer;// +0x001770
    AnmQuadVertex quadVertices[4];// +0x001774
    i32 spritesToDraw;                       // +0x0017c4
    AnmVertex vertexBuffer[0x20000]; // +0x0017c8
    AnmVertex *vertexBufferEndPtr;   // +0x3817c8
    AnmVertex *vertexBufferStartPtr; // +0x3817cc
    i32 captureSourceX;
    i32 captureSourceY;
    i32 captureSourceWidth;
    i32 captureSourceHeight;
    i32 captureDestinationX;
    i32 captureDestinationY;
    i32 captureDestinationWidth;
    i32 captureDestinationHeight;
    i32 textureCaptureEntryIndex;
    i32 surfaceCaptureSourceX;
    i32 surfaceCaptureSourceY;
    i32 surfaceCaptureSourceWidth;
    i32 surfaceCaptureSourceHeight;
    i32 surfaceCaptureDestinationX;
    i32 surfaceCaptureDestinationY;
    i32 surfaceCaptureDestinationWidth;
    i32 surfaceCaptureDestinationHeight;
    AnmVm *vmListHead;                       // +0x381814
    AnmVm *vmListTail;                       // +0x381818
    AnmVm drawLayerHeads[ANM_VM_DRAW_LAYER_COUNT];                 // +0x38181c
    AnmVmIdStorage nextVmId;                 // +0x383148

    AnmManager();
    ~AnmManager();
    AnmLoaded *LoadAnm(i32 anmIdx, const char *path);
    AnmLoaded *PreloadAnm(i32 anmIdx, const char *path);
    AnmLoaded *ReadAnmEntries(i32 anmIdx, const char *path);
    AnmLoaded *PostloadAnmEntry(AnmLoaded *anm);
    i32 LoadExternalTextureData(AnmLoaded *anm, i32 entryNumber,
                                i32 *sprites, i32 *scripts,
                                AnmFileEntryV4 *rawEntry);
    i32 LoadTextureData(AnmLoaded *anm, i32 entryNumber, i32 spriteCount,
                        i32 scriptCount, AnmFileEntryV4 *rawEntry);
    i32 CreateTextureFromFile(AnmTextureEntry *entry, i32 format,
                              i32 colorKey);
    i32 CreateTextureFromAnm(AnmTextureEntry *entry,
                             void *textureData, i32 format);
    i32 CreateEmptyTexture(AnmTextureEntry *entry, i32 width,
                           i32 height, i32 format);
    void ApplyTextureAlphaBleed(AnmTextureEntry *entry);
    i32 LoadTexture(AnmTextureEntry *entry, u8 *data, i32 size,
                    i32 format, i32 unused, i32 hasData);
    i32 LoadTextureRegion(AnmTextureEntry *entry, u8 *data, i32 size,
                          i32 format, i32 unused, i32 hasData, i32 top);
    void ReleaseAnmEntry(AnmTextureEntry *entry);
    ZunResult ServicePreloadedAnims();
    i32 LoadSurface(i32 surfaceIndex, const char *path);
    void SetupVertexBuffer();
    void ReleaseAnm(i32 anmIdx);
    void ClearVertexBuffer();
    void FlushVertexBuffer();
    void SetRenderStateForVm3D(AnmVm *vm);
    void SetRenderStateForVm(AnmVm *vm);
    void DrawTextInner(IDirect3DTexture8 *texture, i32 x, i32 y, i32 width,
                       i32 height, i32 glyphWidth, i32 glyphHeight,
                       COLORREF textColor, COLORREF shadowColor,
                       const char *text, f32 scaleX, f32 scaleY);
    void DrawTextLeft(AnmVm *vm, COLORREF textColor, COLORREF shadowColor,
                      const char *format, ...);
    void DrawTextRight(AnmVm *vm, COLORREF textColor, COLORREF shadowColor,
                       const char *format, ...);
    void DrawTextCentered(AnmVm *vm, COLORREF textColor, COLORREF shadowColor,
                          const char *format, ...);
    ZunResult DrawInner(AnmVm *vm, i32 flags);
    ZunResult AddSpriteToDrawBuffer(AnmVertex *vertices);
    void ReleaseSurfaces();
    void ReleaseSurface(i32 surfaceIndex);
    void CopySurfaceToBackbuffer(i32 surfaceIndex, i32 left, i32 top, i32 x, i32 y);
    void TakeScreenshots();
    void CaptureToTexture(i32 anmIndex, i32 entryIndex, i32 srcX, i32 srcY,
                          i32 srcW, i32 srcH, i32 dstX, i32 dstY, i32 dstW, i32 dstH);
    void CaptureToSurface(i32 surfaceIndex, i32 srcX, i32 srcY, i32 srcW,
                          i32 srcH, i32 dstX, i32 dstY, i32 dstW, i32 dstH);
    AnmVmIdStorage AddVm(AnmVm *vm);
    i32 RemoveVm(AnmVm *vm);
    AnmVm *GetVm(AnmVmIdStorage id);
    void SetInterrupt(AnmVmIdStorage id, i32 interrupt);
    void MarkVmForDeletion(AnmVmIdStorage id);
    void SetPosition(AnmVmIdStorage id, const Float3 *position);
    Float3 *GetPosition(AnmVmIdStorage id);
    void MarkVmsForDeletion(AnmLoaded *anmFile);
    static AnmScriptResult __fastcall ExecuteScript(AnmVm *vm);
    ZunResult Draw(AnmVm *vm);
    ZunResult DrawNoRotation(AnmVm *vm);
    ZunResult DrawNoRotationNoRound(AnmVm *vm);
    void TranslateRotation(AnmVertex *vertex, f32 x, f32 y,
                           f32 sine, f32 cosine, f32 xOffset, f32 yOffset);
    ZunResult Draw2D(AnmVm *vm);
    ZunResult ProjectCameraFacingQuad(AnmVm *vm);
    ZunResult DrawCameraFacingQuad(AnmVm *vm);
    ZunResult Project3DQuad(AnmVm *vm);
    ZunResult DrawProjected3DQuad(AnmVm *vm);
    ZunResult DrawMode6(AnmVm *vm);
    ZunResult DrawMode7(AnmVm *vm);
    ZunResult Draw3D(AnmVm *vm);
    ZunResult InitializeHorizontalTextureStrip(AnmVm *vm, AnmVertex *vertices,
                                               i32 vertexCount);
    ZunResult DrawVertices(AnmVm *vm, AnmVertex *vertices, i32 vertexCount);
    ZunResult DrawTriangleFan(AnmVm *vm, AnmVertex *vertices, i32 vertexCount);

    i32 UpdateVms();
    i32 DrawLayer(i32 layer);
    static ChainCallbackResult __fastcall OnUpdate(void *arg);
    static ChainCallbackResult __fastcall DrawLayer0(void *arg);
    static ChainCallbackResult __fastcall DrawLayer1(void *arg);
    static ChainCallbackResult __fastcall DrawLayer2(void *arg);
    static ChainCallbackResult __fastcall DrawLayer3(void *arg);
    static ChainCallbackResult __fastcall DrawLayer4(void *arg);
    static ChainCallbackResult __fastcall DrawLayer5(void *arg);
    static ChainCallbackResult __fastcall DrawLayer6(void *arg);
    static ChainCallbackResult __fastcall DrawLayer7(void *arg);
    static ChainCallbackResult __fastcall DrawLayer8(void *arg);

    void SetMixColorDefault()
    {
        this->useMixColor = 0;
        this->color.color = 0x80808080;
    }
    void SetMixColor(u32 color)
    {
        this->useMixColor = 1;
        this->color.color = color;
    }

    void InvalidateBlendMode() { this->cachedBlendMode = ANM_BLEND_CACHE_INVALIDATED; }
    void ClearColorOp() { this->currentColorOp = 0xff; }
    void InvalidateDrawPath() { this->cachedDrawPath = ANM_DRAW_PATH_INVALIDATED; }
    void ClearTexture() { this->currentTexture = NULL; }
    void InvalidateSpriteTextureTransform() { this->cachedTextureMatrixSprite = NULL; }
    void ClearZWrite() { this->disableZWrite = 0xff; }
    void ClearCameraSettings() { this->cameraMode = 0xff; }
};

typedef char VertexTex1XyzrhwSizeIs18[(sizeof(VertexTex1Xyzrhw) == 0x18) ? 1 : -1];
typedef char AnmManagerPrimaryVmAtF0C[(offsetof(AnmManager, primaryVm) == 0xf0c) ? 1 : -1];
typedef char AnmManagerPreloadSlotsAt2C[(offsetof(AnmManager, slots) == 0x2c) ? 1 : -1];
typedef char AnmManagerCachedWorldMatrixAtECC[(offsetof(AnmManager, cachedWorldMatrix) == 0xecc) ? 1 : -1];
typedef char AnmManagerSurfacesAt11DC[(offsetof(AnmManager, surfaces) == 0x11dc) ? 1 : -1];
typedef char AnmManagerBlendCacheAt1764[
    (offsetof(AnmManager, cachedBlendMode) == 0x1764 &&
     sizeof(((AnmManager *)0)->cachedBlendMode) == 1) ? 1 : -1];
typedef char AnmManagerLegacyByteAt1768[
    (offsetof(AnmManager, cameraMode) == 0x1768 &&
     sizeof(((AnmManager *)0)->cameraMode) == 1) ? 1 : -1];
typedef char AnmManagerDrawPathAt1766[
    (offsetof(AnmManager, cachedDrawPath) == 0x1766 &&
     sizeof(((AnmManager *)0)->cachedDrawPath) == 1) ? 1 : -1];
typedef char AnmManagerTextureMatrixSpriteAt176C[
    (offsetof(AnmManager, cachedTextureMatrixSprite) == 0x176c) ? 1 : -1];
typedef char AnmManagerVerticesAt1774[(offsetof(AnmManager, quadVertices) == 0x1774) ? 1 : -1];
typedef char AnmManagerShakeAt20[
    (offsetof(AnmManager, screenShakeOffset) == 0x20 && sizeof(Float2) == 8) ? 1 : -1];
typedef char AnmManagerVertexBufferAt17C8[(offsetof(AnmManager, vertexBuffer) == 0x17c8) ? 1 : -1];
typedef char AnmManagerBatchCountAt17C4[(offsetof(AnmManager, spritesToDraw) == 0x17c4) ? 1 : -1];
typedef char AnmManagerBatchEndAt3817C8[(offsetof(AnmManager, vertexBufferEndPtr) == 0x3817c8) ? 1 : -1];
typedef char AnmManagerBatchStartAt3817CC[(offsetof(AnmManager, vertexBufferStartPtr) == 0x3817cc) ? 1 : -1];
typedef char AnmManagerSurfaceRestoreCopiesAt125C[
    (offsetof(AnmManager, surfaceRestoreCopies) == 0x125c) ? 1 : -1];
typedef char AnmManagerDeferredSurfaceDataAt12DC[
    (offsetof(AnmManager, deferredSurfaceData) == 0x12dc) ? 1 : -1];
typedef char AnmManagerDeferredSurfaceDataSizesAt135C[
    (offsetof(AnmManager, deferredSurfaceDataSizes) == 0x135c) ? 1 : -1];
typedef char AnmManagerSurfaceInfoAt13DC[
    (offsetof(AnmManager, surfaceInfo) == 0x13dc) ? 1 : -1];
typedef char AnmManagerTextureCaptureSourceAt3817D0[
    (offsetof(AnmManager, captureSourceX) == 0x3817d0) ? 1 : -1];
typedef char AnmManagerTextureCaptureEntryIndexAt3817F0[
    (offsetof(AnmManager, textureCaptureEntryIndex) == 0x3817f0) ? 1 : -1];
typedef char AnmManagerSurfaceCaptureSourceAt3817F4[
    (offsetof(AnmManager, surfaceCaptureSourceX) == 0x3817f4) ? 1 : -1];
typedef char AnmManagerSurfaceCaptureDestinationHeightAt381810[
    (offsetof(AnmManager, surfaceCaptureDestinationHeight) == 0x381810) ? 1 : -1];
typedef char AnmManagerVmListAt381814[(offsetof(AnmManager, vmListHead) == 0x381814) ? 1 : -1];
typedef char AnmManagerDrawLayerHeadsAt38181C[
    (offsetof(AnmManager, drawLayerHeads) == 0x38181c) ? 1 : -1];
typedef char AnmManagerVmsProcessedAt28[
    (offsetof(AnmManager, vmsProcessedThisFrame) == 0x28) ? 1 : -1];
typedef char AnmManagerNextVmIdAt383148[
    (offsetof(AnmManager, nextVmId) == 0x383148) ? 1 : -1];
typedef char AnmManagerSizeIs38314C[(sizeof(AnmManager) == 0x38314c) ? 1 : -1];

extern AnmVertex g_AnmTexturedVertices[4];
extern VertexTex1Xyzrhw g_AnmTexturedVerticesNoDiffuse[4];

extern f32 g_AnmGameSpeed;

f32 AddNormalizeAngle(f32 angle, f32 delta);

} // namespace th095

#endif
