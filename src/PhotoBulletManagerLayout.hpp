#pragma once

// The includer supplies the ANM declarations for this translation unit.
#include "PhotoBulletRuntime.hpp"
#include "PhotoBulletSpawnDescriptor.hpp"
#include "ZunTimer.hpp"

#include <stddef.h>
#include <string.h>

namespace th095
{

// Transform arguments at or below these keep the bullet's current value.
#define PHOTO_BULLET_KEEP_ANGLE -990.0f
#define PHOTO_BULLET_KEEP_SPEED -999.0f

// Sprite widths that separate the bullet size classes.
#define PHOTO_BULLET_WIDTH_TINY 8.0f
#define PHOTO_BULLET_WIDTH_SMALL 16.0f
#define PHOTO_BULLET_WIDTH_MEDIUM 32.0f
#define PHOTO_BULLET_WIDTH_LARGE 64.0f

class ChainElem;

enum PhotoBulletPoolDimensions
{
    PHOTO_BULLET_POOL_CAPACITY = 0x640,
    PHOTO_BULLET_DRAW_BUCKET_COUNT = 6,
};

// One resident timer/payload record per transform family. The two wrap
// commands share a countdown; wait has a separate timer.
enum PhotoBulletTransformSlot
{
    PHOTO_BULLET_SLOT_DECELERATION = 0,
    PHOTO_BULLET_SLOT_VECTOR_ACCELERATION = 1,
    PHOTO_BULLET_SLOT_POLAR_ACCELERATION = 2,
    PHOTO_BULLET_SLOT_DIRECTION_CHANGE = 3,
    PHOTO_BULLET_SLOT_BOUNDARY_BOUNCE = 4,
    PHOTO_BULLET_SLOT_WAIT = 5,
    PHOTO_BULLET_SLOT_WRAP = 6,
    PHOTO_BULLET_TRANSFORM_SLOT_COUNT = 7,
};

struct PhotoBulletTransformState
{
    ZunTimer timer;
    union
    {
        f32 accelerationMagnitude;
        f32 speedDelta;
        f32 directionChangeSpeed;
        f32 bounceSpeed;
    };
    union
    {
        f32 accelerationAngle;
        f32 angleDelta;
        f32 directionChangeAngle;
    };
    Float3 vector;
    union
    {
        i32 durationFrames;
        i32 directionChangeIntervalFrames;
        i32 bouncesCompleted;
    };
    union
    {
        i32 directionChangeRepeatCount;
        i32 bounceLimit;
    };
    i32 directionChangesCompleted;
};

typedef char PhotoBulletTransformStateLayout[
    (sizeof(PhotoBulletTransformState) == 0x2c &&
     offsetof(PhotoBulletTransformState, timer) == 0 &&
     offsetof(PhotoBulletTransformState, accelerationMagnitude) == 0xc &&
     offsetof(PhotoBulletTransformState, accelerationAngle) == 0x10 &&
     offsetof(PhotoBulletTransformState, vector) == 0x14 &&
     offsetof(PhotoBulletTransformState, durationFrames) == 0x20 &&
     offsetof(PhotoBulletTransformState, directionChangeRepeatCount) == 0x24 &&
     offsetof(PhotoBulletTransformState, directionChangesCompleted) == 0x28) ? 1 : -1];

struct PhotoBulletControlBits
{
    u32 unknownBit0 : 1;
    u32 collidable : 1;
    u32 unknownBit2 : 1;
    u32 unknownBit3 : 1;
    u32 captureDisabled : 1;
    u32 unknownBits5To31 : 27;
};

typedef char PhotoBulletControlBitsSizeIs4[
    (sizeof(PhotoBulletControlBits) == 4) ? 1 : -1];

struct PhotoBullet
{
    PhotoBulletControlBits control;    // +0x000
    AnmVm vm;                          // +0x004
    Float3 position;        // +0x2d0
    Float3 velocity;        // +0x2dc
    Float3 acceleration;    // +0x2e8
    f32 speed;                         // +0x2f4
    u32 unknown2f8[2];
    f32 angle;                         // +0x300
    u32 unknown304[2];
    Float3 collisionSize;   // +0x30c
    ZunTimer stateTimer;               // +0x318
    ZunTimer activeTimer;              // +0x324
    i32 ownerTag;                      // +0x330
    u8 unknown334[0x344 - 0x334];
    i32 offscreenCullDelayFrames;      // +0x344
    u32 activeTransformFlags;          // +0x348
    u32 transformFlags;                // +0x34c
    i16 unknown350;
    PhotoBulletState state;            // +0x352
    u16 offscreenFrames;
    u16 unknown356;
    PhotoBullet *nextInDrawBucket; // +0x358
    PhotoBullet *nextCaptured;     // +0x35c; temporary photo target list
    i32 unknown360;                    // Cleared on spawn.
    i32 transformSound;                // +0x364
    i32 transformIndex;                // +0x368
    i32 drawBucketIndex;               // +0x36c
    PhotoBulletTransformRecord transforms[PHOTO_BULLET_TRANSFORM_PROGRAM_CAPACITY]; // +0x370
    PhotoBulletTransformState transformStates[PHOTO_BULLET_TRANSFORM_SLOT_COUNT]; // +0x520
    u8 unknown654[2];
    i16 bulletType;                    // +0x656
    i16 color;                         // +0x658
    u8 trailingAlignment65A[2];

