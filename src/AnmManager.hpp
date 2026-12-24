#ifndef TH095_ANM_MANAGER_HPP
#define TH095_ANM_MANAGER_HPP

#include "Main.hpp"
#include "utils.hpp"
#include "AnmQuadVertex.hpp"
#include "AnmDrawPath.hpp"
#include "AnmBlendMode.hpp"
#include "AnmAlignment.hpp"
#include "AnmResourceSlot.hpp"
#include "AnmVmId.hpp"
#include "Rng.hpp"
#include "ZunResult.hpp"
#include "ZunTimer.hpp"
#include "ZunMath.hpp"
#include "ZunColor.hpp"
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

enum
{
    ANM_FLIP_X = 1,
    ANM_FLIP_Y = 2,
    // Sprite batches draw each quad as two triangles.
    ANM_VERTICES_PER_SPRITE = 6,
};

enum
{
    // visible, drawEnabled, updateRotation
    ANM_VM_INITIAL_FLAGS = 7,
    ANM_TEXT_DEFAULT_GLYPH_SIZE = 15,
    ANM_SURFACE_SLOT_COUNT = 32,
    ANM_SPRITE_BUFFER_VERTEX_COUNT = 0x20000,
    // Vertex color mixing leaves colors unchanged at this value.
    ANM_MIX_COLOR_NEUTRAL = 0x80808080,
    ANM_COLOR_OP_CACHE_INVALIDATED = 0xff,
    ANM_ZWRITE_CACHE_INVALIDATED = 0xff,
    ANM_NO_ACTIVE_SPRITE = -1,
    ANM_NO_CAPTURE = -1,
    // A label with this number catches interrupts that have no label.
    ANM_INTERRUPT_LABEL_FALLBACK = -1,
};

// Three-dimensional quads are built at this size and scaled by the matrix.
#define ANM_UNIT_QUAD_SIZE 256.0f

enum
{
    RADIAL_TRAIL_FIRST_RING_VERTEX = 1, // Vertex zero is the fan center.
    RADIAL_TRAIL_RING_VERTEX_COUNT = 31,
    RADIAL_TRAIL_CLOSING_VERTEX = RADIAL_TRAIL_FIRST_RING_VERTEX + RADIAL_TRAIL_RING_VERTEX_COUNT,
    RADIAL_TRAIL_FAN_VERTEX_COUNT = RADIAL_TRAIL_CLOSING_VERTEX + 1
};

struct PulsingRadialTrailData
{
    AnmVertex vertices[RADIAL_TRAIL_FAN_VERTEX_COUNT];
    f32 radii[RADIAL_TRAIL_FAN_VERTEX_COUNT];
    f32 radialVelocities[RADIAL_TRAIL_FAN_VERTEX_COUNT];
    Float2 uvVelocity;
    u32 unknown4ac;
};

typedef char PulsingRadialTrailDataSizeIs4B0[
    (sizeof(PulsingRadialTrailData) == 0x4b0) ? 1 : -1];

struct AnmRawInstr;

struct AnmLoadedSprite
{
    i32 anmIdx;
    IDirect3DTexture8 *texture;
    Float2 startPixelInclusive;
    Float2 endPixelInclusive;
    f32 height;
    f32 width;
    Float2 uvStart;
    Float2 uvEnd;
    f32 heightPx;
    f32 widthPx;
    Float2 scaleFactor;
    u32 unknown40;
};

typedef char AnmLoadedSpriteLayout[
    (sizeof(AnmLoadedSprite) == 0x44 && offsetof(AnmLoadedSprite, uvEnd) == 0x28) ? 1 : -1];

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
    void InitializeAndSetSprite(struct AnmVm *vm, i32 spriteIdx);
    AnmVmIdStorage CreateVm(i32 scriptIndex, i32 drawLayer);
    void InitializeVm(struct AnmVm *vm, i32 scriptIndex);
    AnmVmIdStorage CreateVmAtScreen(i32 scriptIndex, const Float3 *position);
    AnmVmIdStorage CreateVmAtWorld(i32 scriptIndex, const Float3 *position);
    void SetAndExecuteScript(struct AnmVm *vm, AnmRawInstr *beginningOfScript);

    void SetAndExecuteScriptIdx(struct AnmVm *vm, i32 scriptIndex);
};

typedef char AnmLoadedSizeIs1C[(sizeof(AnmLoaded) == 0x1c) ? 1 : -1];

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
    Float2 spriteSize;              // +0x040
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
        // Initialize() publishes the default low half in one 16-bit store.
        u16 initialFlags;           // +0x228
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
            u32 skipMatrixRebuild : 1;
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

typedef char AnmVmBaseLayout[
    (sizeof(AnmVmBase) == 0x248 && offsetof(AnmVmBase, spriteSize) == 0x40) ? 1 : -1];

struct AnmVm : AnmVmBase
{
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
    u8 glyphWidth;                  // +0x2c0
    u8 glyphHeight;                 // +0x2c1
    u8 unknownGlyph2c2[0x0a];

