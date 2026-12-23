#include "Playfield.hpp"
#include "SupervisorRuntime.hpp"
#include "FileOpenSource.hpp"
#include "Global.hpp"
#include "AnmManager.hpp"
#include "AnmResourceSlot.hpp"
#include "PhotoAnmScript.hpp"
#include "AnmVmId.hpp"
#include "Background.hpp"
#include "D3dxVectorView.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoGameTask.hpp"
#include "PhotoStage.hpp"
#include "PhotoEnemyManager.hpp"
#include "RuntimeAbi.hpp"
#include "SceneData.hpp"
#include "SupervisorViewportConfiguration.hpp"
#include "ZunBool.hpp"

namespace th095
{

// Projection and starting camera of the stage script.
#define BACKGROUND_NEAR_PLANE 30.0f
#define BACKGROUND_FAR_PLANE 1800.0f
#define BACKGROUND_START_CAMERA_Z -600.0f
#define BACKGROUND_START_LOOK_AT_Y 300.0f
#define BACKGROUND_START_LOOK_AT_Z 600.0f

// Stage objects are skipped beyond the culling distance, behind the near
// limit, or past the far limit plus half their size.
#define BACKGROUND_CULLING_DISTANCE 2100.0f
#define BACKGROUND_CULL_NEAR_DEPTH 80.0f
#define BACKGROUND_CULL_FAR_DEPTH 1280.0f

// The stage is darkened behind the photo frame.
#define BACKGROUND_PHOTO_AREA_MIX_COLOR 0xff404040

// Amplitudes of the looping camera motions.
#define BACKGROUND_SWAY_DISTANCE 40.0f
#define BACKGROUND_WIDE_SWAY_DISTANCE 70.0f
#define BACKGROUND_ORBIT_RADIUS 30.0f
#define BACKGROUND_SWAY_TILT 0.1f

enum
{
    BACKGROUND_COLOR_CHANNEL_COUNT = 4,
};

enum BackgroundPhotoMaskVmSlot
{
    BACKGROUND_PHOTO_MASK_DARK_PLATE = 0,
    BACKGROUND_PHOTO_MASK_SCROLL_GRAIN = 1,
    BACKGROUND_PHOTO_MASK_MIRRORED_GRAIN = 2,
};

// Runtime script indices in the selected enemy ANM, not sprite or VM IDs.
enum SpellBackgroundAnmScript
{
    SPELL_BACKGROUND_ANM_SCRIPT_BASE = 0,
    SPELL_BACKGROUND_ANM_SCRIPT_OVERLAY = 1,
};

typedef i16 BackgroundStageOpcode;
enum BackgroundStageOpcodeValue
{
    BACKGROUND_STAGE_OPCODE_HALT = 0,
    BACKGROUND_STAGE_OPCODE_JUMP = 1,
    BACKGROUND_STAGE_OPCODE_SET_CAMERA_POSITION = 2,
    BACKGROUND_STAGE_OPCODE_INTERPOLATE_CAMERA_POSITION = 3,
    BACKGROUND_STAGE_OPCODE_SET_CAMERA_LOOK_AT = 4,
    BACKGROUND_STAGE_OPCODE_INTERPOLATE_CAMERA_LOOK_AT = 5,
    BACKGROUND_STAGE_OPCODE_SET_CAMERA_UP = 6,
    BACKGROUND_STAGE_OPCODE_SET_FIELD_OF_VIEW = 7,
    BACKGROUND_STAGE_OPCODE_SET_PHOTO_BLEND = 8,
    BACKGROUND_STAGE_OPCODE_INTERPOLATE_PHOTO_BLEND = 9,
    BACKGROUND_STAGE_OPCODE_INTERPOLATE_CAMERA_POSITION_HERMITE = 10,
    BACKGROUND_STAGE_OPCODE_INTERPOLATE_CAMERA_LOOK_AT_HERMITE = 11,
    BACKGROUND_STAGE_OPCODE_SET_CAMERA_MOTION_MODE = 12,
    BACKGROUND_STAGE_OPCODE_SET_BACKBUFFER_CLEAR_COLOR = 13,
    BACKGROUND_STAGE_OPCODE_CONFIGURE_STAGE_VM = 14,
};

union BackgroundStageOperand
{
    i32 asInt;
    f32 asFloat;
    u8 lowByte;
};

struct BackgroundStageInstruction
{
    i32 time;
    BackgroundStageOpcode opcode;
    i16 size;
    BackgroundStageOperand args[1];
};

typedef char BackgroundStageOperandSizeIs4[
    (sizeof(BackgroundStageOperand) == 4) ? 1 : -1];
typedef char BackgroundStageInstructionArgsAt8[
    (offsetof(BackgroundStageInstruction, args) == 8) ? 1 : -1];

enum { BACKGROUND_STAGE_ANM_PATH_SIZE = 0x80 };

struct BackgroundStageHeader
{
    i16 objectCount;
    i16 quadCount;
    i32 objectInstancesOffset;
    i32 scriptOffset;
    i32 unknown00c;
    char anmPath[BACKGROUND_STAGE_ANM_PATH_SIZE];
    // File-relative offsets on disk; the loader rebases them to Win32 addresses.
    u32 objectLocations[1];
};

typedef char BackgroundStageObjectLocationsAt90[
    (offsetof(BackgroundStageHeader, objectLocations) == 0x90) ? 1 : -1];

enum BackgroundStageObjectOpcode
{
    BACKGROUND_OBJECT_DRAW_VM = 0,
};

enum BackgroundStageObjectFlags
{
    BACKGROUND_OBJECT_UPDATE_VMS = 1 << 0,
    BACKGROUND_OBJECT_PASSED_DRAW_CULL = 1 << 1, // Set even if no command draws.
};

// Include every selector at or above mode 4, even unhandled ANM modes.
enum { BACKGROUND_STAGE_TRANSFORM_DRAW_MODE_MIN = 4 };

struct BackgroundStageObjectInstruction
{
    i16 opcode;
    i16 size;
    i16 scriptIndex;
    i16 vmIndex;
    Float3 position;
    Float2 sizeOverride;
};

struct BackgroundStageObject
{
    i16 id;
    i8 mode;
    i8 flags;
    Float3 position;
    Float3 size;
    BackgroundStageObjectInstruction firstInstruction;

