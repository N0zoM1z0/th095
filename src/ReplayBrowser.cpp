#include "ReplayBrowser.hpp"
#include "AnmDrawLayer.hpp"
#include "AnmManager.hpp"
#include "ControllerInputSlot.hpp"
#include "FrontEndController.hpp"
#include "TitleVersionAnm.hpp"
#include "TitleSharedAnm.hpp"
#include "ReplayManager.hpp"
#include "ReplayPlayback.hpp"
#include "SceneSelect.hpp"
#include "SoundPlayer.hpp"
#include "SupervisorLockSlot.hpp"

#include <direct.h>
#include <stdio.h>
#include <string.h>

namespace th095
{

// Replay Browser scripts in title.anm. Each handle is stored by script index.
enum ReplayBrowserAnmScript
{
    REPLAY_BROWSER_ANM_SCRIPT_HEADING = 0x1f,
    REPLAY_BROWSER_ANM_SCRIPT_NAVIGATION_HINT = 0x47,
};

enum ReplayBrowserAnmInterrupt
{
    REPLAY_BROWSER_ANM_DISMISS = 1,
};

// Target 0x004BDECC remembers the browser cursor.
i32 g_ReplayBrowserSelection;

static __forceinline void ReplayBrowserCreateVmAt(FrontEndController *view, i32 index)
{
    view->vmIds[index] = view->sceneAnm->CreateVm(index, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
}

struct ReplayBrowserLoadLocals
{
    i32 scanFinished1;
    i32 i;
    char path[MAX_PATH];
    FrontEndController *browser;
    WIN32_FIND_DATAA findData;
    i32 slot;
    HANDLE findHandle;
};

typedef char ReplayBrowserLoadLocalsSizeIs258[
    (sizeof(ReplayBrowserLoadLocals) == 0x258) ? 1 : -1];
typedef char ReplayBrowserLoadPathAt08[
    (offsetof(ReplayBrowserLoadLocals, path) == 0x08) ? 1 : -1];
typedef char ReplayBrowserLoadFindDataAt110[
    (offsetof(ReplayBrowserLoadLocals, findData) == 0x110) ? 1 : -1];

inline u16 GetReplayBrowserPressedButtons(u16 buttons)
{
    return g_ControllerInputSlots[0].pressed & buttons;
}

inline u16 IsReplayBrowserMenuInputPressed(u16 buttons)
{
    return (u16)((GetReplayBrowserPressedButtons(buttons) != 0) ||
                 ((g_ControllerInputSlots[0].repeat & buttons) != 0));
}

ChainCallbackResult FrontEndController::UpdateReplayBrowser()
{
    i32 i;
    i32 replayIndex;

    switch (this->state)
    {
    case REPLAY_BROWSER_STATE_INITIALIZE:
        g_Supervisor.StopReplayScan();

        g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;
        for (i = 0; i < REPLAY_BROWSER_SLOT_COUNT; i++)
        {
            if (this->replays[i] != NULL)
            {
                delete this->replays[i];
                this->replays[i] = NULL;
            }
        }
        g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;

        g_Supervisor.StartReplayScan(
            LoadReplayBrowserEntries, NULL);

        FrontEndResetTimer(&this->stateTimer);
        this->groupCursor.Push();
        this->groupCursor.count = REPLAY_BROWSER_PAGE_COUNT;
        this->groupCursor.wraps = 1;
        this->groupCursor.Set(g_ReplayBrowserSelection / REPLAY_BROWSER_ROWS_PER_PAGE);
        this->state = REPLAY_BROWSER_STATE_BROWSE;
        // The browser clears the shared scene-selection field on entry.
        this->selectedScoreEntryIndex = 0;

        ReplayBrowserCreateVmAt(this, TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_LEFT);
        ReplayBrowserCreateVmAt(this, TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_RIGHT);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_JAPANESE_LOGO, TITLE_ANM_LOGO_ENTER_SUBMENU);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_ENGLISH_SUBTITLE, TITLE_ANM_LOGO_ENTER_SUBMENU);
        this->versionBadgeVm.SetInterrupt(TITLE_VERSION_ANM_DIM_IN_SUBMENU);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_COPYRIGHT, TITLE_ANM_LOGO_ENTER_SUBMENU);
        ReplayBrowserCreateVmAt(this, REPLAY_BROWSER_ANM_SCRIPT_HEADING);
        ReplayBrowserCreateVmAt(this, REPLAY_BROWSER_ANM_SCRIPT_NAVIGATION_HINT);

        this->secondaryCursor.count = REPLAY_BROWSER_ROWS_PER_PAGE;
        this->secondaryCursor.wraps = 1;
        this->secondaryCursor.Set(g_ReplayBrowserSelection % REPLAY_BROWSER_ROWS_PER_PAGE);
        g_ReplayBrowserSelection = 0;

    case REPLAY_BROWSER_STATE_BROWSE:
        if (this->stateTimer < 30)
        {
            return CHAIN_CALLBACK_RESULT_CONTINUE;
        }

