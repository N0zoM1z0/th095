#include "Playfield.hpp"
#include "PhotoCamera.hpp"
#include "D3dxVectorView.hpp"
#include "AnmDrawLayer.hpp"
#include "Background.hpp"
#include "PhotoGamePlayer.hpp"
#include "PhotoAnmScript.hpp"
#include "PhotoBulletAnmScript.hpp"
#include "PhotoPlayerAnmScript.hpp"
#include "PhotoAnmComparisonEmission.hpp"
#if defined(_WIN32) && defined(_M_IX86)
#include "PhotoCameraBulletEmission.inl"
#else
// Only Microsoft x86 uses the return-slot binding. Other ABIs call the
// canonical factory with its ordinary C++ aggregate return.
#define TH095_PHOTO_BULLET_SPAWN_WORLD(anm, output, script, position) \
    (*(output) = (anm)->CreateVmAtWorld(script, position))
#endif
#include "PhotoBulletManager.hpp"
#include "PhotoEnemy.hpp"
#include "PhotoEnemyManager.hpp"
#include "PhotoGameTask.hpp"
#include "GameplayGlobals.hpp"
#include "Global.hpp"
#include "ControllerInputSlot.hpp"
#include "PhotoEffectRuntime.hpp"
#include "SoundPlayer.hpp"
#include "PhotoStage.hpp"

// Viewfinder movement while aiming, and its size as the charge grows.
#define PHOTO_VIEWFINDER_SPEED 3.3f
#define PHOTO_VIEWFINDER_DIAGONAL_SPEED 2.3334749f
#define PHOTO_VIEWFINDER_BASE_WIDTH 96.0f
#define PHOTO_VIEWFINDER_CHARGE_GROWTH 160.0f
#define PHOTO_VIEWFINDER_ASPECT 0.75f
#define PHOTO_VIEWFINDER_FULL_WIDTH 256.0f
#define PHOTO_VIEWFINDER_FULL_HEIGHT 192.0f
#define PHOTO_TRACKING_TURN_EASE 0.04f
#define PHOTO_TRACKING_POSITION_EASE 0.4f
#define PHOTO_TRACKING_STILL_DISTANCE_SQUARED 0.1f

// Charge gained per tick. Both charge styles ramp up, then hold a steady rate.
#define PHOTO_CHARGE_RAMP_FRAMES 60.0f
#define PHOTO_CHARGE_RAMP_DIVISOR 800.0f
#define PHOTO_CHARGE_BASE_RATE 0.000625f
#define PHOTO_CHARGE_CRUISE_RATE 0.001875f
#define PHOTO_FOCUS_BASE_RATE 0.00125f
#define PHOTO_FOCUS_CRUISE_RATE 0.005f
#define PHOTO_SLOWMO_CHARGE 0.35f
#define PHOTO_SLOWMO_MIN_SPEED 0.25f

// Score inputs.
#define PHOTO_TARGET_MARKER_SIZE 8.0f
#define PHOTO_NEARBY_BULLET_RADIUS 22.0f
#define PHOTO_SELF_SHOT_CORE_SIZE 16.0f
#define PHOTO_SPEED_BONUS_GAIN 4.0f
#define PHOTO_SPEED_BONUS_RANGE 4.0f
#define PHOTO_ENEMY_CLOSE_DISTANCE 8.0f
#define PHOTO_ENEMY_FAR_DISTANCE 96.0f
#define PHOTO_ENEMY_CLOSE_MULTIPLIER 2.0f
#define PHOTO_ENEMY_FAR_MULTIPLIER 1.2f
// Spelled out: folding the differences above would be one ulp off.
#define PHOTO_ENEMY_DISTANCE_BONUS_SPAN 0.8f
#define PHOTO_BOSS_BONUS_SPAN 0.3f
#define PHOTO_BOSS_FULL_RATE 0.8f
#define PHOTO_BOSS_FULL_MULTIPLIER 1.5f
#define PHOTO_BOSS_BASE_MULTIPLIER 1.2f
#define PHOTO_NO_TARGET_DISTANCE 999.0f

// The charge meter around the viewfinder center grows with the charge.
#define PHOTO_CHARGE_METER_SCALE 2.0f
#define PHOTO_FOCUS_RAMP_GAIN 3.0f
// How far the tracking radius leads or trails Aya.
#define PHOTO_TRACKING_RADIUS_LEAD 2.0f
// Aya's aiming sprites cover eight directions.
#define PHOTO_AIM_SECTOR_ANGLE (ZUN_PI / 4.0f)
// The stage darkens while time is slowed, fading back as the charge drains.
#define PHOTO_SLOWMO_MIX_COLOR 0x60404040
#define PHOTO_SLOWMO_TINT_BASE 0x40
#define PHOTO_SLOWMO_TINT_RANGE 64.0f

enum
{
    PHOTO_FASTEST_BULLET_MULTIPLIER = 4,
    PHOTO_FOCUS_DELAY_FRAMES = 5,
    PHOTO_FOCUS_PARTICLE_FRAMES = 60,
    PHOTO_FOCUS_RAMP_FRAMES = 70,
    PHOTO_CAMERA_READY_FRAMES = 60,
    PHOTO_AIM_RELEASE_FRAMES = 4,
    PHOTO_CHARGE_DRAIN_DELAY = 4,
    PHOTO_CHARGE_DRAIN_FRAMES = 42,
    PHOTO_VERDICT_FRAME = 20,
    PHOTO_CAPTURED_FRAMES = 60,
    PHOTO_RECOVERY_FRAMES = 20,
    // Bullet rewards and photo scores are truncated to this step.
    PHOTO_SCORE_STEP = 10,
};
#include "ZunMath.hpp"