    ZunBool IsCulled(const Float3 *instancePosition, f32 cullingDistanceSq);
};

struct BackgroundStageObjectInstance
{
    i16 objectId;
    i16 unknown002;
    Float3 position;
};

enum BackgroundCameraMotionModeValue
{
    BACKGROUND_CAMERA_MOTION_NONE = 0,
    BACKGROUND_CAMERA_MOTION_POSITION_X = 1,
    BACKGROUND_CAMERA_MOTION_POSITION_X_WITH_UP_X = 2,
    BACKGROUND_CAMERA_MOTION_UP_XZ = 3,
    BACKGROUND_CAMERA_MOTION_POSITION_XZ_WITH_UP_X = 4,
};

// Slots 0–2 publish interpolated values. Slot 3's current timer drives the
// periodic camera motion, but the interpolation loop still visits all four.
// Periods of the looping camera motions.
enum
{
    BACKGROUND_SWAY_PERIOD_FRAMES = 480,
    BACKGROUND_ORBIT_PERIOD_FRAMES = 2048,
    BACKGROUND_ROLL_PERIOD_FRAMES = 4800,
};

enum BackgroundStageTimerSlot
{
    BACKGROUND_TIMER_CAMERA_POSITION = 0,
    BACKGROUND_TIMER_LOOK_AT = 1,
    BACKGROUND_TIMER_PHOTO_BLEND = 2,
    BACKGROUND_TIMER_CAMERA_MOTION = 3,
};

enum BackgroundInterpolationModeValue
{
    BACKGROUND_INTERPOLATION_CURVE_MASK = 0x00ff,
    BACKGROUND_INTERPOLATION_PATH_SHIFT = 8,
    BACKGROUND_INTERPOLATION_PATH_MASK = 0x00ff,
    BACKGROUND_INTERPOLATION_LINEAR_PATH = 0,
    BACKGROUND_INTERPOLATION_EASE_IN_QUADRATIC = 1,
    BACKGROUND_INTERPOLATION_EASE_IN_CUBIC = 2,
    BACKGROUND_INTERPOLATION_EASE_IN_QUARTIC = 3,
    BACKGROUND_INTERPOLATION_EASE_OUT_QUADRATIC = 4,
    BACKGROUND_INTERPOLATION_EASE_OUT_CUBIC = 5,
    BACKGROUND_INTERPOLATION_EASE_OUT_QUARTIC = 6,
    BACKGROUND_INTERPOLATION_CUBIC_HERMITE_PATH = 0x0800,
};

typedef char BackgroundSpellFrameCounterAt175C[
    (offsetof(Background, spellBackgroundFrameCounter) == 0x175c) ? 1 : -1];
typedef char BackgroundStageScriptAtC[
    (offsetof(Background, stageScript) == 0x0c) ? 1 : -1];
typedef char BackgroundStageInstructionAt1C[
    (offsetof(Background, stageInstruction) == 0x1c) ? 1 : -1];
typedef char BackgroundInterpolationModesAt80[
    (offsetof(Background, interpolationModes) == 0x80) ? 1 : -1];
typedef char BackgroundCameraMotionModeAtE8[
    (offsetof(Background, cameraMotionMode) == 0xe8) ? 1 : -1];
typedef char BackgroundAnmAtF0[
    (offsetof(Background, anm) == 0xf0) ? 1 : -1];
typedef char BackgroundStageObjectVmsAtF4[
    (offsetof(Background, stageObjectVms) == 0xf4) ? 1 : -1];
typedef char BackgroundStageVmsAtF8[
    (offsetof(Background, stageVms) == 0xf8) ? 1 : -1];
typedef char BackgroundPhotoAreaAt1764[
    (offsetof(Background, photoAreaActive) == 0x1764) ? 1 : -1];
typedef char BackgroundPhotoVmsAt1780[
    (offsetof(Background, photoAreaVms) == 0x1780) ? 1 : -1];
typedef char BackgroundPhotoBlendAt1FEC[
    (offsetof(Background, photoBlendCurrent) == 0x1fec) ? 1 : -1];
typedef char BackgroundStateSizeIs201C[
    (sizeof(Background) == 0x201c) ? 1 : -1];
typedef char BackgroundClassSizeIs201C[
    (sizeof(Background) == 0x201c) ? 1 : -1];
typedef char BackgroundStageObjectSizeIs24[
    (offsetof(BackgroundStageObject, firstInstruction) == 0x1c) ? 1 : -1];
typedef char BackgroundStageObjectInstructionPositionAt8[
    (offsetof(BackgroundStageObjectInstruction, position) == 8) ? 1 : -1];
typedef char BackgroundStageObjectInstanceSizeIs10[
    (sizeof(BackgroundStageObjectInstance) == 0x10) ? 1 : -1];

DIFFABLE_STATIC(Background *, g_Background);
// The loader copies the retained source blob before rebasing its private stage data.
DIFFABLE_STATIC(u8 *, g_OwnedBackgroundStageDataCache);
DIFFABLE_STATIC(i32, g_BackgroundStageDataCacheSize);

// The script camera writes fields of the playfield viewport configuration
// inside g_Supervisor; they are not independent globals.
#define PLAYFIELD_VIEWPORT \
    (g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_PLAYFIELD])

f32 __stdcall CubicHermiteInterpolate(
    f32 startValue, f32 endValue, f32 startTangent, f32 endTangent, f32 time);

static inline i32 BackgroundEitherFlag(i32 first, i32 second)
{
    return first | second;
}

// FUNCTION: TH095 0x00425AA0.
#pragma var_order(eye, lookAt, this)
void Supervisor::ApplyBackgroundViewport(
    SupervisorViewportConfiguration *configuration)
{
    if (g_AnmManager != NULL)
        g_AnmManager->FlushVertexBuffer();

    Float3 lookAt =
        configuration->cameraLookAtOffset + configuration->cameraPosition;
    Float3 eye =
        configuration->cameraPositionOffset + configuration->cameraPosition;

    D3DXMatrixLookAtLH(
        &configuration->viewMatrix,
        D3DXVECTOR3_PTR(&eye),
        D3DXVECTOR3_PTR(&lookAt),
        D3DXVECTOR3_PTR(&configuration->cameraUp));
    D3DXMatrixPerspectiveFovLH(
        &configuration->projectionMatrix,
        configuration->fieldOfView,
        (f32)configuration->viewport.Width /
            (f32)configuration->viewport.Height,
        BACKGROUND_NEAR_PLANE,
        BACKGROUND_FAR_PLANE);
    g_Supervisor.d3dDevice->SetTransform(
        D3DTS_VIEW, &configuration->viewMatrix);
    g_Supervisor.d3dDevice->SetTransform(
        D3DTS_PROJECTION, &configuration->projectionMatrix);
    D3DXVec3Cross(
        D3DXVECTOR3_PTR(&configuration->cameraRight),
        D3DXVECTOR3_PTR(&configuration->cameraLookAtOffset),
        D3DXVECTOR3_PTR(&configuration->cameraUp));
    D3DXVec3Normalize(
        D3DXVECTOR3_PTR(&configuration->cameraRight),
        D3DXVECTOR3_PTR(&configuration->cameraRight));

    // Target 0x00425C91..0x00425CB2 publishes each float component with its
    // own ANM-owner load. Typed scalar assignments preserve those thirteen
    // relocations and all 539 bytes; aggregate Float2 copying emits 530 bytes.
    // Both profiles use this one body, without the old integer-alias stores.
    if (g_AnmManager != NULL)
    {
        g_AnmManager->screenShakeOffset.x = configuration->screenShakeOffset.x;
        g_AnmManager->screenShakeOffset.y = configuration->screenShakeOffset.y;
    }
}

// FUNCTION: TH095 0x00401B70.
void Supervisor::ConfigureBackgroundViewport(i32 index)
{
    this->currentViewportConfiguration = &this->viewportConfigurations[index];
    this->ApplyBackgroundViewport(this->currentViewportConfiguration);
    this->d3dDevice->SetViewport(&this->currentViewportConfiguration->viewport);
    this->currentViewportIndex = index;
}

// FUNCTION: TH095 0x004020C0 is implemented in BackgroundLifecycle.cpp.

// FUNCTION: TH095 0x00402330 is implemented in BackgroundLifecycle.cpp.

