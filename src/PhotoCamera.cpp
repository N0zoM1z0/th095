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
    return position->x + 8.0f <= -PLAYFIELD_HALF_WIDTH ||
           position->x - 8.0f >= PLAYFIELD_HALF_WIDTH ||
           position->y + 8.0f <= 0.0f ||
           position->y - 8.0f >= PLAYFIELD_HEIGHT;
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
        return 1.5707964f;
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
    struct ViewfinderLocals
    {
        Float3 cornerPosition;
        Float3 screenPosition;
        AnmVm *centerVm;
        PhotoViewfinderDirection direction;
        f32 offsetX;
        f32 offsetY;
    } locals;

    locals.offsetX = 0.0f;
    locals.offsetY = 0.0f;

    if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_UP_LEFT) == TH_BUTTON_UP_LEFT)
    {
        locals.direction = PHOTO_DIRECTION_UP_LEFT;
    }
    else if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_DOWN_LEFT) == TH_BUTTON_DOWN_LEFT)
    {
        locals.direction = PHOTO_DIRECTION_DOWN_LEFT;
    }
    else if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_UP_RIGHT) == TH_BUTTON_UP_RIGHT)
    {
        locals.direction = PHOTO_DIRECTION_UP_RIGHT;
    }
    else if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_DOWN_RIGHT) == TH_BUTTON_DOWN_RIGHT)
    {
        locals.direction = PHOTO_DIRECTION_DOWN_RIGHT;
    }
    else if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_DOWN) != 0)
    {
        locals.direction = PHOTO_DIRECTION_DOWN;
    }
    else if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_UP) != 0)
    {
        locals.direction = PHOTO_DIRECTION_UP;
    }
    else if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_LEFT) != 0)
    {
        locals.direction = PHOTO_DIRECTION_LEFT;
    }
    else if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_RIGHT) != 0)
    {
        locals.direction = PHOTO_DIRECTION_RIGHT;
    }
    else
    {
        locals.direction = PHOTO_DIRECTION_NONE;
    }

    switch (locals.direction)
    {
    case PHOTO_DIRECTION_RIGHT:
        locals.offsetX = 3.3f;
        break;
    case PHOTO_DIRECTION_LEFT:
        locals.offsetX = -3.3f;
        break;
    case PHOTO_DIRECTION_UP:
        locals.offsetY = -3.3f;
        break;
    case PHOTO_DIRECTION_DOWN:
        locals.offsetY = 3.3f;
        break;
    case PHOTO_DIRECTION_UP_LEFT:
        locals.offsetX = -2.3334749f;
        locals.offsetY = locals.offsetX;
        break;
    case PHOTO_DIRECTION_DOWN_LEFT:
        locals.offsetY = 2.3334749f;
        locals.offsetX = -locals.offsetY;
        break;
    case PHOTO_DIRECTION_UP_RIGHT:
        locals.offsetX = 2.3334749f;
        locals.offsetY = -locals.offsetX;
        break;
    case PHOTO_DIRECTION_DOWN_RIGHT:
        locals.offsetX = 2.3334749f;
        locals.offsetY = locals.offsetX;
        break;
    }

    this->viewfinderPosition.x += locals.offsetX;
    this->viewfinderPosition.y += locals.offsetY;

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

    this->viewfinderSize.x = this->charge * 160.0f + 96.0f;
    this->viewfinderSize.y =
        (this->charge * 160.0f + 96.0f) * 0.75f;
    this->viewfinderSize.z = 0.0f;

    PhotoToScreen(&locals.screenPosition, &this->viewfinderPosition);
    locals.cornerPosition.z = 0.0f;
    locals.cornerPosition.x =
        locals.screenPosition.x - this->viewfinderSize.x / 2.0f;
    locals.cornerPosition.y =
        locals.screenPosition.y + this->viewfinderSize.y / 2.0f;
    g_AnmManager->SetPosition(this->vmIds[PHOTO_CAMERA_VM_BOTTOM_LEFT], &locals.cornerPosition);
    locals.cornerPosition.x =
        locals.screenPosition.x - this->viewfinderSize.x / 2.0f;
    locals.cornerPosition.y =
        locals.screenPosition.y - this->viewfinderSize.y / 2.0f;
    g_AnmManager->SetPosition(this->vmIds[PHOTO_CAMERA_VM_TOP_LEFT], &locals.cornerPosition);
    locals.cornerPosition.x =
        locals.screenPosition.x + this->viewfinderSize.x / 2.0f;
    locals.cornerPosition.y =
        locals.screenPosition.y - this->viewfinderSize.y / 2.0f;
    g_AnmManager->SetPosition(this->vmIds[PHOTO_CAMERA_VM_TOP_RIGHT], &locals.cornerPosition);
    locals.cornerPosition.x =
        locals.screenPosition.x + this->viewfinderSize.x / 2.0f;
    locals.cornerPosition.y =
        locals.screenPosition.y + this->viewfinderSize.y / 2.0f;
    g_AnmManager->SetPosition(this->vmIds[PHOTO_CAMERA_VM_BOTTOM_RIGHT], &locals.cornerPosition);

    locals.centerVm = g_AnmManager->GetVm(this->vmIds[PHOTO_CAMERA_VM_CENTER]);
    if (locals.centerVm != NULL)
    {
        locals.centerVm->scale.y = this->charge * 2.0f;
        locals.centerVm->scale.x = locals.centerVm->scale.y;
    }
    g_AnmManager->SetPosition(
        this->vmIds[PHOTO_CAMERA_VM_CENTER], PhotoToScreen(&locals.screenPosition, &this->viewfinderPosition));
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
        22.0f);
    scoreData.nearbyTargetCount += g_PhotoEffectManager->CountNearbyTargets(
        &g_PhotoPlayer->playerPosition, 22.0f);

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
    this->charge = 0.5f;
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
    struct PhotoScoreLocals
    {
        f32 viewfinderHalfWidth;
        f32 viewfinderHalfHeight;
        i32 rainbowIndex;
        i32 colorfulIndex;
        f32 bossRate;
        f32 closestDistance;
        i32 preservedNearbyTargets;
        PhotoBullet *firstBullet;
        i32 bulletScore;
        i32 colorCounts[PHOTO_COLOR_GROUP_COUNT];
        i32 colorPresenceCount;
        i32 totalScore;
    } locals;

    locals.preservedNearbyTargets = scoreData->nearbyTargetCount;
    memset(scoreData, 0, sizeof(*scoreData));
    scoreData->nearbyTargetCount = locals.preservedNearbyTargets;
    locals.totalScore = 0;
    locals.firstBullet = bulletTargets;
    scoreData->capturedBulletCount = 0;
    while (bulletTargets != NULL)
    {
        scoreData->capturedBulletCount++;
        if (bulletTargets->vm.loadedSprite == NULL ||
            bulletTargets->vm.loadedSprite->widthPx <= 8.0f)
        {
            locals.bulletScore = PHOTO_BULLET_SCORE_UP_TO_8PX;
        }
        else if (bulletTargets->vm.loadedSprite->widthPx <= 16.0f)
        {
            locals.bulletScore = PHOTO_BULLET_SCORE_UP_TO_16PX;
        }
        else if (bulletTargets->vm.loadedSprite->widthPx <= 32.0f)
        {
            locals.bulletScore = PHOTO_BULLET_SCORE_UP_TO_32PX;
        }
        else if (bulletTargets->vm.loadedSprite->widthPx <= 64.0f)
        {
            locals.bulletScore = PHOTO_BULLET_SCORE_UP_TO_64PX;
        }

        if (bulletTargets->speed >= PHOTO_FASTEST_BULLET_SPEED)
        {
            locals.bulletScore *= 4;
        }
        else if (bulletTargets->speed >= PHOTO_FAST_BULLET_SPEED)
        {
            locals.bulletScore += (i32)(
                (f32)locals.bulletScore * (bulletTargets->speed - PHOTO_FAST_BULLET_SPEED) *
                4.0f / 4.0f);
        }
        locals.bulletScore -= locals.bulletScore % 10;
        locals.totalScore += locals.bulletScore;
        bulletTargets = bulletTargets->nextCaptured;
    }

    locals.totalScore += runtimeTargets * PHOTO_LASER_SEGMENT_SCORE;
    locals.totalScore += stageTargets * PHOTO_STAGE_TARGET_SCORE;
    scoreData->baseScore = locals.totalScore;

    this->scoringTargetPhotographed =
        this->CountPhotoTargets(&locals.closestDistance, &locals.bossRate) != 0;
    scoreData->flagBits.enemyPhotographed = this->scoringTargetPhotographed;

    scoreData->enemyDistanceMultiplier =
        locals.closestDistance >= 96.0f
            ? 1.2f
            : (locals.closestDistance <= 8.0f
                   ? 2.0f
                   : 2.0f -
                         ((locals.closestDistance - 8.0f) / 88.0f) * 0.8f);

    scoreData->flagBits.bossRateApplied =
        locals.bossRate > 0.0f;
    scoreData->bossRateMultiplier =
        locals.bossRate >= 0.8f
            ? 1.5f
            : locals.bossRate * 0.3f / 0.8f + 1.2f;

    struct PhotoScoreBoundsLocals
    {
        Float3 *playerPosition;
        f32 playerHalfWidth;
        f32 playerHalfHeight;
        Float3 *viewfinderPosition;
    } bounds;
    locals.viewfinderHalfHeight = this->viewfinderSize.y;
    locals.viewfinderHalfWidth = this->viewfinderSize.x;
    bounds.viewfinderPosition = &this->viewfinderPosition;
    bounds.playerHalfHeight = 16.0f;
    bounds.playerHalfWidth = 16.0f;
    bounds.playerPosition =
        &g_PhotoPlayer->playerPosition;
    bounds.playerHalfWidth *= 0.5f;
    bounds.playerHalfHeight *= 0.5f;
    locals.viewfinderHalfWidth *= 0.5f;
    locals.viewfinderHalfHeight *= 0.5f;
    if ((bounds.playerPosition->x - bounds.playerHalfWidth >=
            bounds.viewfinderPosition->x - locals.viewfinderHalfWidth &&
        bounds.playerPosition->x + bounds.playerHalfWidth <=
            bounds.viewfinderPosition->x + locals.viewfinderHalfWidth &&
        bounds.playerPosition->y - bounds.playerHalfHeight >=
            bounds.viewfinderPosition->y - locals.viewfinderHalfHeight &&
        bounds.playerPosition->y + bounds.playerHalfHeight <=
            bounds.viewfinderPosition->y + locals.viewfinderHalfHeight) ? 1 : 0)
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
            locals.totalScore += PHOTO_BONUS_NO_BULLETS;
        }
    }
    else if ((scoreData->flagBits.selfPhotographed != 0))
    {
        if (scoreData->capturedBulletCount == 0)
        {
            scoreData->flagBits.noBullets = 1;
            locals.totalScore += PHOTO_BONUS_NO_BULLETS;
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

    bulletTargets = locals.firstBullet;
    locals.colorCounts[PHOTO_COLOR_GROUP_RED] = 0;
    locals.colorCounts[PHOTO_COLOR_GROUP_PURPLE] = 0;
    locals.colorCounts[PHOTO_COLOR_GROUP_BLUE] = 0;
    locals.colorCounts[PHOTO_COLOR_GROUP_CYAN] = 0;
    locals.colorCounts[PHOTO_COLOR_GROUP_GREEN] = 0;
    locals.colorCounts[PHOTO_COLOR_GROUP_YELLOW] = 0;
    locals.colorCounts[PHOTO_COLOR_GROUP_ORANGE] = 0;
    while (bulletTargets != NULL)
    {
        if (bulletTargets->bulletType <= PHOTO_LAST_COLORED_BULLET_TYPE)
        {
            if (bulletTargets->color == 1 || bulletTargets->color == 2)
                locals.colorCounts[PHOTO_COLOR_GROUP_RED]++;
            else if (bulletTargets->color == 3 || bulletTargets->color == 4)
                locals.colorCounts[PHOTO_COLOR_GROUP_PURPLE]++;
            else if (bulletTargets->color == 5 || bulletTargets->color == 6)
                locals.colorCounts[PHOTO_COLOR_GROUP_BLUE]++;
            else if (bulletTargets->color == 7 || bulletTargets->color == 8)
                locals.colorCounts[PHOTO_COLOR_GROUP_CYAN]++;
            else if (bulletTargets->color == 9 ||
                     bulletTargets->color == 10 ||
                     bulletTargets->color == 11)
                locals.colorCounts[PHOTO_COLOR_GROUP_GREEN]++;
            else if (bulletTargets->color == 12 || bulletTargets->color == 13)
                locals.colorCounts[PHOTO_COLOR_GROUP_YELLOW]++;
            else if (bulletTargets->color == 14)
                locals.colorCounts[PHOTO_COLOR_GROUP_ORANGE]++;
        }
        bulletTargets = bulletTargets->nextCaptured;
    }

    if (locals.colorCounts[PHOTO_COLOR_GROUP_RED] >= PHOTO_COLOR_SHOT_BULLETS)
    {
        scoreData->flagBits.red = 1;
        locals.totalScore += PHOTO_BONUS_COLOR_SHOT;
    }
    if (locals.colorCounts[PHOTO_COLOR_GROUP_PURPLE] >= PHOTO_COLOR_SHOT_BULLETS)
    {
        scoreData->flagBits.purple = 1;
        locals.totalScore += PHOTO_BONUS_COLOR_SHOT;
    }
    if (locals.colorCounts[PHOTO_COLOR_GROUP_BLUE] >= PHOTO_COLOR_SHOT_BULLETS)
    {
        scoreData->flagBits.blue = 1;
        locals.totalScore += PHOTO_BONUS_COLOR_SHOT;
    }
    if (locals.colorCounts[PHOTO_COLOR_GROUP_CYAN] >= PHOTO_COLOR_SHOT_BULLETS)
    {
        scoreData->flagBits.cyan = 1;
        locals.totalScore += PHOTO_BONUS_COLOR_SHOT;
    }
    if (locals.colorCounts[PHOTO_COLOR_GROUP_GREEN] >= PHOTO_COLOR_SHOT_BULLETS)
    {
        scoreData->flagBits.green = 1;
        locals.totalScore += PHOTO_BONUS_COLOR_SHOT;
    }
    if (locals.colorCounts[PHOTO_COLOR_GROUP_YELLOW] >= PHOTO_COLOR_SHOT_BULLETS)
    {
        scoreData->flagBits.yellow = 1;
        locals.totalScore += PHOTO_BONUS_COLOR_SHOT;
    }
    if (locals.colorCounts[PHOTO_COLOR_GROUP_ORANGE] >= PHOTO_COLOR_SHOT_BULLETS)
    {
        scoreData->flagBits.orange = 1;
        locals.totalScore += PHOTO_BONUS_COLOR_SHOT;
    }

    locals.colorPresenceCount = 0;
    for (locals.colorfulIndex = 0; locals.colorfulIndex < PHOTO_COLOR_GROUP_COUNT;
         locals.colorfulIndex++)
    {
        if (locals.colorCounts[locals.colorfulIndex] >= PHOTO_COLORFUL_GROUP_BULLETS)
            locals.colorPresenceCount++;
    }
    if (locals.colorPresenceCount >= PHOTO_COLORFUL_GROUPS)
    {
        scoreData->flagBits.colorful = 1;
        locals.totalScore += PHOTO_BONUS_COLORFUL_SHOT;
    }

    locals.colorPresenceCount = 0;
    for (locals.rainbowIndex = 0; locals.rainbowIndex < PHOTO_COLOR_GROUP_COUNT;
         locals.rainbowIndex++)
    {
        if (locals.colorCounts[locals.rainbowIndex] >= 1)
            locals.colorPresenceCount++;
    }
    if (locals.colorPresenceCount >= PHOTO_COLOR_GROUP_COUNT)
    {
        scoreData->flagBits.rainbow = 1;
        locals.totalScore += PHOTO_BONUS_RAINBOW_SHOT;
    }

    if ((scoreData->flagBits.enemyPhotographed != 0) &&
        (scoreData->flagBits.selfPhotographed != 0))
    {
        scoreData->flagBits.twoShot = 1;
        locals.totalScore = (i32)(
            (f32)locals.totalScore *
            scoreData->enemyDistanceMultiplier * PHOTO_TWO_SHOT_MULTIPLIER * PHOTO_SELF_SHOT_MULTIPLIER);
    }
    else if ((scoreData->flagBits.enemyPhotographed != 0))
    {
        locals.totalScore = (i32)((f32)locals.totalScore *
            scoreData->enemyDistanceMultiplier);
    }
    else if ((scoreData->flagBits.selfPhotographed != 0))
    {
        locals.totalScore = (i32)((f32)locals.totalScore * PHOTO_SELF_SHOT_MULTIPLIER);
    }
    if ((scoreData->flagBits.bossRateApplied != 0))
    {
        locals.totalScore = (i32)((f32)locals.totalScore *
            scoreData->bossRateMultiplier);
    }
    locals.totalScore =
        (i32)((f32)locals.totalScore * g_PhotoStage->scoreMultiplier);
    scoreData->finalScore = locals.totalScore - locals.totalScore % 10;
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
    nearestDistance = 999.0f * 999.0f; // No target in the viewfinder yet.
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
                    8.0f, 8.0f, &this->viewfinderPosition,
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
    struct ChargeLocals
    {
        f32 timerValue;
        f32 timerComparison;
        ZunTimer *timer;
        AnmVmIdStorage effect;
    } locals;

    if (this->focused == 0)
    {
        if (this->charge < 1.0f)
        {
            if (PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_PHOTO) != 0 &&
                PhotoInputMask(g_ControllerInputSlots[0].replayHistory.current, TH_BUTTON_AIM) != 0)
            {
                this->focusChargeFrames++;
                if (this->focusChargeFrames >= 5)
                {
                    this->focused = 1;
                    if (g_ActivePhotoGameTask->photoSoundSuppressed == 0)
                    {
                        PhotoSoundPlayer()->PlaySoundByIdx(
                            SOUND_FOCUS_CHARGE, 0);
                    }
                    locals.timer = &this->chargeTimer;
                    locals.timer->current = 0;
                    locals.timer->subFrame = 0.0f;
                    locals.timer->previous = ZUN_TIMER_NO_PREVIOUS;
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
            locals.timerComparison = this->chargeTimer.subFrame;
            this->charge +=
                locals.timerComparison < 60.0f
                    ? ((locals.timerValue = this->chargeTimer.subFrame),
                       ((locals.timerValue * 1.0f / 800.0f) / 60.0f +
                        0.000625f) * g_AnmGameSpeed)
                    : 0.001875f * g_AnmGameSpeed;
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
        if (this->focusChargeFrames > 60 ||
            PhotoTimerAdvancedOnEvenFrame(&this->cameraAgeTimer))
        {
            TH095_PHOTO_BULLET_SPAWN_WORLD(
                g_PhotoBulletManager->bulletAnm, &locals.effect,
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
                this->focusChargeFrames < 70
                    ? (((f32)this->focusChargeFrames * 3.0f / 800.0f) / 70.0f +
                       0.00125f) * g_AnmGameSpeed
                    : 0.005f * g_AnmGameSpeed;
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

static __forceinline void PhotoCameraModeTimerResetPhase(ZunTimer *timer)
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
                        camera->trackingRadius = playerDistance + 2.0f;
                    }
                    else if (playerDistance > bossDistance)
                    {
                        camera->trackingRadius = playerDistance - 2.0f;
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
                    if (playerDelta.y * playerDelta.y + playerDelta.x * playerDelta.x < 0.1f)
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
                    camera->trackingAngle += targetAngle * 0.04f;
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
                        0.4f +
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
                        0.4f +
                    camera->viewfinderPosition;
            }
            else
            {
                camera->viewfinderPosition =
                    (camera->trackingGoal - camera->viewfinderPosition) *
                        0.4f +
                    camera->viewfinderPosition;
            }
        }
        else
        {
            camera->trackingGoal =
                g_PhotoPlayer->playerPosition;
            camera->viewfinderPosition =
                (camera->trackingGoal - camera->viewfinderPosition) * 0.4f +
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
        if (camera->cameraAgeTimer >= 60)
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
                camera->viewfinderSize.x = 256.0f;
                camera->viewfinderSize.y = 192.0f;
                camera->viewfinderSize.z = 0.0f;
                if (camera->CountPhotoTargets(NULL, NULL) != 0)
                {
                    AnmVm *frameVm = camera->vmIds[PHOTO_CAMERA_VM_TRACKING_FRAME].GetVm();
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
            (camera->aimReleasedFrames > 4 ||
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
        if (camera->modeTimer >= 4)
        {
            camera->charge -= 1.0f / 42.0f;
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
            targetAngle += 0.3926991f;
            if (targetAngle < 0.0f)
                targetAngle += 6.2831855f;
            i32 angleSector = (i32)(targetAngle / 0.7853982f);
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
            if (camera->charge >= 0.35f)
            {
                g_AnmGameSpeed = 0.25f;
                PhotoCameraSetPhotoBlendColor(0x60404040);
            }
            else
            {
                f32 slowRate = (0.35f - camera->charge) / 0.35f;
                g_AnmGameSpeed = slowRate * 0.75f + 0.25f;
                ZunColor captureColor;
                captureColor.r = (u8)(32.0f * slowRate) + 0x60;
                captureColor.r = (u8)(64.0f * slowRate) + 0x40;
                captureColor.g = (u8)(64.0f * slowRate) + 0x40;
                captureColor.b = (u8)(64.0f * slowRate) + 0x40;
                PhotoCameraSetPhotoBlendColor(captureColor.color);
            }
        }
        goto finish;

    case PHOTO_CAMERA_CAPTURED:
    {
        if (PhotoTimerAdvancedTo(&camera->modeTimer, 20) != 0)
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
        if (camera->modeTimer >= 60)
        {
            camera->mode = PHOTO_CAMERA_RECOVERING;
            PhotoCameraModeTimerResetPhase(&camera->modeTimer);
        }
        break;
    }

    case PHOTO_CAMERA_RECOVERING:
        if (camera->modeTimer >= 20)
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