    AnmVm()
    {
        memset(this, 0, sizeof(AnmVm));
        this->activeSpriteIndex = ANM_NO_ACTIVE_SPRITE;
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
    void Hide() { this->visible = false; }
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
typedef char AnmVmFlagsAt228[(offsetof(AnmVm, initialFlags) == 0x228) ? 1 : -1];
typedef char AnmVmAnmFileAt230[(offsetof(AnmVm, anmFile) == 0x230) ? 1 : -1];
typedef char AnmVmCurrentInstructionAt240[(offsetof(AnmVm, currentInstruction) == 0x240) ? 1 : -1];
typedef char AnmVmLoadedSpriteAt244[(offsetof(AnmVm, loadedSprite) == 0x244) ? 1 : -1];
typedef char AnmVmColor1InterpolationEndpoints[
    (offsetof(AnmVm, color1Initial) == 0x298 &&
     offsetof(AnmVm, color1Final) == 0x29c) ? 1 : -1];
typedef char AnmVmSizeIs2CC[(sizeof(AnmVm) == 0x2cc) ? 1 : -1];
typedef char AnmVmGlyphDimensionsLayout[
    (offsetof(AnmVm, glyphWidth) == 0x2c0 && offsetof(AnmVm, glyphHeight) == 0x2c1) ? 1 : -1];
typedef char AnmVmNextAt0[(offsetof(AnmVm, next) == 0x0) ? 1 : -1];
typedef char AnmVmNextInDrawLayerAt4[
    (offsetof(AnmVm, nextInDrawLayer) == 0x4) ? 1 : -1];
typedef char AnmVmPreviousAt8[(offsetof(AnmVm, previous) == 0x8) ? 1 : -1];
typedef char AnmVmDrawLayerAtC[(offsetof(AnmVm, drawLayer) == 0xc) ? 1 : -1];
typedef char AnmVmIdAt10[(offsetof(AnmVm, id) == 0x10) ? 1 : -1];

inline void AnmVm::Initialize()
{
    memset(this, 0, sizeof(AnmVm));
    this->scale.x = 1.0f;
    this->scale.y = 1.0f;
    this->color1.color = COLOR_WHITE;
    D3DXMatrixIdentity(&this->matrix1);
    this->initialFlags = ANM_VM_INITIAL_FLAGS;
    this->currentTimeInScript.Initialize();
}

inline void AnmLoaded::InitializeVm(AnmVm *vm, i32 scriptIndex)
{
    vm->Initialize();
    vm->scriptIndex = (i16)scriptIndex;
    vm->positionOffset = Float3(0.0f, 0.0f, 0.0f);
    vm->position = Float3(0.0f, 0.0f, 0.0f);
    vm->alternatePosition = Float3(0.0f, 0.0f, 0.0f);
    vm->glyphHeight = ANM_TEXT_DEFAULT_GLYPH_SIZE;
    vm->glyphWidth = ANM_TEXT_DEFAULT_GLYPH_SIZE;
    this->SetAndExecuteScript(vm, this->scripts[scriptIndex]);
}

inline void AnmLoaded::InitializeAndSetSprite(AnmVm *vm, i32 spriteIdx)
{
    vm->Initialize();
    vm->anmFile = this;
    this->SetSprite(vm, spriteIdx);
}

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

// Written around stage drawing; no reader is known.
enum AnmCameraMode
{
    ANM_CAMERA_MODE_STAGE = 1,
    ANM_CAMERA_MODE_NONE = 0xff,
};

struct AnmManager
{
    ZunColor color;                         // +0x0000: mix color.
    i32 useMixColor;                        // +0x0004
    i32 captureSurfaceIdx;                  // +0x000008
    i32 captureAnmIdx;                      // +0x00000c
    i32 scriptsStartedThisFrame;            // +0x000010
    i32 scriptsExecutedThisFrame;           // +0x000014
    i32 renderStateChangesThisFrame;        // +0x000018
    i32 flushesThisFrame;                   // +0x00001c
    Float2 screenShakeOffset; // +0x20: applied viewport shake, consumed by DrawInner.
    i32 vmsProcessedThisFrame;      // +0x28
    AnmPreloadSlot slots[ANM_RESOURCE_SLOT_COUNT];                // +0x00002c
    D3DXMATRIX cachedWorldMatrix;             // +0x000ecc
    AnmVm primaryVm;                         // +0x000f0c
    u8 unknown11d8[4];
    IDirect3DSurface8 *surfaces[ANM_SURFACE_SLOT_COUNT];         // +0x0011dc
    IDirect3DSurface8 *surfaceRestoreCopies[ANM_SURFACE_SLOT_COUNT]; // +0x00125c
    u8 *deferredSurfaceData[ANM_SURFACE_SLOT_COUNT];             // +0x0012dc
    i32 deferredSurfaceDataSizes[ANM_SURFACE_SLOT_COUNT];        // +0x00135c
    D3DXIMAGE_INFO surfaceInfo[ANM_SURFACE_SLOT_COUNT];           // +0x0013dc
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
    AnmVertex vertexBuffer[ANM_SPRITE_BUFFER_VERTEX_COUNT]; // +0x0017c8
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

    // Queue one backbuffer copy into a loaded ANM texture. A pending request wins.
    void RequestTextureCapture(
        i32 anmSlot, i32 sourceX, i32 sourceY, i32 sourceWidth, i32 sourceHeight,
        i32 destinationX, i32 destinationY, i32 destinationWidth, i32 destinationHeight,
        i32 textureIndex)
    {
        if (this->captureAnmIdx >= 0)
        {
            return;
        }
        this->captureAnmIdx = anmSlot;
        this->captureSourceX = sourceX;
        this->captureSourceY = sourceY;
        this->captureSourceWidth = sourceWidth;
        this->captureSourceHeight = sourceHeight;
        this->captureDestinationX = destinationX;
        this->captureDestinationY = destinationY;
        this->captureDestinationWidth = destinationWidth;
        this->captureDestinationHeight = destinationHeight;
        this->textureCaptureEntryIndex = textureIndex;
    }

    void MarkVmForDeletion(AnmVmIdStorage id);
    void SetPosition(AnmVmIdStorage id, const Float3 *position);
    Float3 *GetPosition(AnmVmIdStorage id);
    void MarkVmsForDeletion(AnmLoaded *anmFile);
    static AnmScriptResult __fastcall ExecuteScript(AnmVm *vm);
    void RunScript(AnmVm *vm) { ExecuteScript(vm); }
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
        this->color.color = ANM_MIX_COLOR_NEUTRAL;
    }
    void SetMixColor(u32 color)
    {
        this->useMixColor = 1;
        this->color.color = color;
    }

    void InvalidateBlendMode() { this->cachedBlendMode = ANM_BLEND_CACHE_INVALIDATED; }
    void ClearColorOp() { this->currentColorOp = ANM_COLOR_OP_CACHE_INVALIDATED; }
    void InvalidateDrawPath() { this->cachedDrawPath = ANM_DRAW_PATH_INVALIDATED; }
    void ClearTexture() { this->currentTexture = NULL; }
    void InvalidateSpriteTextureTransform() { this->cachedTextureMatrixSprite = NULL; }
    void ClearZWrite() { this->disableZWrite = ANM_ZWRITE_CACHE_INVALIDATED; }
    void SetCameraMode(i32 mode) { this->cameraMode = (u8)mode; }
    void ClearCameraSettings() { this->cameraMode = ANM_CAMERA_MODE_NONE; }
};

inline void AnmVm::SetColor1Interpolation(i32 duration, u8 mode, u32 initial, u32 final)
{
    this->interpCurrentTimers[ANM_INTERP_COLOR1].SetCurrent(0);
    this->interpEndTimers[ANM_INTERP_COLOR1].SetCurrent(duration);
    this->interpModes[ANM_INTERP_COLOR1] = mode;
    this->color1Initial.r = (u8)((initial >> 16) & 0xff);
    this->color1Initial.g = (u8)((initial >> 8) & 0xff);
    this->color1Initial.b = (u8)(initial & 0xff);
    this->color1Final.r = (u8)((final >> 16) & 0xff);
    this->color1Final.g = (u8)((final >> 8) & 0xff);
    this->color1Final.b = (u8)(final & 0xff);
}

inline void AnmManager::ReleaseSurfaces()
{
    for (i32 i = 0; i < ARRAY_SIZE_SIGNED(this->surfaces); i++)
    {
        if (this->surfaces[i] != NULL)
        {
            this->surfaces[i]->Release();
            this->surfaces[i] = NULL;
        }
    }
}

inline void AnmManager::TakeScreenshots()
{
    if (this->captureAnmIdx >= 0)
    {
        this->CaptureToTexture(
            this->captureAnmIdx, this->textureCaptureEntryIndex,
            this->captureSourceX,
            this->captureSourceY,
            this->captureSourceWidth,
            this->captureSourceHeight,
            this->captureDestinationX,
            this->captureDestinationY,
            this->captureDestinationWidth,
            this->captureDestinationHeight);
        this->captureAnmIdx = ANM_NO_CAPTURE;
    }

    if (this->captureSurfaceIdx >= 0)
    {
        this->CaptureToSurface(
            this->captureSurfaceIdx, this->surfaceCaptureSourceX,
            this->surfaceCaptureSourceY,
            this->surfaceCaptureSourceWidth,
            this->surfaceCaptureSourceHeight,
            this->surfaceCaptureDestinationX,
            this->surfaceCaptureDestinationY,
            this->surfaceCaptureDestinationWidth,
            this->surfaceCaptureDestinationHeight);
        this->captureSurfaceIdx = ANM_NO_CAPTURE;
    }
}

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
typedef char AnmManagerMixColorLayout[
    (offsetof(AnmManager, color) == 0 && offsetof(AnmManager, useMixColor) == 4) ? 1 : -1];

extern AnmVertex g_AnmTexturedVertices[4];
extern VertexTex1Xyzrhw g_AnmTexturedVerticesNoDiffuse[4];

extern f32 g_AnmGameSpeed;

f32 AddNormalizeAngle(f32 angle, f32 delta);

} // namespace th095

#endif