        this->groupCursor.SaveCurrent();
        if (IsReplayBrowserMenuInputPressed(TH_BUTTON_LEFT))
        {
            this->groupCursor.Move(-1);
        }
        if (IsReplayBrowserMenuInputPressed(TH_BUTTON_RIGHT))
        {
            this->groupCursor.Move(1);
        }
        if (this->groupCursor.HasChanged())
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_MOVE_MENU, 0);
        }

        this->secondaryCursor.SaveCurrent();
        if (IsReplayBrowserMenuInputPressed(TH_BUTTON_UP))
        {
            this->secondaryCursor.Move(-1);
        }
        if (IsReplayBrowserMenuInputPressed(TH_BUTTON_DOWN))
        {
            this->secondaryCursor.Move(1);
        }
        if (this->secondaryCursor.HasChanged())
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_MOVE_MENU, 0);
        }

        if (GetReplayBrowserPressedButtons(TH_BUTTON_MENU_CONFIRM) != 0)
        {
            replayIndex = this->groupCursor.GetCurrent() * REPLAY_BROWSER_ROWS_PER_PAGE +
                          this->secondaryCursor.GetCurrent();
            if (this->replays[replayIndex] == NULL ||
                this->replays[replayIndex]->activeInputData == NULL)
            {
                g_SoundPlayer.PlaySoundByIdx(SOUND_INVALID, 0);
            }
            else
            {
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                this->requestedState = FRONT_END_REQUESTED_STATE_START_REPLAY;
                this->groupCursor.Pop();
                FrontEndResetTimer(&this->stateTimer);
                this->state = REPLAY_BROWSER_STATE_INITIALIZE;
                strcpy(g_SelectedReplayPath,
                       this->replays[replayIndex]->path);
                g_ReplayBrowserSelection = replayIndex;
            }
        }

        if (GetReplayBrowserPressedButtons(TH_BUTTON_MENU_CANCEL) != 0)
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_BACK, 0);
            this->requestedState = FRONT_END_REQUESTED_STATE_MAIN_MENU;
            this->groupCursor.Pop();
            FrontEndResetTimer(&this->stateTimer);
            this->state = FRONT_END_MAIN_MENU_STATE_INITIALIZE;
            g_Supervisor.replayScanWorker.RequestExit();
            this->vmIds.SetInterrupt(REPLAY_BROWSER_ANM_SCRIPT_HEADING, REPLAY_BROWSER_ANM_DISMISS);
            this->vmIds.SetInterrupt(REPLAY_BROWSER_ANM_SCRIPT_NAVIGATION_HINT, REPLAY_BROWSER_ANM_DISMISS);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_LEFT, TITLE_ANM_BACKGROUND_FADE_OUT);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_RIGHT, TITLE_ANM_BACKGROUND_FADE_OUT);
            ReplayBrowserCreateVmAt(this, TITLE_ANM_SCRIPT_MAIN_BACKGROUND_LEFT);
            ReplayBrowserCreateVmAt(this, TITLE_ANM_SCRIPT_MAIN_BACKGROUND_RIGHT);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_JAPANESE_LOGO, TITLE_ANM_LOGO_RESTORE_MAIN_MENU);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_ENGLISH_SUBTITLE, TITLE_ANM_LOGO_RESTORE_MAIN_MENU);
            this->versionBadgeVm.SetInterrupt(TITLE_VERSION_ANM_RESTORE_MAIN_MENU);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_COPYRIGHT, TITLE_ANM_LOGO_RESTORE_MAIN_MENU);
        }

    default:
        break;
    }

    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

ZunResult FrontEndController::LoadReplaySlot(i32 slot, char *path)
{
    g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;
    if (this->replays[slot] != NULL)
    {
        delete this->replays[slot];
        this->replays[slot] = NULL;
    }
    this->replays[slot] = NULL;
    g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;

    ReplayManager *replay = ReplayManager::Load(path);

    g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;
    this->replays[slot] = replay;
    g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;
    return ZUN_SUCCESS;
}

void __fastcall LoadReplayBrowserEntries(void *)
{
    i32 scanFinished2;
    ReplayBrowserLoadLocals locals;

    locals.browser = g_ActiveMenuController;
    for (locals.i = 0; locals.i < REPLAY_NUMBERED_SLOT_COUNT; locals.i++)
    {
        if (locals.browser->requestedState != FRONT_END_REQUESTED_STATE_REPLAY_BROWSER)
        {
            goto finish;
        }
        ReadWorkerSignal(locals.scanFinished1, g_Supervisor.replayScanWorker.exitSignal);
        if (locals.scanFinished1 != 0)
        {
            goto finish;
        }
        sprintf(locals.path, "th95_%.2d.rpy", locals.i + 1);
        locals.browser->LoadReplaySlot(locals.i, locals.path);
    }

    locals.slot = REPLAY_BROWSER_FIRST_USER_SLOT;
    _mkdir("replay");
    _chdir("replay");
    locals.findHandle = FindFirstFileA(
        "th95_ud????.rpy", &locals.findData);
    if (locals.findHandle != INVALID_HANDLE_VALUE)
    {
        while (locals.slot < REPLAY_BROWSER_SLOT_COUNT)
        {
            if (locals.browser->requestedState != FRONT_END_REQUESTED_STATE_REPLAY_BROWSER)
            {
                break;
            }
            ReadWorkerSignal(scanFinished2, g_Supervisor.replayScanWorker.exitSignal);
            if (scanFinished2 != 0)
            {
                break;
            }
            _chdir("../");
            locals.browser->LoadReplaySlot(
                locals.slot, locals.findData.cFileName);
            locals.slot++;
            _chdir("replay");
            if (FindNextFileA(
                    locals.findHandle, &locals.findData) == 0)
            {
                break;
            }
        }
    }
    FindClose(locals.findHandle);
    _chdir("../");

finish:
    WriteWorkerSignal(g_Supervisor.replayScanWorker.active, 0);
    WriteWorkerSignal(g_Supervisor.replayScanWorker.exitSignal, 1);
}

} // namespace th095
