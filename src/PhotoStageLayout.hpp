#pragma once

#include "AnmManager.hpp"
#include "Chain.hpp"
#include "AnmVmId.hpp"
#include "PhotoScoreBreakdown.hpp"

#include <stddef.h>

namespace th095
{

// Each photo slot animates one image VM and one overlay VM per layer.
enum { PHOTO_STAGE_SLOT_LAYER_COUNT = 6 };

enum { PHOTO_STAGE_DISPLAY_VM_COUNT = 80 };

// Numbered captures use 0–9. The last slot shows an unnumbered or
// cancelled capture without creating a numbered entry VM.
enum PhotoStageCaptureSlot
{
    PHOTO_STAGE_UNNUMBERED_CAPTURE_SLOT = 10,
    PHOTO_STAGE_CAPTURE_SLOT_COUNT = PHOTO_STAGE_UNNUMBERED_CAPTURE_SLOT + 1
};

struct PhotoStageCapture
{
    AnmVmIdStorage entryVms[PHOTO_STAGE_CAPTURE_SLOT_COUNT];
    Float3 position;
    i32 width;
    i32 height;
    i32 slot;
};

struct PhotoStageSlot
{
    AnmVm primaryVms[PHOTO_STAGE_SLOT_LAYER_COUNT];
    AnmVm overlayVms[PHOTO_STAGE_SLOT_LAYER_COUNT];
    PhotoScoreBreakdown scoreBreakdown;
    i32 score;

    i32 timestamp;
    f32 slowRate;
    i32 width;
    i32 height;
    char comment[PHOTO_COMMENT_SIZE];

    PhotoStageSlot();
    ~PhotoStageSlot();

    void Build(
        i32 score, Float3 *photoPosition, Float3 *entryPosition,
        const PhotoScoreBreakdown *scoreData);
};

typedef char PhotoStageCaptureSizeIs44[
    (sizeof(PhotoStageCapture) == 0x44) ? 1 : -1];
typedef char PhotoStageCapturePositionAt2C[
    (offsetof(PhotoStageCapture, position) == 0x2c) ? 1 : -1];
typedef char PhotoStageCaptureWidthAt38[
    (offsetof(PhotoStageCapture, width) == 0x38) ? 1 : -1];
typedef char PhotoStageCaptureHeightAt3C[
    (offsetof(PhotoStageCapture, height) == 0x3c) ? 1 : -1];
typedef char PhotoStageCaptureSlotAt40[
    (offsetof(PhotoStageCapture, slot) == 0x40) ? 1 : -1];
typedef char PhotoStageSlotSizeIs2214[
    (sizeof(PhotoStageSlot) == 0x2214) ? 1 : -1];
typedef char PhotoStageSlotPrimaryVmsAt0[
    (offsetof(PhotoStageSlot, primaryVms) == 0) ? 1 : -1];
typedef char PhotoStageSlotOverlayVmsAt10C8[
    (offsetof(PhotoStageSlot, overlayVms) == 0x10c8) ? 1 : -1];
typedef char PhotoStageSlotScoreBreakdownAt2190[
    (offsetof(PhotoStageSlot, scoreBreakdown) == 0x2190) ? 1 : -1];
typedef char PhotoStageSlotScoreAt21B0[
    (offsetof(PhotoStageSlot, score) == 0x21b0) ? 1 : -1];
typedef char PhotoStageSlotTimestampAt21B4[
    (offsetof(PhotoStageSlot, timestamp) == 0x21b4) ? 1 : -1];
typedef char PhotoStageSlotSlowRateAt21B8[
    (offsetof(PhotoStageSlot, slowRate) == 0x21b8) ? 1 : -1];
typedef char PhotoStageSlotWidthAt21BC[
    (offsetof(PhotoStageSlot, width) == 0x21bc) ? 1 : -1];
typedef char PhotoStageSlotHeightAt21C0[
    (offsetof(PhotoStageSlot, height) == 0x21c0) ? 1 : -1];
typedef char PhotoStageSlotCommentAt21C4[
    (offsetof(PhotoStageSlot, comment) == 0x21c4) ? 1 : -1];

// Canonical 0x25730 PhotoInf/stage owner.
struct PhotoStage
{
    PhotoStageCapture capture;
    PhotoStageSlot slots[PHOTO_STAGE_CAPTURE_SLOT_COUNT];
    AnmVmIdStorage capturedPhotoVms[PHOTO_STAGE_CAPTURE_SLOT_COUNT];
    AnmVm displayVms[PHOTO_STAGE_DISPLAY_VM_COUNT];
    Float3 displayBoundary;
    f32 scoreMultiplier;
    AnmLoaded *anm;
    union
    {
        u32 flags;
        struct
        {
            u32 capturing : 1;
            u32 blankCapture : 1; // The request had no positive image width.
            u32 firstCaptureFrame : 1;
            u32 playerPassed : 1;
            u32 unknownFlags04 : 28;
        };
    };
    i32 captureFrame;
    ChainElem *calcChain;
    ChainElem *drawChain;

