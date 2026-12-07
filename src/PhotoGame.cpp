#include "ControllerInputSlot.hpp"
#include "AnmDrawLayer.hpp"
#include "FileOpenSource.hpp"
#include "AnmResourceSlot.hpp"
#include "PhotoAnmScript.hpp"
#include "PhotoBulletAnmScript.hpp"
#include "PhotoPlayerAnmScript.hpp"
#include "PhotoGamePlayer.hpp"
#include "PhotoAnmComparisonEmission.hpp"
#include "Global.hpp"
#include "PhotoStage.hpp"
#include "PhotoBulletManager.hpp"
#include "AnmVmId.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoGameTask.hpp"
#include "PhotoEffectRuntime.hpp"
#include "PhotoEnemyManager.hpp"
#include "SoundPlayer.hpp"

namespace th095
{

PhotoPlayer *g_PhotoPlayer; // Retail 0x004C4E70

enum { PLAYER_AIM_EFFECT_ANM_RELEASE = 1 };

static __forceinline i32 PhotoGameFocusVmIsZero(const AnmVmIdStorage *vm)
{
    return vm->value == PhotoAnmVmIdValue(0).value;
}

static __forceinline void PhotoGameClearFocusVm(AnmVmIdStorage *vm)
{
    AnmVmIdStorage clearedVm = { 0 };
    *vm = clearedVm;
}

Float3 *__fastcall PhotoToScreen(Float3 *output, const Float3 *position);

static inline u16 PhotoGameInputMask(u16 input, u16 mask)
{
    return input & mask;
}

PhotoCameraState::PhotoCameraState()
{
}

static __forceinline void PhotoCameraInitializeViewfinderPhase(AnmVm *vm)
{
    // Exact PhotoItem/Bullet InitializeVm frontends independently prove this
    // 0x2C VC7.1 allocation phase.  A single live VM pointer is essential:
    // extra explicit parameters add a non-target dword to each inline phase.
    u8 compilerStorage[0x2c];
    g_PhotoStage->anm->InitializeVm(vm, PHOTO_ANM_SCRIPT_CHARGE_GLYPH);
}

void PhotoCameraState::Initialize()
{
    memset(this, 0, sizeof(*this));
    this->vmIds[PHOTO_CAMERA_VM_TRACKING_FRAME] =
        g_PhotoStage->anm->CreateVm(PHOTO_ANM_SCRIPT_TRACKING_FRAME, ANM_DRAW_LAYER_BEFORE_LOW_BACKGROUND);
    this->vmIds[PHOTO_CAMERA_VM_TRACKING_COMPANION] =
        g_PhotoStage->anm->CreateVm(PHOTO_ANM_SCRIPT_TRACKING_COMPANION, ANM_DRAW_LAYER_BEFORE_LOW_BACKGROUND);
    this->viewfinderPosition = g_PhotoPlayer->playerPosition;
    this->viewfinderPosition.x = 0.0f;
    this->viewfinderPosition.y = 400.0f;
    this->charge = 0.5f;
    this->photoLimit = 0;
    this->chargeUiState = PHOTO_CAMERA_CHARGE_UI_INITIAL;
    this->captureRequested = 1;
    this->trackingRadius = PHOTO_CAMERA_DEFAULT_TRACKING_RADIUS;

    PhotoCameraInitializeViewfinderPhase(&this->viewfinderVms[PHOTO_CAMERA_GLYPH_HUNDREDS]);
    PhotoCameraInitializeViewfinderPhase(&this->viewfinderVms[PHOTO_CAMERA_GLYPH_TENS]);
    PhotoCameraInitializeViewfinderPhase(&this->viewfinderVms[PHOTO_CAMERA_GLYPH_ONES]);
    PhotoCameraInitializeViewfinderPhase(&this->viewfinderVms[PHOTO_CAMERA_GLYPH_SUFFIX]);
    g_PhotoStage->anm->SetSprite(&this->viewfinderVms[PHOTO_CAMERA_GLYPH_HUNDREDS], PHOTO_ANM_SPRITE_DIGIT_ZERO + 1);
    g_PhotoStage->anm->SetSprite(&this->viewfinderVms[PHOTO_CAMERA_GLYPH_TENS], PHOTO_ANM_SPRITE_DIGIT_ZERO);
    g_PhotoStage->anm->SetSprite(&this->viewfinderVms[PHOTO_CAMERA_GLYPH_ONES], PHOTO_ANM_SPRITE_DIGIT_ZERO);
    g_PhotoStage->anm->SetSprite(&this->viewfinderVms[PHOTO_CAMERA_GLYPH_SUFFIX], PHOTO_ANM_SPRITE_CHARGE_SUFFIX);

    this->viewfinderVms[PHOTO_CAMERA_GLYPH_HUNDREDS].position = Float3(-36.0f, -12.0f, 0.0f);
    this->viewfinderVms[PHOTO_CAMERA_GLYPH_TENS].position = Float3(-27.0f, -12.0f, 0.0f);
    this->viewfinderVms[PHOTO_CAMERA_GLYPH_ONES].position = Float3(-18.0f, -12.0f, 0.0f);
    this->viewfinderVms[PHOTO_CAMERA_GLYPH_SUFFIX].position = Float3(-9.0f, -12.0f, 0.0f);
    this->trackingAngle = -1.5707964f;
}

static __forceinline void PhotoGameConstructorBodyPhase(
    PhotoPlayer *view)
{
    u8 compilerStorage[0x0c];
    utils::DebugPrint("initialize PlayerInf\n");
    memset(view, 0, sizeof(*view));
    g_PhotoPlayer = view;
}

PhotoPlayer::PhotoPlayer()
{
    PhotoGameConstructorBodyPhase(this);
}

PhotoPlayer::~PhotoPlayer()
{
    utils::DebugPrint("shutdown PlayerInf\n");
    g_Chain.Cut(this->calcChain);
    g_Chain.Cut(this->drawPlayerChain);
    g_Chain.Cut(this->drawCameraChain);
    g_PhotoPlayer = NULL;
    g_AnmManager->MarkVmsForDeletion(this->effectAnm);
    if (this->shotFile != NULL)
    {
        PhotoShtFile *shotFile = this->shotFile;
        free(shotFile);
    }
}

static __forceinline void PhotoGameSetStateTimerPhase(ZunTimer *timer)
{
    u8 compilerStorage[0x2c];
    *timer = -1;
}

ZunResult PhotoPlayer::Initialize()
{
    this->effectAnm = g_AnmManager->PreloadAnm(ANM_RESOURCE_SLOT_PLAYER, "player.anm");
    if (this->effectAnm == NULL)
    {
        g_GameErrorContext.Log(
            "\x8e\xa9\x8b\x40\x83\x66\x81\x5b\x83\x5e\x82\xaa"
            "\x8c\xa9\x82\xc2\x82\xa9\x82\xe8\x82\xdc\x82\xb9"
            "\x82\xf1\x81\x42\x83\x66\x81\x5b\x83\x5e\x82\xaa"
            "\x89\xf3\x82\xea\x82\xc4\x82\xa2\x82\xdc\x82\xb7"
            "\r\n");
        return ZUN_ERROR;
    }

    if (this->LoadSht("player.sht") != ZUN_SUCCESS)
    {
        g_GameErrorContext.Log(
            "\x8e\xa9\x8b\x40\x83\x66\x81\x5b\x83\x5e\x82\xaa"
            "\x8c\xa9\x82\xc2\x82\xa9\x82\xe8\x82\xdc\x82\xb9"
            "\x82\xf1\x81\x42\x83\x66\x81\x5b\x83\x5e\x82\xaa"
            "\x89\xf3\x82\xea\x82\xc4\x82\xa2\x82\xdc\x82\xb7"
            "\r\n");
        return ZUN_ERROR;
    }

    this->camera.Initialize();
    this->effectAnm->InitializeVm(&this->effectVm, PHOTO_PLAYER_SCRIPT_IDLE);
    this->playerPosition.x = 0.0f;
    this->playerPosition.y = 400.0f;
    PhotoGameSetStateTimerPhase(&this->stateTimer);
    this->hurtboxHalfSize.x =
        this->hurtboxHalfSize.y = this->shotFile->hurtboxSize / 2.0f;
    this->hurtboxHalfSize.z = 5.0f;
    this->grazeHalfSize.x =
        this->grazeHalfSize.y = this->shotFile->grazeSize / 2.0f;
    this->grazeHalfSize.z = 5.0f;
    this->photoTargetHalfSize.x =
        this->photoTargetHalfSize.y =
            this->shotFile->photoTargetSize / 2.0f;
    this->photoTargetHalfSize.z = 5.0f;
    return ZUN_SUCCESS;
}

i32 LoadPhotoPlayerAnm()
{
    if (g_AnmManager->PreloadAnm(ANM_RESOURCE_SLOT_PLAYER, "player.anm") == NULL)
    {
        g_GameErrorContext.Log(
            "\x8e\xa9\x8b\x40\x83\x66\x81\x5b\x83\x5e\x82\xaa"
            "\x8c\xa9\x82\xc2\x82\xa9\x82\xe8\x82\xdc\x82\xb9"
            "\x82\xf1\x81\x42\x83\x66\x81\x5b\x83\x5e\x82\xaa"
            "\x89\xf3\x82\xea\x82\xc4\x82\xa2\x82\xdc\x82\xb7"
            "\r\n");
        return ZUN_ERROR;
    }
    return ZUN_SUCCESS;
}

i32 ReleasePhotoPlayerAnm()
{
    g_AnmManager->ReleaseAnm(ANM_RESOURCE_SLOT_PLAYER);
    return ZUN_SUCCESS;
}

PhotoPlayer *PhotoPlayer::Create()
{
    struct
    {
        PhotoPlayer *player;
        ChainElem *elem;
    } locals;

    locals.player = new PhotoPlayer();
    if (locals.player->Initialize() != ZUN_SUCCESS)
    {
        goto failure;
    }

    locals.elem = g_Chain.CreateElem(PhotoPlayer::OnUpdate);
    locals.elem->arg = locals.player;
    g_Chain.AddToCalcChain(locals.elem, CHAIN_CALC_PLAYER);
    locals.player->calcChain = locals.elem;

    locals.elem = g_Chain.CreateElem(PhotoPlayer::OnDrawPlayer);
    locals.elem->arg = locals.player;
    g_Chain.AddToDrawChain(locals.elem, CHAIN_DRAW_PLAYER);
    locals.player->drawPlayerChain = locals.elem;

    locals.elem = g_Chain.CreateElem(PhotoPlayer::OnDrawCamera);
    locals.elem->arg = locals.player;
    g_Chain.AddToDrawChain(locals.elem, CHAIN_DRAW_CAMERA);
    locals.player->drawCameraChain = locals.elem;
    return locals.player;

failure:
    if (locals.player != NULL)
    {
        delete locals.player;
        locals.player = NULL;
    }
    return NULL;
}

void PhotoPlayer::Destroy()
{
    PhotoPlayer *player = this;
    if (player != NULL)
    {
        delete player;
        player = NULL;
    }
}

ZunResult PhotoPlayer::LoadSht(char *path)
{
    struct
    {
        f32 focusedDiagonalFactor;
        f32 normalDiagonalFactor;
        const u8 *descriptorCursor;
        i32 powerLevelIndex;
    } locals;

    this->shotFile = reinterpret_cast<PhotoShtFile *>(
        FileSystem::OpenFile(path, NULL, FileSystem::FILE_OPEN_ARCHIVE_ENTRY));
    if (this->shotFile == NULL)
    {
        return ZUN_ERROR;
    }

    locals.normalDiagonalFactor = static_cast<f32>(cos(0.7853982f));
    this->shotFile->normalDiagonalSpeed =
        locals.normalDiagonalFactor * this->shotFile->normalAxisSpeed;
    locals.focusedDiagonalFactor = static_cast<f32>(cos(0.7853982f));
    this->shotFile->focusedDiagonalSpeed =
        locals.focusedDiagonalFactor * this->shotFile->focusedAxisSpeed;

    for (locals.powerLevelIndex = 0;
         locals.powerLevelIndex < this->shotFile->shotPowerLevelCount;
         ++locals.powerLevelIndex)
    {
        this->shotFile->shotPowerLevels[locals.powerLevelIndex].descriptorLocation +=
            reinterpret_cast<u32>(this->shotFile);
        locals.descriptorCursor = reinterpret_cast<const u8 *>(
            this->shotFile->shotPowerLevels[locals.powerLevelIndex].descriptorLocation);
        while (reinterpret_cast<const PhotoShtDescriptorPrefix *>(
                   locals.descriptorCursor)->intervalOrTerminator >= 0)
        {
            locals.descriptorCursor += PHOTO_SHT_DESCRIPTOR_STRIDE;
        }
    }
    return ZUN_SUCCESS;
}

#include "PhotoGamePlayerCollision.inl"

void PhotoPlayer::Die()
{
    Float3 screenPosition;

    this->mode = PHOTO_PLAYER_MODE_DEATH_TRANSITION;
    PhotoToScreen(&screenPosition, &this->playerPosition);
    g_AnmManager->SetPosition(
        g_PhotoBulletManager->bulletAnm->CreateVm(
            BULLET_ANM_SCRIPT_PLAYER_DEATH_EFFECT, ANM_DRAW_LAYER_BEFORE_LOW_BACKGROUND),
        &screenPosition);
    for (i32 i = 0; i < 32; ++i)
    {
        g_AnmManager->SetPosition(
            g_PhotoBulletManager->bulletAnm->CreateVm(
                BULLET_ANM_SCRIPT_DEATH_PARTICLE, ANM_DRAW_LAYER_BEFORE_LOW_BACKGROUND),
            &screenPosition);
    }
    this->completionTimer = 0;
    if (g_ActivePhotoGameTask->photoSoundSuppressed == 0)
    {
        g_SoundPlayer.PlaySoundByIdx(SOUND_PICHUN, 0);
    }
    g_AnmGameSpeed = 0.5f;
}

ChainCallbackResult PhotoPlayer::DrawPlayer()
{
    if (this->mode == PHOTO_PLAYER_MODE_DEATH_TRANSITION)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }

