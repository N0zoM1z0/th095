#ifndef TH095_PHOTO_CAMERA_HPP
#define TH095_PHOTO_CAMERA_HPP

#include "AnmManager.hpp"
#include "AnmVmId.hpp"
#include "PhotoCameraMode.hpp"
#include "PhotoScoreBreakdown.hpp"

namespace th095
{

struct PhotoBullet;
// Compiler-only four-byte equality temporary; this is not handle storage.
struct PhotoAnmVmIdValue;

enum PhotoCameraChargeUiState
{
    PHOTO_CAMERA_CHARGE_UI_BELOW_FULL = 0,
    PHOTO_CAMERA_CHARGE_UI_FULL = 1,
    PHOTO_CAMERA_CHARGE_UI_INITIAL = 2
};

enum PhotoCameraVmSlot
{
    PHOTO_CAMERA_VM_TRACKING_FRAME = 0,
    PHOTO_CAMERA_VM_TRACKING_COMPANION = 1,
    PHOTO_CAMERA_VM_BOTTOM_LEFT = 2,
    PHOTO_CAMERA_VM_TOP_LEFT = 3,
    PHOTO_CAMERA_VM_TOP_RIGHT = 4,
    PHOTO_CAMERA_VM_BOTTOM_RIGHT = 5,
    PHOTO_CAMERA_VM_CENTER = 6,
    // Slots 7 and 8 have no established publisher.
    PHOTO_CAMERA_VM_FULL_CHARGE = 9,
    PHOTO_CAMERA_VM_BELOW_FULL_CHARGE = 10,
    PHOTO_CAMERA_VM_COUNT = 11,
};

// The draw visibility sweep includes slots 7 and 8, but not either charge marker.
enum { PHOTO_CAMERA_VISIBILITY_VM_COUNT = 9 };

enum PhotoCameraChargeGlyph
{
    PHOTO_CAMERA_GLYPH_HUNDREDS = 0,
    PHOTO_CAMERA_GLYPH_TENS = 1,
    PHOTO_CAMERA_GLYPH_ONES = 2,
    PHOTO_CAMERA_GLYPH_SUFFIX = 3,
    PHOTO_CAMERA_GLYPH_COUNT = 4,
};

enum { PHOTO_CAMERA_DEFAULT_TRACKING_RADIUS = 56 };

struct PhotoCameraState
{
    PhotoCameraMode mode;             // +0x000
    Float3 trackingGoal;              // +0x004; world-space goal after tracking setup.
    AnmVmIdStorage vmIds[PHOTO_CAMERA_VM_COUNT];  // +0x010
    AnmVm viewfinderVms[PHOTO_CAMERA_GLYPH_COUNT]; // +0x03c
    f32 trackingRadius;               // +0xb6c
    f32 trackingAngle;                // +0xb70
    Float3 previousTrackingOrigin;    // +0xb74
    f32 charge;                       // +0xb80
    ZunTimer modeTimer;               // +0xb84
    ZunTimer chargeTimer;             // +0xb90
    ZunTimer cameraAgeTimer;          // +0xb9c: Game time since initialization.
    i32 photoIndex;                   // +0xba8
    i32 photosTaken;                  // +0xbac
    i32 photoLimit;                   // +0xbb0
    union
    {
        u32 flags;                    // +0xbb4
        struct
        {
            u32 scoringTargetPhotographed : 1;
            u32 focused : 1;
            u32 targetFrameActive : 1;
            u32 chargeUiState : 2;
            u32 chargeEffectActive : 1;
            u32 targetSoundPlayed : 1;
            u32 unknownFlags7_31 : 25;
        };
    };
    i32 focusChargeFrames;            // +0xbb8
    i32 aimReleasedFrames;              // +0xbbc
    i32 captureRequested;             // +0xbc0
    Float3 viewfinderPosition;        // +0xbc4
    Float3 viewfinderSize;            // +0xbd0

    PhotoCameraState();
    ~PhotoCameraState() {}
    void Initialize();
    void BeginCapture();
    void UpdateViewfinder();
    u32 TakePhoto();
    i32 CalculatePhotoScore(PhotoBullet *bulletTargets,
                            PhotoScoreBreakdown *scoreData, i32 runtimeTargets,
                            i32 stageTargets);
    void CancelCapture();
    i32 CountPhotoTargets(f32 *score, f32 *rate);
    void UpdateCharge();
    void Draw();

    // VC7.1 materializes these return values in the ECL operand readers.
    i32 GetPhotoIndex() const { return this->photoIndex; }
    i32 GetPhotosTaken() const { return this->photosTaken; }
};

typedef char PhotoCameraVmsAt03C[
    (offsetof(PhotoCameraState, viewfinderVms) == 0x03c) ? 1 : -1];
typedef char PhotoCameraTrackingOffsets[
    (offsetof(PhotoCameraState, mode) == 0x000 &&
     offsetof(PhotoCameraState, trackingGoal) == 0x004 &&
     offsetof(PhotoCameraState, trackingRadius) == 0xb6c) ? 1 : -1];
typedef char PhotoCameraChargeAtB80[
    (offsetof(PhotoCameraState, charge) == 0xb80) ? 1 : -1];
typedef char PhotoCameraAgeAtB9C[
    (offsetof(PhotoCameraState, cameraAgeTimer) == 0xb9c) ? 1 : -1];
typedef char PhotoCameraCounterOffsets[
    (offsetof(PhotoCameraState, photoIndex) == 0xba8 &&
     offsetof(PhotoCameraState, photosTaken) == 0xbac &&
     offsetof(PhotoCameraState, photoLimit) == 0xbb0) ? 1 : -1];
typedef char PhotoCameraFlagsAtBB4[
    (offsetof(PhotoCameraState, flags) == 0xbb4) ? 1 : -1];
typedef char PhotoCameraFocusChargeFramesAtBB8[
    (offsetof(PhotoCameraState, focusChargeFrames) == 0xbb8) ? 1 : -1];
typedef char PhotoCameraPositionAtBC4[
    (offsetof(PhotoCameraState, viewfinderPosition) == 0xbc4 &&
     offsetof(PhotoCameraState, viewfinderSize) == 0xbd0) ? 1 : -1];
typedef char PhotoCameraStateSizeIsBDC[
    (sizeof(PhotoCameraState) == 0xbdc) ? 1 : -1];

f32 __fastcall PhotoDistance2D(const Float3 *left, const Float3 *right);
void __fastcall UpdatePhotoCamera(PhotoCameraState *camera);

} // namespace th095

#endif