namespace th095
{

static inline SoundPlayer *PhotoSoundPlayer()
{
    return &g_SoundPlayer;
}

Float3 *__fastcall PhotoToScreen(Float3 *output, const Float3 *position);
f32 NormalizeAngle(f32 angle);

enum PhotoViewfinderDirection
{
    PHOTO_DIRECTION_NONE = 0,
    PHOTO_DIRECTION_UP = 1,
    PHOTO_DIRECTION_DOWN = 2,
    PHOTO_DIRECTION_LEFT = 3,
    PHOTO_DIRECTION_RIGHT = 4,
    PHOTO_DIRECTION_UP_LEFT = 5,
    PHOTO_DIRECTION_UP_RIGHT = 6,
    PHOTO_DIRECTION_DOWN_LEFT = 7,
    PHOTO_DIRECTION_DOWN_RIGHT = 8,
};

static inline u16 PhotoInputMask(u16 input, u16 mask)
{
    return input & mask;
}

static inline void SetPhotoVmColor(AnmVm *vm, u8 red, u8 green, u8 blue)
{
    vm->color1.r = red;
    vm->color1.g = green;
    vm->color1.b = blue;
}

static inline i32 PreservePhotoId(i32 value)
{
    return *reinterpret_cast<volatile i32 *>(&value);
}

static inline i32 PhotoEnemyIsOffscreen(const Float3 *position)
{
    return position->x + PHOTO_TARGET_MARKER_SIZE <= -PLAYFIELD_HALF_WIDTH ||
           position->x - PHOTO_TARGET_MARKER_SIZE >= PLAYFIELD_HALF_WIDTH ||
           position->y + PHOTO_TARGET_MARKER_SIZE <= 0.0f ||
           position->y - PHOTO_TARGET_MARKER_SIZE >= PLAYFIELD_HEIGHT;
}

static inline i32 PhotoRectangleContains(
    const Float3 *objectPosition, f32 objectWidth, f32 objectHeight,
    const Float3 *containerPosition, f32 containerWidth,
    f32 containerHeight)
{
    objectWidth *= 0.5f;
    objectHeight *= 0.5f;
    containerWidth *= 0.5f;
    containerHeight *= 0.5f;
    return objectPosition->x - objectWidth >=
               containerPosition->x - containerWidth &&
           objectPosition->x + objectWidth <=
               containerPosition->x + containerWidth &&
           objectPosition->y - objectHeight >=
               containerPosition->y - containerHeight &&
           objectPosition->y + objectHeight <=
               containerPosition->y + containerHeight;
}

static inline f32 PhotoRatio(volatile f32 denominator, volatile f32 numerator)
{
    return numerator / denominator;
}

static inline i32 PhotoTimerAdvancedOnEvenFrame(ZunTimer *timer)
{
    return timer->current != timer->previous && timer->current % 2 == 0;
}

static inline u32 PhotoEitherFlag(u32 left, u32 right)
{
    return left | right;
}

f32 PhotoPlayer::AngleToPoint(const Float3 *point)
{
    f32 deltaX = point->x - this->playerPosition.x;
    f32 deltaY = point->y - this->playerPosition.y;

    if (deltaY == 0.0f && deltaX == 0.0f)
    {
        return ZUN_PI / 2.0f;
    }
    return atan2f(deltaY, deltaX);
}

void PhotoCameraState::BeginCapture()
{
    if (this->mode != PHOTO_CAMERA_TRACKING)
    {
        return;
    }
    this->mode = PHOTO_CAMERA_CHARGING;
    this->modeTimer = 0;
    this->targetSoundPlayed = 0;
    this->vmIds[PHOTO_CAMERA_VM_BOTTOM_LEFT] =
        g_PhotoStage->anm->CreateVm(PHOTO_ANM_SCRIPT_BOTTOM_LEFT_CORNER, ANM_DRAW_LAYER_BEFORE_LOW_BACKGROUND);
    this->vmIds[PHOTO_CAMERA_VM_TOP_LEFT] =
        g_PhotoStage->anm->CreateVm(PHOTO_ANM_SCRIPT_TOP_LEFT_CORNER, ANM_DRAW_LAYER_BEFORE_LOW_BACKGROUND);
    this->vmIds[PHOTO_CAMERA_VM_TOP_RIGHT] =
        g_PhotoStage->anm->CreateVm(PHOTO_ANM_SCRIPT_TOP_RIGHT_CORNER, ANM_DRAW_LAYER_BEFORE_LOW_BACKGROUND);
    this->vmIds[PHOTO_CAMERA_VM_BOTTOM_RIGHT] =
        g_PhotoStage->anm->CreateVm(PHOTO_ANM_SCRIPT_BOTTOM_RIGHT_CORNER, ANM_DRAW_LAYER_BEFORE_LOW_BACKGROUND);
    this->vmIds[PHOTO_CAMERA_VM_CENTER] =
        g_PhotoStage->anm->CreateVm(PHOTO_ANM_SCRIPT_VIEWFINDER_CENTER, ANM_DRAW_LAYER_BEFORE_LOW_BACKGROUND);
    if (ReadStoredPhotoVmId(&this->vmIds[PHOTO_CAMERA_VM_FULL_CHARGE]) != 0)
    {
        g_AnmManager->MarkVmForDeletion(this->vmIds[PHOTO_CAMERA_VM_FULL_CHARGE]);
        this->vmIds[PHOTO_CAMERA_VM_FULL_CHARGE].value = PreservePhotoId(0);
    }
    if (ReadStoredPhotoVmId(&this->vmIds[PHOTO_CAMERA_VM_BELOW_FULL_CHARGE]) != 0)
    {
        g_AnmManager->MarkVmForDeletion(this->vmIds[PHOTO_CAMERA_VM_BELOW_FULL_CHARGE]);
        this->vmIds[PHOTO_CAMERA_VM_BELOW_FULL_CHARGE].value = PreservePhotoId(0);
    }
    if (g_ActivePhotoGameTask->photoSoundSuppressed == 0)
    {
        PhotoSoundPlayer()->PlaySoundByIdx(SOUND_CAMERA_FOCUS, 0);
    }
}

void PhotoCameraState::UpdateViewfinder()
{
    Float3 frameCorner;
    Float3 screenPosition;
    AnmVm *vm;
    PhotoViewfinderDirection direction;
    f32 x;
    f32 y;

    x = 0.0f;
    y = 0.0f;

    if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_UP_LEFT) == TH_BUTTON_UP_LEFT)
    {
        direction = PHOTO_DIRECTION_UP_LEFT;
    }
    else if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_DOWN_LEFT) == TH_BUTTON_DOWN_LEFT)
    {
        direction = PHOTO_DIRECTION_DOWN_LEFT;
    }
    else if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_UP_RIGHT) == TH_BUTTON_UP_RIGHT)
    {
        direction = PHOTO_DIRECTION_UP_RIGHT;
    }
    else if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_DOWN_RIGHT) == TH_BUTTON_DOWN_RIGHT)
    {
        direction = PHOTO_DIRECTION_DOWN_RIGHT;
    }
    else if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_DOWN) != 0)
    {
        direction = PHOTO_DIRECTION_DOWN;
    }
    else if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_UP) != 0)
    {
        direction = PHOTO_DIRECTION_UP;
    }
    else if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_LEFT) != 0)
    {
        direction = PHOTO_DIRECTION_LEFT;
    }
    else if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_RIGHT) != 0)
    {
        direction = PHOTO_DIRECTION_RIGHT;
    }
    else
    {
        direction = PHOTO_DIRECTION_NONE;
    }

    switch (direction)
    {
    case PHOTO_DIRECTION_RIGHT:
        x = PHOTO_VIEWFINDER_SPEED;
        break;
    case PHOTO_DIRECTION_LEFT:
        x = -PHOTO_VIEWFINDER_SPEED;
        break;
    case PHOTO_DIRECTION_UP:
        y = -PHOTO_VIEWFINDER_SPEED;
        break;
    case PHOTO_DIRECTION_DOWN:
        y = PHOTO_VIEWFINDER_SPEED;
        break;
    case PHOTO_DIRECTION_UP_LEFT:
        x = -PHOTO_VIEWFINDER_DIAGONAL_SPEED;
        y = x;
        break;
    case PHOTO_DIRECTION_DOWN_LEFT:
        y = PHOTO_VIEWFINDER_DIAGONAL_SPEED;
        x = -y;
        break;
    case PHOTO_DIRECTION_UP_RIGHT:
        x = PHOTO_VIEWFINDER_DIAGONAL_SPEED;
        y = -x;
        break;
    case PHOTO_DIRECTION_DOWN_RIGHT:
        x = PHOTO_VIEWFINDER_DIAGONAL_SPEED;
        y = x;
        break;
    }

    this->viewfinderPosition.x += x;
    this->viewfinderPosition.y += y;

    if (this->viewfinderPosition.x < -(f64)PLAYFIELD_MOVE_LIMIT_X)
    {
        this->viewfinderPosition.x = -PLAYFIELD_MOVE_LIMIT_X;
    }
    else if (this->viewfinderPosition.x > (f64)PLAYFIELD_MOVE_LIMIT_X)
    {
        this->viewfinderPosition.x = PLAYFIELD_MOVE_LIMIT_X;
    }
    if (this->viewfinderPosition.y < PLAYFIELD_MOVE_LIMIT_TOP)
    {
        this->viewfinderPosition.y = PLAYFIELD_MOVE_LIMIT_TOP;
    }
    else if (this->viewfinderPosition.y > PLAYFIELD_MOVE_LIMIT_BOTTOM)
    {
        this->viewfinderPosition.y = PLAYFIELD_MOVE_LIMIT_BOTTOM;
    }

    this->viewfinderSize.x = this->charge * PHOTO_VIEWFINDER_CHARGE_GROWTH + PHOTO_VIEWFINDER_BASE_WIDTH;
    this->viewfinderSize.y =
        (this->charge * PHOTO_VIEWFINDER_CHARGE_GROWTH + PHOTO_VIEWFINDER_BASE_WIDTH) * PHOTO_VIEWFINDER_ASPECT;
    this->viewfinderSize.z = 0.0f;

    PhotoToScreen(&screenPosition, &this->viewfinderPosition);
    frameCorner.z = 0.0f;
    frameCorner.x =
        screenPosition.x - this->viewfinderSize.x / 2.0f;
    frameCorner.y =
        screenPosition.y + this->viewfinderSize.y / 2.0f;
    g_AnmManager->SetPosition(this->vmIds[PHOTO_CAMERA_VM_BOTTOM_LEFT], &frameCorner);
    frameCorner.x =
        screenPosition.x - this->viewfinderSize.x / 2.0f;
    frameCorner.y =
        screenPosition.y - this->viewfinderSize.y / 2.0f;
    g_AnmManager->SetPosition(this->vmIds[PHOTO_CAMERA_VM_TOP_LEFT], &frameCorner);
    frameCorner.x =
        screenPosition.x + this->viewfinderSize.x / 2.0f;
    frameCorner.y =
        screenPosition.y - this->viewfinderSize.y / 2.0f;
    g_AnmManager->SetPosition(this->vmIds[PHOTO_CAMERA_VM_TOP_RIGHT], &frameCorner);
    frameCorner.x =
        screenPosition.x + this->viewfinderSize.x / 2.0f;
    frameCorner.y =
        screenPosition.y + this->viewfinderSize.y / 2.0f;
    g_AnmManager->SetPosition(this->vmIds[PHOTO_CAMERA_VM_BOTTOM_RIGHT], &frameCorner);

    vm = g_AnmManager->GetVm(this->vmIds[PHOTO_CAMERA_VM_CENTER]);
    if (vm != NULL)
    {
        vm->scale.y = this->charge * PHOTO_CHARGE_METER_SCALE;
        vm->scale.x = vm->scale.y;
    }
    g_AnmManager->SetPosition(
        this->vmIds[PHOTO_CAMERA_VM_CENTER], PhotoToScreen(&screenPosition, &this->viewfinderPosition));
}
#undef TH_BUTTON_DOWN_RIGHT
#undef TH_BUTTON_UP_RIGHT
#undef TH_BUTTON_DOWN_LEFT
#undef TH_BUTTON_UP_LEFT
#undef TH_BUTTON_RIGHT
#undef TH_BUTTON_LEFT
#undef TH_BUTTON_DOWN
#undef TH_BUTTON_UP

