#include "AnmManager.hpp"
#include "AnmDrawLayer.hpp"
#include "AnmTextureFormat.hpp"
#include "FileOpenSource.hpp"
#include "ControllerInputSlot.hpp"
#include "Global.hpp"
#include "FrontEndController.hpp"
#include "TitleVersionAnm.hpp"
#include "TitleSharedAnm.hpp"
#include "SceneSelect.hpp"
#include "SoundPlayer.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace th095
{

enum HelpAnmScript
{
    HELP_ANM_SCRIPT_HEADING = 0x18,
    HELP_ANM_SCRIPT_PAGE = 0x90,
    HELP_ANM_SCRIPT_TOPIC_FIRST = 0x91,
};

enum HelpAnmInterrupt
{
    HELP_ANM_DISMISS = 1,
    HELP_ANM_SELECT_TOPIC = 2,
    HELP_ANM_DESELECT_TOPIC = 3,
};

enum { HELP_PAGE_COUNT = 9 };
// The page list and pages ignore input while they fade in.
enum { HELP_MENU_INPUT_DELAY_FRAMES = 20 };

static __forceinline void HelpMenuCreateVmAt(FrontEndController *view, i32 scriptIndex)
{
    view->vmIds[scriptIndex] =
        view->sceneAnm->CreateVm(scriptIndex, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
}

static __forceinline void HelpMenuFreeAnmData(FrontEndController *view)
{
    u8 *data = view->helpAnmData;
    free(data);
    view->helpAnmData = NULL;
}

static __forceinline u16 GetHelpPressedButtons(u16 buttons)
{
    return g_ControllerInputSlots[0].pressed & buttons;
}

static __forceinline u16 IsHelpMenuInputPressed(u16 buttons)
{
    return (u16)((GetHelpPressedButtons(buttons) != 0) ||
                 ((g_ControllerInputSlots[0].repeat & buttons) != 0));
}

void __fastcall LoadHelpAnm(void *unused)
{
    FrontEndController *helpMenu = g_ActiveMenuController;

    helpMenu->helpAnmData = FileSystem::OpenFile(
        helpMenu->helpAnmPath, &helpMenu->helpAnmSize, FileSystem::FILE_OPEN_ARCHIVE_ENTRY);
    helpMenu->state = HELP_MENU_PAGE_DATA_READY;
    WriteWorkerSignal(g_Supervisor.replayScanWorker.active, 0);
    WriteWorkerSignal(g_Supervisor.replayScanWorker.exitSignal, 1);
}

i32 FrontEndController::UpdateHelpMenu()
{
    switch (this->state)
    {
    case HELP_MENU_INITIALIZE:
        this->groupCursor.Push();
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_MAIN_BACKGROUND_LEFT, TITLE_ANM_BACKGROUND_FADE_OUT);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_MAIN_BACKGROUND_RIGHT, TITLE_ANM_BACKGROUND_FADE_OUT);
        HelpMenuCreateVmAt(this, TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_LEFT);
        HelpMenuCreateVmAt(this, TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_RIGHT);
        HelpMenuCreateVmAt(this, HELP_ANM_SCRIPT_HEADING);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_JAPANESE_LOGO, TITLE_ANM_LOGO_ENTER_SUBMENU);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_ENGLISH_SUBTITLE, TITLE_ANM_LOGO_ENTER_SUBMENU);
        this->versionBadgeVm.SetInterrupt(TITLE_VERSION_ANM_DIM_IN_SUBMENU);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_COPYRIGHT, TITLE_ANM_LOGO_ENTER_SUBMENU);
        this->state = HELP_MENU_PAGE_SELECT;
        FrontEndResetTimer(&this->stateTimer);
        this->groupCursor.count = HELP_PAGE_COUNT;
        this->groupCursor.Set(0);

        this->sceneAnm->textures[TITLE_ANM_TEXTURE_MENU_CONTENT].Clear();
        for (i32 i = 0; i < HELP_PAGE_COUNT; i++)
        {
            HelpMenuCreateVmAt(this, static_cast<i32>(HELP_ANM_SCRIPT_TOPIC_FIRST) + i);
            if (this->groupCursor.GetCurrent() == i)
            {
                this->vmIds.SetInterrupt(static_cast<i32>(HELP_ANM_SCRIPT_TOPIC_FIRST) + i,
                                         HELP_ANM_SELECT_TOPIC);
            }
            else
            {
                this->vmIds.SetInterrupt(static_cast<i32>(HELP_ANM_SCRIPT_TOPIC_FIRST) + i,
                                         HELP_ANM_DESELECT_TOPIC);
            }
        }
        break;

    case HELP_MENU_PAGE_SELECT:
        if (this->stateTimer < HELP_MENU_INPUT_DELAY_FRAMES)
        {
            break;
        }

        this->groupCursor.SaveCurrent();
        if (IsHelpMenuInputPressed(TH_BUTTON_UP))
        {
            this->groupCursor.Move(-1);
        }
        if (IsHelpMenuInputPressed(TH_BUTTON_DOWN))
        {
            this->groupCursor.Move(1);
        }
        if (this->groupCursor.HasChanged())
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_MOVE_MENU, 0);
            for (i32 i = 0; i < HELP_PAGE_COUNT; i++)
            {
                if (this->groupCursor.GetCurrent() == i)
                {
                    this->vmIds.SetInterrupt(static_cast<i32>(HELP_ANM_SCRIPT_TOPIC_FIRST) + i,
                                             HELP_ANM_SELECT_TOPIC);
                }
                else
                {
                    this->vmIds.SetInterrupt(static_cast<i32>(HELP_ANM_SCRIPT_TOPIC_FIRST) + i,
                                             HELP_ANM_DESELECT_TOPIC);
                }
            }
        }

        if (GetHelpPressedButtons(TH_BUTTON_MENU_CONFIRM) != 0)
        {
        load_page:
            g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
            this->state = HELP_MENU_PAGE_LOADING;
            FrontEndResetTimer(&this->stateTimer);
            sprintf(this->helpAnmPath, "help_%.2d.anm",
                    this->groupCursor.GetCurrent());
            g_Supervisor.StartReplayScan(LoadHelpAnm, NULL);
            for (i32 i = 0; i < HELP_PAGE_COUNT; i++)
            {
                this->vmIds.SetInterrupt(static_cast<i32>(HELP_ANM_SCRIPT_TOPIC_FIRST) + i,
                                         HELP_ANM_DISMISS);
            }
            break;
        }

        if (GetHelpPressedButtons(TH_BUTTON_MENU_CANCEL) != 0)
        {
            this->groupCursor.Pop();
            g_SoundPlayer.PlaySoundByIdx(SOUND_BACK, 0);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_LEFT, TITLE_ANM_BACKGROUND_FADE_OUT);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_RIGHT, TITLE_ANM_BACKGROUND_FADE_OUT);
            HelpMenuCreateVmAt(this, TITLE_ANM_SCRIPT_MAIN_BACKGROUND_LEFT);
            HelpMenuCreateVmAt(this, TITLE_ANM_SCRIPT_MAIN_BACKGROUND_RIGHT);
            this->vmIds.SetInterrupt(HELP_ANM_SCRIPT_HEADING, HELP_ANM_DISMISS);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_JAPANESE_LOGO, TITLE_ANM_LOGO_RESTORE_MAIN_MENU);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_ENGLISH_SUBTITLE, TITLE_ANM_LOGO_RESTORE_MAIN_MENU);
            this->versionBadgeVm.SetInterrupt(TITLE_VERSION_ANM_RESTORE_MAIN_MENU);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_COPYRIGHT, TITLE_ANM_LOGO_RESTORE_MAIN_MENU);
            for (i32 i = 0; i < HELP_PAGE_COUNT; i++)
            {
                this->vmIds.SetInterrupt(static_cast<i32>(HELP_ANM_SCRIPT_TOPIC_FIRST) + i,
                                         HELP_ANM_DISMISS);
            }
            this->requestedState = FRONT_END_REQUESTED_STATE_MAIN_MENU;
            this->state = FRONT_END_MAIN_MENU_STATE_INITIALIZE;
            FrontEndResetTimer(&this->stateTimer);
            break;
        }
        break;

    case HELP_MENU_PAGE_LOADING:
        break;

    case HELP_MENU_PAGE_DATA_READY:
    {
        g_AnmManager->LoadTexture(
            &this->sceneAnm->textures[TITLE_ANM_TEXTURE_MENU_CONTENT],
            this->helpAnmData, this->helpAnmSize,
            ANM_TEXTURE_FORMAT_A8R8G8B8, 0, ANM_TEXTURE_UPLOAD_EMBEDDED);
        HelpMenuFreeAnmData(this);
        this->sceneAnm->textures[TITLE_ANM_TEXTURE_MENU_CONTENT].texture->PreLoad();
        HelpMenuCreateVmAt(this, HELP_ANM_SCRIPT_PAGE);
        this->state = HELP_MENU_PAGE_VIEW;
    }

    case HELP_MENU_PAGE_VIEW:
        if (this->stateTimer < HELP_MENU_INPUT_DELAY_FRAMES)
        {
            break;
        }

        if (GetHelpPressedButtons(TH_BUTTON_RIGHT) != 0 &&
            this->groupCursor.GetCurrent() < HELP_PAGE_COUNT - 1)
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_TAKE_PHOTO, 0);
            this->groupCursor.Move(1);
            this->vmIds.SetInterrupt(HELP_ANM_SCRIPT_PAGE, HELP_ANM_DISMISS);
            goto load_page;
        }
        if (GetHelpPressedButtons(TH_BUTTON_LEFT) != 0 &&
            this->groupCursor.GetCurrent() > 0)
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_TAKE_PHOTO, 0);
            this->groupCursor.Move(-1);
            this->vmIds.SetInterrupt(HELP_ANM_SCRIPT_PAGE, HELP_ANM_DISMISS);
            goto load_page;
        }

        if (GetHelpPressedButtons(TH_BUTTON_MENU_CONFIRM) != 0 ||
            GetHelpPressedButtons(TH_BUTTON_MENU_CANCEL) != 0)
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_BACK, 0);
            this->state = HELP_MENU_PAGE_SELECT;
            FrontEndResetTimer(&this->stateTimer);
            this->vmIds.SetInterrupt(HELP_ANM_SCRIPT_PAGE, HELP_ANM_DISMISS);
            for (i32 i = 0; i < HELP_PAGE_COUNT; i++)
            {
                HelpMenuCreateVmAt(this, static_cast<i32>(HELP_ANM_SCRIPT_TOPIC_FIRST) + i);
                if (this->groupCursor.GetCurrent() == i)
                {
                    this->vmIds.SetInterrupt(static_cast<i32>(HELP_ANM_SCRIPT_TOPIC_FIRST) + i,
                                             HELP_ANM_SELECT_TOPIC);
                }
                else
                {
                    this->vmIds.SetInterrupt(static_cast<i32>(HELP_ANM_SCRIPT_TOPIC_FIRST) + i,
                                             HELP_ANM_DESELECT_TOPIC);
                }
            }
        }
        break;
    }

    return 0;
}

} // namespace th095
