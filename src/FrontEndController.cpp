#include "AnmManager.hpp"
#include "AnmDrawLayer.hpp"
#include "FrontEndController.hpp"
#include "TitleVersionAnm.hpp"
#include "TitleSharedAnm.hpp"
#include "TitleMenuAnm.hpp"
#include "SceneSelect.hpp"
#include "FrontEndGlobals.hpp"
#include "ReplayPlayback.hpp"
#include "SoundPlayer.hpp"
#include "ZunMath.hpp"
#include "GameplayGlobals.hpp"
#include "ControllerInputSlot.hpp"
#include "PhotoGameTask.hpp"

#include <d3d8.h>
#include <stdio.h>
#include <stdlib.h>

namespace th095
{



// This broadcast addresses only the script-indexed title.anm VM table.
// The version badge has its own handle and interrupt domain.
enum { TITLE_ANM_INTERRUPT_DISMISS_FOR_GAMEPLAY = 1 };

// The group cursor holds these choices on the title, not mission group IDs.
enum TitleMenuChoice
{
    TITLE_MENU_SCENE_SELECT = 0,
    TITLE_MENU_REPLAY = 1,
    TITLE_MENU_MUSIC_ROOM = 2,
    TITLE_MENU_OPTIONS = 3,
    TITLE_MENU_HELP = 4,
    TITLE_MENU_EXIT = 5,
    TITLE_MENU_CHOICE_COUNT = 6,
};

// Returning to the title resets the idle counter, not the demo rotation.
struct TitleAttractState
{
    i32 idleFrames;
    i32 nextDemoIndex;
};

TitleAttractState g_TitleAttractState;

static const i32 TITLE_ATTRACT_IDLE_FRAMES = 1800;
static const i32 TITLE_ATTRACT_DEMO_COUNT = 3;
#define TITLE_MUSIC_FADE_SECONDS 2.0f

enum
{
    // Frames the main menu animates in before it accepts input, and frames a
    // gameplay transition runs before the title assets are dismissed.
    TITLE_MENU_OPEN_FRAMES = 30,
    FRONT_END_GAMEPLAY_FADE_FRAMES = 40,
    TITLE_STREAK_SPAWN_INTERVAL = 5,
    // The part of the scene texture cleared to opaque black after loading.
    TITLE_SCENE_CLEAR_WIDTH = 256,
    TITLE_SCENE_CLEAR_HEIGHT = 192,
    ARGB8888_ALPHA_OPAQUE = 0xff,
    ARGB4444_ALPHA_OPAQUE_HIGH_BYTE = 0xf0,
};

// Backgrounds are split into two sprites placed side by side.
#define TITLE_BACKGROUND_SPRITE_WIDTH 512.0f
#define TITLE_MENU_X 64.0f
#define TITLE_MENU_ITEM_Y(choice) (130.0f + 38.0f * (choice))

static __forceinline u16 FrontEndInputAnd(u16 input, u16 mask)
{
    return input & mask;
}

static __forceinline u16 FrontEndUpInputMask()
{
    return TH_BUTTON_UP;
}

static __forceinline u16 FrontEndDownInputMask()
{
    return TH_BUTTON_DOWN;
}

static __forceinline i32 PrimaryWorkerActiveSnapshot()
{
    i32 active;
    ReadWorkerSignal(active, g_Supervisor.replayScanWorker.active);
    return active;
}

static __forceinline void FrontEndFreePoppedValue(void *block)
{
    free(block);
}

static __forceinline void FrontEndCreateSceneVm(
    FrontEndController *controller,
    i32 scriptIndex)
{
    controller->vmIds[scriptIndex] =
        controller->sceneAnm->CreateVm(scriptIndex, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
}

ChainCallbackResult FrontEndController::Update()
{
    AnmVm *submenuRightVm;
    AnmVm *leftSubmenuVm;
    AnmVm *rightCoverVm;
    AnmVm *leftTitleVm;
    i32 replayVm;
    i32 gameVm;
    u8 *pixel16;
    i32 column16;
    i32 line16;
    u8 *pixel32;
    i32 col32;
    i32 y32;
    D3DLOCKED_RECT lockInfo;
    IDirect3DSurface8 *level;

    switch (this->requestedState)
    {
    case FRONT_END_REQUESTED_STATE_INITIALIZE:
    {
        if (this->flagBits.titleLoadFailed)
        {
            g_Supervisor.StopReplayScan();
            g_Supervisor.requestedSceneState = SUPERVISOR_STATE_ERROR;
            return CHAIN_CALLBACK_RESULT_CONTINUE;
        }
        if (PrimaryWorkerActiveSnapshot() != 0)
        {
            return CHAIN_CALLBACK_RESULT_BREAK;
        }

        g_Supervisor.StopReplayScan();
        level = NULL;
        this->sceneAnm->textures[1].texture->GetSurfaceLevel(0, &level);
        level->LockRect(&lockInfo, NULL, 0);
        if (this->sceneAnm->textures[1].bytesPerPixel == 4)
        {
            for (y32 = 0; y32 < TITLE_SCENE_CLEAR_HEIGHT;
                 y32++)
            {
                pixel32 =
                    reinterpret_cast<u8 *>(lockInfo.pBits) +
                    y32 * lockInfo.Pitch;
                for (col32 = 0; col32 < TITLE_SCENE_CLEAR_WIDTH;
                     col32++)
                {
                    pixel32[0] = 0;
                    pixel32[1] = 0;
                    pixel32[2] = 0;
                    pixel32[3] = ARGB8888_ALPHA_OPAQUE;
                    pixel32 += 4;
                }
            }
        }
        else
        {
            for (line16 = 0; line16 < TITLE_SCENE_CLEAR_HEIGHT;
                 line16++)
            {
                pixel16 =
                    reinterpret_cast<u8 *>(lockInfo.pBits) +
                    line16 * lockInfo.Pitch;
                for (column16 = 0; column16 < TITLE_SCENE_CLEAR_WIDTH;
                     column16++)
                {
                    pixel16[0] = 0;
                    pixel16[1] = ARGB4444_ALPHA_OPAQUE_HIGH_BYTE;
                    pixel16 += 2;
                }
            }
        }
        level->UnlockRect();
        level->Release();
        g_TitleAttractState.idleFrames = 0;

        if (g_ReplayUsesArchive == REPLAY_PLAYBACK_SOURCE_LOOSE_FILE)
        {
            g_Supervisor.LoadMusic(0, "bgm/th09_00.wav");
            g_Supervisor.PlayMusic(0, 0);
        }
        else
        {
            this->entryMode = FRONT_END_ENTRY_MAIN_MENU;
            g_ReplayUsesArchive = REPLAY_PLAYBACK_SOURCE_LOOSE_FILE;
        }

        switch (this->entryMode)
        {
        case FRONT_END_ENTRY_MAIN_MENU:
        {
            this->requestedState = FRONT_END_REQUESTED_STATE_MAIN_MENU;
            FrontEndResetTimer(&this->stateTimer);
            this->state = FRONT_END_MAIN_MENU_STATE_INITIALIZE;
            FrontEndCreateSceneVm(this, TITLE_ANM_SCRIPT_MAIN_BACKGROUND_LEFT);
            FrontEndCreateSceneVm(this, TITLE_ANM_SCRIPT_MAIN_BACKGROUND_RIGHT);
            FrontEndCreateSceneVm(this, TITLE_ANM_SCRIPT_JAPANESE_LOGO);
            FrontEndCreateSceneVm(this, TITLE_ANM_SCRIPT_ENGLISH_SUBTITLE);
            this->versionBadgeVm = this->versionBadgeAnm->CreateVm(TITLE_VERSION_ANM_SCRIPT_BADGE, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
            FrontEndCreateSceneVm(this, TITLE_ANM_SCRIPT_COPYRIGHT);
            FrontEndCreateSceneVm(this, TITLE_ANM_SCRIPT_GRAIN_TOP);
            FrontEndCreateSceneVm(this, TITLE_ANM_SCRIPT_GRAIN_BOTTOM);
            break;
        }
        case FRONT_END_ENTRY_SCENE_SELECT:
        {
            this->requestedState = FRONT_END_REQUESTED_STATE_SCENE_SELECT;
            this->state = SCENE_SELECT_STATE_INITIALIZE;
            FrontEndResetTimer(&this->stateTimer);
            FrontEndCreateSceneVm(this, TITLE_ANM_SCRIPT_JAPANESE_LOGO);
            FrontEndCreateSceneVm(this, TITLE_ANM_SCRIPT_ENGLISH_SUBTITLE);
            this->versionBadgeVm = this->versionBadgeAnm->CreateVm(TITLE_VERSION_ANM_SCRIPT_BADGE, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
            FrontEndCreateSceneVm(this, TITLE_ANM_SCRIPT_COPYRIGHT);
            FrontEndCreateSceneVm(this, TITLE_ANM_SCRIPT_GRAIN_TOP);
            FrontEndCreateSceneVm(this, TITLE_ANM_SCRIPT_GRAIN_BOTTOM);
            this->entryMode = FRONT_END_ENTRY_MAIN_MENU;
            return CHAIN_CALLBACK_RESULT_CONTINUE;
        }
        case FRONT_END_ENTRY_REPLAY_BROWSER:
        {
            this->requestedState = FRONT_END_REQUESTED_STATE_REPLAY_BROWSER;
            this->state = REPLAY_BROWSER_STATE_INITIALIZE;
            FrontEndResetTimer(&this->stateTimer);
            this->groupCursor.Set(1);
            FrontEndCreateSceneVm(this, TITLE_ANM_SCRIPT_JAPANESE_LOGO);
            FrontEndCreateSceneVm(this, TITLE_ANM_SCRIPT_ENGLISH_SUBTITLE);
            this->versionBadgeVm = this->versionBadgeAnm->CreateVm(TITLE_VERSION_ANM_SCRIPT_BADGE, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
            FrontEndCreateSceneVm(this, TITLE_ANM_SCRIPT_COPYRIGHT);
            FrontEndCreateSceneVm(this, TITLE_ANM_SCRIPT_GRAIN_TOP);
            FrontEndCreateSceneVm(this, TITLE_ANM_SCRIPT_GRAIN_BOTTOM);
            this->entryMode = FRONT_END_ENTRY_MAIN_MENU;
            return CHAIN_CALLBACK_RESULT_CONTINUE;
        }
        default:
            break;
        }
    }
    case FRONT_END_REQUESTED_STATE_MAIN_MENU:
        this->UpdateMainMenu();
        break;

    case FRONT_END_REQUESTED_STATE_SCENE_SELECT:
        this->UpdateSceneSelect();
        break;

    case FRONT_END_REQUESTED_STATE_REPLAY_BROWSER:
        this->UpdateReplayBrowser();
        break;

    case FRONT_END_REQUESTED_STATE_OPTIONS:
        if (this->UpdateOptionsMenu() ==
            CHAIN_CALLBACK_RESULT_EXIT_GAME_ERROR)
        {
            return CHAIN_CALLBACK_RESULT_EXIT_GAME_ERROR;
        }
        break;

    case FRONT_END_REQUESTED_STATE_MUSIC_ROOM:
        this->UpdateMusicRoom();
        break;

    case FRONT_END_REQUESTED_STATE_HELP:
        this->UpdateHelpMenu();
        break;

    case FRONT_END_REQUESTED_STATE_START_GAME:
        if ((this->stateTimer.current == 1) != 0)
        {
            g_Supervisor.FadeOutMusic(TITLE_MUSIC_FADE_SECONDS);
            if (PrimaryWorkerActiveSnapshot() != 0)
            {
                return CHAIN_CALLBACK_RESULT_CONTINUE;
            }
            g_Supervisor.StopReplayScan();
            g_Supervisor.photoGameTask =
                PhotoGameTask::Create(REPLAY_MANAGER_RECORD);
            if (g_Supervisor.photoGameTask == NULL)
            {
                g_Supervisor.requestedSceneState = SUPERVISOR_STATE_EXIT;
            }
        }
        if ((this->stateTimer.current < FRONT_END_GAMEPLAY_FADE_FRAMES) != 0)
        {
            break;
        }
        if (this->transitionReady != 0)
        {
            if (g_ActivePhotoGameTask->gameplayLoadFailed)
            {
                g_Supervisor.requestedSceneState = SUPERVISOR_STATE_EXIT;
                break;
            }
            for (gameVm = 0;
                 gameVm < SceneAnmVmIdArray::COUNT;
                 gameVm++)
            {
                g_AnmManager->SetInterrupt(
                    this->vmIds[gameVm],
                    TITLE_ANM_INTERRUPT_DISMISS_FOR_GAMEPLAY);
            }
            this->versionBadgeVm.SetInterrupt(TITLE_VERSION_ANM_FADE_OUT);
            g_Supervisor.requestedSceneState = SUPERVISOR_STATE_PHOTO_GAME;
            if (g_ReplayUsesArchive == REPLAY_PLAYBACK_SOURCE_LOOSE_FILE)
            {
                g_Supervisor.PlayMusic(0, 0);
            }
            break;
        }
        break;

    case FRONT_END_REQUESTED_STATE_START_REPLAY:
        if ((this->stateTimer.current == 1) != 0)
        {
            if (g_ReplayUsesArchive == REPLAY_PLAYBACK_SOURCE_LOOSE_FILE)
            {
                g_Supervisor.FadeOutMusic(TITLE_MUSIC_FADE_SECONDS);
            }
            if (PrimaryWorkerActiveSnapshot() != 0)
            {
                return CHAIN_CALLBACK_RESULT_CONTINUE;
            }
            g_Supervisor.StopReplayScan();
            g_Supervisor.photoGameTask =
                PhotoGameTask::Create(REPLAY_MANAGER_PLAYBACK);
            if (g_Supervisor.photoGameTask == NULL)
            {
                g_Supervisor.requestedSceneState = SUPERVISOR_STATE_EXIT;
            }
        }
        if ((this->stateTimer.current < FRONT_END_GAMEPLAY_FADE_FRAMES) != 0)
        {
            break;
        }
        if (this->transitionReady != 0)
        {
            if (g_ActivePhotoGameTask->gameplayLoadFailed)
            {
                g_Supervisor.requestedSceneState = SUPERVISOR_STATE_EXIT;
                break;
            }
            for (replayVm = 0;
                 replayVm < SceneAnmVmIdArray::COUNT;
                 replayVm++)
            {
                g_AnmManager->SetInterrupt(
                    this->vmIds[replayVm],
                    TITLE_ANM_INTERRUPT_DISMISS_FOR_GAMEPLAY);
            }
            this->versionBadgeVm.SetInterrupt(TITLE_VERSION_ANM_FADE_OUT);
            g_Supervisor.requestedSceneState = SUPERVISOR_STATE_START_REPLAY;
            if (g_ReplayUsesArchive == REPLAY_PLAYBACK_SOURCE_LOOSE_FILE)
            {
                g_Supervisor.PlayMusic(0, 0);
            }
            break;
        }
        break;

    case FRONT_END_REQUESTED_STATE_EXIT:
        if (PrimaryWorkerActiveSnapshot() != 0)
        {
            return CHAIN_CALLBACK_RESULT_CONTINUE;
        }
        g_Supervisor.StopReplayScan();
        g_Supervisor.requestedSceneState = SUPERVISOR_STATE_EXIT;
        break;
    }

    // The right-hand sprite follows its paired left sprite by 512 pixels.
    // Copy the tint as well, including Scene Select's group color.
    leftTitleVm =
        this->vmIds.values[TITLE_ANM_SCRIPT_MAIN_BACKGROUND_LEFT].GetVm();
    rightCoverVm =
        this->vmIds.values[TITLE_ANM_SCRIPT_MAIN_BACKGROUND_RIGHT].GetVm();
    if (leftTitleVm != NULL && rightCoverVm != NULL)
    {
        rightCoverVm->position = leftTitleVm->position;
        rightCoverVm->position.x += TITLE_BACKGROUND_SPRITE_WIDTH;
        rightCoverVm->color1.color = leftTitleVm->color1.color;
    }

    leftSubmenuVm =
        this->vmIds.values[TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_LEFT].GetVm();
    submenuRightVm =
        this->vmIds.values[TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_RIGHT].GetVm();
    if (leftSubmenuVm != NULL && submenuRightVm != NULL)
    {
        submenuRightVm->position = leftSubmenuVm->position;
        submenuRightVm->position.x += TITLE_BACKGROUND_SPRITE_WIDTH;
        submenuRightVm->color1.color = leftSubmenuVm->color1.color;
    }

    if (this->animationTimer.current % TITLE_STREAK_SPAWN_INTERVAL == 0)
    {
        this->sceneAnm->CreateVm(TITLE_ANM_SCRIPT_VERTICAL_STREAK, ANM_DRAW_LAYER_BEFORE_LOW_BACKGROUND);
    }
    this->stateTimer.Tick();
    this->animationTimer.Tick();
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

void FrontEndController::CloseMainMenu()
{
    this->vmIds.SetInterrupt(TITLE_MENU_SCRIPT_START_STREAK, TITLE_MENU_ROW_DISMISS);
    this->vmIds.SetInterrupt(TITLE_MENU_SCRIPT_REPLAY_STREAK, TITLE_MENU_ROW_DISMISS);
    this->vmIds.SetInterrupt(TITLE_MENU_SCRIPT_MUSIC_ROOM_STREAK, TITLE_MENU_ROW_DISMISS);
    this->vmIds.SetInterrupt(TITLE_MENU_SCRIPT_OPTIONS_STREAK, TITLE_MENU_ROW_DISMISS);
    this->vmIds.SetInterrupt(TITLE_MENU_SCRIPT_QUIT_STREAK, TITLE_MENU_ROW_DISMISS);
    this->vmIds.SetInterrupt(TITLE_MENU_SCRIPT_START_BRIGHT_TEXT, TITLE_MENU_ROW_DISMISS);
    this->vmIds.SetInterrupt(TITLE_MENU_SCRIPT_REPLAY_BRIGHT_TEXT, TITLE_MENU_ROW_DISMISS);
    this->vmIds.SetInterrupt(TITLE_MENU_SCRIPT_MUSIC_ROOM_BRIGHT_TEXT, TITLE_MENU_ROW_DISMISS);
    this->vmIds.SetInterrupt(TITLE_MENU_SCRIPT_OPTIONS_BRIGHT_TEXT, TITLE_MENU_ROW_DISMISS);
    this->vmIds.SetInterrupt(TITLE_MENU_SCRIPT_QUIT_BRIGHT_TEXT, TITLE_MENU_ROW_DISMISS);
    this->vmIds.SetInterrupt(TITLE_MENU_SCRIPT_START_DIM_TEXT, TITLE_MENU_ROW_DISMISS);
    this->vmIds.SetInterrupt(TITLE_MENU_SCRIPT_REPLAY_DIM_TEXT, TITLE_MENU_ROW_DISMISS);
    this->vmIds.SetInterrupt(TITLE_MENU_SCRIPT_MUSIC_ROOM_DIM_TEXT, TITLE_MENU_ROW_DISMISS);
    this->vmIds.SetInterrupt(TITLE_MENU_SCRIPT_OPTIONS_DIM_TEXT, TITLE_MENU_ROW_DISMISS);
    this->vmIds.SetInterrupt(TITLE_MENU_SCRIPT_QUIT_DIM_TEXT, TITLE_MENU_ROW_DISMISS);
    this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_MAIN_BACKGROUND_LEFT, TITLE_ANM_BACKGROUND_FADE_OUT);
    this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_MAIN_BACKGROUND_RIGHT, TITLE_ANM_BACKGROUND_FADE_OUT);
    this->vmIds.SetInterrupt(TITLE_MENU_SCRIPT_HELP_STREAK, TITLE_MENU_ROW_DISMISS);
    this->vmIds.SetInterrupt(TITLE_MENU_SCRIPT_HELP_BRIGHT_TEXT, TITLE_MENU_ROW_DISMISS);
    this->vmIds.SetInterrupt(TITLE_MENU_SCRIPT_HELP_DIM_TEXT, TITLE_MENU_ROW_DISMISS);
}

void FrontEndController::UpdateMainMenuSelection()
{
    g_AnmManager->SetInterrupt(
        this->vmIds.values[TITLE_MENU_SCRIPT_START_STREAK],
        (this->GetSelectedGroup() != TITLE_MENU_SCENE_SELECT) + static_cast<i32>(TITLE_MENU_ROW_SELECT));
    g_AnmManager->SetInterrupt(
        this->vmIds.values[TITLE_MENU_SCRIPT_START_BRIGHT_TEXT],
        (this->GetSelectedGroup() != TITLE_MENU_SCENE_SELECT) + static_cast<i32>(TITLE_MENU_ROW_SELECT));
    g_AnmManager->SetInterrupt(
        this->vmIds.values[TITLE_MENU_SCRIPT_REPLAY_STREAK],
        (this->GetSelectedGroup() != TITLE_MENU_REPLAY) + static_cast<i32>(TITLE_MENU_ROW_SELECT));
    g_AnmManager->SetInterrupt(
        this->vmIds.values[TITLE_MENU_SCRIPT_REPLAY_BRIGHT_TEXT],
        (this->GetSelectedGroup() != TITLE_MENU_REPLAY) + static_cast<i32>(TITLE_MENU_ROW_SELECT));
    g_AnmManager->SetInterrupt(
        this->vmIds.values[TITLE_MENU_SCRIPT_MUSIC_ROOM_STREAK],
        (this->GetSelectedGroup() != TITLE_MENU_MUSIC_ROOM) + static_cast<i32>(TITLE_MENU_ROW_SELECT));
    g_AnmManager->SetInterrupt(
        this->vmIds.values[TITLE_MENU_SCRIPT_MUSIC_ROOM_BRIGHT_TEXT],
        (this->GetSelectedGroup() != TITLE_MENU_MUSIC_ROOM) + static_cast<i32>(TITLE_MENU_ROW_SELECT));
    g_AnmManager->SetInterrupt(
        this->vmIds.values[TITLE_MENU_SCRIPT_OPTIONS_STREAK],
        (this->GetSelectedGroup() != TITLE_MENU_OPTIONS) + static_cast<i32>(TITLE_MENU_ROW_SELECT));
    g_AnmManager->SetInterrupt(
        this->vmIds.values[TITLE_MENU_SCRIPT_OPTIONS_BRIGHT_TEXT],
        (this->GetSelectedGroup() != TITLE_MENU_OPTIONS) + static_cast<i32>(TITLE_MENU_ROW_SELECT));
    g_AnmManager->SetInterrupt(
        this->vmIds.values[TITLE_MENU_SCRIPT_HELP_STREAK],
        (this->GetSelectedGroup() != TITLE_MENU_HELP) + static_cast<i32>(TITLE_MENU_ROW_SELECT));
    g_AnmManager->SetInterrupt(
        this->vmIds.values[TITLE_MENU_SCRIPT_HELP_BRIGHT_TEXT],
        (this->GetSelectedGroup() != TITLE_MENU_HELP) + static_cast<i32>(TITLE_MENU_ROW_SELECT));
    g_AnmManager->SetInterrupt(
        this->vmIds.values[TITLE_MENU_SCRIPT_QUIT_STREAK],
        (this->GetSelectedGroup() != TITLE_MENU_EXIT) + static_cast<i32>(TITLE_MENU_ROW_SELECT));
    g_AnmManager->SetInterrupt(
        this->vmIds.values[TITLE_MENU_SCRIPT_QUIT_BRIGHT_TEXT],
        (this->GetSelectedGroup() != TITLE_MENU_EXIT) + static_cast<i32>(TITLE_MENU_ROW_SELECT));
    g_AnmManager->SetInterrupt(
        this->vmIds.values[TITLE_MENU_SCRIPT_START_DIM_TEXT],
        (this->GetSelectedGroup() != TITLE_MENU_SCENE_SELECT) + static_cast<i32>(TITLE_MENU_ROW_SELECT));
    g_AnmManager->SetInterrupt(
        this->vmIds.values[TITLE_MENU_SCRIPT_REPLAY_DIM_TEXT],
        (this->GetSelectedGroup() != TITLE_MENU_REPLAY) + static_cast<i32>(TITLE_MENU_ROW_SELECT));
    g_AnmManager->SetInterrupt(
        this->vmIds.values[TITLE_MENU_SCRIPT_MUSIC_ROOM_DIM_TEXT],
        (this->GetSelectedGroup() != TITLE_MENU_MUSIC_ROOM) + static_cast<i32>(TITLE_MENU_ROW_SELECT));
    g_AnmManager->SetInterrupt(
        this->vmIds.values[TITLE_MENU_SCRIPT_OPTIONS_DIM_TEXT],
        (this->GetSelectedGroup() != TITLE_MENU_OPTIONS) + static_cast<i32>(TITLE_MENU_ROW_SELECT));
    g_AnmManager->SetInterrupt(
        this->vmIds.values[TITLE_MENU_SCRIPT_HELP_DIM_TEXT],
        (this->GetSelectedGroup() != TITLE_MENU_HELP) + static_cast<i32>(TITLE_MENU_ROW_SELECT));
    g_AnmManager->SetInterrupt(
        this->vmIds.values[TITLE_MENU_SCRIPT_QUIT_DIM_TEXT],
        (this->GetSelectedGroup() != TITLE_MENU_EXIT) + static_cast<i32>(TITLE_MENU_ROW_SELECT));
}

ChainCallbackResult FrontEndController::UpdateMainMenu()
{
    switch (this->state)
    {
    case FRONT_END_MAIN_MENU_STATE_INITIALIZE:
    {
        this->groupCursor.count = TITLE_MENU_CHOICE_COUNT;
        this->groupCursor.wraps = 1;
        this->state = FRONT_END_MAIN_MENU_STATE_ACTIVE;

// Each VM gets its own block-scoped position; VC7.1 places those in call order.
#define CREATE_MAIN_MENU_VM(index, yValue)                                    \
    {                                                                         \
        Float3 position;                                                      \
        position.x = TITLE_MENU_X;                                            \
        position.y = yValue;                                                  \
        position.z = 0.0f;                                                    \
        this->vmIds[index] =                                                  \
            this->sceneAnm->CreateVmAtScreen(index, &position);               \
    }
        CREATE_MAIN_MENU_VM(TITLE_MENU_SCRIPT_START_STREAK,
                            TITLE_MENU_ITEM_Y(TITLE_MENU_SCENE_SELECT));
        CREATE_MAIN_MENU_VM(TITLE_MENU_SCRIPT_REPLAY_STREAK,
                            TITLE_MENU_ITEM_Y(TITLE_MENU_REPLAY));
        CREATE_MAIN_MENU_VM(TITLE_MENU_SCRIPT_MUSIC_ROOM_STREAK,
                            TITLE_MENU_ITEM_Y(TITLE_MENU_MUSIC_ROOM));
        CREATE_MAIN_MENU_VM(TITLE_MENU_SCRIPT_OPTIONS_STREAK,
                            TITLE_MENU_ITEM_Y(TITLE_MENU_OPTIONS));
        CREATE_MAIN_MENU_VM(TITLE_MENU_SCRIPT_HELP_STREAK,
                            TITLE_MENU_ITEM_Y(TITLE_MENU_HELP));
        CREATE_MAIN_MENU_VM(TITLE_MENU_SCRIPT_QUIT_STREAK,
                            TITLE_MENU_ITEM_Y(TITLE_MENU_EXIT));
        CREATE_MAIN_MENU_VM(TITLE_MENU_SCRIPT_START_DIM_TEXT,
                            TITLE_MENU_ITEM_Y(TITLE_MENU_SCENE_SELECT));
        CREATE_MAIN_MENU_VM(TITLE_MENU_SCRIPT_REPLAY_DIM_TEXT,
                            TITLE_MENU_ITEM_Y(TITLE_MENU_REPLAY));
        CREATE_MAIN_MENU_VM(TITLE_MENU_SCRIPT_MUSIC_ROOM_DIM_TEXT,
                            TITLE_MENU_ITEM_Y(TITLE_MENU_MUSIC_ROOM));
        CREATE_MAIN_MENU_VM(TITLE_MENU_SCRIPT_OPTIONS_DIM_TEXT,
                            TITLE_MENU_ITEM_Y(TITLE_MENU_OPTIONS));
        CREATE_MAIN_MENU_VM(TITLE_MENU_SCRIPT_HELP_DIM_TEXT,
                            TITLE_MENU_ITEM_Y(TITLE_MENU_HELP));
        CREATE_MAIN_MENU_VM(TITLE_MENU_SCRIPT_QUIT_DIM_TEXT,
                            TITLE_MENU_ITEM_Y(TITLE_MENU_EXIT));
        CREATE_MAIN_MENU_VM(TITLE_MENU_SCRIPT_START_BRIGHT_TEXT,
                            TITLE_MENU_ITEM_Y(TITLE_MENU_SCENE_SELECT));
        CREATE_MAIN_MENU_VM(TITLE_MENU_SCRIPT_REPLAY_BRIGHT_TEXT,
                            TITLE_MENU_ITEM_Y(TITLE_MENU_REPLAY));
        CREATE_MAIN_MENU_VM(TITLE_MENU_SCRIPT_MUSIC_ROOM_BRIGHT_TEXT,
                            TITLE_MENU_ITEM_Y(TITLE_MENU_MUSIC_ROOM));
        CREATE_MAIN_MENU_VM(TITLE_MENU_SCRIPT_OPTIONS_BRIGHT_TEXT,
                            TITLE_MENU_ITEM_Y(TITLE_MENU_OPTIONS));
        CREATE_MAIN_MENU_VM(TITLE_MENU_SCRIPT_HELP_BRIGHT_TEXT,
                            TITLE_MENU_ITEM_Y(TITLE_MENU_HELP));
        CREATE_MAIN_MENU_VM(TITLE_MENU_SCRIPT_QUIT_BRIGHT_TEXT,
                            TITLE_MENU_ITEM_Y(TITLE_MENU_EXIT));
#undef CREATE_MAIN_MENU_VM
        FrontEndResetTimer(&this->stateTimer);
    }
    case FRONT_END_MAIN_MENU_STATE_ACTIVE:
    if ((this->stateTimer.current < TITLE_MENU_OPEN_FRAMES) != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    if ((this->stateTimer.current == TITLE_MENU_OPEN_FRAMES) != 0)
    {
        this->UpdateMainMenuSelection();
    }

    this->groupCursor.SaveCurrent();
    if ((u16)(FrontEndInputAnd(g_ControllerInputSlots[0].pressed, TH_BUTTON_UP) != 0 ||
              (g_ControllerInputSlots[0].repeat & FrontEndUpInputMask()) != 0) != 0)
    {
        this->groupCursor.Move(-1);
    }
    if ((u16)(FrontEndInputAnd(g_ControllerInputSlots[0].pressed, TH_BUTTON_DOWN) != 0 ||
              (g_ControllerInputSlots[0].repeat & FrontEndDownInputMask()) != 0) != 0)
    {
        this->groupCursor.Move(1);
    }
    if (this->groupCursor.HasChanged())
    {
        g_SoundPlayer.PlaySoundByIdx(SOUND_MOVE_MENU, 0);
        this->UpdateMainMenuSelection();
    }

    if (FrontEndInputAnd(g_ControllerInputSlots[0].current, TH_BUTTON_DEMO_INTERRUPT) != 0)
    {
        g_TitleAttractState.idleFrames = 0;
    }
    else
    {
        g_TitleAttractState.idleFrames++;
        if (g_TitleAttractState.idleFrames >= TITLE_ATTRACT_IDLE_FRAMES)
        {
            g_TitleAttractState.idleFrames = 0;
            g_ReplayUsesArchive = REPLAY_PLAYBACK_SOURCE_ARCHIVE;
            sprintf(g_SelectedReplayPath, "demo/demo%d.rpy", g_TitleAttractState.nextDemoIndex);
            g_TitleAttractState.nextDemoIndex++;
            g_TitleAttractState.nextDemoIndex %= TITLE_ATTRACT_DEMO_COUNT;
            this->requestedState = FRONT_END_REQUESTED_STATE_START_REPLAY;
            FrontEndResetTimer(&this->stateTimer);
            this->state = FRONT_END_MAIN_MENU_STATE_INITIALIZE;
            break;
        }
    }

    if (FrontEndInputAnd(g_ControllerInputSlots[0].pressed, TH_BUTTON_MENU_CONFIRM) != 0)
    {
        g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
        switch (this->groupCursor.GetCurrent())
        {
        case TITLE_MENU_SCENE_SELECT:
        {
            this->CloseMainMenu();
            this->requestedState = FRONT_END_REQUESTED_STATE_SCENE_SELECT;
            this->state = SCENE_SELECT_STATE_INITIALIZE;
            FrontEndResetTimer(&this->stateTimer);
            while (PrimaryWorkerActiveSnapshot() != 0)
            {
                Sleep(1);
            }
            while (this->groupPreviewDataQueue.Size() != 0)
            {
                FrontEndFreePoppedValue(reinterpret_cast<void *>(this->groupPreviewDataQueue.Pop()));
            }
            while (this->scenePreviewDataQueue.Size() != 0)
            {
                FrontEndFreePoppedValue(reinterpret_cast<void *>(this->scenePreviewDataQueue.Pop()));
            }
            WriteSceneQueueWord32(this->groupPreviewSizeQueue.words[SCENE_QUEUE_COUNT_WORD].value, 0);
            WriteSceneQueueWord32(this->scenePreviewSizeQueue.words[SCENE_QUEUE_COUNT_WORD].value, 0);
            WriteSceneQueueWord32(this->groupPreviewQueue.words[SCENE_QUEUE_COUNT_WORD].value, 0);
            WriteSceneQueueWord32(this->scenePreviewQueue.words[SCENE_QUEUE_COUNT_WORD].value, 0);
            WriteSceneQueueWord32(this->loadedGroupQueue.words[SCENE_QUEUE_COUNT_WORD].value, 0);
            WriteSceneQueueWord32(this->selectionQueue.words[SCENE_QUEUE_COUNT_WORD].value, 0);
            WriteSceneQueueWord32(this->loadedSceneQueue.words[SCENE_QUEUE_COUNT_WORD].value, 0);
            this->pendingTextures.count = 0;
            this->faceAssetQueue.count = 0;
            this->lastQueuedFaceAssetIndex = SCENE_FACE_NOT_QUEUED;
            return CHAIN_CALLBACK_RESULT_CONTINUE;
        }
        case TITLE_MENU_REPLAY:
            this->CloseMainMenu();
            this->requestedState = FRONT_END_REQUESTED_STATE_REPLAY_BROWSER;
            this->state = REPLAY_BROWSER_STATE_INITIALIZE;
            FrontEndResetTimer(&this->stateTimer);
            return CHAIN_CALLBACK_RESULT_CONTINUE;
        case TITLE_MENU_OPTIONS:
            this->CloseMainMenu();
            this->requestedState = FRONT_END_REQUESTED_STATE_OPTIONS;
            this->state = OPTIONS_MENU_STATE_INITIALIZE;
            FrontEndResetTimer(&this->stateTimer);
            return CHAIN_CALLBACK_RESULT_CONTINUE;
        case TITLE_MENU_MUSIC_ROOM:
            // The target emits the state-7 block before state 8, while its
            // adjacent switch table routes menu row 2 to state 8 and row 3
            // to state 7.  Keeping the cases in this source order preserves
            // both the target block chronology and the real menu semantics;
            // ordering these labels numerically makes a relocation-normalized
            // COFF comparison look exact while swapping Music Room/Options in
            // the fully linked executable.
            this->CloseMainMenu();
            this->requestedState = FRONT_END_REQUESTED_STATE_MUSIC_ROOM;
            this->state = MUSIC_ROOM_STATE_INITIALIZE;
            FrontEndResetTimer(&this->stateTimer);
            return CHAIN_CALLBACK_RESULT_CONTINUE;
        case TITLE_MENU_HELP:
            this->CloseMainMenu();
            this->requestedState = FRONT_END_REQUESTED_STATE_HELP;
            this->state = HELP_MENU_INITIALIZE;
            FrontEndResetTimer(&this->stateTimer);
            return CHAIN_CALLBACK_RESULT_CONTINUE;
        case TITLE_MENU_EXIT:
        exitMainMenu:
            this->requestedState = FRONT_END_REQUESTED_STATE_EXIT;
            this->state = FRONT_END_MAIN_MENU_STATE_INITIALIZE;
            FrontEndResetTimer(&this->stateTimer);
            return CHAIN_CALLBACK_RESULT_CONTINUE;
        }
    }

    if (FrontEndInputAnd(g_ControllerInputSlots[0].pressed, TH_BUTTON_MENU_CANCEL) != 0)
    {
        g_SoundPlayer.PlaySoundByIdx(SOUND_BACK, 0);
        if (this->groupCursor.GetCurrent() == TITLE_MENU_EXIT)
        {
            goto exitMainMenu;
        }
        this->groupCursor.Set(TITLE_MENU_EXIT);
        this->UpdateMainMenuSelection();
    }
    break;
    default:
        break;
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

} // namespace th095