u32 PhotoCameraState::TakePhoto()
{
    PhotoScoreBreakdown scoreData;

    g_AnmManager->MarkVmForDeletion(this->vmIds[PHOTO_CAMERA_VM_BOTTOM_LEFT]);
    g_AnmManager->MarkVmForDeletion(this->vmIds[PHOTO_CAMERA_VM_TOP_LEFT]);
    g_AnmManager->MarkVmForDeletion(this->vmIds[PHOTO_CAMERA_VM_TOP_RIGHT]);
    g_AnmManager->MarkVmForDeletion(this->vmIds[PHOTO_CAMERA_VM_BOTTOM_RIGHT]);
    g_AnmManager->MarkVmForDeletion(this->vmIds[PHOTO_CAMERA_VM_CENTER]);

    scoreData.nearbyTargetCount = g_PhotoBulletManager->CountNearbyTargets(
        &g_PhotoPlayer->playerPosition,
        PHOTO_NEARBY_BULLET_RADIUS);
    scoreData.nearbyTargetCount += g_PhotoEffectManager->CountNearbyTargets(
        &g_PhotoPlayer->playerPosition, PHOTO_NEARBY_BULLET_RADIUS);

    this->CalculatePhotoScore(
        g_PhotoBulletManager->CapturePhotoTargets(
            &this->viewfinderPosition,
            &this->viewfinderSize),
        &scoreData,
        g_PhotoEnemyManager->CountPhotoTargets(
            &this->viewfinderPosition, &this->viewfinderSize),
        g_PhotoEffectManager->CountPhotoTargets(
            &this->viewfinderPosition, &this->viewfinderSize));

    if (this->scoringTargetPhotographed != 0)
    {
        g_PhotoStage->SavePhoto(
            this->photoIndex, &this->viewfinderPosition,
            (i32)this->viewfinderSize.x, (i32)this->viewfinderSize.y,
            scoreData.finalScore, &scoreData);
        this->photoIndex++;
    }
    else
    {
        g_PhotoStage->SavePhoto(
            PHOTO_STAGE_UNNUMBERED_CAPTURE_SLOT, &this->viewfinderPosition,
            (i32)this->viewfinderSize.x, (i32)this->viewfinderSize.y,
            scoreData.finalScore, &scoreData);
    }

    this->photosTaken++;
    this->charge -= 1.0f;
    if (this->charge <= 0.0f)
    {
        this->charge = 0.0f;
    }
    if (this->photoIndex >= this->photoLimit)
    {
        this->charge = 0.0f;
        this->mode = PHOTO_CAMERA_DISABLED;
        g_PhotoPlayer->mode =
            PHOTO_PLAYER_MODE_PHOTO_LIMIT_TRANSITION;
        g_PhotoPlayer->completionTimer = 0;
    }
    else
    {
        this->mode = PHOTO_CAMERA_CAPTURED;
    }
    g_AnmGameSpeed = 1.0f;
    this->modeTimer = 0;
    PhotoSoundPlayer()->StopSoundByIdx(SOUND_CAMERA_FOCUS);
    if (g_ActivePhotoGameTask->photoSoundSuppressed == 0)
    {
        PhotoSoundPlayer()->PlaySoundByIdx(SOUND_TAKE_PHOTO, 0);
    }
    return this->scoringTargetPhotographed;
}

void PhotoCameraState::CancelCapture()
{
    PhotoScoreBreakdown scoreData;

    g_AnmManager->MarkVmForDeletion(this->vmIds[PHOTO_CAMERA_VM_BOTTOM_LEFT]);
    g_AnmManager->MarkVmForDeletion(this->vmIds[PHOTO_CAMERA_VM_TOP_LEFT]);
    g_AnmManager->MarkVmForDeletion(this->vmIds[PHOTO_CAMERA_VM_TOP_RIGHT]);
    g_AnmManager->MarkVmForDeletion(this->vmIds[PHOTO_CAMERA_VM_BOTTOM_RIGHT]);
    g_AnmManager->MarkVmForDeletion(this->vmIds[PHOTO_CAMERA_VM_CENTER]);
    memset(&scoreData, 0, sizeof(scoreData));
    g_PhotoStage->SavePhoto(
        PHOTO_STAGE_UNNUMBERED_CAPTURE_SLOT, &this->viewfinderPosition, 0, 0, 0, &scoreData);
    this->charge = PHOTO_CAMERA_INITIAL_CHARGE;
    g_AnmGameSpeed = 1.0f;
    this->modeTimer = 0;
    this->scoringTargetPhotographed = 0;
    this->mode = PHOTO_CAMERA_CAPTURED;
    g_AnmGameSpeed = 1.0f;
    this->modeTimer = 0;
    PhotoSoundPlayer()->StopSoundByIdx(SOUND_CAMERA_FOCUS);
}

// Bullet types past this one have no color variants to count.
enum { PHOTO_LAST_COLORED_BULLET_TYPE = 11 };