    PhotoToScreen(&this->effectVm.positionOffset, &this->playerPosition);
    g_AnmManager->Draw(&this->effectVm);
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

ChainCallbackResult PhotoPlayer::DrawCamera()
{
    this->camera.Draw();
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

static __forceinline i32 PhotoGameEitherFlag(i32 first, i32 second)
{
    return first | second;
}

ChainCallbackResult __fastcall PhotoPlayer::OnUpdate(void *argument)
{
    if (PhotoGameEitherFlag(g_ActivePhotoGameTask->captureActive,
                            g_ActivePhotoGameTask->gameplayLoadActive) != 0 ||
        g_ActivePhotoGameTask->capturedPhotoActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }

    if (g_ActivePhotoGameTask->photoTransitionActive != 0)
    {
        if (PhotoGameInputMask(g_ControllerInputSlots[0].replayHistory.pressed, TH_BUTTON_PHOTO) != 0)
        {
            static_cast<PhotoPlayer *>(argument)->camera.captureRequested = 1;
        }
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<PhotoPlayer *>(argument)->Update();
}

ChainCallbackResult __fastcall PhotoPlayer::OnDrawPlayer(void *argument)
{
    if (g_ActivePhotoGameTask->gameplayLoadActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<PhotoPlayer *>(argument)->DrawPlayer();
}

ChainCallbackResult __fastcall PhotoPlayer::OnDrawCamera(void *argument)
{
    return static_cast<PhotoPlayer *>(argument)->DrawCamera();
}

i32 PhotoPlayer::UpdateMainState()
{
    struct
    {
        i32 historyIndex;
        Float3 screenPosition;
        f32 horizontalSpeed;
        f32 verticalSpeed;
        i32 oldDirection;
    } locals;

#define historyIndex locals.historyIndex
#define screenPosition locals.screenPosition
#define horizontalSpeed locals.horizontalSpeed
#define verticalSpeed locals.verticalSpeed
#define oldDirection locals.oldDirection

    horizontalSpeed = 0.0f;
    verticalSpeed = 0.0f;
    oldDirection = this->movementState;

    if (this->camera.mode != PHOTO_CAMERA_CHARGING)
    {
        if (PhotoGameInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_UP_LEFT) == TH_BUTTON_UP_LEFT)
        {
            this->movementState = PHOTO_PLAYER_DIRECTION_UP_LEFT;
        }
        else if (PhotoGameInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_DOWN_LEFT) == TH_BUTTON_DOWN_LEFT)
        {
            this->movementState = PHOTO_PLAYER_DIRECTION_DOWN_LEFT;
        }
        else if (PhotoGameInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_UP_RIGHT) == TH_BUTTON_UP_RIGHT)
        {
            this->movementState = PHOTO_PLAYER_DIRECTION_UP_RIGHT;
        }
        else if (PhotoGameInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_DOWN_RIGHT) == TH_BUTTON_DOWN_RIGHT)
        {
            this->movementState = PHOTO_PLAYER_DIRECTION_DOWN_RIGHT;
        }
        else if (PhotoGameInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_DOWN) != 0)
        {
            this->movementState = PHOTO_PLAYER_DIRECTION_DOWN;
        }
        else if (PhotoGameInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_UP) != 0)
        {
            this->movementState = PHOTO_PLAYER_DIRECTION_UP;
        }
        else if (PhotoGameInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_LEFT) != 0)
        {
            this->movementState = PHOTO_PLAYER_DIRECTION_LEFT;
        }
        else if (PhotoGameInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_RIGHT) != 0)
        {
            this->movementState = PHOTO_PLAYER_DIRECTION_RIGHT;
        }
        else
        {
            this->movementState = PHOTO_PLAYER_DIRECTION_NONE;
        }
    }
    else
    {
        this->movementState = PHOTO_PLAYER_DIRECTION_NONE;
    }

    this->cameraTrackingMode = static_cast<PhotoPlayerCameraTrackingMode>(
        PhotoGameInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_AIM) != 0);

    if (this->cameraTrackingMode != PHOTO_PLAYER_CAMERA_TRACKING_FREE)
    {
        if (PhotoGameFocusVmIsZero(&this->focusVm))
        {
            this->focusVm = g_PhotoBulletManager->bulletAnm->CreateVm(
                BULLET_ANM_SCRIPT_PLAYER_AIM_EFFECT, ANM_DRAW_LAYER_CLEAR_SHAKE);
        }

        switch (this->movementState)
        {
        case PHOTO_PLAYER_DIRECTION_RIGHT:
            horizontalSpeed = this->shotFile->focusedAxisSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_LEFT:
            horizontalSpeed = -this->shotFile->focusedAxisSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_UP:
            verticalSpeed = -this->shotFile->focusedAxisSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_DOWN:
            verticalSpeed = this->shotFile->focusedAxisSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_UP_LEFT:
            horizontalSpeed = -this->shotFile->focusedDiagonalSpeed;
            verticalSpeed = horizontalSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_DOWN_LEFT:
            verticalSpeed = this->shotFile->focusedDiagonalSpeed;
            horizontalSpeed = -verticalSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_UP_RIGHT:
            horizontalSpeed = this->shotFile->focusedDiagonalSpeed;
            verticalSpeed = -horizontalSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_DOWN_RIGHT:
            horizontalSpeed = this->shotFile->focusedDiagonalSpeed;
            verticalSpeed = horizontalSpeed;
            break;
        default:
            break;
        }

        if (PhotoGameInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_PHOTO) != 0)
        {
            verticalSpeed *= 0.22f;
            horizontalSpeed *= 0.22f;
            this->cameraTrackingMode = PHOTO_PLAYER_CAMERA_TRACKING_TARGET_SLOW;
        }
    }
    else
    {
        if (ReadStoredPhotoVmId(&this->focusVm) != 0)
        {
            g_AnmManager->SetInterrupt(this->focusVm, PLAYER_AIM_EFFECT_ANM_RELEASE);
            PhotoGameClearFocusVm(&this->focusVm);
        }

        switch (this->movementState)
        {
        case PHOTO_PLAYER_DIRECTION_RIGHT:
            horizontalSpeed = this->shotFile->normalAxisSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_LEFT:
            horizontalSpeed = -this->shotFile->normalAxisSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_UP:
            verticalSpeed = -this->shotFile->normalAxisSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_DOWN:
            verticalSpeed = this->shotFile->normalAxisSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_UP_LEFT:
            horizontalSpeed = -this->shotFile->normalDiagonalSpeed;
            verticalSpeed = horizontalSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_DOWN_LEFT:
            verticalSpeed = this->shotFile->normalDiagonalSpeed;
            horizontalSpeed = -verticalSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_UP_RIGHT:
            horizontalSpeed = this->shotFile->normalDiagonalSpeed;
            verticalSpeed = -horizontalSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_DOWN_RIGHT:
            horizontalSpeed = this->shotFile->normalDiagonalSpeed;
            verticalSpeed = horizontalSpeed;
            break;
        default:
            break;
        }
    }

    horizontalSpeed *= this->movementScale;
    verticalSpeed *= this->movementScale;