    PhotoStage();
    ~PhotoStage();

    static PhotoStage *Create();
    void Destroy();
    ZunResult Initialize();
    ChainCallbackResult Draw();
    ChainCallbackResult Update();
    static ChainCallbackResult __fastcall OnUpdate(void *argument);
    static ChainCallbackResult __fastcall OnDraw(void *argument);
    i32 SavePhoto(
        i32 slot, const Float3 *position, i32 width, i32 height,
        i32 score, const PhotoScoreBreakdown *scoreData);
    i32 CapturePhotoPixels(i32 photoIndex);
    i32 FindBestShot();
};

// Also the initial best score, so any capture beats it.
enum { PHOTO_STAGE_NO_BEST_SHOT = -1 };

inline i32 PhotoStage::FindBestShot()
{
    i32 bestShotIndex = PHOTO_STAGE_NO_BEST_SHOT;
    i32 bestScore = PHOTO_STAGE_NO_BEST_SHOT;

    for (i32 i = 0; i < PHOTO_STAGE_CAPTURE_SLOT_COUNT; i++)
    {
        if (this->slots[i].score > bestScore)
        {
            bestScore = this->slots[i].score;
            bestShotIndex = i;
        }
    }
    return bestShotIndex;
}

typedef char PhotoStageStateSizeIs25730[
    (sizeof(PhotoStage) == 0x25730) ? 1 : -1];
typedef char PhotoStageSlotsAt44[
    (offsetof(PhotoStage, slots) == 0x44) ? 1 : -1];
typedef char PhotoStageCapturedVmsAt17720[
    (offsetof(PhotoStage, capturedPhotoVms) == 0x17720) ? 1 : -1];
typedef char PhotoStageDisplayVmsAt1774C[
    (offsetof(PhotoStage, displayVms) == 0x1774c) ? 1 : -1];
typedef char PhotoStageDisplayBoundaryAt2570C[
    (offsetof(PhotoStage, displayBoundary) == 0x2570c) ? 1 : -1];
typedef char PhotoStageFlagsAt25720[
    (offsetof(PhotoStage, flags) == 0x25720) ? 1 : -1];
typedef char PhotoStageCaptureFrameAt25724[
    (offsetof(PhotoStage, captureFrame) == 0x25724) ? 1 : -1];
typedef char PhotoStageScoreMultiplierAt25718[
    (offsetof(PhotoStage, scoreMultiplier) == 0x25718) ? 1 : -1];
typedef char PhotoStageAnmAt2571C[
    (offsetof(PhotoStage, anm) == 0x2571c) ? 1 : -1];
typedef char PhotoStageCalcChainAt25728[
    (offsetof(PhotoStage, calcChain) == 0x25728) ? 1 : -1];
typedef char PhotoStageDrawChainAt2572C[
    (offsetof(PhotoStage, drawChain) == 0x2572c) ? 1 : -1];

} // namespace th095