i32 PhotoCameraState::CalculatePhotoScore(
    PhotoBullet *bulletTargets, PhotoScoreBreakdown *scoreData,
    i32 runtimeTargets, i32 stageTargets)
{
    Float3 *playerCenter;
    f32 coreBoxHalfWidth;
    f32 coreBoxHalfHeight;
    Float3 *frameCenter;
    f32 viewfinderHalfWidth;
    f32 viewfinderHalfHeight;
    i32 rainbowGroup;
    i32 fullGroup;
    f32 bonusRate;
    f32 closestDistance;
    i32 preservedNearbyTargets;
    PhotoBullet *bulletPool;
    i32 reward;
    i32 counts[PHOTO_COLOR_GROUP_COUNT];
    i32 colorPresenceCount;
    i32 score;

    preservedNearbyTargets = scoreData->nearbyTargetCount;
    memset(scoreData, 0, sizeof(*scoreData));
    scoreData->nearbyTargetCount = preservedNearbyTargets;
    score = 0;
    bulletPool = bulletTargets;
    scoreData->capturedBulletCount = 0;
    while (bulletTargets != NULL)
    {
        scoreData->capturedBulletCount++;
        if (bulletTargets->vm.loadedSprite == NULL ||
            bulletTargets->vm.loadedSprite->widthPx <= PHOTO_BULLET_WIDTH_TINY)
        {
            reward = PHOTO_BULLET_SCORE_UP_TO_8PX;
        }
        else if (bulletTargets->vm.loadedSprite->widthPx <= PHOTO_BULLET_WIDTH_SMALL)
        {
            reward = PHOTO_BULLET_SCORE_UP_TO_16PX;
        }
        else if (bulletTargets->vm.loadedSprite->widthPx <= PHOTO_BULLET_WIDTH_MEDIUM)
        {
            reward = PHOTO_BULLET_SCORE_UP_TO_32PX;
        }
        else if (bulletTargets->vm.loadedSprite->widthPx <= PHOTO_BULLET_WIDTH_LARGE)
        {
            reward = PHOTO_BULLET_SCORE_UP_TO_64PX;
        }

        if (bulletTargets->speed >= PHOTO_FASTEST_BULLET_SPEED)
        {
            reward *= PHOTO_FASTEST_BULLET_MULTIPLIER;
        }
        else if (bulletTargets->speed >= PHOTO_FAST_BULLET_SPEED)
        {
            reward += (i32)(
                (f32)reward * (bulletTargets->speed - PHOTO_FAST_BULLET_SPEED) *
                PHOTO_SPEED_BONUS_GAIN / PHOTO_SPEED_BONUS_RANGE);
        }
        reward -= reward % PHOTO_SCORE_STEP;
        score += reward;
        bulletTargets = bulletTargets->nextCaptured;
    }

    score += runtimeTargets * PHOTO_LASER_SEGMENT_SCORE;
    score += stageTargets * PHOTO_STAGE_TARGET_SCORE;
    scoreData->baseScore = score;

    this->scoringTargetPhotographed =
        this->CountPhotoTargets(&closestDistance, &bonusRate) != 0;
    scoreData->flagBits.enemyPhotographed = this->scoringTargetPhotographed;

    scoreData->enemyDistanceMultiplier =
        closestDistance >= PHOTO_ENEMY_FAR_DISTANCE
            ? PHOTO_ENEMY_FAR_MULTIPLIER
            : (closestDistance <= PHOTO_ENEMY_CLOSE_DISTANCE
                   ? PHOTO_ENEMY_CLOSE_MULTIPLIER
                   : PHOTO_ENEMY_CLOSE_MULTIPLIER -
                         ((closestDistance - PHOTO_ENEMY_CLOSE_DISTANCE) /
                          (PHOTO_ENEMY_FAR_DISTANCE - PHOTO_ENEMY_CLOSE_DISTANCE)) *
                             PHOTO_ENEMY_DISTANCE_BONUS_SPAN);

    scoreData->flagBits.bossRateApplied =
        bonusRate > 0.0f;
    scoreData->bossRateMultiplier =
        bonusRate >= PHOTO_BOSS_FULL_RATE
            ? PHOTO_BOSS_FULL_MULTIPLIER
            : bonusRate * PHOTO_BOSS_BONUS_SPAN / PHOTO_BOSS_FULL_RATE +
                  PHOTO_BOSS_BASE_MULTIPLIER;

    viewfinderHalfHeight = this->viewfinderSize.y;
    viewfinderHalfWidth = this->viewfinderSize.x;
    frameCenter = &this->viewfinderPosition;
    coreBoxHalfHeight = PHOTO_SELF_SHOT_CORE_SIZE;
    coreBoxHalfWidth = PHOTO_SELF_SHOT_CORE_SIZE;
    playerCenter =
        &g_PhotoPlayer->playerPosition;
    coreBoxHalfWidth *= 0.5f;
    coreBoxHalfHeight *= 0.5f;
    viewfinderHalfWidth *= 0.5f;
    viewfinderHalfHeight *= 0.5f;
    if ((playerCenter->x - coreBoxHalfWidth >=
            frameCenter->x - viewfinderHalfWidth &&
        playerCenter->x + coreBoxHalfWidth <=
            frameCenter->x + viewfinderHalfWidth &&
        playerCenter->y - coreBoxHalfHeight >=
            frameCenter->y - viewfinderHalfHeight &&
        playerCenter->y + coreBoxHalfHeight <=
            frameCenter->y + viewfinderHalfHeight) ? 1 : 0)
    {
        scoreData->flagBits.selfPhotographed = 1;
    }

    if ((scoreData->flagBits.enemyPhotographed != 0) &&
        (scoreData->flagBits.selfPhotographed != 0))
    {
        goto score_flag_done;
    }
    if ((scoreData->flagBits.enemyPhotographed != 0))
    {
        if (scoreData->capturedBulletCount == 0)
        {
            scoreData->flagBits.noBullets = 1;
            score += PHOTO_BONUS_NO_BULLETS;
        }
    }
    else if ((scoreData->flagBits.selfPhotographed != 0))
    {
        if (scoreData->capturedBulletCount == 0)
        {
            scoreData->flagBits.noBullets = 1;
            score += PHOTO_BONUS_NO_BULLETS;
        }
    }
    else if (scoreData->capturedBulletCount == 0)
    {
        scoreData->flagBits.empty = 1;
    }
score_flag_done:

    if (scoreData->nearbyTargetCount > PHOTO_NEARBY_UNREWARDED_BULLETS)
    {
        scoreData->nearbyTargetBonus =
            scoreData->nearbyTargetCount >= PHOTO_NEARBY_BONUS_MAX_BULLETS
                ? PHOTO_NEARBY_BONUS_MAX_BULLETS * PHOTO_NEARBY_BONUS_PER_BULLET
                : scoreData->nearbyTargetCount * PHOTO_NEARBY_BONUS_PER_BULLET;
        scoreData->flagBits.nearbyBonus = 1;
    }

    bulletTargets = bulletPool;
    counts[PHOTO_COLOR_GROUP_RED] = 0;
    counts[PHOTO_COLOR_GROUP_PURPLE] = 0;
    counts[PHOTO_COLOR_GROUP_BLUE] = 0;
    counts[PHOTO_COLOR_GROUP_CYAN] = 0;
    counts[PHOTO_COLOR_GROUP_GREEN] = 0;
    counts[PHOTO_COLOR_GROUP_YELLOW] = 0;
    counts[PHOTO_COLOR_GROUP_ORANGE] = 0;
    while (bulletTargets != NULL)
    {
        if (bulletTargets->bulletType <= PHOTO_LAST_COLORED_BULLET_TYPE)
        {
            if (bulletTargets->color == PHOTO_BULLET_COLOR_RED_1 || bulletTargets->color == PHOTO_BULLET_COLOR_RED_2)
                counts[PHOTO_COLOR_GROUP_RED]++;
            else if (bulletTargets->color == PHOTO_BULLET_COLOR_PURPLE_1 || bulletTargets->color == PHOTO_BULLET_COLOR_PURPLE_2)
                counts[PHOTO_COLOR_GROUP_PURPLE]++;
            else if (bulletTargets->color == PHOTO_BULLET_COLOR_BLUE_1 || bulletTargets->color == PHOTO_BULLET_COLOR_BLUE_2)
                counts[PHOTO_COLOR_GROUP_BLUE]++;
            else if (bulletTargets->color == PHOTO_BULLET_COLOR_CYAN_1 || bulletTargets->color == PHOTO_BULLET_COLOR_CYAN_2)
                counts[PHOTO_COLOR_GROUP_CYAN]++;
            else if (bulletTargets->color == PHOTO_BULLET_COLOR_GREEN_1 ||
                     bulletTargets->color == PHOTO_BULLET_COLOR_GREEN_2 ||
                     bulletTargets->color == PHOTO_BULLET_COLOR_GREEN_3)
                counts[PHOTO_COLOR_GROUP_GREEN]++;
            else if (bulletTargets->color == PHOTO_BULLET_COLOR_YELLOW_1 || bulletTargets->color == PHOTO_BULLET_COLOR_YELLOW_2)
                counts[PHOTO_COLOR_GROUP_YELLOW]++;
            else if (bulletTargets->color == PHOTO_BULLET_COLOR_ORANGE)
                counts[PHOTO_COLOR_GROUP_ORANGE]++;
        }
        bulletTargets = bulletTargets->nextCaptured;
    }

    if (counts[PHOTO_COLOR_GROUP_RED] >= PHOTO_COLOR_SHOT_BULLETS)
    {
        scoreData->flagBits.red = 1;
        score += PHOTO_BONUS_COLOR_SHOT;
    }
    if (counts[PHOTO_COLOR_GROUP_PURPLE] >= PHOTO_COLOR_SHOT_BULLETS)
    {
        scoreData->flagBits.purple = 1;
        score += PHOTO_BONUS_COLOR_SHOT;
    }
    if (counts[PHOTO_COLOR_GROUP_BLUE] >= PHOTO_COLOR_SHOT_BULLETS)
    {
        scoreData->flagBits.blue = 1;
        score += PHOTO_BONUS_COLOR_SHOT;
    }
    if (counts[PHOTO_COLOR_GROUP_CYAN] >= PHOTO_COLOR_SHOT_BULLETS)
    {
        scoreData->flagBits.cyan = 1;
        score += PHOTO_BONUS_COLOR_SHOT;
    }
    if (counts[PHOTO_COLOR_GROUP_GREEN] >= PHOTO_COLOR_SHOT_BULLETS)
    {
        scoreData->flagBits.green = 1;
        score += PHOTO_BONUS_COLOR_SHOT;
    }
    if (counts[PHOTO_COLOR_GROUP_YELLOW] >= PHOTO_COLOR_SHOT_BULLETS)
    {
        scoreData->flagBits.yellow = 1;
        score += PHOTO_BONUS_COLOR_SHOT;
    }
    if (counts[PHOTO_COLOR_GROUP_ORANGE] >= PHOTO_COLOR_SHOT_BULLETS)
    {
        scoreData->flagBits.orange = 1;
        score += PHOTO_BONUS_COLOR_SHOT;
    }

    colorPresenceCount = 0;
    for (fullGroup = 0; fullGroup < PHOTO_COLOR_GROUP_COUNT;
         fullGroup++)
    {
        if (counts[fullGroup] >= PHOTO_COLORFUL_GROUP_BULLETS)
            colorPresenceCount++;
    }
    if (colorPresenceCount >= PHOTO_COLORFUL_GROUPS)
    {
        scoreData->flagBits.colorful = 1;
        score += PHOTO_BONUS_COLORFUL_SHOT;
    }

    colorPresenceCount = 0;
    for (rainbowGroup = 0; rainbowGroup < PHOTO_COLOR_GROUP_COUNT;
         rainbowGroup++)
    {
        if (counts[rainbowGroup] >= 1)
            colorPresenceCount++;
    }
    if (colorPresenceCount >= PHOTO_COLOR_GROUP_COUNT)
    {
        scoreData->flagBits.rainbow = 1;
        score += PHOTO_BONUS_RAINBOW_SHOT;
    }

    if ((scoreData->flagBits.enemyPhotographed != 0) &&
        (scoreData->flagBits.selfPhotographed != 0))
    {
        scoreData->flagBits.twoShot = 1;
        score = (i32)(
            (f32)score *
            scoreData->enemyDistanceMultiplier * PHOTO_TWO_SHOT_MULTIPLIER * PHOTO_SELF_SHOT_MULTIPLIER);
    }
    else if ((scoreData->flagBits.enemyPhotographed != 0))
    {
        score = (i32)((f32)score *
            scoreData->enemyDistanceMultiplier);
    }
    else if ((scoreData->flagBits.selfPhotographed != 0))
    {
        score = (i32)((f32)score * PHOTO_SELF_SHOT_MULTIPLIER);
    }
    if ((scoreData->flagBits.bossRateApplied != 0))
    {
        score = (i32)((f32)score *
            scoreData->bossRateMultiplier);
    }
    score =
        (i32)((f32)score * g_PhotoStage->scoreMultiplier);
    scoreData->finalScore = score - score % PHOTO_SCORE_STEP;
    return 0;
}

