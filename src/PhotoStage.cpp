#include "Playfield.hpp"
#include "PhotoStage.hpp"
#include "AnmDrawLayer.hpp"
#include "AnmResourceSlot.hpp"
#include "PhotoAnmScript.hpp"
#include "PhotoAnmComparisonEmission.hpp"
#include "PhotoCardInfo.hpp"
#include "PhotoFront.hpp"
#include "PhotoFrontAnmScript.hpp"
#include "PhotoEffectRuntime.hpp"
#include "PhotoBulletManager.hpp"
#include "SceneData.hpp"
#include "ScoreData.hpp"
#include "PhotoGamePlayer.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoGameTask.hpp"
#include "FrontEndLocalTime.hpp"
#include "ScreenEffect.hpp"
#include "ZunMath.hpp"

#include <stdlib.h>
#include <string.h>

namespace th095
{

enum PhotoStageCaptureFrame
{
    PHOTO_CAPTURE_BEGIN_FRAME = 0,
    PHOTO_CAPTURE_TEXTURE_FRAME = 1,
    PHOTO_CAPTURE_SCORE_FRAME = 2,
    PHOTO_CAPTURE_ENTRY_INTERRUPT_FRAME = 10,
    PHOTO_CAPTURE_FINISH_FRAME = 35
};

// Score breakdown panel, in pixels from the photo position.
#define PHOTO_SCORE_DIGIT_ADVANCE 9.0f
#define PHOTO_SCORE_VALUE_COLUMN_X 90.0f
#define PHOTO_SCORE_MULTIPLIER_COLUMN_X 99.0f
#define PHOTO_SCORE_HEADER_HEIGHT 16.0f
#define PHOTO_SCORE_ROW_HEIGHT 12.0f
// The breakdown dims while Aya is above this margin under it, on the same side.
#define PHOTO_SCORE_PANEL_PASS_MARGIN 32.0f
#define PHOTO_SCORE_PANEL_SIDE_X 320.0f

// The numbered photos pile up in one column on each side of the screen.
#define PHOTO_ALBUM_LEFT_X 64.0f
#define PHOTO_ALBUM_RIGHT_X 576.0f
#define PHOTO_ALBUM_ROW_SPACING 80.0f
#define PHOTO_ALBUM_STAR_BOTTOM_Y 400.0f
#define PHOTO_ALBUM_PHOTO_BOTTOM_Y 440.0f
// The captured star sits above a filed photo, as a fraction of its height.
#define PHOTO_ALBUM_STAR_RAISE_RATE 0.4f
#define PHOTO_ALBUM_GLINT_RAISE 6.0f

// A fresh photo appears on the side away from Aya.
#define PHOTO_PRESENT_LEFT_X 160.0f
#define PHOTO_PRESENT_RIGHT_X 352.0f
#define PHOTO_PRESENT_Y 80.0f

#define PHOTO_CAPTURE_TEXTURE_SIZE 256.0f
#define PHOTO_SHUTTER_FLASH_COLOR 0xc0ffafcf

enum
{
    PHOTO_ALBUM_ROWS = 5,
    PHOTO_CAPTURE_BORDER = 3,
    PHOTO_CAPTURE_BORDER_BOTH_SIDES = PHOTO_CAPTURE_BORDER * 2,
    PHOTO_CAPTURE_BORDER_BYTE = 0xff, // White in every texture format.
    PHOTO_CAPTURE_BYTES_32BPP = 4,
    PHOTO_BLANK_CAPTURE_WIDTH = 64,
    PHOTO_BLANK_CAPTURE_HEIGHT = 48,
    PHOTO_SHUTTER_FLASH_FRAMES = 15,
    PHOTO_SCORE_ROW_FADE_FRAMES = 16,
    PHOTO_SCORE_ROW_DIMMED_ALPHA = 0x20,
    PHOTO_SCORE_ROW_OPAQUE_ALPHA = 0xff,
};





Float3 *__fastcall PhotoToScreen(Float3 *output, const Float3 *position);

static inline SceneScoreRecord *GetPhotoStageScoreEntry(i32 index)
{
    return &g_ResultSaveData->scoreEntries[index];
}

static inline ResultBestShotRecord *GetPhotoStageBestShotRecord(i32 index)
{
    return &g_ResultSaveData->bestShotRecords[index];
}

static __forceinline void ClearPhotoStageGlobalCaptureActive(
    PhotoGameTask *state)
{
    state->captureActive = 0;
}

static __forceinline void ClearPhotoStageGlobalCapturedPhotoActive(
    PhotoGameTask *state)
{
    state->capturedPhotoActive = 0;
}

static __forceinline void SetPhotoStageGlobalCapturedPhotoActive(
    PhotoGameTask *state)
{
    state->capturedPhotoActive = 1;
}

// photo.anm script 0x23 waits on intVar0 before starting the row animation.
// It clears counterVar1 when the final fade takes over from player proximity.
enum { PHOTO_SCORE_ROW_DELAY_STEP = 4 };

enum PhotoScoreRowAlphaTracking
{
    PHOTO_SCORE_ROW_ALPHA_TRACKING_OFF = 0,
    PHOTO_SCORE_ROW_ALPHA_TRACKING_ON = 1,
};

void __fastcall InitializePhotoStageDisplayVm(
    AnmVm *vm, const Float3 *position, i32 spriteIndex, i32 rowDelay)
{
    g_PhotoStage->anm->InitializeVm(vm, PHOTO_ANM_SCRIPT_SCORE_BREAKDOWN);
    g_PhotoStage->anm->SetSprite(vm, spriteIndex);
    vm->positionOffset = *position;
    vm->intVar0 = rowDelay;
    vm->counterVar1 = PHOTO_SCORE_ROW_ALPHA_TRACKING_ON;
}

static inline u32 GetPhotoStagePixelCount(u32 width, u32 height)
{
    return width * height;
}

#define ADD_PHOTO_STAGE_DISPLAY_VM(spriteIndex)                              \
    {                                                                        \
        InitializePhotoStageDisplayVm(                                      \
            &g_PhotoStage->displayVms[displayedVmCount++],                \
            &displayPosition, (spriteIndex), displayRowDelay);               \
    }

#define ADD_PHOTO_STAGE_SCORE_ROW(labelSprite, value)                       \
    ADD_PHOTO_STAGE_DISPLAY_VM(labelSprite);                                 \
    displayPosition.x += PHOTO_SCORE_VALUE_COLUMN_X;        \
    if ((value) >= 1000)                                                     \
    {                                                                        \
        ADD_PHOTO_STAGE_DISPLAY_VM(((value) / 1000) % 10 + PHOTO_ANM_SPRITE_DIGIT_ZERO); \
    }                                                                        \
    displayPosition.x += PHOTO_SCORE_DIGIT_ADVANCE;                          \
    if ((value) >= 100)                                                      \
    {                                                                        \
        ADD_PHOTO_STAGE_DISPLAY_VM(((value) / 100) % 10 + PHOTO_ANM_SPRITE_DIGIT_ZERO); \
    }                                                                        \
    displayPosition.x += PHOTO_SCORE_DIGIT_ADVANCE;                          \
    if ((value) >= 10)                                                       \
    {                                                                        \
        ADD_PHOTO_STAGE_DISPLAY_VM(((value) / 10) % 10 + PHOTO_ANM_SPRITE_DIGIT_ZERO); \
    }                                                                        \
    displayPosition.x += PHOTO_SCORE_DIGIT_ADVANCE;                          \
    ADD_PHOTO_STAGE_DISPLAY_VM((value) % 10 + PHOTO_ANM_SPRITE_DIGIT_ZERO);   \
    displayPosition.x = photoPositionCopy.x;                               \
    displayRowDelay += PHOTO_SCORE_ROW_DELAY_STEP;                           \
    displayPosition.y += PHOTO_SCORE_ROW_HEIGHT

void PhotoStageSlot::Build(
    i32 score, Float3 *photoPosition, Float3 *entryPosition,
    const PhotoScoreBreakdown *scoreData)
{
    Float3 displayPosition = *photoPosition;
    Float3 digitCoords;
    Float3 photoPositionCopy = displayPosition;
    this->score = score;
    if (scoreData != NULL)
    {
        this->scoreBreakdown = *scoreData;
    }

    if (entryPosition != NULL)
    {
        digitCoords = *entryPosition;
        i32 digit = score / 100000;
        i32 leadingDigitVisible;

        leadingDigitVisible = 0;
        if (digit != 0)
        {
            g_PhotoStage->anm->InitializeVm(&this->overlayVms[0], PHOTO_ANM_SCRIPT_CAPTURE_SCORE_DIGIT);
            g_PhotoStage->anm->SetSprite(
                &this->overlayVms[0], digit + PHOTO_ANM_SPRITE_DIGIT_ZERO);
            leadingDigitVisible = 1;
        }
        this->overlayVms[0].positionOffset = digitCoords;
        digitCoords.x += PHOTO_SCORE_DIGIT_ADVANCE;

        digit = (score / 10000) % 10;
        if (digit != 0 || leadingDigitVisible != 0)
        {
            g_PhotoStage->anm->InitializeVm(&this->overlayVms[1], PHOTO_ANM_SCRIPT_CAPTURE_SCORE_DIGIT);
            g_PhotoStage->anm->SetSprite(
                &this->overlayVms[1], digit + PHOTO_ANM_SPRITE_DIGIT_ZERO);
            leadingDigitVisible = 1;
        }
        this->overlayVms[1].positionOffset = digitCoords;
        digitCoords.x += PHOTO_SCORE_DIGIT_ADVANCE;

        digit = (score / 1000) % 10;
        if (digit != 0 || leadingDigitVisible != 0)
        {
            g_PhotoStage->anm->InitializeVm(&this->overlayVms[2], PHOTO_ANM_SCRIPT_CAPTURE_SCORE_DIGIT);
            g_PhotoStage->anm->SetSprite(
                &this->overlayVms[2], digit + PHOTO_ANM_SPRITE_DIGIT_ZERO);
            leadingDigitVisible = 1;
        }
        this->overlayVms[2].positionOffset = digitCoords;
        digitCoords.x += PHOTO_SCORE_DIGIT_ADVANCE;

        digit = (score / 100) % 10;
        if (digit != 0 || leadingDigitVisible != 0)
        {
            g_PhotoStage->anm->InitializeVm(&this->overlayVms[3], PHOTO_ANM_SCRIPT_CAPTURE_SCORE_DIGIT);
            g_PhotoStage->anm->SetSprite(
                &this->overlayVms[3], digit + PHOTO_ANM_SPRITE_DIGIT_ZERO);
            leadingDigitVisible = 1;
        }
        this->overlayVms[3].positionOffset = digitCoords;
        digitCoords.x += PHOTO_SCORE_DIGIT_ADVANCE;

        digit = (score / 10) % 10;
        g_PhotoStage->anm->InitializeVm(&this->overlayVms[4], PHOTO_ANM_SCRIPT_CAPTURE_SCORE_DIGIT);
        g_PhotoStage->anm->SetSprite(
            &this->overlayVms[4], digit + PHOTO_ANM_SPRITE_DIGIT_ZERO);
        this->overlayVms[4].positionOffset = digitCoords;
        digitCoords.x += PHOTO_SCORE_DIGIT_ADVANCE;

        digit = score % 10;
        g_PhotoStage->anm->InitializeVm(&this->overlayVms[5], PHOTO_ANM_SCRIPT_CAPTURE_SCORE_DIGIT);
        g_PhotoStage->anm->SetSprite(
            &this->overlayVms[5], digit + PHOTO_ANM_SPRITE_DIGIT_ZERO);
        this->overlayVms[5].positionOffset = digitCoords;
    }

    i32 displayRowDelay = PHOTO_SCORE_ROW_DELAY_STEP;
    displayPosition = photoPositionCopy;
    displayPosition.y += PHOTO_SCORE_HEADER_HEIGHT;
    i32 displayedVmCount = 0;
    memset(
        g_PhotoStage->displayVms, 0,
        sizeof(g_PhotoStage->displayVms));
    g_PhotoStage->playerPassed = 0;

    if ((scoreData->flagBits.showGeometric != 0))
    {
        ADD_PHOTO_STAGE_DISPLAY_VM(PHOTO_ANM_SPRITE_GEOMETRIC);
        displayRowDelay += PHOTO_SCORE_ROW_DELAY_STEP;
        displayPosition.y += PHOTO_SCORE_ROW_HEIGHT;
    }
    if ((scoreData->flagBits.red != 0))
    {
        ADD_PHOTO_STAGE_SCORE_ROW(PHOTO_ANM_SPRITE_RED_SHOT, PHOTO_BONUS_COLOR_SHOT);
    }
    if ((scoreData->flagBits.purple != 0))
    {
        ADD_PHOTO_STAGE_SCORE_ROW(PHOTO_ANM_SPRITE_PURPLE_SHOT, PHOTO_BONUS_COLOR_SHOT);
    }
    if ((scoreData->flagBits.blue != 0))
    {
        ADD_PHOTO_STAGE_SCORE_ROW(PHOTO_ANM_SPRITE_BLUE_SHOT, PHOTO_BONUS_COLOR_SHOT);
    }
    if ((scoreData->flagBits.cyan != 0))
    {
        ADD_PHOTO_STAGE_SCORE_ROW(PHOTO_ANM_SPRITE_CYAN_SHOT, PHOTO_BONUS_COLOR_SHOT);
    }
    if ((scoreData->flagBits.green != 0))
    {
        ADD_PHOTO_STAGE_SCORE_ROW(PHOTO_ANM_SPRITE_GREEN_SHOT, PHOTO_BONUS_COLOR_SHOT);
    }
    if ((scoreData->flagBits.yellow != 0))
    {
        ADD_PHOTO_STAGE_SCORE_ROW(PHOTO_ANM_SPRITE_YELLOW_SHOT, PHOTO_BONUS_COLOR_SHOT);
    }
    if ((scoreData->flagBits.orange != 0))
    {
        ADD_PHOTO_STAGE_SCORE_ROW(PHOTO_ANM_SPRITE_ORANGE_SHOT, PHOTO_BONUS_COLOR_SHOT);
    }
    if ((scoreData->flagBits.colorful != 0))
    {
        ADD_PHOTO_STAGE_SCORE_ROW(PHOTO_ANM_SPRITE_COLORFUL_SHOT, PHOTO_BONUS_COLORFUL_SHOT);
    }
    if ((scoreData->flagBits.rainbow != 0))
    {
        ADD_PHOTO_STAGE_SCORE_ROW(PHOTO_ANM_SPRITE_RAINBOW_SHOT, PHOTO_BONUS_RAINBOW_SHOT);
    }
    if ((scoreData->flagBits.empty != 0))
    {
        ADD_PHOTO_STAGE_SCORE_ROW(PHOTO_ANM_SPRITE_EMPTY_SHOT, 0);
    }
    if ((scoreData->flagBits.noBullets != 0))
    {
        ADD_PHOTO_STAGE_SCORE_ROW(PHOTO_ANM_SPRITE_SOLO_SHOT, PHOTO_BONUS_NO_BULLETS);
    }
    if ((scoreData->flagBits.showLonely != 0))
    {
        ADD_PHOTO_STAGE_SCORE_ROW(PHOTO_ANM_SPRITE_LONELY_SHOT, PHOTO_BONUS_NO_BULLETS);
    }
    if ((scoreData->flagBits.showMiss != 0))
    {
        ADD_PHOTO_STAGE_SCORE_ROW(PHOTO_ANM_SPRITE_MISS_SHOT, 0);
    }
    if ((scoreData->flagBits.showCounterFlash != 0))
    {
        ADD_PHOTO_STAGE_SCORE_ROW(PHOTO_ANM_SPRITE_COUNTER_FLASH, 0);
    }
    if ((scoreData->flagBits.nearbyBonus != 0))
    {
        ADD_PHOTO_STAGE_SCORE_ROW(PHOTO_ANM_SPRITE_RISK_SHOT, scoreData->nearbyTargetBonus);
    }

    if (scoreData->flagBits.enemyPhotographed != 0)
    {
        ADD_PHOTO_STAGE_DISPLAY_VM(PHOTO_ANM_SPRITE_BOSS_SHOT);
        displayPosition.x += PHOTO_SCORE_MULTIPLIER_COLUMN_X;
        ADD_PHOTO_STAGE_DISPLAY_VM(
            (i32)(scoreData->enemyDistanceMultiplier * 10.0f) /
                10 + PHOTO_ANM_SPRITE_DIGIT_ZERO);
        displayPosition.x += PHOTO_SCORE_DIGIT_ADVANCE;
        ADD_PHOTO_STAGE_DISPLAY_VM(PHOTO_ANM_SPRITE_DECIMAL_POINT);
        displayPosition.x += PHOTO_SCORE_DIGIT_ADVANCE;
        ADD_PHOTO_STAGE_DISPLAY_VM(
            (i32)(scoreData->enemyDistanceMultiplier * 10.0f) %
                10 + PHOTO_ANM_SPRITE_DIGIT_ZERO);
        displayRowDelay += PHOTO_SCORE_ROW_DELAY_STEP;
        displayPosition.x = photoPositionCopy.x;
        displayPosition.y += PHOTO_SCORE_ROW_HEIGHT;
    }
    if ((scoreData->flagBits.selfPhotographed != 0))
    {
        ADD_PHOTO_STAGE_DISPLAY_VM(PHOTO_ANM_SPRITE_SELF_SHOT);
        displayPosition.x += PHOTO_SCORE_MULTIPLIER_COLUMN_X;
        ADD_PHOTO_STAGE_DISPLAY_VM(PHOTO_ANM_SPRITE_DIGIT_ZERO + 1);
        displayPosition.x += PHOTO_SCORE_DIGIT_ADVANCE;
        ADD_PHOTO_STAGE_DISPLAY_VM(PHOTO_ANM_SPRITE_DECIMAL_POINT);
        displayPosition.x += PHOTO_SCORE_DIGIT_ADVANCE;
        ADD_PHOTO_STAGE_DISPLAY_VM(PHOTO_ANM_SPRITE_DIGIT_ZERO + 2); // x1.2
        displayRowDelay += PHOTO_SCORE_ROW_DELAY_STEP;
        displayPosition.x = photoPositionCopy.x;
        displayPosition.y += PHOTO_SCORE_ROW_HEIGHT;
    }
    if ((scoreData->flagBits.twoShot != 0))
    {
        ADD_PHOTO_STAGE_DISPLAY_VM(PHOTO_ANM_SPRITE_TWO_SHOT);
        displayPosition.x += PHOTO_SCORE_MULTIPLIER_COLUMN_X;
        ADD_PHOTO_STAGE_DISPLAY_VM(PHOTO_ANM_SPRITE_DIGIT_ZERO + 1);
        displayPosition.x += PHOTO_SCORE_DIGIT_ADVANCE;
        ADD_PHOTO_STAGE_DISPLAY_VM(PHOTO_ANM_SPRITE_DECIMAL_POINT);
        displayPosition.x += PHOTO_SCORE_DIGIT_ADVANCE;
        ADD_PHOTO_STAGE_DISPLAY_VM(PHOTO_ANM_SPRITE_DIGIT_ZERO + 5); // x1.5
        displayRowDelay += PHOTO_SCORE_ROW_DELAY_STEP;
        displayPosition.x = photoPositionCopy.x;
        displayPosition.y += PHOTO_SCORE_ROW_HEIGHT;
    }
    if ((scoreData->flagBits.bossRateApplied != 0))
    {
        ADD_PHOTO_STAGE_DISPLAY_VM(PHOTO_ANM_SPRITE_NICE_SHOT);
        displayPosition.x += PHOTO_SCORE_MULTIPLIER_COLUMN_X;
        ADD_PHOTO_STAGE_DISPLAY_VM(
            (i32)(scoreData->bossRateMultiplier * 10.0f) /
                10 + PHOTO_ANM_SPRITE_DIGIT_ZERO);
        displayPosition.x += PHOTO_SCORE_DIGIT_ADVANCE;
        ADD_PHOTO_STAGE_DISPLAY_VM(PHOTO_ANM_SPRITE_DECIMAL_POINT);
        displayPosition.x += PHOTO_SCORE_DIGIT_ADVANCE;
        InitializePhotoStageDisplayVm(
            &g_PhotoStage->displayVms[displayedVmCount++],
            &displayPosition,
            (i32)(scoreData->bossRateMultiplier * 10.0f) %
                    10 +
                PHOTO_ANM_SPRITE_DIGIT_ZERO,
            displayRowDelay);
        displayRowDelay += PHOTO_SCORE_ROW_DELAY_STEP;
        displayPosition.x = photoPositionCopy.x;
        displayPosition.y += PHOTO_SCORE_ROW_HEIGHT;
    }

    g_PhotoStage->displayBoundary = displayPosition;
}

#undef ADD_PHOTO_STAGE_SCORE_ROW
#undef ADD_PHOTO_STAGE_DISPLAY_VM


static __forceinline void PhotoStageAccumulateCapturedScore(PhotoStage *state)
{
    if (state->slots[state->capture.slot].scoreBreakdown.flagBits.enemyPhotographed != 0)
    {
        PhotoGameTask *globalState;
        i32 capturedScore =
            state->slots[state->capture.slot].score;
        globalState = g_ActivePhotoGameTask;
        globalState->score += capturedScore;
    }
}

static __forceinline void PhotoStagePublishSlowRate(PhotoStage *state)
{
    state->slots[state->capture.slot].slowRate =
        GetPhotoStageBestShotRecord(g_ActivePhotoGameTask->bestShotIndex)->slowRate =
            100.0f -
            (f32)(g_Supervisor.lagNumerator / g_Supervisor.lagDenominator) * 100.0f;
}


static __forceinline void SetPhotoStageDisplayAlpha(AnmVm *vm, u8 finalAlpha)
{
    i32 easing;
    i32 initialAlpha;
    ZunTimer *endTimer;
    ZunTimer *currentTimer;
    initialAlpha = vm->color1.a;
    easing = ANM_INTERP_LINEAR;
    currentTimer = &vm->interpCurrentTimers[ANM_INTERP_ALPHA1];
    currentTimer->current = 0;
    currentTimer->subFrame = 0.0f;
    currentTimer->previous = ZUN_TIMER_NO_PREVIOUS;
    endTimer = &vm->interpEndTimers[ANM_INTERP_ALPHA1];
    endTimer->current = PHOTO_SCORE_ROW_FADE_FRAMES;
    endTimer->subFrame = (f32)PHOTO_SCORE_ROW_FADE_FRAMES;
    endTimer->previous = ZUN_TIMER_NO_PREVIOUS;
    vm->interpModes[ANM_INTERP_ALPHA1] = (u8)easing;
    vm->color1Initial.a = (u8)initialAlpha;
    vm->color1Final.a = finalAlpha;
}



static __forceinline f32 PhotoStageEntryXValue(i32 index)
{
    f32 value;
    if (index >= PHOTO_ALBUM_ROWS)
    {
        value = PHOTO_ALBUM_RIGHT_X;
    }
    else
    {
        value = PHOTO_ALBUM_LEFT_X;
    }
    return value;
}

static __forceinline i32 PhotoStageEntryVmIsZero(const AnmVmIdStorage &id)
{
    return id.value == PhotoAnmVmIdValue(0).value;
}

static __forceinline void PhotoStageInitializeFinalEntryOffset(Float3 *position, f32 y)
{
    position->x = 0.0f;
    position->y = y;
    position->z = 0.0f;
}

ChainCallbackResult PhotoStage::Update()
{
    Float3 entryTarget;
    i32 executeIndex;
    i32 entryFadeIndex;
    AnmVm *fadeOutVm;
    i32 photoFadeIndex;
    AnmVm *oldFadeVm;
    Float3 slotPosition;
    i32 entryIdx;
    AnmVm *completedVm;
    i32 closingEntryIndex;
    u8 *pixels;
    i32 pixelLine;
    D3DLOCKED_RECT lockedRect;
    IDirect3DSurface8 *target;
    i32 sourceLeft;
    i32 right;
    Float3 captureScreenPosition;
    i32 copyBottom;
    AnmVm *previewVm;
    i32 topRow;
    i32 rawLeft;
    i32 unclampedTop;
    i32 index;
    i32 vmIndex;
    i32 i;

    for (i = 0; i < PHOTO_STAGE_CAPTURE_SLOT_COUNT; i++)
    {
        for (vmIndex = 0; vmIndex < PHOTO_STAGE_SLOT_LAYER_COUNT; vmIndex++)
        {
            AnmManager::ExecuteScript(&this->slots[i].primaryVms[vmIndex]);
            AnmManager::ExecuteScript(&this->slots[i].overlayVms[vmIndex]);
        }
    }

    if (PhotoStageEntryVmIsZero(this->capture.entryVms[0]) &&
        g_PhotoPlayer->camera.GetPhotoLimit() > 0)
    {
        for (index = 0; index < g_PhotoPlayer->camera.GetPhotoLimit(); index++)
        {
            entryTarget.x = PhotoStageEntryXValue(index);
            entryTarget.y = PHOTO_ALBUM_STAR_BOTTOM_Y -
                (f32)(index % PHOTO_ALBUM_ROWS) * PHOTO_ALBUM_ROW_SPACING;
            entryTarget.z = 0.0f;
            this->capture.entryVms[index] =
                g_PhotoFrontManager->frontAnm->CreateVmAtScreen(
                    PHOTO_FRONT_SCRIPT_EMPTY_STAR, &entryTarget);
        }
    }

    if (this->capturing != 0)
    {
        if (this->captureFrame == PHOTO_CAPTURE_TEXTURE_FRAME)
        {
            PhotoToScreen(&captureScreenPosition, &this->capture.position);

            if (this->capture.width > 0)
            {
                sourceLeft = (i32)captureScreenPosition.x -
                    (this->capture.width - PHOTO_CAPTURE_BORDER_BOTH_SIDES) / 2;
                rawLeft = sourceLeft;
                right = sourceLeft - PHOTO_CAPTURE_BORDER_BOTH_SIDES +
                    this->capture.width;

                if ((f32)sourceLeft < (f32)PLAYFIELD_SCREEN_LEFT)
                {
                    sourceLeft = PLAYFIELD_SCREEN_LEFT;
                }
                if ((f32)right >= (f32)PLAYFIELD_SCREEN_RIGHT)
                {
                    right = PLAYFIELD_SCREEN_RIGHT - 1;
                }

                topRow = (i32)captureScreenPosition.y -
                    (this->capture.height - PHOTO_CAPTURE_BORDER_BOTH_SIDES) / 2;
                unclampedTop = topRow;
                copyBottom = topRow - PHOTO_CAPTURE_BORDER_BOTH_SIDES +
                    this->capture.height;

                if ((f32)topRow < (f32)PLAYFIELD_SCREEN_TOP)
                {
                    topRow = PLAYFIELD_SCREEN_TOP;
                }
                if ((f32)copyBottom >= (f32)PLAYFIELD_SCREEN_BOTTOM)
                {
                    copyBottom = PLAYFIELD_SCREEN_BOTTOM - 1;
                }

                this->capture.width =
                    right - sourceLeft + PHOTO_CAPTURE_BORDER_BOTH_SIDES;
                this->capture.height =
                    copyBottom - topRow + PHOTO_CAPTURE_BORDER_BOTH_SIDES;

                g_AnmManager->RequestTextureCapture(
                    ANM_RESOURCE_SLOT_PHOTO_OVERLAY,
                    sourceLeft, topRow, right - sourceLeft, copyBottom - topRow,
                    PHOTO_CAPTURE_BORDER, PHOTO_CAPTURE_BORDER,
                    right - sourceLeft, copyBottom - topRow, this->capture.slot);

                // The capture texture needs a draw even when frameskip is enabled.
                g_GameWindow.framesSinceRedraw = GAME_WINDOW_REDRAW_DUE;
                g_ActivePhotoGameTask->resetFpsSample = 1;
                this->blankCapture = 0;
            }
            else
            {
                this->capture.width = PHOTO_BLANK_CAPTURE_WIDTH;
                this->capture.height = PHOTO_BLANK_CAPTURE_HEIGHT;
                this->blankCapture = 1;
            }

            target = NULL;
            this->anm->textures
                [this->capture.slot]
                .texture->GetSurfaceLevel(0, &target);
            target->LockRect(&lockedRect, NULL, 0);

            for (pixelLine = 0; pixelLine < this->capture.height; pixelLine++)
            {
                pixels = reinterpret_cast<u8 *>(lockedRect.pBits) +
                    pixelLine * lockedRect.Pitch;
                memset(
                    pixels,
                    0,
                    this->capture.width *
                        this->anm->textures[this->capture.slot]
                            .bytesPerPixel);
            }
            for (pixelLine = 0; pixelLine < PHOTO_CAPTURE_BORDER; pixelLine++)
            {
                pixels = reinterpret_cast<u8 *>(lockedRect.pBits) +
                    pixelLine * lockedRect.Pitch;
                memset(
                    pixels,
                    PHOTO_CAPTURE_BORDER_BYTE,
                    this->capture.width *
                        this->anm->textures[this->capture.slot]
                            .bytesPerPixel);
            }
            for (pixelLine = this->capture.height - PHOTO_CAPTURE_BORDER;
                 pixelLine < this->capture.height;
                 pixelLine++)
            {
                pixels = reinterpret_cast<u8 *>(lockedRect.pBits) +
                    pixelLine * lockedRect.Pitch;
                memset(
                    pixels,
                    PHOTO_CAPTURE_BORDER_BYTE,
                    this->capture.width *
                        this->anm->textures[this->capture.slot]
                            .bytesPerPixel);
            }
            for (pixelLine = PHOTO_CAPTURE_BORDER;
                 pixelLine < this->capture.height - PHOTO_CAPTURE_BORDER;
                 pixelLine++)
            {
                pixels = reinterpret_cast<u8 *>(lockedRect.pBits) +
                    pixelLine * lockedRect.Pitch;
                memset(
                    pixels, PHOTO_CAPTURE_BORDER_BYTE,
                    this->anm->textures[this->capture.slot]
                            .bytesPerPixel *
                        PHOTO_CAPTURE_BORDER);
                memset(
                    pixels + (this->capture.width - PHOTO_CAPTURE_BORDER) *
                        this->anm->textures[this->capture.slot]
                            .bytesPerPixel,
                    PHOTO_CAPTURE_BORDER_BYTE,
                    this->anm->textures[this->capture.slot]
                            .bytesPerPixel *
                        PHOTO_CAPTURE_BORDER);
            }

            target->UnlockRect();
            target->Release();

            if (ReadStoredPhotoVmId(&this->capturedPhotoVms[this->capture.slot]) != 0)
            {
                g_AnmManager->MarkVmForDeletion(
                    this->capturedPhotoVms[this->capture.slot]);
            }
            this->capturedPhotoVms[this->capture.slot] =
                this->anm->CreateVm(
                    this->capture.slot * PHOTO_ANM_CAPTURE_DISPLAY_SCRIPT_STRIDE,
                    ANM_DRAW_LAYER_BEFORE_LOW_BACKGROUND);

            previewVm = g_AnmManager->GetVm(
                this->capturedPhotoVms[this->capture.slot]);
            previewVm->loadedSprite->uvEnd.x =
                (f32)this->capture.width / PHOTO_CAPTURE_TEXTURE_SIZE;
            previewVm->loadedSprite->uvEnd.y =
                (f32)this->capture.height / PHOTO_CAPTURE_TEXTURE_SIZE;
            previewVm->spriteSize.x = (f32)this->capture.width;
            previewVm->spriteSize.y = (f32)this->capture.height;
            g_AnmManager->SetPosition(
                this->capturedPhotoVms[this->capture.slot], &captureScreenPosition);

            ClearPhotoStageGlobalCaptureActive(g_ActivePhotoGameTask);
            SetPhotoStageGlobalCapturedPhotoActive(
                g_ActivePhotoGameTask);
        }
        else if (this->captureFrame == PHOTO_CAPTURE_SCORE_FRAME)
        {
            if (this->blankCapture == 0)
            {
                ScreenEffect::RegisterChain(
                    SCREEN_EFFECT_ARCADE_PULSE, PHOTO_SHUTTER_FLASH_FRAMES, 1,
                    PHOTO_SHUTTER_FLASH_COLOR, 0, CHAIN_DRAW_SCREEN_EFFECT);

                PhotoStageAccumulateCapturedScore(this);

                if (g_ActivePhotoGameTask->replayMode == REPLAY_MANAGER_RECORD)
                {
                    if (GetPhotoStageScoreEntry(
                            g_ActivePhotoGameTask->bestShotIndex)
                            ->attemptCount < SCENE_ATTEMPT_COUNT_MAX)
                    {
                        GetPhotoStageScoreEntry(
                            g_ActivePhotoGameTask->bestShotIndex)
                            ->attemptCount++;
                    }

                    StoreCurrentTimestamp(&this->slots[this->capture.slot].timestamp);

                    PhotoStagePublishSlowRate(this);
                    this->slots[this->capture.slot].width =
                        this->capture.width;
                    this->slots[this->capture.slot].height =
                        this->capture.height;
                    if (g_PhotoCardInfo != NULL)
                    {
                        strcpy(
                            this->slots[this->capture.slot].comment,
                            g_PhotoCardInfo->text);
                    }
                    else
                    {
                        memset(
                            this->slots[this->capture.slot].comment, 0,
                            sizeof(this->slots[this->capture.slot].comment));
                    }

                    if (!GetPhotoStageScoreEntry(
                             g_ActivePhotoGameTask->bestShotIndex)
                             ->flagBits.bestShotLocked &&
                        this->slots[this->capture.slot].score >
                            GetPhotoStageScoreEntry(
                                g_ActivePhotoGameTask->bestShotIndex)
                                ->scoreBreakdown.finalScore)
                    {
                        memcpy(
                            &GetPhotoStageScoreEntry(
                                 g_ActivePhotoGameTask->bestShotIndex)
                                 ->scoreBreakdown,
                            &this->slots[this->capture.slot].scoreBreakdown,
                            sizeof(PhotoScoreBreakdown));
                        g_ResultSaveData->ResetBestShotRecord(
                            g_ActivePhotoGameTask->bestShotIndex);

                        GetPhotoStageBestShotRecord(
                            g_ActivePhotoGameTask->bestShotIndex)->valid = 1;
                        GetPhotoStageBestShotRecord(
                            g_ActivePhotoGameTask->bestShotIndex)->magic =
                            RESULT_BEST_SHOT_FILE_MAGIC;
                        GetPhotoStageBestShotRecord(
                            g_ActivePhotoGameTask->bestShotIndex)->width =
                            (u16)this->capture.width;
                        GetPhotoStageBestShotRecord(
                            g_ActivePhotoGameTask->bestShotIndex)->height =
                            (u16)this->capture.height;
                        GetPhotoStageBestShotRecord(
                            g_ActivePhotoGameTask->bestShotIndex)->score =
                                this->slots[this->capture.slot]
                                    .score;
                        GetPhotoStageBestShotRecord(
                            g_ActivePhotoGameTask->bestShotIndex)->group =
                                (u16)(g_SelectedScene->group + 1);
                        GetPhotoStageBestShotRecord(
                            g_ActivePhotoGameTask->bestShotIndex)->scene =
                                (u16)(g_SelectedScene->scene + 1);
                        GetPhotoStageBestShotRecord(
                            g_ActivePhotoGameTask->bestShotIndex)->payloadFormat =
                            RESULT_BEST_SHOT_PAYLOAD_COMMENT_AND_COMPRESSED_PIXELS;
                        GetPhotoStageBestShotRecord(
                            g_ActivePhotoGameTask->bestShotIndex)
                            ->writerGameVersion = RESULT_BEST_SHOT_WRITER_GAME_VERSION_102A;
                        GetPhotoStageBestShotRecord(
                            g_ActivePhotoGameTask->bestShotIndex)
                            ->bytesPerPixel =
                            (u8)((this->anm->textures
                                      [this->capture.slot]
                                          .bytesPerPixel == PHOTO_CAPTURE_BYTES_32BPP) +
                                RESULT_BEST_SHOT_A4R4G4B4_BYTES);
                        GetPhotoStageScoreEntry(
                            g_ActivePhotoGameTask->bestShotIndex)->bestShotSlowRate =
                            this->slots[this->capture.slot].slowRate;
                        GetPhotoStageScoreEntry(
                            g_ActivePhotoGameTask->bestShotIndex)->captureTime =
                            this->slots[this->capture.slot].timestamp;
                        if (g_PhotoCardInfo != NULL)
                        {
                            strcpy(
                                GetPhotoStageBestShotRecord(
                                    g_ActivePhotoGameTask->bestShotIndex)
                                    ->comment,
                                g_PhotoCardInfo->text);
                        }
                        else
                        {
                            memset(
                                GetPhotoStageBestShotRecord(
                                    g_ActivePhotoGameTask->bestShotIndex)
                                    ->comment,
                                0, PHOTO_COMMENT_SIZE);
                        }

                        if (this->capture.slot != PHOTO_STAGE_UNNUMBERED_CAPTURE_SLOT)
                        {
                            GetPhotoStageBestShotRecord(
                                g_ActivePhotoGameTask->bestShotIndex)
                                ->photoIndex = this->capture.slot;
                        }
                        else
                        {
                            GetPhotoStageBestShotRecord(
                                g_ActivePhotoGameTask->bestShotIndex)
                                ->photoIndex = RESULT_BEST_SHOT_NO_PHOTO_INDEX;
                            this->CapturePhotoPixels(
                                this->capture.slot);
                        }
                    }
                }

                PhotoEffectManager::CheckCollisionStored(g_PhotoEffectManager);
                g_PhotoBulletManager->ClearCapturedBullets();
            }
        }
        else if (this->captureFrame == PHOTO_CAPTURE_ENTRY_INTERRUPT_FRAME)
        {
            if (this->blankCapture == 0 &&
                this->capture.slot != PHOTO_STAGE_UNNUMBERED_CAPTURE_SLOT)
            {
                closingEntryIndex = g_PhotoPlayer->camera.GetPhotoIndex() - 1;
                g_AnmManager->SetInterrupt(
                    this->capture.entryVms[closingEntryIndex], PHOTO_FRONT_STAR_FADE_OUT);
            }
        }
        else if (this->captureFrame == PHOTO_CAPTURE_FINISH_FRAME)
        {
            if (this->blankCapture == 0 &&
                this->capture.slot != PHOTO_STAGE_UNNUMBERED_CAPTURE_SLOT)
            {
                entryIdx = g_PhotoPlayer->camera.GetPhotoIndex() - 1;
                g_AnmManager->SetInterrupt(
                    this->capture.entryVms[entryIdx], PHOTO_FRONT_STAR_FADE_OUT);

                completedVm = g_AnmManager->GetVm(
                    this->capturedPhotoVms[this->capture.slot]);
                PhotoStageInitializeFinalEntryOffset(
                    &slotPosition,
                    (-completedVm->spriteSize.y * PHOTO_ALBUM_STAR_RAISE_RATE) /
                        2.0f);
                Rotate(&slotPosition, &slotPosition, completedVm->rotation.z);
                slotPosition += completedVm->position;
                this->capture.entryVms[entryIdx] =
                    g_PhotoFrontManager->frontAnm->CreateVmAtScreen(
                        PHOTO_FRONT_SCRIPT_CAPTURED_STAR, &slotPosition);
                slotPosition.y -= PHOTO_ALBUM_GLINT_RAISE;
                g_PhotoFrontManager->frontAnm->CreateVmAtScreen(
                    PHOTO_FRONT_SCRIPT_CAPTURE_STAR_GLINT, &slotPosition);
            }

            ClearPhotoStageGlobalCapturedPhotoActive(
                g_ActivePhotoGameTask);
            this->capturing = 0;
        }

        this->captureFrame++;
        if (this->captureFrame == PHOTO_CAPTURE_TEXTURE_FRAME)
        {
            this->firstCaptureFrame = 1;
        }
        else
        {
            this->firstCaptureFrame = 0;
        }
    }

    if (this->playerPassed == 0)
    {
        if (this->displayBoundary.y + PHOTO_SCORE_PANEL_PASS_MARGIN >
                g_PhotoPlayer->playerPosition.y &&
            ((this->displayBoundary.x < PHOTO_SCORE_PANEL_SIDE_X &&
              g_PhotoPlayer->playerPosition.x < 0.0f) ||
             (this->displayBoundary.x >= PHOTO_SCORE_PANEL_SIDE_X &&
              g_PhotoPlayer->playerPosition.x >= 0.0f)))
        {
            this->playerPassed = 1;
            oldFadeVm = this->displayVms;
            for (photoFadeIndex = 0; photoFadeIndex < PHOTO_STAGE_DISPLAY_VM_COUNT; photoFadeIndex++, oldFadeVm++)
            {
                if (oldFadeVm->counterVar1 != PHOTO_SCORE_ROW_ALPHA_TRACKING_OFF)
                {
                    SetPhotoStageDisplayAlpha(oldFadeVm, PHOTO_SCORE_ROW_DIMMED_ALPHA);
                }
            }
        }
    }
    else if (!(this->displayBoundary.y + PHOTO_SCORE_PANEL_PASS_MARGIN >
                   g_PhotoPlayer->playerPosition.y &&
               ((this->displayBoundary.x < PHOTO_SCORE_PANEL_SIDE_X &&
                 g_PhotoPlayer->playerPosition.x < 0.0f) ||
                (this->displayBoundary.x >= PHOTO_SCORE_PANEL_SIDE_X &&
                 g_PhotoPlayer->playerPosition.x >= 0.0f))))
    {
        this->playerPassed = 0;
        fadeOutVm = this->displayVms;
        for (entryFadeIndex = 0; entryFadeIndex < PHOTO_STAGE_DISPLAY_VM_COUNT; entryFadeIndex++, fadeOutVm++)
        {
            if (fadeOutVm->counterVar1 != PHOTO_SCORE_ROW_ALPHA_TRACKING_OFF)
            {
                SetPhotoStageDisplayAlpha(fadeOutVm, PHOTO_SCORE_ROW_OPAQUE_ALPHA);
            }
        }
    }

    for (executeIndex = 0; executeIndex < PHOTO_STAGE_DISPLAY_VM_COUNT; executeIndex++)
    {
        AnmManager::ExecuteScript(&this->displayVms[executeIndex]);
    }

    return CHAIN_CALLBACK_RESULT_CONTINUE;
}


ChainCallbackResult __fastcall PhotoStage::OnUpdate(void *argument)
{
    if (g_ActivePhotoGameTask->gameplayLoadActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<PhotoStage *>(argument)->Update();
}

i32 PhotoStage::SavePhoto(
    i32 slotIndex, const Float3 *position, i32 width, i32 height,
    i32 score, const PhotoScoreBreakdown *scoreData)
{
    f32 entryX;
    f32 startX;
    PhotoGameTask *game;
    Float3 targetPosition;
    Float3 photoPosition;

    if (this->capturing != 0)
    {
        return ZUN_ERROR;
    }

    this->capturing = 1;
    game = g_ActivePhotoGameTask;
    game->captureActive = 1;
    this->captureFrame = PHOTO_CAPTURE_BEGIN_FRAME;
    this->capture.position = *position;
    this->capture.width = width;
    this->capture.height = height;
    this->capture.slot = slotIndex;

    if (g_PhotoPlayer->playerPosition.y < PLAYFIELD_HEIGHT / 2.0f &&
        g_PhotoPlayer->playerPosition.x < 0.0f)
    {
        startX = PHOTO_PRESENT_RIGHT_X;
    }
    else
    {
        startX = PHOTO_PRESENT_LEFT_X;
    }
    photoPosition.x = startX;
    photoPosition.y = PHOTO_PRESENT_Y;
    photoPosition.z = 0.0f;

    if (slotIndex >= PHOTO_ALBUM_ROWS)
    {
        entryX = PHOTO_ALBUM_RIGHT_X;
    }
    else
    {
        entryX = PHOTO_ALBUM_LEFT_X;
    }
    targetPosition.x = entryX;
    targetPosition.y =
        PHOTO_ALBUM_PHOTO_BOTTOM_Y -
        (f32)(slotIndex % PHOTO_ALBUM_ROWS) * PHOTO_ALBUM_ROW_SPACING;
    targetPosition.z = 0.0f;

    this->slots[slotIndex].Build(
        score, &photoPosition,
        slotIndex == PHOTO_STAGE_UNNUMBERED_CAPTURE_SLOT ? NULL : &targetPosition,
        scoreData);
    return ZUN_SUCCESS;
}

i32 PhotoStage::CapturePhotoPixels(i32 photoIndex)
{
    ResultBestShotRecord *bestShot;
    i32 bufferSize;
    u8 *destination;
    u8 *input;
    i32 line;
    i32 column;
    D3DLOCKED_RECT lockRect;
    IDirect3DSurface8 *surface;

    surface = NULL;
    bufferSize =
        GetPhotoStagePixelCount(
            (u32)g_ResultSaveData
                ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
                .width,
            (u32)g_ResultSaveData
                ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
                .height) *
        (u32)g_ResultSaveData
            ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
            .bytesPerPixel;
    bestShot = &g_ResultSaveData
        ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex];
    bestShot->pixelData =
        reinterpret_cast<u8 *>(malloc(bufferSize));

    this->anm->textures
        [photoIndex]
            .texture->GetSurfaceLevel(0, &surface);
    surface->LockRect(&lockRect, NULL, 0);

    destination = g_ResultSaveData
        ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
        .pixelData;
    if (g_ResultSaveData
            ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
            .bytesPerPixel == RESULT_BEST_SHOT_BGR24_BYTES)
    {
        for (line = 0;
             line <
                 (i32)g_ResultSaveData
                     ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
                     .height;
             line++)
        {
            input =
                reinterpret_cast<u8 *>(lockRect.pBits) +
                line * lockRect.Pitch;
            for (column = 0;
                 column <
                     (i32)g_ResultSaveData
                         ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
                         .width;
                 column++, input += PHOTO_CAPTURE_BYTES_32BPP,
                 destination += RESULT_BEST_SHOT_BGR24_BYTES)
            {
                destination[0] = input[0];
                destination[1] = input[1];
                destination[2] = input[2];
            }
        }
    }
    else
    {
        for (line = 0;
             line <
                 (i32)g_ResultSaveData
                     ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
                     .height;
             line++)
        {
            input =
                reinterpret_cast<u8 *>(lockRect.pBits) +
                line * lockRect.Pitch;
            for (column = 0;
                 column <
                     (i32)g_ResultSaveData
                         ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
                         .width;
                 column++, input += RESULT_BEST_SHOT_A4R4G4B4_BYTES,
                 destination += RESULT_BEST_SHOT_A4R4G4B4_BYTES)
            {
                destination[0] = input[0];
                // Keep the color nibbles and save packed 4444 with opaque alpha.
                destination[1] = (input[1] & 0x0f) | 0xf0;
            }
        }
    }

    surface->UnlockRect();
    surface->Release();
    return 0;
}

} // namespace th095