#define SET_PHOTO_PLAYER_SCRIPT(idx)                                            \
    this->effectAnm->SetAndExecuteScriptIdx(&this->effectVm, (idx))

    if (horizontalSpeed < 0.0f && this->currentHorizontalSpeed >= 0.0f)
        SET_PHOTO_PLAYER_SCRIPT(PHOTO_PLAYER_SCRIPT_MOVE_LEFT);
    else if (horizontalSpeed == 0.0f && this->currentHorizontalSpeed < 0.0f)
        SET_PHOTO_PLAYER_SCRIPT(PHOTO_PLAYER_SCRIPT_RETURN_FROM_LEFT);
    if (horizontalSpeed > 0.0f && this->currentHorizontalSpeed <= 0.0f)
        SET_PHOTO_PLAYER_SCRIPT(PHOTO_PLAYER_SCRIPT_MOVE_RIGHT);
    else if (horizontalSpeed == 0.0f && this->currentHorizontalSpeed > 0.0f)
        SET_PHOTO_PLAYER_SCRIPT(PHOTO_PLAYER_SCRIPT_RETURN_FROM_RIGHT);

#undef SET_PHOTO_PLAYER_SCRIPT

    this->currentHorizontalSpeed = horizontalSpeed;
    this->currentVerticalSpeed = verticalSpeed;
    this->velocity.x = horizontalSpeed * g_AnmGameSpeed;
    this->velocity.y = verticalSpeed * g_AnmGameSpeed;
    this->playerPosition.operator f32 *()[0] += this->velocity.x;
    this->playerPosition.operator f32 *()[1] += this->velocity.y;

    this->playerPosition.x =
        static_cast<f32>(floor(this->playerPosition.x * 100.0f) / 100.0f);
    this->playerPosition.y =
        static_cast<f32>(floor(this->playerPosition.y * 100.0f) / 100.0f);

    if (this->playerPosition.x < -184.0)
        this->playerPosition.x = -184.0f;
    else if (this->playerPosition.x > 184.0)
        this->playerPosition.x = 184.0f;
    if (this->playerPosition.y < 32.0f)
        this->playerPosition.y = 32.0f;
    else if (this->playerPosition.y > 436.0f)
        this->playerPosition.y = 436.0f;

    this->hurtboxBoundsMin = this->playerPosition - this->hurtboxHalfSize;
    this->hurtboxBoundsMax = this->playerPosition + this->hurtboxHalfSize;
    this->grazeBoundsMin = this->playerPosition - this->grazeHalfSize;
    this->grazeBoundsMax = this->playerPosition + this->grazeHalfSize;
    this->photoTargetBoundsMin =
        this->playerPosition - this->photoTargetHalfSize;
    this->photoTargetBoundsMax =
        this->playerPosition + this->photoTargetHalfSize;

    if (ReadStoredPhotoVmId(&this->focusVm) != 0)
    {
        PhotoToScreen(&screenPosition, &this->playerPosition);
        g_AnmManager->SetPosition(this->focusVm, &screenPosition);
    }

    if (verticalSpeed != 0.0f || horizontalSpeed != 0.0f)
    {
        for (historyIndex = 15; historyIndex > 0; --historyIndex)
            this->positionHistory[historyIndex] =
                this->positionHistory[historyIndex - 1];
        this->positionHistory[0] = this->playerPosition;
    }