i32 PhotoCameraState::CountPhotoTargets(f32 *closestDistance, f32 *bossRate)
{
    u32 enemyIndex;
    f32 nearestDistance;
    i32 count;
    volatile f32 value;
    f32 highestRate;

    count = 0;
    nearestDistance = PHOTO_NO_TARGET_DISTANCE * PHOTO_NO_TARGET_DISTANCE; // No target in the viewfinder yet.
    highestRate = 0.0f;
    for (enemyIndex = 0; enemyIndex < PHOTO_TARGET_SLOT_COUNT;
         enemyIndex++)
    {
        if (g_PhotoEnemyManager->photoTargets[enemyIndex] == NULL)
        {
            continue;
        }
        if (g_PhotoEnemyManager->photoTargets[enemyIndex]
                    ->control.hiddenFromDrawGroups != 0 ||
            g_PhotoEnemyManager->photoTargets[enemyIndex]
                    ->control.excludedFromPhotoTargetChecks != 0 ||
            g_PhotoEnemyManager->photoTargets[enemyIndex]
                    ->secondaryControl.showPhotoMarker != 0)
        {
            continue;
        }

        if (!PhotoEnemyIsOffscreen(
                &g_PhotoEnemyManager->photoTargets[enemyIndex]->position))
        {
            if (PhotoRectangleContains(
                    &g_PhotoEnemyManager->photoTargets[enemyIndex]->position,
                    PHOTO_TARGET_MARKER_SIZE, PHOTO_TARGET_MARKER_SIZE, &this->viewfinderPosition,
                    this->viewfinderSize.x, this->viewfinderSize.y))
            {
                value = PhotoDistance2D(
                    &g_PhotoEnemyManager->photoTargets[enemyIndex]->position,
                    &this->viewfinderPosition);
                if (value < nearestDistance)
                {
                    nearestDistance = value;
                }
                if (g_PhotoEnemyManager->photoTargets[enemyIndex]
                            ->HasActivePhotoPulse() &&
                    (value = PhotoRatio(
                         g_PhotoEnemyManager->photoTargets[enemyIndex]
                             ->photoPulseDurationTimer.subFrame,
                         g_PhotoEnemyManager->photoTargets[enemyIndex]
                             ->photoPulseTimer.subFrame),
                     value > highestRate))
                {
                    highestRate = value;
                }
                count++;
            }
        }
    }

    if (closestDistance != NULL)
    {
        *closestDistance = nearestDistance;
    }
    if (bossRate != NULL)
    {
        *bossRate = highestRate;
    }
    return count;
}

void PhotoCameraState::UpdateCharge()
{
    f32 frame;
    f32 timerComparison;
    ZunTimer *counter;
    AnmVmIdStorage effectId;

    if (this->focused == 0)
    {
        if (this->charge < 1.0f)
        {
            if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_PHOTO) != 0 &&
                PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_AIM) != 0)
            {
                this->focusChargeFrames++;
                if (this->focusChargeFrames >= PHOTO_FOCUS_DELAY_FRAMES)
                {
                    this->focused = 1;
                    if (g_ActivePhotoGameTask->photoSoundSuppressed == 0)
                    {
                        PhotoSoundPlayer()->PlaySoundByIdx(
                            SOUND_FOCUS_CHARGE, 0);
                    }
                    counter = &this->chargeTimer;
                    counter->current = 0;
                    counter->subFrame = 0.0f;
                    counter->previous = ZUN_TIMER_NO_PREVIOUS;
                    goto focusedCharge;
                }
            }
            else
            {
                this->focusChargeFrames = 0;
            }
        }

        if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_AIM) == 0)
        {
            this->aimReleasedFrames++;
            this->chargeEffectActive = 0;
        }
        else
        {
            this->aimReleasedFrames = 0;
        }

normalCharge:
        {
            timerComparison = this->chargeTimer.subFrame;
            this->charge +=
                timerComparison < PHOTO_CHARGE_RAMP_FRAMES
                    ? ((frame = this->chargeTimer.subFrame),
                       ((frame * 1.0f / PHOTO_CHARGE_RAMP_DIVISOR) / PHOTO_CHARGE_RAMP_FRAMES +
                        PHOTO_CHARGE_BASE_RATE) * g_AnmGameSpeed)
                    : PHOTO_CHARGE_CRUISE_RATE * g_AnmGameSpeed;
            if (this->charge > 1.0f)
            {
                this->charge = 1.0f;
            }
            this->chargeTimer.Tick();
        }
    }
    else
    {
        if (g_ActivePhotoGameTask->photoSoundSuppressed != 0)
        {
            PhotoSoundPlayer()->StopSoundByIdx(SOUND_FOCUS_CHARGE);
        }
        if (this->focusChargeFrames > PHOTO_FOCUS_PARTICLE_FRAMES ||
            PhotoTimerAdvancedOnEvenFrame(&this->cameraAgeTimer))
        {
            TH095_PHOTO_BULLET_SPAWN_WORLD(
                g_PhotoBulletManager->bulletAnm, &effectId,
                BULLET_ANM_SCRIPT_FOCUS_CHARGE_PARTICLE, &g_PhotoPlayer->playerPosition);
        }
        this->focusChargeFrames++;
        this->chargeEffectActive = 1;
        this->aimReleasedFrames = 0;
        if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_PHOTO) == 0 ||
            PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_AIM) == 0)
        {
            this->focused = 0;
            this->focusChargeFrames = 0;
            PhotoSoundPlayer()->StopSoundByIdx(SOUND_FOCUS_CHARGE);
            goto normalCharge;
        }

focusedCharge:
        {
            this->charge +=
                this->focusChargeFrames < PHOTO_FOCUS_RAMP_FRAMES
                    ? (((f32)this->focusChargeFrames * PHOTO_FOCUS_RAMP_GAIN / PHOTO_CHARGE_RAMP_DIVISOR) /
                           (f32)PHOTO_FOCUS_RAMP_FRAMES +
                       PHOTO_FOCUS_BASE_RATE) * g_AnmGameSpeed
                    : PHOTO_FOCUS_CRUISE_RATE * g_AnmGameSpeed;
            if (this->charge > 1.0f)
            {
                this->charge = 1.0f;
                this->focused = 0;
                this->focusChargeFrames = 0;
                PhotoSoundPlayer()->StopSoundByIdx(SOUND_FOCUS_CHARGE);
                goto normalCharge;
            }
            return;
        }
    }
}

void PhotoCameraState::Draw()
{
    if (PhotoEitherFlag(g_ActivePhotoGameTask->captureActive,
                        g_ActivePhotoGameTask->gameplayLoadActive) == 0)
    {
        this->viewfinderVms[PHOTO_CAMERA_GLYPH_HUNDREDS].Draw();
        this->viewfinderVms[PHOTO_CAMERA_GLYPH_TENS].Draw();
        this->viewfinderVms[PHOTO_CAMERA_GLYPH_ONES].Draw();
        this->viewfinderVms[PHOTO_CAMERA_GLYPH_SUFFIX].Draw();
    }

    if (PhotoEitherFlag(g_ActivePhotoGameTask->captureActive,
                        g_ActivePhotoGameTask->gameplayLoadActive) != 0)
    {
        AnmVm *vm;
        for (i32 index = 0; index < PHOTO_CAMERA_VISIBILITY_VM_COUNT; index++)
        {
            vm = g_AnmManager->GetVm(this->vmIds[index]);
            if (vm != NULL)
            {
                vm->drawEnabled = 0;
            }
        }
    }
    else
    {
        AnmVm *vm;
        for (i32 index = 0; index < PHOTO_CAMERA_VISIBILITY_VM_COUNT; index++)
        {
            vm = g_AnmManager->GetVm(this->vmIds[index]);
            if (vm != NULL)
            {
                vm->drawEnabled = 1;
            }
        }
    }
}

inline f32 __fastcall PhotoDistance2D(const Float3 *left, const Float3 *right)
{
    return sqrtf(
        (left->x - right->x) * (left->x - right->x) +
        (left->y - right->y) * (left->y - right->y));
}

static inline i32 PhotoTimerAdvancedTo(ZunTimer *timer, i32 frame)
{
    return timer->current != timer->previous && timer->current == frame;
}

static __forceinline void NormalizeAndScalePhotoOffset(
    const Float3 &direction, Float3 *offset, f32 radius)
{
    D3DXVec3Normalize(
        D3DXVECTOR3_PTR(offset),
        D3DXVECTOR3_CONST_PTR(&direction));
    *offset *= radius;
}

static __forceinline void PhotoCameraSetPhotoBlendColor(u32 color)
{
    // Target relocation 0x004BDD90 is Background, not BulletInf at .98.
    Background *background = g_Background;
    background->photoColor.color = color;
}

static __forceinline void ResetPhotoCameraModeTimer(ZunTimer *timer)
{
    timer->current = 0;
    timer->subFrame = 0.0f;
    timer->previous = ZUN_TIMER_NO_PREVIOUS;
}

static __forceinline i32 PhotoCameraVmIdIsZero(const AnmVmIdStorage *vm)
{
    return vm->value == PhotoAnmVmIdValue(0).value;
}

static __forceinline void PhotoCameraClearVmId(AnmVmIdStorage *vm)
{
    AnmVmIdStorage clearedVm = { 0 };
    *vm = clearedVm;
}

