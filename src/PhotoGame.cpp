#include "Playfield.hpp"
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

// Aya enters from below the screen and stops at her start position.
#define PHOTO_PLAYER_START_Y 400.0f
#define PHOTO_PLAYER_ENTRY_DISTANCE 80.0f
#define PHOTO_PLAYER_ENTRY_START_Y 480.0f
#define PHOTO_PLAYER_BOUNDS_HALF_DEPTH 5.0f
// Aya moves at this rate while the photo button is held.
#define PHOTO_PLAYER_AIMING_SPEED_RATE 0.22f
// Positions are truncated to hundredths of a unit.
#define PHOTO_PLAYER_POSITION_STEPS 100.0f
#define PHOTO_PLAYER_DEATH_GAME_SPEED 0.5f
// The charge percentage is drawn as three digits and a suffix.
#define PHOTO_CAMERA_GLYPH_ADVANCE 9.0f
#define PHOTO_CAMERA_GLYPH_Y -12.0f

enum
{
    PHOTO_PLAYER_ENTRY_FRAMES = 60,
    PHOTO_PLAYER_DEATH_PARTICLE_COUNT = 32,
    PHOTO_PLAYER_DEATH_TRANSITION_FRAMES = 30,
    // Schedule of the transition after the last photo.
    PHOTO_LIMIT_RESET_ENEMIES_FRAME = 4,
    PHOTO_LIMIT_CLEAR_BULLETS_FRAME = 15,
    PHOTO_LIMIT_FINISH_FRAME = 30,
};

static inline u16 PhotoGameInputMask(u16 input, u16 mask)
{
    return input & mask;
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
    this->viewfinderPosition.y = PHOTO_PLAYER_START_Y;
    this->charge = PHOTO_CAMERA_INITIAL_CHARGE;
    this->photoLimit = 0;
    this->chargeUiState = PHOTO_CAMERA_CHARGE_UI_INITIAL;
    this->captureRequested = 1;
    this->trackingRadius = PHOTO_CAMERA_DEFAULT_TRACKING_RADIUS;

    g_PhotoStage->anm->InitializeVm(
        &this->viewfinderVms[PHOTO_CAMERA_GLYPH_HUNDREDS], PHOTO_ANM_SCRIPT_CHARGE_GLYPH);
    g_PhotoStage->anm->InitializeVm(
        &this->viewfinderVms[PHOTO_CAMERA_GLYPH_TENS], PHOTO_ANM_SCRIPT_CHARGE_GLYPH);
    g_PhotoStage->anm->InitializeVm(
        &this->viewfinderVms[PHOTO_CAMERA_GLYPH_ONES], PHOTO_ANM_SCRIPT_CHARGE_GLYPH);
    g_PhotoStage->anm->InitializeVm(
        &this->viewfinderVms[PHOTO_CAMERA_GLYPH_SUFFIX], PHOTO_ANM_SCRIPT_CHARGE_GLYPH);
    g_PhotoStage->anm->SetSprite(&this->viewfinderVms[PHOTO_CAMERA_GLYPH_HUNDREDS], PHOTO_ANM_SPRITE_DIGIT_ZERO + 1);
    g_PhotoStage->anm->SetSprite(&this->viewfinderVms[PHOTO_CAMERA_GLYPH_TENS], PHOTO_ANM_SPRITE_DIGIT_ZERO);
    g_PhotoStage->anm->SetSprite(&this->viewfinderVms[PHOTO_CAMERA_GLYPH_ONES], PHOTO_ANM_SPRITE_DIGIT_ZERO);
    g_PhotoStage->anm->SetSprite(&this->viewfinderVms[PHOTO_CAMERA_GLYPH_SUFFIX], PHOTO_ANM_SPRITE_CHARGE_SUFFIX);

    this->viewfinderVms[PHOTO_CAMERA_GLYPH_HUNDREDS].position =
        Float3(-4.0f * PHOTO_CAMERA_GLYPH_ADVANCE, PHOTO_CAMERA_GLYPH_Y, 0.0f);
    this->viewfinderVms[PHOTO_CAMERA_GLYPH_TENS].position =
        Float3(-3.0f * PHOTO_CAMERA_GLYPH_ADVANCE, PHOTO_CAMERA_GLYPH_Y, 0.0f);
    this->viewfinderVms[PHOTO_CAMERA_GLYPH_ONES].position =
        Float3(-2.0f * PHOTO_CAMERA_GLYPH_ADVANCE, PHOTO_CAMERA_GLYPH_Y, 0.0f);
    this->viewfinderVms[PHOTO_CAMERA_GLYPH_SUFFIX].position =
        Float3(-PHOTO_CAMERA_GLYPH_ADVANCE, PHOTO_CAMERA_GLYPH_Y, 0.0f);
    this->trackingAngle = -ZUN_HALF_PI;
}

