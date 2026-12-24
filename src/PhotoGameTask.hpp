#ifndef TH095_PHOTO_GAME_TASK_HPP
#define TH095_PHOTO_GAME_TASK_HPP

#include "Main.hpp"
#include "PhotoGameTaskOwner.hpp"
#include "ReplayManagerMode.hpp"
#include "SupervisorMemberConstruction.hpp"
#include "ZunTimer.hpp"

// HUD text fades while Aya is near the top of the playfield.
#define PHOTO_HUD_DIMMED_Y 64.0f
#define PHOTO_HUD_OPAQUE_Y 128.0f

namespace th095
{

enum
{
    PHOTO_HUD_DIMMED_ALPHA = 0x40,
    PHOTO_HUD_OPAQUE_ALPHA = 0xff,
    // The opacity ramp covers 1 << 6 = 64 units.
    PHOTO_HUD_FADE_SHIFT = 6,
};

struct Background;
struct PhotoBulletManager;
struct PhotoEffectManager;
struct PhotoEnemyManager;
struct PhotoFrontManager;
struct PhotoPlayer;
struct PhotoItemManager;
struct PhotoStage;
struct ReplayManager;
struct ResultScreen;

struct PhotoCompletionCountdown
{
    i32 hudEnabled; // ECL stores the initial countdown value; the HUD tests for nonzero.
    ZunTimer timer;
};

// The active photography task and its owned subsystem pointers.
struct PhotoGameTask
{
    Background *background;                 // +0x000
    PhotoFrontManager *front;                // +0x004
    PhotoBulletManager *bullets;         // +0x008
    PhotoPlayer *player;             // +0x00c
    ReplayManager *replay;                   // +0x010
    PhotoEnemyManager *enemies;          // +0x014
    PhotoStage *photoOverlay;               // +0x018
    PhotoItemManager *items;                // +0x01c
    ResultScreen *pause;                     // +0x020
    PhotoEffectManager *lasers;              // +0x024
    ZunTimer stageTimer;                     // +0x028
    GameConfigurationConstructionAdapter runtimeConfig;        // +0x034
    union
    {
        u32 flags;                           // +0x0fc
        struct
        {
            u32 captureActive : 1;
            u32 capturedPhotoActive : 1;
            u32 gameplayLoadActive : 1;
            u32 gameplayLoadFailed : 1;
            u32 resultScreenActive : 1;
            u32 playerDeathTransitionComplete : 1;
            u32 photoLimitTransitionComplete : 1;
            u32 resetFpsSample : 1;
            u32 unknownFlag8 : 1;
            u32 photoSoundSuppressed : 1;
            u32 photoTransitionActive : 1;
            u32 unknownFlags11_31 : 21;
        };
    };
    i32 bestShotIndex;                       // +0x100
    PhotoCompletionCountdown completion;    // +0x104
    i32 score;                               // +0x114
    ChainElem *calcChain;                    // +0x118
    ChainElem *drawChain;                    // +0x11c
    ReplayManagerMode replayMode;            // +0x120

    PhotoGameTask();
    ~PhotoGameTask();

    static PhotoGameTask *__fastcall Create(ReplayManagerMode replayMode);
    void Destroy();
    static void __fastcall Load(void *argument);
    static ChainCallbackResult __fastcall OnUpdate(void *argument);
    static ChainCallbackResult __fastcall OnDraw(void *argument);
    i32 InitializeSubsystems();
    ChainCallbackResult Update();
    ChainCallbackResult DrawHud();
};

typedef char PhotoGameTaskSizeIs124[
    (sizeof(PhotoGameTask) == 0x124) ? 1 : -1];
typedef char PhotoGameTaskConfigAt34[
    (offsetof(PhotoGameTask, runtimeConfig) == 0x34) ? 1 : -1];
typedef char PhotoGameTaskFlagsAtFC[
    (offsetof(PhotoGameTask, flags) == 0xfc) ? 1 : -1];
typedef char PhotoGameTaskCompletionAt104[
    (offsetof(PhotoGameTask, completion) == 0x104) ? 1 : -1];
typedef char PhotoGameTaskCompletionActiveAt104[
    (offsetof(PhotoGameTask, completion.hudEnabled) == 0x104) ? 1 : -1];
typedef char PhotoGameTaskCompletionTimerAt108[
    (offsetof(PhotoGameTask, completion.timer) == 0x108) ? 1 : -1];
typedef char PhotoGameTaskChainsAt118[
    (offsetof(PhotoGameTask, calcChain) == 0x118) ? 1 : -1];

} // namespace th095

#endif