    PhotoBullet();
    ~PhotoBullet();
    void Deactivate();
    void AdvanceTransformProgram();
    i32 BeginDespawn();
    void UpdateDeceleration();
    void UpdateVectorAcceleration();
    void UpdatePolarAcceleration();
    void UpdateRelativeDirectionChange();
    void UpdateAbsoluteDirectionChange();
    void UpdateAimedDirectionChange();
    void UpdateBoundaryBounce();
    void UpdateHorizontalWrap();
    void UpdateVerticalWrap();
};

inline void PhotoBullet::Deactivate()
{
    this->state = PHOTO_BULLET_STATE_INACTIVE;
    this->stateTimer = 0;
    this->activeTimer = 0;
}

typedef char PhotoBulletSizeIs65C[
    (sizeof(PhotoBullet) == 0x65c) ? 1 : -1];
typedef char PhotoBulletControlAt0[
    (offsetof(PhotoBullet, control) == 0 &&
     offsetof(PhotoBullet, vm) == 4) ? 1 : -1];
typedef char PhotoBulletPositionAt2D0[
    (offsetof(PhotoBullet, position) == 0x2d0) ? 1 : -1];
typedef char PhotoBulletCollisionAt30C[
    (offsetof(PhotoBullet, collisionSize) == 0x30c) ? 1 : -1];
typedef char PhotoBulletStateAt352[
    (offsetof(PhotoBullet, state) == 0x352) ? 1 : -1];
typedef char PhotoBulletCaptureLinkAt35C[
    (offsetof(PhotoBullet, nextCaptured) == 0x35c) ? 1 : -1];
typedef char PhotoBulletTransformsAt370[
    (offsetof(PhotoBullet, transforms) == 0x370) ? 1 : -1];
typedef char PhotoBulletTransformStatesAt520[
    (offsetof(PhotoBullet, transformStates) == 0x520) ? 1 : -1];

struct PhotoBulletManager
{
    PhotoBullet *bulletCursor;       // +0x000000
    PhotoBullet *drawBucketHeads[PHOTO_BULLET_DRAW_BUCKET_COUNT]; // +0x000004
    PhotoBullet *drawBucketTails[PHOTO_BULLET_DRAW_BUCKET_COUNT]; // +0x00001c
    Float3 capturePosition;   // +0x000034
    Float3 captureSize;       // +0x000040
    // The final element is a constructed cursor sentinel, not a usable slot.
    PhotoBullet bullets[PHOTO_BULLET_POOL_CAPACITY + 1]; // +0x00004c
    ChainElem *calcChain;                // +0x27c5a8
    ChainElem *drawChain;                // +0x27c5ac
    AnmLoaded *bulletAnm;                // +0x27c5b0
    i32 activeBulletCount;               // +0x27c5b4

    PhotoBulletManager();
    ~PhotoBulletManager();
    ZunResult Initialize();
    static PhotoBulletManager *__fastcall Create();
    void Destroy();
    ChainCallbackResult Update();
    ChainCallbackResult Draw();
    i32 DrawBucket(i32 bucketIndex);
    static ChainCallbackResult __fastcall OnUpdate(void *argument);
    static ChainCallbackResult __fastcall OnDraw(void *argument);
    i32 SpawnSingleBullet(PhotoBulletSpawnDescriptor *descriptor,
                          i32 index1, i32 index2, f32 angleToPlayer);
    i32 SpawnBulletPattern(PhotoBulletSpawnDescriptor *descriptor);
    PhotoBullet *CapturePhotoTargets(
        Float3 *position, Float3 *size);
    i32 ClearCapturedBullets();
    void DespawnAllBullets();
    i32 CountNearbyTargets(Float3 *position, f32 radius);
};

typedef char PhotoBulletManagerBulletsAt4C[
    (offsetof(PhotoBulletManager, bullets) == 0x4c) ? 1 : -1];
typedef char PhotoBulletManagerSizeIs27C5B8[
    (sizeof(PhotoBulletManager) == 0x27c5b8) ? 1 : -1];
typedef char PhotoBulletManagerChainsAt27C5A8[
    (offsetof(PhotoBulletManager, calcChain) == 0x27c5a8 &&
     offsetof(PhotoBulletManager, drawChain) == 0x27c5ac) ? 1 : -1];
typedef char PhotoBulletManagerAnmAt27C5B0[
    (offsetof(PhotoBulletManager, bulletAnm) == 0x27c5b0) ? 1 : -1];
typedef char PhotoBulletManagerCountAt27C5B4[
    (offsetof(PhotoBulletManager, activeBulletCount) == 0x27c5b4) ? 1 : -1];

extern PhotoBulletManager *g_PhotoBulletManager;

} // namespace th095