PhotoPlayer::PhotoPlayer()
{
    utils::DebugPrint("initialize PlayerInf\n");
    memset(this, 0, sizeof(*this));
    g_PhotoPlayer = this;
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
    this->playerPosition.y = PHOTO_PLAYER_START_Y;
    this->stateTimer = -1;
    this->hurtboxHalfSize.x =
        this->hurtboxHalfSize.y = this->shotFile->hurtboxSize / 2.0f;
    this->hurtboxHalfSize.z = PHOTO_PLAYER_BOUNDS_HALF_DEPTH;
    this->grazeHalfSize.x =
        this->grazeHalfSize.y = this->shotFile->grazeSize / 2.0f;
    this->grazeHalfSize.z = PHOTO_PLAYER_BOUNDS_HALF_DEPTH;
    this->photoTargetHalfSize.x =
        this->photoTargetHalfSize.y =
            this->shotFile->photoTargetSize / 2.0f;
    this->photoTargetHalfSize.z = PHOTO_PLAYER_BOUNDS_HALF_DEPTH;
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
    PhotoPlayer *player;
    ChainElem *element;

    player = new PhotoPlayer();
    if (player->Initialize() != ZUN_SUCCESS)
    {
        goto failure;
    }

    element = g_Chain.CreateElem(PhotoPlayer::OnUpdate);
    element->arg = player;
    g_Chain.AddToCalcChain(element, CHAIN_CALC_PLAYER);
    player->calcChain = element;

    element = g_Chain.CreateElem(PhotoPlayer::OnDrawPlayer);
    element->arg = player;
    g_Chain.AddToDrawChain(element, CHAIN_DRAW_PLAYER);
    player->drawPlayerChain = element;

    element = g_Chain.CreateElem(PhotoPlayer::OnDrawCamera);
    element->arg = player;
    g_Chain.AddToDrawChain(element, CHAIN_DRAW_CAMERA);
    player->drawCameraChain = element;
    return player;

failure:
    if (player != NULL)
    {
        delete player;
        player = NULL;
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
    f32 focusedDiagonalFactor;
    f32 normalDiagonalFactor;
    const u8 *cursor;
    i32 level;

    this->shotFile = reinterpret_cast<PhotoShtFile *>(
        FileSystem::OpenFile(path, NULL, FileSystem::FILE_OPEN_ARCHIVE_ENTRY));
    if (this->shotFile == NULL)
    {
        return ZUN_ERROR;
    }

    normalDiagonalFactor = static_cast<f32>(sin(ZUN_QUARTER_PI));
    this->shotFile->normalDiagonalSpeed =
        normalDiagonalFactor * this->shotFile->normalAxisSpeed;
    focusedDiagonalFactor = static_cast<f32>(sin(ZUN_QUARTER_PI));
    this->shotFile->focusedDiagonalSpeed =
        focusedDiagonalFactor * this->shotFile->focusedAxisSpeed;

    for (level = 0;
         level < this->shotFile->shotPowerLevelCount;
         ++level)
    {
        this->shotFile->shotPowerLevels[level].descriptorLocation +=
            reinterpret_cast<u32>(this->shotFile);
        cursor = reinterpret_cast<const u8 *>(
            this->shotFile->shotPowerLevels[level].descriptorLocation);
        while (reinterpret_cast<const PhotoShtDescriptorPrefix *>(
                   cursor)->intervalOrTerminator >= 0)
        {
            cursor += PHOTO_SHT_DESCRIPTOR_STRIDE;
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
    for (i32 i = 0; i < PHOTO_PLAYER_DEATH_PARTICLE_COUNT; ++i)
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
    g_AnmGameSpeed = PHOTO_PLAYER_DEATH_GAME_SPEED;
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
    i32 trailIndex;
    Float3 screenPosition;
    f32 horizontalSpeed;
    f32 ySpeed;
    i32 oldDirection;


    horizontalSpeed = 0.0f;
    ySpeed = 0.0f;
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
            ySpeed = -this->shotFile->focusedAxisSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_DOWN:
            ySpeed = this->shotFile->focusedAxisSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_UP_LEFT:
            horizontalSpeed = -this->shotFile->focusedDiagonalSpeed;
            ySpeed = horizontalSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_DOWN_LEFT:
            ySpeed = this->shotFile->focusedDiagonalSpeed;
            horizontalSpeed = -ySpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_UP_RIGHT:
            horizontalSpeed = this->shotFile->focusedDiagonalSpeed;
            ySpeed = -horizontalSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_DOWN_RIGHT:
            horizontalSpeed = this->shotFile->focusedDiagonalSpeed;
            ySpeed = horizontalSpeed;
            break;
        default:
            break;
        }

        if (PhotoGameInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_PHOTO) != 0)
        {
            ySpeed *= PHOTO_PLAYER_AIMING_SPEED_RATE;
            horizontalSpeed *= PHOTO_PLAYER_AIMING_SPEED_RATE;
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
            ySpeed = -this->shotFile->normalAxisSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_DOWN:
            ySpeed = this->shotFile->normalAxisSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_UP_LEFT:
            horizontalSpeed = -this->shotFile->normalDiagonalSpeed;
            ySpeed = horizontalSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_DOWN_LEFT:
            ySpeed = this->shotFile->normalDiagonalSpeed;
            horizontalSpeed = -ySpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_UP_RIGHT:
            horizontalSpeed = this->shotFile->normalDiagonalSpeed;
            ySpeed = -horizontalSpeed;
            break;
        case PHOTO_PLAYER_DIRECTION_DOWN_RIGHT:
            horizontalSpeed = this->shotFile->normalDiagonalSpeed;
            ySpeed = horizontalSpeed;
            break;
        default:
            break;
        }
    }

    horizontalSpeed *= this->movementScale;
    ySpeed *= this->movementScale;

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
    this->currentVerticalSpeed = ySpeed;
    this->velocity.x = horizontalSpeed * g_AnmGameSpeed;
    this->velocity.y = ySpeed * g_AnmGameSpeed;
    this->playerPosition.operator f32 *()[0] += this->velocity.x;
    this->playerPosition.operator f32 *()[1] += this->velocity.y;

    this->playerPosition.x =
        static_cast<f32>(floor(this->playerPosition.x * PHOTO_PLAYER_POSITION_STEPS) /
                         PHOTO_PLAYER_POSITION_STEPS);
    this->playerPosition.y =
        static_cast<f32>(floor(this->playerPosition.y * PHOTO_PLAYER_POSITION_STEPS) /
                         PHOTO_PLAYER_POSITION_STEPS);

    if (this->playerPosition.x < -(f64)PLAYFIELD_MOVE_LIMIT_X)
        this->playerPosition.x = -PLAYFIELD_MOVE_LIMIT_X;
    else if (this->playerPosition.x > (f64)PLAYFIELD_MOVE_LIMIT_X)
        this->playerPosition.x = PLAYFIELD_MOVE_LIMIT_X;
    if (this->playerPosition.y < PLAYFIELD_MOVE_LIMIT_TOP)
        this->playerPosition.y = PLAYFIELD_MOVE_LIMIT_TOP;
    else if (this->playerPosition.y > PLAYFIELD_MOVE_LIMIT_BOTTOM)
        this->playerPosition.y = PLAYFIELD_MOVE_LIMIT_BOTTOM;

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

    if (ySpeed != 0.0f || horizontalSpeed != 0.0f)
    {
        for (trailIndex = PHOTO_PLAYER_POSITION_HISTORY_COUNT - 1; trailIndex > 0;
             --trailIndex)
            this->positionHistory[trailIndex] =
                this->positionHistory[trailIndex - 1];
        this->positionHistory[0] = this->playerPosition;
    }


    return 0;
}

