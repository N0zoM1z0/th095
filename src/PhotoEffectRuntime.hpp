#pragma once

#include "Chain.hpp"

#include "ZunMath.hpp"
#include "ZunTimer.hpp"
#include "inttypes.hpp"

#include <stddef.h>
#include <string.h>

namespace th095
{

struct AnmLoaded;

enum PhotoEffectSpawnKind
{
    PHOTO_EFFECT_SPAWN_STRAIGHT_LASER = 0,
    PHOTO_EFFECT_SPAWN_ROTATING_LASER = 1,
};
typedef char PhotoEffectSpawnKindSizeIs4[
    (sizeof(PhotoEffectSpawnKind) == sizeof(i32)) ? 1 : -1];

enum PhotoEffectState
{
    PHOTO_EFFECT_STATE_UNINITIALIZED = 0,
    PHOTO_EFFECT_STATE_RETIRED = 1,
    PHOTO_EFFECT_STATE_ACTIVE = 2,
    PHOTO_EFFECT_STATE_STARTUP = 3,
    PHOTO_EFFECT_STATE_GROWING = 4,
    PHOTO_EFFECT_STATE_FADING = 5,
};
typedef char PhotoEffectStateSizeIs4[
    (sizeof(PhotoEffectState) == sizeof(i32)) ? 1 : -1];

// A process-local identifier, not a signed count. Zero means no issued ID.
typedef u32 PhotoEffectId;

struct PhotoEffect
{
    PhotoEffect()
    {
        memset(this, 0, sizeof(*this));
    }

    virtual i32 Initialize(void *args);
    virtual i32 Update();
    virtual i32 Draw();
    virtual i32 Cleanup();
    virtual i32 DespawnWithParticles();
    virtual i32 CountPhotoTargets(
        Float3 *position, Float3 *size, i32 capture);
    virtual i32 CheckCollision(
        Float3 *position, Float3 *size, i32 capture);
    virtual i32 CountNearbyTargets(Float3 *position, f32 radius);

    PhotoEffect *previous;          // +0x04
    PhotoEffect *next;              // +0x08
    PhotoEffectState state;                 // +0x0c
    ZunTimer timer;                         // +0x10
    Float3 position;                        // +0x1c
    Float3 velocity;                        // +0x28
    f32 angle;                              // +0x34
    f32 length;                             // +0x38
    f32 width;                              // +0x3c
    f32 speed;                              // +0x40
    f32 tailOffset;                         // +0x44
    u8 deletionCounter;                    // +0x48
    u8 unknown49[3];                        // +0x49
    PhotoEffectId id;                       // +0x4c
};

typedef char PhotoEffectSizeIs50[
    (sizeof(PhotoEffect) == 0x50) ? 1 : -1];
typedef char PhotoEffectListFields[
    (offsetof(PhotoEffect, next) == 0x08 &&
     offsetof(PhotoEffect, state) == 0x0c &&
     offsetof(PhotoEffect, id) == 0x4c) ? 1 : -1];
typedef char PhotoEffectMotionAt1C[
    (offsetof(PhotoEffect, position) == 0x1c &&
     offsetof(PhotoEffect, velocity) == 0x28) ? 1 : -1];

struct PhotoEffectManager
{
    PhotoEffect listRoot;           // +0x00
    PhotoEffect *last;              // +0x50
    i32 effectCount;                        // +0x54
    PhotoEffectId lastIssuedId;             // +0x58
    Float3 collisionPosition;               // +0x5c
    Float3 collisionSize;                   // +0x68
    AnmLoaded *anm;                         // +0x74
    ChainElem *calcChain;                   // +0x78
    ChainElem *drawChain;                   // +0x7c

    PhotoEffectManager();
    ~PhotoEffectManager();

    static PhotoEffectManager *Create();
    void Destroy();
    i32 Initialize();

    void Remove(PhotoEffect *effect);
    static ChainCallbackResult __fastcall Update(PhotoEffectManager *manager);
    static ChainCallbackResult __fastcall Draw(PhotoEffectManager *manager);
    static ChainCallbackResult __fastcall OnUpdate(void *argument);
    static ChainCallbackResult __fastcall OnDraw(void *argument);
    PhotoEffectId Spawn(i32 kind, void *args);
    void Append(PhotoEffect *effect)
    {
        PhotoEffect *previous = this->last;
        effect->previous = previous;
        previous->next = effect;
        this->last = effect;
    }
    void IncrementEffectCount() { this->effectCount++; }
    i32 CountPhotoTargets(Float3 *position, Float3 *size);
    static i32 __fastcall CheckCollisionStored(
        PhotoEffectManager *manager);
    static i32 __fastcall DespawnAllLasers(PhotoEffectManager *manager);
    i32 CountNearbyTargets(Float3 *position, f32 radius);
};

typedef char PhotoEffectManagerSizeIs80[
    (sizeof(PhotoEffectManager) == 0x80) ? 1 : -1];
typedef char PhotoEffectManagerLastAt50[
    (offsetof(PhotoEffectManager, last) == 0x50) ? 1 : -1];
typedef char PhotoEffectManagerLastIssuedIdAt58[
    (offsetof(PhotoEffectManager, lastIssuedId) == 0x58) ? 1 : -1];
typedef char PhotoEffectManagerBoundsAt5C[
    (offsetof(PhotoEffectManager, collisionPosition) == 0x5c &&
     offsetof(PhotoEffectManager, collisionSize) == 0x68) ? 1 : -1];
typedef char PhotoEffectManagerAnmAt74[
    (offsetof(PhotoEffectManager, anm) == 0x74) ? 1 : -1];


extern PhotoEffectManager *g_PhotoEffectManager;

} // namespace th095