enum
{
    PHOTO_CAMERA_TARGET_RADIUS_LIMIT = 88,
    PHOTO_CAMERA_RADIUS_STEP_IN_THRESHOLD = 48,
    PHOTO_CAMERA_RADIUS_STEP_OUT_THRESHOLD = 44,
    PHOTO_CAMERA_NO_TARGET_LEAD = 64,
    PHOTO_CAMERA_VIEWFINDER_X_LIMIT = 176,
    PHOTO_CAMERA_VIEWFINDER_MIN_Y = 16,
    PHOTO_CAMERA_VIEWFINDER_MAX_Y = 432
};

void __fastcall UpdatePhotoCamera(PhotoCameraState *camera)
{
    switch (camera->mode)
    {
    case PHOTO_CAMERA_TRACKING:
        if (camera->focused == 0)
        {
            if (g_PhotoEnemyManager->photoTargets[0] == NULL)
            {
                camera->trackingGoal =
                    g_PhotoPlayer->playerPosition;
                camera->trackingGoal.y -= PHOTO_CAMERA_NO_TARGET_LEAD;
            }
            else
            {
                if (g_PhotoPlayer->cameraTrackingMode ==
                    PHOTO_PLAYER_CAMERA_TRACKING_TARGET_SLOW)
                {
                    camera->trackingRadius = PHOTO_CAMERA_DEFAULT_TRACKING_RADIUS;
                }
                else if (g_PhotoPlayer->cameraTrackingMode ==
                         PHOTO_PLAYER_CAMERA_TRACKING_TARGET)
                {
                    f32 playerDistance = PhotoDistance2D(
                        &g_PhotoPlayer->playerPosition,
                        &camera->viewfinderPosition);
                    f32 bossDistance = PhotoDistance2D(
                        &g_PhotoEnemyManager->photoTargets[0]->position,
                        &g_PhotoPlayer->playerPosition);
                    if (playerDistance < PHOTO_CAMERA_DEFAULT_TRACKING_RADIUS)
                    {
                        camera->trackingRadius = PHOTO_CAMERA_DEFAULT_TRACKING_RADIUS;
                    }
                    else if (playerDistance < bossDistance)
                    {
                        camera->trackingRadius = playerDistance + PHOTO_TRACKING_RADIUS_LEAD;
                    }
                    else if (playerDistance > bossDistance)
                    {
                        camera->trackingRadius = playerDistance - PHOTO_TRACKING_RADIUS_LEAD;
                    }
                    if (camera->trackingRadius >= PHOTO_CAMERA_TARGET_RADIUS_LIMIT)
                    {
                        camera->trackingRadius = PHOTO_CAMERA_TARGET_RADIUS_LIMIT;
                    }
                }
                else if (camera->trackingRadius >= PHOTO_CAMERA_RADIUS_STEP_IN_THRESHOLD)
                {
                    camera->trackingRadius -= 1.0f;
                }
                else if (camera->trackingRadius >= PHOTO_CAMERA_RADIUS_STEP_OUT_THRESHOLD)
                {
                    camera->trackingRadius += 1.0f;
                }

                if (g_PhotoPlayer->cameraTrackingMode !=
                    PHOTO_PLAYER_CAMERA_TRACKING_FREE)
                {
                    // Reuse the goal slot for the relative direction until the origin is added.
                    camera->trackingGoal =
                        g_PhotoEnemyManager->photoTargets[0]->position -
                        g_PhotoPlayer->playerPosition;
                    NormalizeAndScalePhotoOffset(
                        camera->trackingGoal,
                        &camera->trackingGoal,
                        camera->trackingRadius);
                }
                else
                {
                    Float3 playerDelta =
                        g_PhotoPlayer->playerPosition -
                        camera->previousTrackingOrigin;
                    f32 targetAngle;
                    if (playerDelta.y * playerDelta.y + playerDelta.x * playerDelta.x < PHOTO_TRACKING_STILL_DISTANCE_SQUARED)
                    {
                        targetAngle = g_PhotoPlayer->AngleToPoint(
                            &g_PhotoEnemyManager->photoTargets[0]->position);
                    }
                    else
                    {
                        targetAngle = atan2f(playerDelta.y, playerDelta.x);
                    }
                    targetAngle = NormalizeAngle(
                        targetAngle - camera->trackingAngle);
                    camera->trackingAngle += targetAngle * PHOTO_TRACKING_TURN_EASE;
                    camera->trackingGoal.FromAngleMagnitude(
                        camera->trackingAngle, camera->trackingRadius);
                }
                camera->trackingGoal =
                    g_PhotoPlayer->playerPosition +
                    camera->trackingGoal;
                camera->previousTrackingOrigin =
                    g_PhotoPlayer->playerPosition;
            }

            if (g_PhotoPlayer->cameraTrackingMode !=
                PHOTO_PLAYER_CAMERA_TRACKING_FREE)
            {
                camera->viewfinderPosition =
                    (camera->trackingGoal - camera->viewfinderPosition) *
                        PHOTO_TRACKING_POSITION_EASE +
                    camera->viewfinderPosition;
                Float3 angleDelta =
                    camera->viewfinderPosition -
                    g_PhotoPlayer->playerPosition;
                camera->trackingAngle = atan2f(angleDelta.y, angleDelta.x);
            }
            // The target branches on movement in free mode, but both paths ease identically.
            else if (g_PhotoPlayer->movementState !=
                     PHOTO_PLAYER_DIRECTION_NONE)
            {
                camera->viewfinderPosition =
                    (camera->trackingGoal - camera->viewfinderPosition) *
                        PHOTO_TRACKING_POSITION_EASE +
                    camera->viewfinderPosition;
            }
            else
            {
                camera->viewfinderPosition =
                    (camera->trackingGoal - camera->viewfinderPosition) *
                        PHOTO_TRACKING_POSITION_EASE +
                    camera->viewfinderPosition;
            }
        }
        else
        {
            camera->trackingGoal =
                g_PhotoPlayer->playerPosition;
            camera->viewfinderPosition =
                (camera->trackingGoal - camera->viewfinderPosition) * PHOTO_TRACKING_POSITION_EASE +
                camera->viewfinderPosition;
        }

        if (camera->viewfinderPosition.x < -PHOTO_CAMERA_VIEWFINDER_X_LIMIT)
            camera->viewfinderPosition.x = -PHOTO_CAMERA_VIEWFINDER_X_LIMIT;
        else if (camera->viewfinderPosition.x > PHOTO_CAMERA_VIEWFINDER_X_LIMIT)
            camera->viewfinderPosition.x = PHOTO_CAMERA_VIEWFINDER_X_LIMIT;
        if (camera->viewfinderPosition.y < PHOTO_CAMERA_VIEWFINDER_MIN_Y)
            camera->viewfinderPosition.y = PHOTO_CAMERA_VIEWFINDER_MIN_Y;
        else if (camera->viewfinderPosition.y > PHOTO_CAMERA_VIEWFINDER_MAX_Y)
            camera->viewfinderPosition.y = PHOTO_CAMERA_VIEWFINDER_MAX_Y;

updateCharge:
        camera->UpdateCharge();
        if (camera->cameraAgeTimer >= PHOTO_CAMERA_READY_FRAMES)
        {
            if (camera->charge >= 1.0f)
            {
                if (camera->chargeUiState !=
                    PHOTO_CAMERA_CHARGE_UI_FULL)
                {
                    if (g_ActivePhotoGameTask->photoSoundSuppressed == 0)
                    {
                        PhotoSoundPlayer()->PlaySoundByIdx(
                            SOUND_CHARGE_FULL, 0);
                    }
                    if (ReadStoredPhotoVmId(&camera->vmIds[PHOTO_CAMERA_VM_BELOW_FULL_CHARGE]))
                    {
                        g_AnmManager->MarkVmForDeletion(camera->vmIds[PHOTO_CAMERA_VM_BELOW_FULL_CHARGE]);
                        PhotoCameraClearVmId(&camera->vmIds[PHOTO_CAMERA_VM_BELOW_FULL_CHARGE]);
                    }
                    if (PhotoCameraVmIdIsZero(&camera->vmIds[PHOTO_CAMERA_VM_FULL_CHARGE]))
                    {
                        camera->vmIds[PHOTO_CAMERA_VM_FULL_CHARGE] =
                            g_PhotoStage->anm->CreateVm(
                                PHOTO_ANM_SCRIPT_FULL_CHARGE, ANM_DRAW_LAYER_BEFORE_LOW_BACKGROUND);
                    }
                    camera->vmIds[PHOTO_CAMERA_VM_TRACKING_FRAME].SetInterrupt(PHOTO_TRACKING_FULL_CHARGE);
                    camera->vmIds[PHOTO_CAMERA_VM_TRACKING_COMPANION].SetInterrupt(PHOTO_TRACKING_FULL_CHARGE);
                    camera->chargeUiState = PHOTO_CAMERA_CHARGE_UI_FULL;
                    camera->viewfinderVms[PHOTO_CAMERA_GLYPH_HUNDREDS].pendingInterrupt = PHOTO_CHARGE_GLYPH_FULL;
                    camera->viewfinderVms[PHOTO_CAMERA_GLYPH_TENS].pendingInterrupt = PHOTO_CHARGE_GLYPH_FULL;
                    camera->viewfinderVms[PHOTO_CAMERA_GLYPH_ONES].pendingInterrupt = PHOTO_CHARGE_GLYPH_FULL;
                    camera->viewfinderVms[PHOTO_CAMERA_GLYPH_SUFFIX].pendingInterrupt = PHOTO_CHARGE_GLYPH_FULL;
                }
                camera->viewfinderSize.x = PHOTO_VIEWFINDER_FULL_WIDTH;
                camera->viewfinderSize.y = PHOTO_VIEWFINDER_FULL_HEIGHT;
                camera->viewfinderSize.z = 0.0f;
                if (camera->CountPhotoTargets(NULL, NULL) != 0)
                {
                    AnmVm *frameVm = camera->vmIds[PHOTO_CAMERA_VM_TRACKING_FRAME].GetVm();
                    // Red while a target is in the frame.
                    SetPhotoVmColor(frameVm, 0xff, 0x20, 0x20);
                }
                else
                {
                    AnmVm *frameVm = camera->vmIds[PHOTO_CAMERA_VM_TRACKING_FRAME].GetVm();
                    SetPhotoVmColor(frameVm, 0xff, 0xff, 0xff);
                }
            }
            else
            {
                if (camera->chargeUiState !=
                    PHOTO_CAMERA_CHARGE_UI_BELOW_FULL)
                {
                    if (ReadStoredPhotoVmId(&camera->vmIds[PHOTO_CAMERA_VM_FULL_CHARGE]))
                    {
                        g_AnmManager->MarkVmForDeletion(camera->vmIds[PHOTO_CAMERA_VM_FULL_CHARGE]);
                        PhotoCameraClearVmId(&camera->vmIds[PHOTO_CAMERA_VM_FULL_CHARGE]);
                    }
                    if (PhotoCameraVmIdIsZero(&camera->vmIds[PHOTO_CAMERA_VM_BELOW_FULL_CHARGE]))
                    {
                        camera->vmIds[PHOTO_CAMERA_VM_BELOW_FULL_CHARGE] =
                            g_PhotoStage->anm->CreateVm(
                                PHOTO_ANM_SCRIPT_BELOW_FULL_CHARGE, ANM_DRAW_LAYER_BEFORE_LOW_BACKGROUND);
                    }
                    g_AnmManager->SetInterrupt(camera->vmIds[PHOTO_CAMERA_VM_TRACKING_FRAME], PHOTO_TRACKING_BELOW_FULL_CHARGE);
                    g_AnmManager->SetInterrupt(camera->vmIds[PHOTO_CAMERA_VM_TRACKING_COMPANION], PHOTO_TRACKING_BELOW_FULL_CHARGE);
                    camera->chargeUiState = PHOTO_CAMERA_CHARGE_UI_BELOW_FULL;
                    camera->viewfinderVms[PHOTO_CAMERA_GLYPH_HUNDREDS].pendingInterrupt = PHOTO_CHARGE_GLYPH_BELOW_FULL;
                    camera->viewfinderVms[PHOTO_CAMERA_GLYPH_TENS].pendingInterrupt = PHOTO_CHARGE_GLYPH_BELOW_FULL;
                    camera->viewfinderVms[PHOTO_CAMERA_GLYPH_ONES].pendingInterrupt = PHOTO_CHARGE_GLYPH_BELOW_FULL;
                    camera->viewfinderVms[PHOTO_CAMERA_GLYPH_SUFFIX].pendingInterrupt = PHOTO_CHARGE_GLYPH_BELOW_FULL;
                    AnmVm *frameVm = camera->vmIds[PHOTO_CAMERA_VM_TRACKING_FRAME].GetVm();
                    SetPhotoVmColor(frameVm, 0xff, 0xff, 0xff);
                }
            }
        }

        if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.pressed, TH_BUTTON_PHOTO) != 0)
            camera->captureRequested = 1;
        else if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_PHOTO) == 0)
            camera->captureRequested = 0;
        else if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_AIM) != 0 &&
                 PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_PHOTO) != 0)
            camera->captureRequested = 1;

        if (camera->focused == 0 &&
            camera->charge >= 1.0f &&
            PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_PHOTO) != 0 &&
            PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_AIM) == 0 &&
            camera->captureRequested != 0 &&
            (camera->aimReleasedFrames > PHOTO_AIM_RELEASE_FRAMES ||
             PhotoInputMask(g_ControllerInputSlots[0].replayHistory.pressed, TH_BUTTON_PHOTO) != 0))
        {
            camera->BeginCapture();
            camera->targetFrameActive = 1;
            goto cameraActive;
        }
        goto finish;

    case PHOTO_CAMERA_CHARGING:
        camera->UpdateViewfinder();
        if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_PHOTO) == 0)
        {
            camera->TakePhoto();
            break;
        }
        if (camera->modeTimer >= PHOTO_CHARGE_DRAIN_DELAY)
        {
            camera->charge -= 1.0f / PHOTO_CHARGE_DRAIN_FRAMES;
        }
        if (camera->charge <= 0.0f)
        {
            camera->CancelCapture();
            break;
        }
        if (g_ActivePhotoGameTask->photoSoundSuppressed != 0)
        {
            PhotoSoundPlayer()->StopSoundByIdx(SOUND_CAMERA_FOCUS);
        }