ChainCallbackResult PhotoPlayer::Update()
{
    switch (this->mode)
    {
    case PHOTO_PLAYER_MODE_ENTERING:
        this->playerPosition.y =
            -PHOTO_PLAYER_ENTRY_DISTANCE * static_cast<f32>(this->completionTimer) /
                (f32)PHOTO_PLAYER_ENTRY_FRAMES +
            PHOTO_PLAYER_ENTRY_START_Y;
        if (this->completionTimer >= PHOTO_PLAYER_ENTRY_FRAMES)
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
        if (this->completionTimer >= PHOTO_PLAYER_DEATH_TRANSITION_FRAMES)
        {
            g_ActivePhotoGameTask->playerDeathTransitionComplete = 1;
            g_AnmGameSpeed = 1.0f;
        }
        break;

    case PHOTO_PLAYER_MODE_PHOTO_LIMIT_TRANSITION:
        if (this->completionTimer == PHOTO_LIMIT_RESET_ENEMIES_FRAME)
        {
            PhotoEnemyManager::ResetNonPhotoTargetsAndPhotoTargetEcls(
                g_PhotoEnemyManager);
        }
        else if (this->completionTimer == PHOTO_LIMIT_CLEAR_BULLETS_FRAME)
        {
            g_PhotoBulletManager->DespawnAllBullets();
            PhotoEffectManager::DespawnAllLasers(g_PhotoEffectManager);
        }
        else if (this->completionTimer == PHOTO_LIMIT_FINISH_FRAME)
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