// FUNCTION: TH095 0x004024A0.
Background *Background::Create()
{
    ChainElem *elem;
    Background *stage = new Background;

    if (stage->Initialize() != ZUN_SUCCESS)
        goto failure;

    elem = g_Chain.CreateElem(Background::OnUpdate);
    elem->arg = stage;
    g_Chain.AddToCalcChain(elem, CHAIN_CALC_BACKGROUND);
    stage->calcChain = elem;

    elem = g_Chain.CreateElem(Background::OnDrawHighPrio);
    elem->arg = stage;
    g_Chain.AddToDrawChain(elem, CHAIN_DRAW_BACKGROUND_HIGH);
    stage->drawHighChain = elem;

    elem = g_Chain.CreateElem(Background::OnDrawLowPrio);
    elem->arg = stage;
    g_Chain.AddToDrawChain(elem, CHAIN_DRAW_BACKGROUND_LOW);
    stage->drawLowChain = elem;
    return stage;

failure:
    if (stage != NULL)
    {
        delete stage;
        stage = NULL;
    }
    return NULL;
}

// FUNCTION: TH095 0x00402250.
i32 Background::Initialize()
{
    if (this->LoadStageData(g_SelectedScene->stageDataPath) != ZUN_SUCCESS)
    {
        g_GameErrorContext.Fatal(
            "\x83\x58\x83\x65\x81\x5b\x83\x57\x83\x66\x81\x5b"
            "\x83\x5e\x82\xaa\x93\xc7\x82\xdd\x8d\x9e\x82\xdf"
            "\x82\xdc\x82\xb9\x82\xf1\x81\x42\x83\x66\x81\x5b"
            "\x83\x5e\x82\xaa\x89\xf3\x82\xea\x82\xc4\x82\xa2"
            "\x82\xdc\x82\xb7\r\n");
        return ZUN_ERROR;
    }

    PLAYFIELD_VIEWPORT.cameraPosition = Float3(0.0f, 0.0f, BACKGROUND_START_CAMERA_Z);
    PLAYFIELD_VIEWPORT.cameraLookAtOffset = Float3(
        0.0f, BACKGROUND_START_LOOK_AT_Y, BACKGROUND_START_LOOK_AT_Z);
    PLAYFIELD_VIEWPORT.cameraUp = Float3(0.0f, 1.0f, 0.0f);
    this->cullingDistanceSq =
        BACKGROUND_CULLING_DISTANCE * BACKGROUND_CULLING_DISTANCE;
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x00402680.
ChainCallbackResult Background::Update()
{
    u32 vmIndex;
    f32 savedGameSpeed;

    D3DXVec3Normalize(
        D3DXVECTOR3_PTR(&PLAYFIELD_VIEWPORT.cameraForward),
        D3DXVECTOR3_PTR(&PLAYFIELD_VIEWPORT.cameraLookAtOffset));
    this->photoColor.color = 0;
    this->UpdateStageObjectVms();
    this->RunStageScript();

    for (vmIndex = 0; vmIndex < BACKGROUND_STAGE_VM_COUNT; vmIndex++)
        AnmManager::ExecuteScript(
            &this->stageVms[vmIndex]);

    if (this->photoAreaActive != 0)
    {
        savedGameSpeed = g_AnmGameSpeed;
        g_AnmGameSpeed = 1.0f;
        AnmManager::ExecuteScript(
            &this->photoAreaVms[BACKGROUND_PHOTO_MASK_DARK_PLATE]);
        AnmManager::ExecuteScript(
            &this->photoAreaVms[BACKGROUND_PHOTO_MASK_SCROLL_GRAIN]);
        AnmManager::ExecuteScript(
            &this->photoAreaVms[BACKGROUND_PHOTO_MASK_MIRRORED_GRAIN]);
        g_AnmGameSpeed = savedGameSpeed;
    }

    this->photoAreaActive = 0;
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x00402750.
ChainCallbackResult Background::DrawHighPrio()
{
    u32 vmIndex;

    g_Supervisor.SetRenderState(
        D3DRS_ZWRITEENABLE, TRUE);
    g_Supervisor.SetRenderState(
        D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
    g_Supervisor.SetRenderState(
        D3DRS_FOGCOLOR,
        this->photoBlendCurrent.color.color);
    g_Supervisor.SetRenderState(
        D3DRS_FOGSTART,
        *reinterpret_cast<i32 *>(
            &this->photoBlendCurrent.nearDistance));
    g_Supervisor.SetRenderState(
        D3DRS_FOGEND,
        *reinterpret_cast<i32 *>(
            &this->photoBlendCurrent.farDistance));
    g_Supervisor.d3dDevice->Clear(
        0, NULL, D3DCLEAR_ZBUFFER, 0, 1.0f, 0);

    if (this->photoColor.a != 0)
    {
        g_AnmManager->SetMixColor(
            this->photoColor.color);
    }

    if (this->spellBackgroundFrameCounter < BACKGROUND_SPELL_FADE_FRAMES)
    {
        if (this
                ->stageVms[0]
                .loadedSprite != NULL)
        {
            g_Supervisor.ConfigureGameplayViewport(TH095_SUPERVISOR_VIEWPORT_PLAYFIELD);
            g_Supervisor.DisableFog();
            g_AnmManager->FlushVertexBuffer();
            g_Supervisor.SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
            for (vmIndex = 0; vmIndex < BACKGROUND_STAGE_VM_COUNT; vmIndex++)
            {
                if (this
                        ->stageVms[vmIndex]
                        .loadedSprite != NULL)
                {
                    this
                        ->stageVms[vmIndex]
                        .Draw();
                }
            }
            g_Supervisor.SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
        }

        g_Supervisor.EnableFog();
        this->RenderObjects(0);
        this->RenderObjects(1);
        this->RenderObjects(2);
        this->RenderObjects(3);
        if (this->spellBackgroundFrameCounter != 0)
            this->spellBackgroundFrameCounter++;
    }

    g_Supervisor.ConfigureGameplayViewport(TH095_SUPERVISOR_VIEWPORT_PLAYFIELD);
    g_AnmManager
        ->SetMixColorDefault();
    g_Supervisor.DisableFog();
    if (this->photoAreaActive != 0)
    {
        g_AnmManager->SetMixColor(
            BACKGROUND_PHOTO_AREA_MIX_COLOR);
    }
    g_Supervisor.SetRenderState(
        D3DRS_ZWRITEENABLE, FALSE);
    g_Supervisor.SetRenderState(
        D3DRS_ZFUNC, D3DCMP_ALWAYS);
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x00402990.
ChainCallbackResult Background::DrawLowPrio()
{
    // All five real draw-rectangle locals occupy one gapless 0x20 target lane.
    // Keeping them as a semantic aggregate restores the VC7.1 physical order
    // without padding or inactive storage.
    i32 clearLeft;
    i32 top;
    D3DRECT clearRect;
    i32 right;
    i32 bottom;

    if (this->photoAreaActive != 0)
    {
        g_AnmManager
            ->SetMixColorDefault();

        clearLeft = (i32)(this
                         ->photoAreaPosition.x -
                     this->photoAreaSize.x /
                         2.0f +
                     (f32)PLAYFIELD_SCREEN_LEFT + PLAYFIELD_HALF_WIDTH);
        top = (i32)(this
                        ->photoAreaPosition.y -
                    this->photoAreaSize.y /
                        2.0f +
                    (f32)PLAYFIELD_SCREEN_TOP);
        right = (i32)(this->photoAreaSize.x /
                          2.0f +
                      this
                          ->photoAreaPosition.x +
                      (f32)PLAYFIELD_SCREEN_LEFT + PLAYFIELD_HALF_WIDTH);
        bottom = (i32)(this->photoAreaSize.y /
                           2.0f +
                       this
                           ->photoAreaPosition.y +
                       (f32)PLAYFIELD_SCREEN_TOP);

        if (clearLeft < PLAYFIELD_SCREEN_LEFT)
            clearLeft = PLAYFIELD_SCREEN_LEFT;
        if (right > PLAYFIELD_SCREEN_RIGHT)
            right = PLAYFIELD_SCREEN_RIGHT;
        if (top < PLAYFIELD_SCREEN_TOP)
            top = PLAYFIELD_SCREEN_TOP;
        if (bottom > PLAYFIELD_SCREEN_BOTTOM)
            bottom = PLAYFIELD_SCREEN_BOTTOM;

        g_Supervisor.d3dDevice->Clear(
            0, NULL, D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
        clearRect.x1 = clearLeft;
        clearRect.y1 = top;
        clearRect.x2 = right;
        clearRect.y2 = bottom;
        g_Supervisor.d3dDevice->Clear(
            1, &clearRect, D3DCLEAR_ZBUFFER, 0, 0.0f, 0);
        g_Supervisor.SetRenderState(
            D3DRS_ZWRITEENABLE, TRUE);
        g_Supervisor.SetRenderState(
            D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
        this->photoAreaVms[BACKGROUND_PHOTO_MASK_DARK_PLATE].Draw();
        this->photoAreaVms[BACKGROUND_PHOTO_MASK_SCROLL_GRAIN].Draw();
        this->photoAreaVms[BACKGROUND_PHOTO_MASK_MIRRORED_GRAIN].Draw();
        g_AnmManager->FlushVertexBuffer();
    }

    g_Supervisor.SetRenderState(
        D3DRS_ZWRITEENABLE, FALSE);
    g_Supervisor.SetRenderState(
        D3DRS_ZFUNC, D3DCMP_ALWAYS);
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

inline ZunBool BackgroundStageObject::IsCulled(
    const Float3 *instancePosition, f32 cullingDistanceSq)
{
    Float3 halfExtents = this->size / 2.0f;
    Float3 objectPosition = this->position + *instancePosition;
    Float3 objectCenter = objectPosition + halfExtents;
    Float3 relativeCenter = objectCenter;
    Float3 cameraPosition =
        g_Supervisor.currentViewportConfiguration->cameraPosition +
        g_Supervisor.currentViewportConfiguration->cameraPositionOffset;
    relativeCenter = relativeCenter - cameraPosition;

    if (D3DXVec3LengthSq(D3DXVECTOR3_PTR(&relativeCenter)) >
        cullingDistanceSq)
        return 1;

    f32 distance = D3DXVec3Dot(
        D3DXVECTOR3_PTR(&relativeCenter),
        D3DXVECTOR3_PTR(&PLAYFIELD_VIEWPORT.cameraForward));
    f32 radius =
        D3DXVec3Length(D3DXVECTOR3_PTR(&this->size)) / 2.0f +
        BACKGROUND_CULL_FAR_DEPTH;
    if (distance > radius || distance < BACKGROUND_CULL_NEAR_DEPTH)
        return 1;
    return 0;
}

i32 Background::RenderObjects(i32 mode)
{
    AnmVm *curQuadVm;
    Float3 quadPos; // Unused; left over from TH08's projected-quad path.
    BackgroundStageObjectInstance *instance = this->stageObjectInstances;
    g_Supervisor.ConfigureBackgroundViewport(TH095_SUPERVISOR_VIEWPORT_PLAYFIELD);
    g_AnmManager->SetCameraMode(ANM_CAMERA_MODE_STAGE);
    while (instance->objectId >= 0)
    {
        // This scope ends before the label, so no goto jumps into an initialization.
        {
            BackgroundStageObject *stageObject = reinterpret_cast<BackgroundStageObject *>(
                this->stageObjectLocations[instance->objectId]);
            if (stageObject->mode != mode)
                goto nextInstance;

            Float3 instancePosition(instance->position.x, instance->position.y, instance->position.z);
            if (stageObject->IsCulled(&instancePosition, this->cullingDistanceSq) != 0)
                goto nextInstance;

            stageObject->flags |= BACKGROUND_OBJECT_PASSED_DRAW_CULL;
            BackgroundStageObjectInstruction *objectInstruction = &stageObject->firstInstruction;
            while (objectInstruction->opcode >= 0)
            {
                curQuadVm = &this->stageObjectVms[objectInstruction->vmIndex];
                switch (objectInstruction->opcode)
                {
                case BACKGROUND_OBJECT_DRAW_VM:
                    if (curQuadVm->renderModeBits >= BACKGROUND_STAGE_TRANSFORM_DRAW_MODE_MIN)
                    {
                        curQuadVm->positionOffset.x = objectInstruction->position.x + instance->position.x;
                        curQuadVm->positionOffset.y = objectInstruction->position.y + instance->position.y;
                        curQuadVm->positionOffset.z = objectInstruction->position.z + instance->position.z;
                        if (objectInstruction->sizeOverride.x != 0.0f)
                        {
                            curQuadVm->scale.x = objectInstruction->sizeOverride.x / curQuadVm->loadedSprite->widthPx;
                        }
                        if (objectInstruction->sizeOverride.y != 0.0f)
                        {
                            curQuadVm->scale.y = objectInstruction->sizeOverride.y / curQuadVm->loadedSprite->heightPx;
                        }
                    }

                    if (curQuadVm->renderModeBits == ANM_VM_DRAW_MODE_DIRECT_3D)
                        g_Supervisor.EnableFog();
                    else
                        g_Supervisor.DisableFog();
                    g_AnmManager->Draw(curQuadVm);
                    break;
                }

                objectInstruction = reinterpret_cast<BackgroundStageObjectInstruction *>(
                    reinterpret_cast<u8 *>(objectInstruction) + objectInstruction->size);
            }
        }
    nextInstance:
        instance++;
    }
    return 0;
}

// FUNCTION: TH095 0x00402E90.
i32 Background::UpdateStageObjectVms()
{
    BackgroundStageObject *object;
    BackgroundStageObjectInstruction *instruction;
    AnmVm *quadVm;
    i32 activeVmCount;

    for (i32 objectIndex = 0; objectIndex < this->stageData->objectCount; objectIndex++)
    {
        object = reinterpret_cast<BackgroundStageObject *>(
            this->stageObjectLocations[objectIndex]);
        if ((object->flags & BACKGROUND_OBJECT_UPDATE_VMS) != 0)
        {
            activeVmCount = 0;
            instruction = &object->firstInstruction;
            while (instruction->opcode >= 0)
            {
                quadVm = &this->stageObjectVms[instruction->vmIndex];
                g_AnmManager->RunScript(quadVm);
                if (quadVm->currentInstruction != NULL)
                    activeVmCount++;
                instruction =
                    reinterpret_cast<BackgroundStageObjectInstruction *>(
                        reinterpret_cast<u8 *>(instruction) +
                        instruction->size);
            }
            if (activeVmCount == 0)
                object->flags &= ~BACKGROUND_OBJECT_UPDATE_VMS;
        }
    }
    return 0;
}

// FUNCTION: TH095 0x00402B80.
ChainCallbackResult __fastcall Background::OnUpdate(void *argument)
{
    if (BackgroundEitherFlag(
            g_ActivePhotoGameTask->captureActive,
            g_ActivePhotoGameTask->gameplayLoadActive) != 0 ||
        g_ActivePhotoGameTask->capturedPhotoActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    if (g_ActivePhotoGameTask->photoTransitionActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<Background *>(argument)->Update();
}

// FUNCTION: TH095 0x00402BF0.
ChainCallbackResult __fastcall Background::OnDrawHighPrio(void *argument)
{
    if (g_ActivePhotoGameTask->gameplayLoadActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<Background *>(argument)->DrawHighPrio();
}

// FUNCTION: TH095 0x00402C20.
ChainCallbackResult __fastcall Background::OnDrawLowPrio(void *argument)
{
    if (g_ActivePhotoGameTask->gameplayLoadActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<Background *>(argument)->DrawLowPrio();
}

// FUNCTION: TH095 0x00402C50.
i32 Background::LoadStageData(const char *path)
{
    if (this->LoadStageDataInner(path) != ZUN_SUCCESS)
        return ZUN_ERROR;
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x00402C80.
i32 Background::LoadStageDataInner(const char *path)
{
    BackgroundStageObjectInstruction *instruction;
    i32 objectIndex;
    i32 vmIndex;

    if (g_OwnedBackgroundStageDataCache == NULL)
    {
        g_OwnedBackgroundStageDataCache = FileSystem::OpenFile(
            const_cast<char *>(path), &g_BackgroundStageDataCacheSize, FileSystem::FILE_OPEN_ARCHIVE_ENTRY);
        if (g_OwnedBackgroundStageDataCache == NULL)
            return ZUN_ERROR;
    }

    this->stageData = reinterpret_cast<BackgroundStageHeader *>(
        ZunMemory::Alloc(g_BackgroundStageDataCacheSize));
    memcpy(
        this->stageData,
        g_OwnedBackgroundStageDataCache,
        g_BackgroundStageDataCacheSize);

    this->anm = g_AnmManager->PreloadAnm(ANM_RESOURCE_SLOT_STAGE_BACKGROUND, this->stageData->anmPath);
    if (this->anm == NULL)
    {
        g_GameErrorContext.Log(
            "\x83\x58\x83\x65\x81\x5b\x83\x57\x83\x66\x81\x5b"
            "\x83\x5e\x82\xaa\x8c\xa9\x82\xc2\x82\xa9\x82\xe8"
            "\x82\xdc\x82\xb9\x82\xf1\x81\x42\x83\x66\x81\x5b"
            "\x83\x5e\x82\xaa\x89\xf3\x82\xea\x82\xc4\x82\xa2"
            "\x82\xdc\x82\xb7\r\n");
        return ZUN_ERROR;
    }

    this->stageObjectLocations = this->stageData->objectLocations;
    this->stageObjectInstances =
        reinterpret_cast<BackgroundStageObjectInstance *>(
            this->stageData->objectInstancesOffset +
            reinterpret_cast<uintptr_t>(this->stageData));
    this->stageScript = reinterpret_cast<u8 *>(
        this->stageData->scriptOffset +
        reinterpret_cast<uintptr_t>(this->stageData));
    for (objectIndex = 0;
         objectIndex < this->stageData->objectCount;
         objectIndex++)
    {
        this->stageObjectLocations[objectIndex] =
            this->stageObjectLocations[objectIndex] +
            static_cast<u32>(reinterpret_cast<uintptr_t>(this->stageData));
    }

    this->stageObjectVms = reinterpret_cast<AnmVm *>(
        ZunMemory::Alloc(this->stageData->quadCount * sizeof(AnmVm)));
    vmIndex = 0;
    for (objectIndex = 0;
         objectIndex < this->stageData->objectCount;
         objectIndex++)
    {
        reinterpret_cast<BackgroundStageObject *>(
            this->stageObjectLocations[objectIndex])->flags =
                BACKGROUND_OBJECT_UPDATE_VMS;
        instruction = &reinterpret_cast<BackgroundStageObject *>(
            this->stageObjectLocations[objectIndex])->firstInstruction;
        while (instruction->opcode >= 0)
        {
            this->anm->InitializeVm(
                &this->stageObjectVms[vmIndex],
                instruction->scriptIndex);
            instruction->vmIndex = (i16)vmIndex;
            vmIndex++;
            instruction =
                reinterpret_cast<BackgroundStageObjectInstruction *>(
                    reinterpret_cast<u8 *>(instruction) + instruction->size);
        }
    }

    this->stageInstruction =
        reinterpret_cast<BackgroundStageInstruction *>(
            this->stageScript);
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x00403440. Variable-size stage-script interpreter and
// TH095-specific photograph-mask/camera interpolation owner.
static __forceinline void BackgroundInitializeStageTimer(ZunTimer *timer)
{
    timer->current = 0;
    timer->subFrame = 0.0f;
    timer->previous = ZUN_TIMER_NO_PREVIOUS;
}

static __forceinline i32 GetBackgroundStageTime(Background *background)
{
    i32 stageTime = background->stageScriptTimer.current;
    return stageTime;
}

i32 Background::RunStageScript()
{
    i32 slotIndex;
    i32 channelIndex;
    f32 interpolationTime;

read_instruction:
    if (this->stageInstruction->time <= GetBackgroundStageTime(this))
    {
        switch (this->stageInstruction->opcode)
        {
        case BACKGROUND_STAGE_OPCODE_HALT:
            goto interpolate;

        case BACKGROUND_STAGE_OPCODE_JUMP:
            this->stageScriptTimer = this->stageInstruction->args[1].asInt;
            this->stageInstruction =
                reinterpret_cast<BackgroundStageInstruction *>(
                    this->stageScript + this->stageInstruction->args[0].asInt);
            goto read_instruction;

        case BACKGROUND_STAGE_OPCODE_SET_CAMERA_POSITION:
            PLAYFIELD_VIEWPORT.cameraPosition.x = this->stageInstruction->args[0].asFloat;
            PLAYFIELD_VIEWPORT.cameraPosition.y = this->stageInstruction->args[1].asFloat;
            PLAYFIELD_VIEWPORT.cameraPosition.z = this->stageInstruction->args[2].asFloat;
            break;

        case BACKGROUND_STAGE_OPCODE_INTERPOLATE_CAMERA_POSITION:
            BackgroundInitializeStageTimer(&this->interpolationCurrentTimers[BACKGROUND_TIMER_CAMERA_POSITION]);
            this->interpolationEndTimers[BACKGROUND_TIMER_CAMERA_POSITION] = this->stageInstruction->args[0].asInt;
            this->interpolationModes[BACKGROUND_TIMER_CAMERA_POSITION] = this->stageInstruction->args[1].asInt;
            this->cameraPositionInitial = PLAYFIELD_VIEWPORT.cameraPosition;
            this->cameraPositionFinal.x = this->stageInstruction->args[2].asFloat;
            this->cameraPositionFinal.y = this->stageInstruction->args[3].asFloat;
            this->cameraPositionFinal.z = this->stageInstruction->args[4].asFloat;
            break;

        case BACKGROUND_STAGE_OPCODE_SET_CAMERA_LOOK_AT:
            PLAYFIELD_VIEWPORT.cameraLookAtOffset.x = this->stageInstruction->args[0].asFloat;
            PLAYFIELD_VIEWPORT.cameraLookAtOffset.y = this->stageInstruction->args[1].asFloat;
            PLAYFIELD_VIEWPORT.cameraLookAtOffset.z = this->stageInstruction->args[2].asFloat;
            break;

        case BACKGROUND_STAGE_OPCODE_INTERPOLATE_CAMERA_LOOK_AT:
            BackgroundInitializeStageTimer(&this->interpolationCurrentTimers[BACKGROUND_TIMER_LOOK_AT]);
            this->interpolationEndTimers[BACKGROUND_TIMER_LOOK_AT] = this->stageInstruction->args[0].asInt;
            this->interpolationModes[BACKGROUND_TIMER_LOOK_AT] = this->stageInstruction->args[1].asInt;
            this->cameraLookAtInitial = PLAYFIELD_VIEWPORT.cameraLookAtOffset;
            this->cameraLookAtFinal.x = this->stageInstruction->args[2].asFloat;
            this->cameraLookAtFinal.y = this->stageInstruction->args[3].asFloat;
            this->cameraLookAtFinal.z = this->stageInstruction->args[4].asFloat;
            break;

        case BACKGROUND_STAGE_OPCODE_SET_CAMERA_UP:
            PLAYFIELD_VIEWPORT.cameraUp.x =
                this->stageInstruction->args[0].asFloat;
            PLAYFIELD_VIEWPORT.cameraUp.y =
                this->stageInstruction->args[1].asFloat;
            PLAYFIELD_VIEWPORT.cameraUp.z =
                this->stageInstruction->args[2].asFloat;
            break;

        case BACKGROUND_STAGE_OPCODE_SET_FIELD_OF_VIEW:
            PLAYFIELD_VIEWPORT.fieldOfView = this->stageInstruction->args[0].asFloat;
            break;

        case BACKGROUND_STAGE_OPCODE_SET_PHOTO_BLEND:
            this->photoBlendCurrent.color.color = this->stageInstruction->args[0].asInt;
            this->photoBlendCurrent.nearDistance =
                this->stageInstruction->args[1].asFloat;
            this->photoBlendCurrent.farDistance =
                this->stageInstruction->args[2].asFloat;
            this->photoBlendFinal = this->photoBlendCurrent;
            g_Supervisor.backbufferClearColor = this->photoBlendCurrent.color.color;
            break;

        case BACKGROUND_STAGE_OPCODE_INTERPOLATE_PHOTO_BLEND:
            BackgroundInitializeStageTimer(&this->interpolationCurrentTimers[BACKGROUND_TIMER_PHOTO_BLEND]);
            this->interpolationEndTimers[BACKGROUND_TIMER_PHOTO_BLEND] = this->stageInstruction->args[0].asInt;
            this->interpolationModes[BACKGROUND_TIMER_PHOTO_BLEND] = this->stageInstruction->args[1].asInt;
            this->photoBlendInitial = this->photoBlendCurrent;
            this->photoBlendFinal.color.color = this->stageInstruction->args[2].asInt;
            this->photoBlendFinal.nearDistance =
                this->stageInstruction->args[3].asFloat;
            this->photoBlendFinal.farDistance =
                this->stageInstruction->args[4].asFloat;
            break;

        case BACKGROUND_STAGE_OPCODE_INTERPOLATE_CAMERA_POSITION_HERMITE:
            BackgroundInitializeStageTimer(&this->interpolationCurrentTimers[BACKGROUND_TIMER_CAMERA_POSITION]);
            this->interpolationEndTimers[BACKGROUND_TIMER_CAMERA_POSITION] = this->stageInstruction->args[0].asInt;
            this->interpolationModes[BACKGROUND_TIMER_CAMERA_POSITION] =
                this->stageInstruction->args[1].asInt | BACKGROUND_INTERPOLATION_CUBIC_HERMITE_PATH;
            this->cameraPositionInitial = PLAYFIELD_VIEWPORT.cameraPosition;
            this->cameraPositionTangentInitial.x =
                this->stageInstruction->args[2].asFloat;
            this->cameraPositionTangentInitial.y =
                this->stageInstruction->args[3].asFloat;
            this->cameraPositionTangentInitial.z =
                this->stageInstruction->args[4].asFloat;
            this->cameraPositionFinal.x =
                this->stageInstruction->args[5].asFloat;
            this->cameraPositionFinal.y =
                this->stageInstruction->args[6].asFloat;
            this->cameraPositionFinal.z =
                this->stageInstruction->args[7].asFloat;
            this->cameraPositionTangentFinal.x =
                this->stageInstruction->args[8].asFloat;
            this->cameraPositionTangentFinal.y =
                this->stageInstruction->args[9].asFloat;
            this->cameraPositionTangentFinal.z =
                this->stageInstruction->args[10].asFloat;
            break;

        case BACKGROUND_STAGE_OPCODE_INTERPOLATE_CAMERA_LOOK_AT_HERMITE:
            BackgroundInitializeStageTimer(&this->interpolationCurrentTimers[BACKGROUND_TIMER_LOOK_AT]);
            this->interpolationEndTimers[BACKGROUND_TIMER_LOOK_AT] = this->stageInstruction->args[0].asInt;
            this->interpolationModes[BACKGROUND_TIMER_LOOK_AT] =
                this->stageInstruction->args[1].asInt | BACKGROUND_INTERPOLATION_CUBIC_HERMITE_PATH;
            this->cameraLookAtInitial = PLAYFIELD_VIEWPORT.cameraLookAtOffset;
            this->cameraLookAtTangentInitial.x =
                this->stageInstruction->args[2].asFloat;
            this->cameraLookAtTangentInitial.y =
                this->stageInstruction->args[3].asFloat;
            this->cameraLookAtTangentInitial.z =
                this->stageInstruction->args[4].asFloat;
            this->cameraLookAtFinal.x =
                this->stageInstruction->args[5].asFloat;
            this->cameraLookAtFinal.y =
                this->stageInstruction->args[6].asFloat;
            this->cameraLookAtFinal.z =
                this->stageInstruction->args[7].asFloat;
            this->cameraLookAtTangentFinal.x =
                this->stageInstruction->args[8].asFloat;
            this->cameraLookAtTangentFinal.y =
                this->stageInstruction->args[9].asFloat;
            this->cameraLookAtTangentFinal.z =
                this->stageInstruction->args[10].asFloat;
            break;

        case BACKGROUND_STAGE_OPCODE_SET_CAMERA_MOTION_MODE:
            this->cameraMotionMode =
                this->stageInstruction->args[0].lowByte;
            break;

        case BACKGROUND_STAGE_OPCODE_SET_BACKBUFFER_CLEAR_COLOR:
            g_Supervisor.backbufferClearColor = this->stageInstruction->args[0].asInt;
            break;

        case BACKGROUND_STAGE_OPCODE_CONFIGURE_STAGE_VM:
            if (this->stageInstruction->args[1].asInt >= 0)
            {
                this->anm->InitializeVm(
                    &this->stageVms[this->stageInstruction->args[0].asInt],
                    this->stageInstruction->args[1].asInt);
            }
            else
            {
                this->stageVms[this->stageInstruction->args[0].asInt].Hide();
            }
            break;
        }

        this->stageInstruction =
            reinterpret_cast<BackgroundStageInstruction *>(
                reinterpret_cast<u8 *>(this->stageInstruction) + this->stageInstruction->size);
        goto read_instruction;
    }

    this->stageScriptTimer.Tick();

interpolate:
    for (slotIndex = 0; slotIndex < BACKGROUND_TIMER_SLOT_COUNT;
         slotIndex++)
    {
        if (this->interpolationEndTimers[slotIndex] > 0)
        {
            this->interpolationCurrentTimers[slotIndex].Tick();
            if (this->interpolationCurrentTimers[slotIndex] >=
                this->interpolationEndTimers[slotIndex])
            {
                interpolationTime = 1.0f;
                BackgroundInitializeStageTimer(
                    &this->interpolationEndTimers[slotIndex]);
            }
            else
            {
                interpolationTime =
                    (f32)this->interpolationCurrentTimers[slotIndex] /
                    (f32)this->interpolationEndTimers[slotIndex];
            }

            switch (this->interpolationModes[slotIndex] & BACKGROUND_INTERPOLATION_CURVE_MASK)
            {
            case BACKGROUND_INTERPOLATION_EASE_IN_QUADRATIC:
                interpolationTime *= interpolationTime;
                break;
            case BACKGROUND_INTERPOLATION_EASE_IN_CUBIC:
                interpolationTime *= interpolationTime * interpolationTime;
                break;
            case BACKGROUND_INTERPOLATION_EASE_IN_QUARTIC:
                interpolationTime *= interpolationTime;
                interpolationTime *= interpolationTime;
                break;
            case BACKGROUND_INTERPOLATION_EASE_OUT_QUADRATIC:
                interpolationTime = 1.0f - interpolationTime;
                interpolationTime *= interpolationTime;
                interpolationTime = 1.0f - interpolationTime;
                break;
            case BACKGROUND_INTERPOLATION_EASE_OUT_CUBIC:
                interpolationTime = 1.0f - interpolationTime;
                interpolationTime *= interpolationTime * interpolationTime;
                interpolationTime = 1.0f - interpolationTime;
                break;
            case BACKGROUND_INTERPOLATION_EASE_OUT_QUARTIC:
                interpolationTime = 1.0f - interpolationTime;
                interpolationTime *= interpolationTime;
                interpolationTime *= interpolationTime;
                interpolationTime = 1.0f - interpolationTime;
                break;
            }

            if (((this->interpolationModes[slotIndex] >>
                  BACKGROUND_INTERPOLATION_PATH_SHIFT) &
                 BACKGROUND_INTERPOLATION_PATH_MASK) ==
                BACKGROUND_INTERPOLATION_LINEAR_PATH)
            {
                switch (slotIndex)
                {
                case BACKGROUND_TIMER_CAMERA_POSITION:
                    PLAYFIELD_VIEWPORT.cameraPosition =
                        (this->cameraPositionFinal -
                         this->cameraPositionInitial) *
                            interpolationTime +
                        this->cameraPositionInitial;
                    break;
                case BACKGROUND_TIMER_LOOK_AT:
                    PLAYFIELD_VIEWPORT.cameraLookAtOffset =
                        (this->cameraLookAtFinal -
                         this->cameraLookAtInitial) *
                            interpolationTime +
                        this->cameraLookAtInitial;
                    break;
                case BACKGROUND_TIMER_PHOTO_BLEND:
                    for (channelIndex = 0; channelIndex < BACKGROUND_COLOR_CHANNEL_COUNT; channelIndex++)
                    {
                        reinterpret_cast<u8 *>(
                            &this->photoBlendCurrent.color)[channelIndex] =
                            (u8)(((f32)reinterpret_cast<u8 *>(
                                      &this->photoBlendFinal.color)
                                      [channelIndex] -
                                  (f32)reinterpret_cast<u8 *>(
                                      &this->photoBlendInitial.color)
                                      [channelIndex]) *
                                     interpolationTime +
                                 (f32)reinterpret_cast<u8 *>(
                                     &this->photoBlendInitial.color)
                                     [channelIndex]);
                    }
                    this->photoBlendCurrent.nearDistance =
                        (this->photoBlendFinal.nearDistance -
                         this->photoBlendInitial.nearDistance) *
                            interpolationTime +
                        this->photoBlendInitial.nearDistance;
                    this->photoBlendCurrent.farDistance =
                        (this->photoBlendFinal.farDistance -
                         this->photoBlendInitial.farDistance) *
                            interpolationTime +
                        this->photoBlendInitial.farDistance;
                    g_Supervisor.backbufferClearColor =
                        this->photoBlendCurrent.color.color;
                    break;
                }
            }
            else
            {
                switch (slotIndex)
                {
                case BACKGROUND_TIMER_CAMERA_POSITION:
                {
                    Float3 *out = &PLAYFIELD_VIEWPORT.cameraPosition;
                    out->x = CubicHermiteInterpolate(
                    this->cameraPositionInitial.x,
                    this->cameraPositionFinal.x,
                    this->cameraPositionTangentInitial.x,
                    this->cameraPositionTangentFinal.x,
                    interpolationTime);
                out->y = CubicHermiteInterpolate(
                    this->cameraPositionInitial.y,
                    this->cameraPositionFinal.y,
                    this->cameraPositionTangentInitial.y,
                    this->cameraPositionTangentFinal.y,
                    interpolationTime);
                out->z = CubicHermiteInterpolate(
                    this->cameraPositionInitial.z,
                    this->cameraPositionFinal.z,
                    this->cameraPositionTangentInitial.z,
                    this->cameraPositionTangentFinal.z,
                    interpolationTime);
                    break;
                }
                case BACKGROUND_TIMER_LOOK_AT:
                {
                    Float3 *out = &PLAYFIELD_VIEWPORT.cameraLookAtOffset;
                    out->x = CubicHermiteInterpolate(
                    this->cameraLookAtInitial.x,
                    this->cameraLookAtFinal.x,
                    this->cameraLookAtTangentInitial.x,
                    this->cameraLookAtTangentFinal.x,
                    interpolationTime);
                out->y = CubicHermiteInterpolate(
                    this->cameraLookAtInitial.y,
                    this->cameraLookAtFinal.y,
                    this->cameraLookAtTangentInitial.y,
                    this->cameraLookAtTangentFinal.y,
                    interpolationTime);
                out->z = CubicHermiteInterpolate(
                    this->cameraLookAtInitial.z,
                    this->cameraLookAtFinal.z,
                    this->cameraLookAtTangentInitial.z,
                    this->cameraLookAtTangentFinal.z,
                    interpolationTime);
                    break;
                }
                }
            }
        }
    }

    if (this->cameraMotionMode != BACKGROUND_CAMERA_MOTION_NONE)
    {
        switch (this->cameraMotionMode)
        {
        case BACKGROUND_CAMERA_MOTION_POSITION_X:
        {
            f32 angle = (f32)this->interpolationCurrentTimers[BACKGROUND_TIMER_CAMERA_MOTION] *
                            ZUN_PI * 2.0f / (f32)BACKGROUND_SWAY_PERIOD_FRAMES -
                        ZUN_PI;
            PLAYFIELD_VIEWPORT.cameraPositionOffset.x = sinf(angle) * BACKGROUND_SWAY_DISTANCE;
            this->interpolationCurrentTimers[BACKGROUND_TIMER_CAMERA_MOTION].Tick();
            if (this->interpolationCurrentTimers[BACKGROUND_TIMER_CAMERA_MOTION] >= BACKGROUND_SWAY_PERIOD_FRAMES)
                BackgroundInitializeStageTimer(&this->interpolationCurrentTimers[BACKGROUND_TIMER_CAMERA_MOTION]);
            break;
        }
        case BACKGROUND_CAMERA_MOTION_POSITION_X_WITH_UP_X:
        {
            f32 angle = (f32)this->interpolationCurrentTimers[BACKGROUND_TIMER_CAMERA_MOTION] *
                            ZUN_PI * 2.0f / (f32)BACKGROUND_SWAY_PERIOD_FRAMES -
                        ZUN_PI;
            PLAYFIELD_VIEWPORT.cameraPositionOffset.x = sinf(angle) * BACKGROUND_WIDE_SWAY_DISTANCE;
            PLAYFIELD_VIEWPORT.cameraUp.x = -sinf(angle) * BACKGROUND_SWAY_TILT;
            this->interpolationCurrentTimers[BACKGROUND_TIMER_CAMERA_MOTION].Tick();
            if (this->interpolationCurrentTimers[BACKGROUND_TIMER_CAMERA_MOTION] >= BACKGROUND_SWAY_PERIOD_FRAMES)
                BackgroundInitializeStageTimer(&this->interpolationCurrentTimers[BACKGROUND_TIMER_CAMERA_MOTION]);
            break;
        }
        case BACKGROUND_CAMERA_MOTION_POSITION_XZ_WITH_UP_X:
        {
            f32 angle = (f32)this->interpolationCurrentTimers[BACKGROUND_TIMER_CAMERA_MOTION] *
                            ZUN_PI * 2.0f / (f32)BACKGROUND_ORBIT_PERIOD_FRAMES -
                        ZUN_PI;
            PLAYFIELD_VIEWPORT.cameraPositionOffset.x = sinf(angle) * BACKGROUND_ORBIT_RADIUS;
            PLAYFIELD_VIEWPORT.cameraPositionOffset.z = cosf(angle) * BACKGROUND_ORBIT_RADIUS;
            PLAYFIELD_VIEWPORT.cameraUp.x = -sinf(angle) * BACKGROUND_SWAY_TILT;
            this->interpolationCurrentTimers[BACKGROUND_TIMER_CAMERA_MOTION].Tick();
            if (this->interpolationCurrentTimers[BACKGROUND_TIMER_CAMERA_MOTION] >= BACKGROUND_ORBIT_PERIOD_FRAMES)
                BackgroundInitializeStageTimer(&this->interpolationCurrentTimers[BACKGROUND_TIMER_CAMERA_MOTION]);
            break;
        }
        case BACKGROUND_CAMERA_MOTION_UP_XZ:
        {
            f32 angle = (f32)this->interpolationCurrentTimers[BACKGROUND_TIMER_CAMERA_MOTION] *
                            ZUN_PI * 2.0f / (f32)BACKGROUND_ROLL_PERIOD_FRAMES -
                        ZUN_PI;
            PLAYFIELD_VIEWPORT.cameraUp.x = sinf(angle) * 1.0f;
            PLAYFIELD_VIEWPORT.cameraUp.z = cosf(angle) * 1.0f;
            this->interpolationCurrentTimers[BACKGROUND_TIMER_CAMERA_MOTION].Tick();
            if (this->interpolationCurrentTimers[BACKGROUND_TIMER_CAMERA_MOTION] >= BACKGROUND_ROLL_PERIOD_FRAMES)
                BackgroundInitializeStageTimer(&this->interpolationCurrentTimers[BACKGROUND_TIMER_CAMERA_MOTION]);
            break;
        }
        }
    }

    return 0;
}

// FUNCTION: TH095 0x004048B0; TH08 0x00408FC0 is the adjacent source oracle.
f32 __stdcall CubicHermiteInterpolate(
    f32 startValue, f32 endValue, f32 startTangent, f32 endTangent, f32 time)
{
    f32 startWeight = (time - 1.0f) * (time - 1.0f) * (2.0f * time + 1.0f);
    f32 endFactor = time * time * (3.0f - 2.0f * time);
    f32 startTangentWeight = (1.0f - time) * (1.0f - time) * time;
    f32 endTangentWeight = (time - 1.0f) * time * time;
    return startWeight * startValue + endFactor * endValue +
           startTangentWeight * startTangent +
           endTangentWeight * endTangent;
}

// FUNCTION: TH095 0x00404950.
void Background::SetPhotoArea(const Float3 *position, const Float3 *size)
{
    this->photoAreaActive = 1;
    this->photoAreaPosition = *position;
    this->photoAreaSize = *size;
    if (!this->photoAreaVms[BACKGROUND_PHOTO_MASK_DARK_PLATE].visible)
    {
        g_PhotoStage->anm->InitializeVm(
            &this->photoAreaVms[BACKGROUND_PHOTO_MASK_DARK_PLATE],
            PHOTO_ANM_SCRIPT_MASK_DARK_PLATE);
        g_PhotoStage->anm->InitializeVm(
            &this->photoAreaVms[BACKGROUND_PHOTO_MASK_SCROLL_GRAIN],
            PHOTO_ANM_SCRIPT_MASK_SCROLL_GRAIN);
        g_PhotoStage->anm->InitializeVm(
            &this->photoAreaVms[BACKGROUND_PHOTO_MASK_MIRRORED_GRAIN],
            PHOTO_ANM_SCRIPT_MASK_MIRRORED_GRAIN);
    }
}

// FUNCTION: TH095 0x00404A30.
void Background::StartSpellBackground()
{
    this->spellBackgroundFrameCounter = 1;

    // Each call reads its own temporary origin through PhotoToScreen.
    this->spellBackgroundBaseVmId =
        g_PhotoEnemyManager->enemyAnm->CreateVmAtWorld(
            SPELL_BACKGROUND_ANM_SCRIPT_BASE,
            &static_cast<const Float3 &>(Float3(0.0f, 0.0f, 0.0f)));

    this->spellBackgroundOverlayVmId =
        g_PhotoEnemyManager->enemyAnm->CreateVmAtWorld(
            SPELL_BACKGROUND_ANM_SCRIPT_OVERLAY,
            &static_cast<const Float3 &>(Float3(0.0f, 0.0f, 0.0f)));
}

// FUNCTION: TH095 0x00404AC0.
void Background::StopSpellBackground()
{
    this->spellBackgroundFrameCounter = 0;
    g_AnmManager->MarkVmForDeletion(this->spellBackgroundBaseVmId);
    g_AnmManager->MarkVmForDeletion(this->spellBackgroundOverlayVmId);
}

} // namespace th095