cameraActive:
        {
            f32 targetAngle =
                g_PhotoPlayer->AngleToPoint(&camera->viewfinderPosition);
            targetAngle += PHOTO_AIM_SECTOR_ANGLE / 2.0f;
            if (targetAngle < 0.0f)
                targetAngle += ZUN_2PI;
            i32 angleSector = (i32)(targetAngle / PHOTO_AIM_SECTOR_ANGLE);
            g_PhotoPlayer->effectAnm->SetAndExecuteScriptIdx(
                &g_PhotoPlayer->effectVm,
                PHOTO_PLAYER_SCRIPT_AIM_CAMERA);
            g_PhotoPlayer->effectAnm->SetSprite(
                &g_PhotoPlayer->effectVm,
                angleSector + PHOTO_PLAYER_SPRITE_AIM_POSITIVE_X);

            if (camera->CountPhotoTargets(NULL, NULL) != 0)
            {
                if (camera->targetSoundPlayed == 0)
                {
                    if (g_ActivePhotoGameTask->photoSoundSuppressed == 0)
                        PhotoSoundPlayer()->PlaySoundByIdx(
                            SOUND_TARGET_ACQUIRED, 0);
                    camera->targetSoundPlayed = 1;
                }
                if (camera->targetFrameActive == 0)
                {
                    AnmVm *frameVm = camera->vmIds[PHOTO_CAMERA_VM_TRACKING_FRAME].GetVm();
                    SetPhotoVmColor(frameVm, 0xff, 0x20, 0x20);
                    g_AnmManager->SetInterrupt(camera->vmIds[PHOTO_CAMERA_VM_BOTTOM_LEFT], PHOTO_TARGET_ACQUIRED);
                    g_AnmManager->SetInterrupt(camera->vmIds[PHOTO_CAMERA_VM_TOP_LEFT], PHOTO_TARGET_ACQUIRED);
                    g_AnmManager->SetInterrupt(camera->vmIds[PHOTO_CAMERA_VM_TOP_RIGHT], PHOTO_TARGET_ACQUIRED);
                    g_AnmManager->SetInterrupt(camera->vmIds[PHOTO_CAMERA_VM_BOTTOM_RIGHT], PHOTO_TARGET_ACQUIRED);
                    g_AnmManager->SetInterrupt(camera->vmIds[PHOTO_CAMERA_VM_CENTER], PHOTO_TARGET_ACQUIRED);
                    camera->targetFrameActive = 1;
                }
            }
            else
            {
                camera->targetSoundPlayed = 0;
                if (camera->targetFrameActive != 0)
                {
                    AnmVm *frameVm = camera->vmIds[PHOTO_CAMERA_VM_TRACKING_FRAME].GetVm();
                    SetPhotoVmColor(frameVm, 0xff, 0xff, 0xff);
                    g_AnmManager->SetInterrupt(camera->vmIds[PHOTO_CAMERA_VM_BOTTOM_LEFT], PHOTO_TARGET_LOST);
                    g_AnmManager->SetInterrupt(camera->vmIds[PHOTO_CAMERA_VM_TOP_LEFT], PHOTO_TARGET_LOST);
                    g_AnmManager->SetInterrupt(camera->vmIds[PHOTO_CAMERA_VM_TOP_RIGHT], PHOTO_TARGET_LOST);
                    g_AnmManager->SetInterrupt(camera->vmIds[PHOTO_CAMERA_VM_BOTTOM_RIGHT], PHOTO_TARGET_LOST);
                    g_AnmManager->SetInterrupt(camera->vmIds[PHOTO_CAMERA_VM_CENTER], PHOTO_TARGET_LOST);
                    camera->targetFrameActive = 0;
                }
            }

            g_Background->SetPhotoArea(
                &camera->viewfinderPosition, &camera->viewfinderSize);
            if (camera->charge >= PHOTO_SLOWMO_CHARGE)
            {
                g_AnmGameSpeed = PHOTO_SLOWMO_MIN_SPEED;
                PhotoCameraSetPhotoBlendColor(PHOTO_SLOWMO_MIX_COLOR);
            }
            else
            {
                f32 slowRate = (PHOTO_SLOWMO_CHARGE - camera->charge) / PHOTO_SLOWMO_CHARGE;
                g_AnmGameSpeed = slowRate * (1.0f - PHOTO_SLOWMO_MIN_SPEED) + PHOTO_SLOWMO_MIN_SPEED;
                ZunColor captureColor;
                // Overwritten by the next line, as in the target.
                captureColor.r = (u8)(32.0f * slowRate) + 0x60;
                captureColor.r =
                    (u8)(PHOTO_SLOWMO_TINT_RANGE * slowRate) + PHOTO_SLOWMO_TINT_BASE;
                captureColor.g =
                    (u8)(PHOTO_SLOWMO_TINT_RANGE * slowRate) + PHOTO_SLOWMO_TINT_BASE;
                captureColor.b =
                    (u8)(PHOTO_SLOWMO_TINT_RANGE * slowRate) + PHOTO_SLOWMO_TINT_BASE;
                PhotoCameraSetPhotoBlendColor(captureColor.color);
            }
        }
        goto finish;

    case PHOTO_CAMERA_CAPTURED:
    {
        if (PhotoTimerAdvancedTo(&camera->modeTimer, PHOTO_VERDICT_FRAME) != 0)
        {
            if (g_PhotoPlayer->movementState ==
                    PHOTO_PLAYER_DIRECTION_NONE ||
                g_PhotoPlayer->movementState ==
                    PHOTO_PLAYER_DIRECTION_UP ||
                g_PhotoPlayer->movementState ==
                    PHOTO_PLAYER_DIRECTION_DOWN)
            {
                g_PhotoPlayer->effectAnm->InitializeVm(
                    &g_PhotoPlayer->effectVm,
                    PHOTO_PLAYER_SCRIPT_IDLE);
            }
            if (camera->scoringTargetPhotographed != 0)
            {
                if (g_ActivePhotoGameTask->photoSoundSuppressed == 0)
                {
                    PhotoSoundPlayer()->PlaySoundPositionedByIdx(
                        SOUND_PHOTO_ACCEPTED,
                        camera->viewfinderPosition.x);
                }
                Float3 effectPosition;
                g_AnmManager->SetPosition(
                    g_PhotoStage->anm->CreateVm(
                        PHOTO_ANM_SCRIPT_PHOTO_ACCEPTED, ANM_DRAW_LAYER_BEFORE_LOW_BACKGROUND),
                    PhotoToScreen(
                        &effectPosition,
                        &g_PhotoPlayer->playerPosition));
            }
            else
            {
                if (g_ActivePhotoGameTask->photoSoundSuppressed == 0)
                {
                    PhotoSoundPlayer()->PlaySoundPositionedByIdx(
                        SOUND_INVALID,
                        camera->viewfinderPosition.x);
                }
                Float3 effectPosition;
                g_AnmManager->SetPosition(
                    g_PhotoStage->anm->CreateVm(
                        PHOTO_ANM_SCRIPT_PHOTO_REJECTED, ANM_DRAW_LAYER_BEFORE_LOW_BACKGROUND),
                    PhotoToScreen(
                        &effectPosition,
                        &g_PhotoPlayer->playerPosition));
            }
        }
        if (camera->modeTimer >= PHOTO_CAPTURED_FRAMES)
        {
            camera->mode = PHOTO_CAMERA_RECOVERING;
            ResetPhotoCameraModeTimer(&camera->modeTimer);
        }
        break;
    }

    case PHOTO_CAMERA_RECOVERING:
        if (camera->modeTimer >= PHOTO_RECOVERY_FRAMES)
        {
            camera->mode = PHOTO_CAMERA_TRACKING;
        }
        goto updateCharge;

    case PHOTO_CAMERA_DISABLED:
        camera->charge = 0.0f;
        if (ReadStoredPhotoVmId(&camera->vmIds[PHOTO_CAMERA_VM_TRACKING_FRAME]))
        {
            g_AnmManager->SetInterrupt(camera->vmIds[PHOTO_CAMERA_VM_TRACKING_FRAME], PHOTO_TRACKING_DISMISS);
            g_AnmManager->SetInterrupt(camera->vmIds[PHOTO_CAMERA_VM_TRACKING_COMPANION], PHOTO_TRACKING_DISMISS);
            camera->vmIds[PHOTO_CAMERA_VM_TRACKING_FRAME].value = PreservePhotoId(0);
            camera->vmIds[PHOTO_CAMERA_VM_TRACKING_COMPANION].value = PreservePhotoId(0);
        }
        break;
    }
