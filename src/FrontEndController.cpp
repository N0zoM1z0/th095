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

struct FrontEndUpdateLocals
{
    AnmVm *submenuBackgroundRight;
    AnmVm *submenuBackgroundLeft;
    AnmVm *mainBackgroundRight;
    AnmVm *mainBackgroundLeft;
    i32 replayInterruptIndex;
    i32 gameInterruptIndex;
    u8 *rgb16Pixel;
    i32 rgb16X;
    i32 rgb16Y;
    u8 *argb32Pixel;
    i32 argb32X;
    i32 argb32Y;
    D3DLOCKED_RECT lockedRect;
    IDirect3DSurface8 *surface;
};

struct MainMenuVmPositions
{
    Float3 position11;
    Float3 position10;
    Float3 position9;
    Float3 position8;
    Float3 position7;
    Float3 position6;
    Float3 position17;
    Float3 position16;
    Float3 position15;
    Float3 position14;
    Float3 position13;
    Float3 position12;
    Float3 position5;
    Float3 position4;
    Float3 position3;
    Float3 position2;
    Float3 position1;
    Float3 position0;
};

typedef char FrontEndUpdateLocalsSizeIs3C[
    (sizeof(FrontEndUpdateLocals) == 0x3c) ? 1 : -1];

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

static __forceinline void FrontEndDrainQueueValue(ScenePreviewDataQueue *queue)
{
    u32 compilerStorage;
    FrontEndFreePoppedValue(reinterpret_cast<void *>(queue->Pop()));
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
    FrontEndUpdateLocals locals;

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
        locals.surface = NULL;
        this->sceneAnm->textures[1].texture->GetSurfaceLevel(0, &locals.surface);
        locals.surface->LockRect(&locals.lockedRect, NULL, 0);
        if (this->sceneAnm->textures[1].bytesPerPixel == 4)
        {
            for (locals.argb32Y = 0; locals.argb32Y < 192;
                 locals.argb32Y++)
            {
                locals.argb32Pixel =
                    reinterpret_cast<u8 *>(locals.lockedRect.pBits) +
                    locals.argb32Y * locals.lockedRect.Pitch;
                for (locals.argb32X = 0; locals.argb32X < 256;
                     locals.argb32X++)
                {
                    locals.argb32Pixel[0] = 0;
                    locals.argb32Pixel[1] = 0;
                    locals.argb32Pixel[2] = 0;
                    locals.argb32Pixel[3] = 0xff;
                    locals.argb32Pixel += 4;
                }
            }
        }
        else
        {
            for (locals.rgb16Y = 0; locals.rgb16Y < 192;
                 locals.rgb16Y++)
            {
                locals.rgb16Pixel =
                    reinterpret_cast<u8 *>(locals.lockedRect.pBits) +
                    locals.rgb16Y * locals.lockedRect.Pitch;
                for (locals.rgb16X = 0; locals.rgb16X < 256;
                     locals.rgb16X++)
                {
                    locals.rgb16Pixel[0] = 0;
                    locals.rgb16Pixel[1] = 0xf0;
                    locals.rgb16Pixel += 2;
                }
            }
        }
        locals.surface->UnlockRect();
        locals.surface->Release();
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
            g_Supervisor.FadeOutMusic(2.0f);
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
        if ((this->stateTimer.current < 40) != 0)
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
            for (locals.gameInterruptIndex = 0;
                 locals.gameInterruptIndex < SceneAnmVmIdArray::COUNT;
                 locals.gameInterruptIndex++)
            {
                g_AnmManager->SetInterrupt(
                    this->vmIds[locals.gameInterruptIndex],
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
                g_Supervisor.FadeOutMusic(2.0f);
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
        if ((this->stateTimer.current < 40) != 0)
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
            for (locals.replayInterruptIndex = 0;
                 locals.replayInterruptIndex < SceneAnmVmIdArray::COUNT;
                 locals.replayInterruptIndex++)
            {
                g_AnmManager->SetInterrupt(
                    this->vmIds[locals.replayInterruptIndex],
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
    locals.mainBackgroundLeft =
        this->vmIds.values[TITLE_ANM_SCRIPT_MAIN_BACKGROUND_LEFT].GetVm();
    locals.mainBackgroundRight =
        this->vmIds.values[TITLE_ANM_SCRIPT_MAIN_BACKGROUND_RIGHT].GetVm();
    if (locals.mainBackgroundLeft != NULL && locals.mainBackgroundRight != NULL)
    {
        locals.mainBackgroundRight->position = locals.mainBackgroundLeft->position;
        locals.mainBackgroundRight->position.x += 512.0f;
        locals.mainBackgroundRight->color1.color = locals.mainBackgroundLeft->color1.color;
    }

    locals.submenuBackgroundLeft =
        this->vmIds.values[TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_LEFT].GetVm();
    locals.submenuBackgroundRight =
        this->vmIds.values[TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_RIGHT].GetVm();
    if (locals.submenuBackgroundLeft != NULL && locals.submenuBackgroundRight != NULL)
    {
        locals.submenuBackgroundRight->position = locals.submenuBackgroundLeft->position;
        locals.submenuBackgroundRight->position.x += 512.0f;
        locals.submenuBackgroundRight->color1.color = locals.submenuBackgroundLeft->color1.color;
    }

    if (this->animationTimer.current % 5 == 0)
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
    MainMenuVmPositions positions;

    switch (this->state)
    {
    case FRONT_END_MAIN_MENU_STATE_INITIALIZE:
    {
        this->groupCursor.count = TITLE_MENU_CHOICE_COUNT;
        this->groupCursor.wraps = 1;
        this->state = FRONT_END_MAIN_MENU_STATE_ACTIVE;

#define CREATE_MAIN_MENU_VM(position, index, yValue)                           \
    positions.position.x = 64.0f;                                             \
    positions.position.y = yValue;                                            \
    positions.position.z = 0.0f;                                              \
    this->vmIds[index] =                                                      \
        this->sceneAnm->CreateVmAtScreen(index, &positions.position)
        CREATE_MAIN_MENU_VM(position0, TITLE_MENU_SCRIPT_START_STREAK, 130.0f);
        CREATE_MAIN_MENU_VM(position1, TITLE_MENU_SCRIPT_REPLAY_STREAK, 168.0f);
        CREATE_MAIN_MENU_VM(position2, TITLE_MENU_SCRIPT_MUSIC_ROOM_STREAK, 206.0f);
        CREATE_MAIN_MENU_VM(position3, TITLE_MENU_SCRIPT_OPTIONS_STREAK, 244.0f);
        CREATE_MAIN_MENU_VM(position4, TITLE_MENU_SCRIPT_HELP_STREAK, 282.0f);
        CREATE_MAIN_MENU_VM(position5, TITLE_MENU_SCRIPT_QUIT_STREAK, 320.0f);
        CREATE_MAIN_MENU_VM(position12, TITLE_MENU_SCRIPT_START_DIM_TEXT, 130.0f);
        CREATE_MAIN_MENU_VM(position13, TITLE_MENU_SCRIPT_REPLAY_DIM_TEXT, 168.0f);
        CREATE_MAIN_MENU_VM(position14, TITLE_MENU_SCRIPT_MUSIC_ROOM_DIM_TEXT, 206.0f);
        CREATE_MAIN_MENU_VM(position15, TITLE_MENU_SCRIPT_OPTIONS_DIM_TEXT, 244.0f);
        CREATE_MAIN_MENU_VM(position16, TITLE_MENU_SCRIPT_HELP_DIM_TEXT, 282.0f);
        CREATE_MAIN_MENU_VM(position17, TITLE_MENU_SCRIPT_QUIT_DIM_TEXT, 320.0f);
        CREATE_MAIN_MENU_VM(position6, TITLE_MENU_SCRIPT_START_BRIGHT_TEXT, 130.0f);
        CREATE_MAIN_MENU_VM(position7, TITLE_MENU_SCRIPT_REPLAY_BRIGHT_TEXT, 168.0f);
        CREATE_MAIN_MENU_VM(position8, TITLE_MENU_SCRIPT_MUSIC_ROOM_BRIGHT_TEXT, 206.0f);
        CREATE_MAIN_MENU_VM(position9, TITLE_MENU_SCRIPT_OPTIONS_BRIGHT_TEXT, 244.0f);
        CREATE_MAIN_MENU_VM(position10, TITLE_MENU_SCRIPT_HELP_BRIGHT_TEXT, 282.0f);
        CREATE_MAIN_MENU_VM(position11, TITLE_MENU_SCRIPT_QUIT_BRIGHT_TEXT, 320.0f);
#undef CREATE_MAIN_MENU_VM
        FrontEndResetTimer(&this->stateTimer);
    }
    case FRONT_END_MAIN_MENU_STATE_ACTIVE:
    if ((this->stateTimer.current < 30) != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    if ((this->stateTimer.current == 30) != 0)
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
            this->state = 0;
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
                FrontEndDrainQueueValue(&this->groupPreviewDataQueue);
            }
            while (this->scenePreviewDataQueue.Size() != 0)
            {
                FrontEndDrainQueueValue(&this->scenePreviewDataQueue);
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
            this->state = 0;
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