#undef oldDirection
#undef verticalSpeed
#undef horizontalSpeed
#undef screenPosition
#undef historyIndex

    return 0;
}

ChainCallbackResult PhotoPlayer::Update()
{
    switch (this->mode)
    {
    case PHOTO_PLAYER_MODE_ENTERING:
        this->playerPosition.y =
            -80.0f * static_cast<f32>(this->completionTimer) / 60.0f +
            480.0f;
        if (this->completionTimer >= 60)
        {
            this->mode = PHOTO_PLAYER_MODE_ACTIVE;
            this->completionTimer = 0;
        }
        else
        {
            break;
        }

    case PHOTO_PLAYER_MODE_ACTIVE:
        this->UpdateMainState();
        UpdatePhotoCamera(&this->camera);
        break;

    case PHOTO_PLAYER_MODE_DEATH_TRANSITION:
        if (this->completionTimer >= 30)
        {
            g_ActivePhotoGameTask->playerDeathTransitionComplete = 1;
            g_AnmGameSpeed = 1.0f;
        }
        break;

    case PHOTO_PLAYER_MODE_PHOTO_LIMIT_TRANSITION:
        if (this->completionTimer == 4)
        {
            PhotoEnemyManager::ResetNonPhotoTargetsAndPhotoTargetEcls(
                g_PhotoEnemyManager);
        }
        else if (this->completionTimer == 15)
        {
            g_PhotoBulletManager->DespawnAllBullets();
            PhotoEffectManager::DespawnAllLasers(g_PhotoEffectManager);
        }
        else if (this->completionTimer == 30)
        {
            g_ActivePhotoGameTask->photoLimitTransitionComplete = 1;
        }
        break;
    }

    this->movementScale = 1.0f;
    AnmManager::ExecuteScript(&this->effectVm);
    this->completionTimer.Tick();
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

} // namespace th095