finish:
    Float3 screenPosition;
    g_AnmManager->SetPosition(
        camera->vmIds[PHOTO_CAMERA_VM_TRACKING_FRAME], PhotoToScreen(&screenPosition, &camera->viewfinderPosition));
    g_AnmManager->SetPosition(camera->vmIds[PHOTO_CAMERA_VM_TRACKING_COMPANION], &screenPosition);
    g_AnmManager->SetPosition(camera->vmIds[PHOTO_CAMERA_VM_FULL_CHARGE], &screenPosition);
    g_AnmManager->SetPosition(camera->vmIds[PHOTO_CAMERA_VM_BELOW_FULL_CHARGE], &screenPosition);
    if (g_PhotoStage->firstCaptureFrame != 0)
    {
        g_AnmManager->SetInterrupt(camera->vmIds[PHOTO_CAMERA_VM_TRACKING_FRAME], PHOTO_TRACKING_FIRST_CAPTURE_FRAME);
        g_AnmManager->SetInterrupt(camera->vmIds[PHOTO_CAMERA_VM_TRACKING_COMPANION], PHOTO_TRACKING_FIRST_CAPTURE_FRAME);
        g_AnmManager->SetInterrupt(camera->vmIds[PHOTO_CAMERA_VM_FULL_CHARGE], PHOTO_CHARGE_MARKER_FIRST_CAPTURE_FRAME);
        g_AnmManager->SetInterrupt(camera->vmIds[PHOTO_CAMERA_VM_BELOW_FULL_CHARGE], PHOTO_CHARGE_MARKER_FIRST_CAPTURE_FRAME);
    }
    camera->viewfinderVms[PHOTO_CAMERA_GLYPH_HUNDREDS].positionOffset = screenPosition;
    camera->viewfinderVms[PHOTO_CAMERA_GLYPH_TENS].positionOffset = screenPosition;
    camera->viewfinderVms[PHOTO_CAMERA_GLYPH_ONES].positionOffset = screenPosition;
    camera->viewfinderVms[PHOTO_CAMERA_GLYPH_SUFFIX].positionOffset = screenPosition;

    {
        i32 chargeDisplay = (i32)(camera->charge * 100.0f);
        if (chargeDisplay / 100 != 0)
        {
            g_PhotoStage->anm->SetSprite(
                &camera->viewfinderVms[PHOTO_CAMERA_GLYPH_HUNDREDS],
                chargeDisplay / 100 + PHOTO_ANM_SPRITE_DIGIT_ZERO);
            camera->viewfinderVms[PHOTO_CAMERA_GLYPH_HUNDREDS].drawEnabled = 1;
        }
        else
        {
            camera->viewfinderVms[PHOTO_CAMERA_GLYPH_HUNDREDS].drawEnabled = 0;
        }
        if (chargeDisplay / 10 != 0)
        {
            g_PhotoStage->anm->SetSprite(
                &camera->viewfinderVms[PHOTO_CAMERA_GLYPH_TENS],
                chargeDisplay / 10 % 10 + PHOTO_ANM_SPRITE_DIGIT_ZERO);
            camera->viewfinderVms[PHOTO_CAMERA_GLYPH_TENS].drawEnabled = 1;
        }
        else
        {
            camera->viewfinderVms[PHOTO_CAMERA_GLYPH_TENS].drawEnabled = 0;
        }
        g_PhotoStage->anm->SetSprite(
            &camera->viewfinderVms[PHOTO_CAMERA_GLYPH_ONES],
            chargeDisplay % 10 + PHOTO_ANM_SPRITE_DIGIT_ZERO);
        camera->viewfinderVms[PHOTO_CAMERA_GLYPH_ONES].drawEnabled = 1;
        camera->viewfinderVms[PHOTO_CAMERA_GLYPH_SUFFIX].drawEnabled = 1;

    }

    AnmManager::ExecuteScript(&camera->viewfinderVms[PHOTO_CAMERA_GLYPH_HUNDREDS]);
    AnmManager::ExecuteScript(&camera->viewfinderVms[PHOTO_CAMERA_GLYPH_TENS]);
    AnmManager::ExecuteScript(&camera->viewfinderVms[PHOTO_CAMERA_GLYPH_ONES]);
    AnmManager::ExecuteScript(&camera->viewfinderVms[PHOTO_CAMERA_GLYPH_SUFFIX]);
    camera->modeTimer.Tick();
    camera->cameraAgeTimer.Tick();
}


} // namespace th095
