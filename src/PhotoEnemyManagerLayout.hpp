#pragma once

#include "PhotoEnemyLayout.hpp"
#include "ZunTimer.hpp"
#include "inttypes.hpp"

#include <stddef.h>

namespace th095
{

// Bosses register here so the camera can find and rate them.
enum { PHOTO_TARGET_SLOT_COUNT = 8 };

class ChainElem;
struct PhotoCardInfo;
struct PhotoEclManager;
struct PhotoEnemyTimelineInstruction;

enum PhotoEnemyPoolDimensions
{
    PHOTO_ENEMY_POOL_CAPACITY = 128,
    PHOTO_ENEMY_TIMELINE_COUNT = 16,
    PHOTO_ENEMY_TIMELINE_SLOT_COUNT = 4,
    PHOTO_ENEMY_DRAW_GROUP_COUNT = 4,
};

struct PhotoEnemyTimeline
{
    ZunTimer timer;
    const PhotoEnemyTimelineInstruction *instruction;

    void Run();
};

// Canonical TH095 EnemyInf allocation.  The factory at 0x004149F0 allocates
// exactly 0x26AE30 bytes and publishes this receiver through target global
// 0x004BDDC0.  +0x4DFC is the ANM file that consumers use instead of enemyAnm
// when alternateAnmBank is set.  Only the constructor's clear is known to
// write it, so it names no resource and owns nothing.
struct PhotoEnemyManager
{
    PhotoEnemy spawnTemplate;              // +0x000000
    PhotoEnemyTimeline timelines[PHOTO_ENEMY_TIMELINE_COUNT];      // +0x004cc0
    PhotoEnemy *drawGroupHeads[PHOTO_ENEMY_DRAW_GROUP_COUNT];         // +0x004dc0
    u8 unknown4dd0[4];
    i32 timelineEventSlots[PHOTO_ENEMY_TIMELINE_SLOT_COUNT];                 // +0x004dd4
    PhotoEnemy *timelineEnemySlots[PHOTO_ENEMY_TIMELINE_SLOT_COUNT];     // +0x004de4
    PhotoEclManager *eclManager;      // +0x004df4
    AnmLoaded *enemyAnm;                       // +0x004df8
    AnmLoaded *alternateEnemyAnm;              // +0x004dfc
    PhotoEnemy enemyPool[PHOTO_ENEMY_POOL_CAPACITY];             // +0x004e00
    PhotoEnemy *photoTargets[PHOTO_TARGET_SLOT_COUNT];           // +0x26ae00
    ChainElem *calcChain;                      // +0x26ae20
    ChainElem *drawChain;                      // +0x26ae24
    PhotoCardInfo *eclPhotoCardSession;    // +0x26ae28
    i32 activeEnemyCount;                      // +0x26ae2c

    PhotoEnemyManager();
    ~PhotoEnemyManager();
    void Destroy();
    ZunResult LoadResources();
    static PhotoEnemyManager *Create();
    ChainCallbackResult Draw();
    i32 DrawGroup(i32 groupIndex);
    static ChainCallbackResult __fastcall OnTaskUpdate(void *argument);
    static ChainCallbackResult __fastcall OnTaskDraw(void *argument);
    static ChainCallbackResult __fastcall OnUpdate(PhotoEnemyManager *enemyManager);
    PhotoEnemy *Spawn(
        i32 subroutineId,
        const Float3 *position,
        i32 life,
        i32 itemDrop,
        i32 score,
        u32 mirrorMovementX);
    PhotoEnemy *SpawnWithContext(
        i32 subroutineId,
        const Float3 *position,
        i32 life,
        i32 itemDrop,
        i32 score,
        const EclScriptState *scriptState);
    i32 CountPhotoTargets(const Float3 *position, const Float3 *size);
    static void __fastcall ResetNonPhotoTargets(
        PhotoEnemyManager *enemyManager);
    static void __fastcall RestartPhotoTargetEcls(
        PhotoEnemyManager *enemyManager);
    static void __fastcall ResetNonPhotoTargetsAndPhotoTargetEcls(
        PhotoEnemyManager *enemyManager);

    PhotoEnemy *SpawnTemplate()
    {
        return &this->spawnTemplate;
    }

    PhotoEnemy *EnemyAt(i32 index)
    {
        return &this->enemyPool[index];
    }
};

typedef char PhotoEnemyTimelineSizeIs10[
    (sizeof(PhotoEnemyTimeline) == 0x10) ? 1 : -1];
typedef char PhotoEnemyManagerTimelinesAt4CC0[
    (offsetof(PhotoEnemyManager, timelines) == 0x4cc0) ? 1 : -1];
typedef char PhotoEnemyManagerDrawGroupsAt4DC0[
    (offsetof(PhotoEnemyManager, drawGroupHeads) == 0x4dc0) ? 1 : -1];
typedef char PhotoEnemyManagerTimelineEventsAt4DD4[
    (offsetof(PhotoEnemyManager, timelineEventSlots) == 0x4dd4) ? 1 : -1];
typedef char PhotoEnemyManagerEclManagerAt4DF4[
    (offsetof(PhotoEnemyManager, eclManager) == 0x4df4) ? 1 : -1];
typedef char PhotoEnemyManagerEnemyAnmAt4DF8[
    (offsetof(PhotoEnemyManager, enemyAnm) == 0x4df8) ? 1 : -1];
typedef char PhotoEnemyManagerUnknown4DFCAt4DFC[
    (offsetof(PhotoEnemyManager, alternateEnemyAnm) == 0x4dfc) ? 1 : -1];
typedef char PhotoEnemyManagerEnemiesAt4E00[
    (offsetof(PhotoEnemyManager, enemyPool) == 0x4e00) ? 1 : -1];
typedef char PhotoEnemyManagerPhotoTargetsAt26AE00[
    (offsetof(PhotoEnemyManager, photoTargets) == 0x26ae00) ? 1 : -1];
typedef char PhotoEnemyManagerChainsAt26AE20[
    (offsetof(PhotoEnemyManager, calcChain) == 0x26ae20 &&
     offsetof(PhotoEnemyManager, drawChain) == 0x26ae24) ? 1 : -1];
typedef char PhotoEnemyManagerPhotoCardSessionAt26AE28[
    (offsetof(PhotoEnemyManager, eclPhotoCardSession) == 0x26ae28) ? 1 : -1];
typedef char PhotoEnemyManagerCountAt26AE2C[
    (offsetof(PhotoEnemyManager, activeEnemyCount) == 0x26ae2c) ? 1 : -1];
typedef char PhotoEnemyManagerSizeIs26AE30[
    (sizeof(PhotoEnemyManager) == 0x26ae30) ? 1 : -1];

extern PhotoEnemyManager *g_PhotoEnemyManager;

} // namespace th095
