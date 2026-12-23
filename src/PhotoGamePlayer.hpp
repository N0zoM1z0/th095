#ifndef TH095_PHOTO_GAME_PLAYER_HPP
#define TH095_PHOTO_GAME_PLAYER_HPP

#include "PhotoCamera.hpp"
#include "PhotoShtFile.hpp"

namespace th095
{

enum PhotoPlayerMode
{
    PHOTO_PLAYER_MODE_ENTERING = 0,
    PHOTO_PLAYER_MODE_ACTIVE = 1,
    PHOTO_PLAYER_MODE_DEATH_TRANSITION = 2,
    PHOTO_PLAYER_MODE_PHOTO_LIMIT_TRANSITION = 3,
};

enum PhotoPlayerMovementDirection
{
    PHOTO_PLAYER_DIRECTION_NONE = 0,
    PHOTO_PLAYER_DIRECTION_UP = 1,
    PHOTO_PLAYER_DIRECTION_DOWN = 2,
    PHOTO_PLAYER_DIRECTION_LEFT = 3,
    PHOTO_PLAYER_DIRECTION_RIGHT = 4,
    PHOTO_PLAYER_DIRECTION_UP_LEFT = 5,
    PHOTO_PLAYER_DIRECTION_UP_RIGHT = 6,
    PHOTO_PLAYER_DIRECTION_DOWN_LEFT = 7,
    PHOTO_PLAYER_DIRECTION_DOWN_RIGHT = 8,
};

typedef char PhotoPlayerMovementDirectionSizeIs4[
    (sizeof(PhotoPlayerMovementDirection) == 4) ? 1 : -1];

enum PhotoPlayerCameraTrackingMode
{
    PHOTO_PLAYER_CAMERA_TRACKING_FREE = 0,
    PHOTO_PLAYER_CAMERA_TRACKING_TARGET = 1,
    PHOTO_PLAYER_CAMERA_TRACKING_TARGET_SLOW = 2,
};

typedef char PhotoPlayerCameraTrackingModeSizeIs4[
    (sizeof(PhotoPlayerCameraTrackingMode) == 4) ? 1 : -1];

enum
{
    PHOTO_PLAYER_POSITION_HISTORY_COUNT = 16,
};

// Allocation at the PlayerInf lifecycle boundary.
struct PhotoPlayer
{
    struct TimerSlot
    {
        ZunTimer timer;
        u8 unknown00c[0x28];
    };

    PhotoPlayerMode mode;
    AnmLoaded *effectAnm;
    AnmVm effectVm;
    PhotoPlayerMovementDirection movementState;
    PhotoPlayerCameraTrackingMode cameraTrackingMode;
    Float3 previousPosition;
    Float3 positionHistory[PHOTO_PLAYER_POSITION_HISTORY_COUNT];
    Float3 hurtboxBoundsMin;
    Float3 hurtboxBoundsMax;
    Float3 grazeBoundsMin;
    Float3 grazeBoundsMax;
    Float3 hurtboxHalfSize;
    Float3 grazeHalfSize;
    Float3 photoTargetHalfSize;
    Float3 velocity;
    f32 currentHorizontalSpeed;
    f32 currentVerticalSpeed;
    PhotoShtFile *shotFile; // Owned file buffer; descriptors borrow from it.
    ZunTimer stateTimer;
    ZunTimer completionTimer;
    TimerSlot timerSlots[128]; // Constructed before the player-wide clear.
    AnmVmIdStorage focusVm;
    Float3 playerPosition;
    PhotoCameraState camera;
    f32 movementScale;
    ChainElem *calcChain;
    ChainElem *drawPlayerChain;
    ChainElem *drawCameraChain;
    Float3 photoTargetBoundsMin;
    Float3 photoTargetBoundsMax;

    PhotoPlayer();
    ~PhotoPlayer();
    ZunResult Initialize();
    ZunResult LoadSht(char *path);
    f32 AngleToPoint(const Float3 *point);
    f32 AngleFromPoint(Float3 *position);
    i32 CheckBulletCollision(Float3 *position, Float3 *size);
    u32 CalcLaserHitbox(Float3 *origin, f32 angle, f32 width, f32 length);
    void Die();
    i32 UpdateMainState();
    ChainCallbackResult Update();
    ChainCallbackResult DrawPlayer();
    ChainCallbackResult DrawCamera();

    static PhotoPlayer *__fastcall Create();
    void Destroy();
    static ChainCallbackResult __fastcall OnUpdate(void *argument);
    static ChainCallbackResult __fastcall OnDrawPlayer(void *argument);
    static ChainCallbackResult __fastcall OnDrawCamera(void *argument);
};

typedef char PhotoGameUpdateEffectOffsets[
    (offsetof(PhotoPlayer, effectAnm) == 0x0004 &&
     offsetof(PhotoPlayer, effectVm) == 0x0008) ? 1 : -1];
typedef char PhotoGameUpdateInputOffsets[
    (offsetof(PhotoPlayer, movementState) == 0x02d4 &&
     offsetof(PhotoPlayer, cameraTrackingMode) == 0x02d8) ? 1 : -1];
typedef char PhotoGameUpdateCompletionAt420[
    (offsetof(PhotoPlayer, completionTimer) == 0x0420) ? 1 : -1];
typedef char PhotoGameUpdateBoundsEnds[
    (offsetof(PhotoPlayer, hurtboxBoundsMax) == 0x03b4 &&
     offsetof(PhotoPlayer, photoTargetBoundsMax) == 0x2a34) ? 1 : -1];
typedef char PhotoGameUpdateHistoryAt2E8[
    (offsetof(PhotoPlayer, positionHistory) == 0x02e8) ? 1 : -1];
typedef char PhotoGameUpdateBoundsAt3A8[
    (offsetof(PhotoPlayer, hurtboxBoundsMin) == 0x03a8) ? 1 : -1];
typedef char PhotoGameUpdateVelocityAt3FC[
    (offsetof(PhotoPlayer, velocity) == 0x03fc) ? 1 : -1];
typedef char PhotoPlayerShotFileAt410[
    (offsetof(PhotoPlayer, shotFile) == 0x0410) ? 1 : -1];
typedef char PhotoGameUpdateStateTimerAt414[
    (offsetof(PhotoPlayer, stateTimer) == 0x0414) ? 1 : -1];
typedef char PhotoPlayerTimerSlotsLayout[
    (offsetof(PhotoPlayer, timerSlots) == 0x042c &&
     offsetof(PhotoPlayer::TimerSlot, timer) == 0 &&
     sizeof(PhotoPlayer::TimerSlot) == 0x34) ? 1 : -1];
typedef char PhotoGameUpdateFocusVmAt1E2C[
    (offsetof(PhotoPlayer, focusVm) == 0x1e2c) ? 1 : -1];
typedef char PhotoGameUpdatePositionAt1E30[
    (offsetof(PhotoPlayer, playerPosition) == 0x1e30) ? 1 : -1];
typedef char PhotoGameUpdateCameraAt1E3C[
    (offsetof(PhotoPlayer, camera) == 0x1e3c) ? 1 : -1];
typedef char PhotoGameUpdateScaleAt2A18[
    (offsetof(PhotoPlayer, movementScale) == 0x2a18) ? 1 : -1];
typedef char PhotoGameUpdatePhotoBoundsAt2A28[
    (offsetof(PhotoPlayer, photoTargetBoundsMin) == 0x2a28) ? 1 : -1];
typedef char PhotoGameUpdateSizeIs2A40[
    (sizeof(PhotoPlayer) == 0x2a40) ? 1 : -1];

} // namespace th095

#endif
