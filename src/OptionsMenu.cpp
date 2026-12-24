#include "OptionsMenu.hpp"
#include "AnmDrawLayer.hpp"
#include "OptionsAnm.hpp"
#include "AnmManager.hpp"
#include "Controller.hpp"
#include "FrontEndController.hpp"
#include "GameConfigWireValues.hpp"
#include "TitleVersionAnm.hpp"
#include "TitleSharedAnm.hpp"
#include "SceneSelect.hpp"
#include "Main.hpp"
#include "SoundPlayer.hpp"

namespace th095
{

static const i16 OPTIONS_JOYSTICK_BUTTON_COUNT = 32;

enum
{
    // Frames the menu animates in before it accepts input.
    OPTIONS_MENU_OPEN_FRAMES = 30,
    OPTIONS_VOLUME_MAX = 100,
    OPTIONS_VOLUME_STEP = 5,
    // While the SFX volume is selected, a sample plays at this interval.
    OPTIONS_SFX_PREVIEW_FRAMES = 40,
    DINPUT_BUTTON_PRESSED_BIT = 0x80,
};

// Target 0x004A5894 starts at the sentinel immediately beyond the 0..31
// joystick-button range; Update replaces it after each poll.
i16 g_OptionsLastJoystickButton = OPTIONS_JOYSTICK_BUTTON_COUNT;

inline u16 GetOptionsPressedButtons(u16 buttons)
{
    return g_ControllerInputSlots[0].pressed & buttons;
}

inline u16 IsOptionsMenuInputPressed(u16 buttons)
{
    return (u16)((GetOptionsPressedButtons(buttons) != 0) ||
                 ((g_ControllerInputSlots[0].repeat & buttons) != 0));
}

static __forceinline void OptionsCreateFixedVm(FrontEndController *menu, i32 scriptIndex)
{
    menu->vmIds[scriptIndex] = menu->sceneAnm->CreateVm(scriptIndex, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
}

static __forceinline void OptionsCreateInitialVm(
    FrontEndController *menu, i32 scriptIndex)
{
    menu->vmIds[scriptIndex] = menu->sceneAnm->CreateVm(scriptIndex, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
}


static __forceinline AnmVm *FindOptionsVm(FrontEndController *menu, i32 index)
{
    // Pass the stored handle by value through this inline boundary for VC7.1.
    // GetVm returns the manager's VM; the menu does not own its storage.
    return g_AnmManager->GetVm(menu->vmIds[index]);
}

__forceinline void FrontEndController::SetOptionDigitSprite(i32 vmIndex, i32 digit)
{
    this->sceneAnm->SetSprite(FindOptionsVm(this, vmIndex), digit + static_cast<i32>(OPTIONS_ANM_SPRITE_ZERO));
}

__forceinline void FrontEndController::UpdateAimButtonSprites()
{
    i32 lowSprite;
    i32 tens;
    tens = this->optionsButtonMapping.aimButton / 10 + static_cast<i32>(OPTIONS_ANM_SPRITE_ZERO);
    this->sceneAnm->SetSprite(FindOptionsVm(this, OPTIONS_ANM_SCRIPT_AIM_TENS), tens);
    lowSprite = this->optionsButtonMapping.aimButton % 10 + static_cast<i32>(OPTIONS_ANM_SPRITE_ZERO);
    this->sceneAnm->SetSprite(FindOptionsVm(this, OPTIONS_ANM_SCRIPT_AIM_ONES), lowSprite);
}

__forceinline void FrontEndController::UpdatePhotoButtonSprites()
{
    i32 lowSprite;
    i32 tens;
    tens = this->optionsButtonMapping.photoButton / 10 + static_cast<i32>(OPTIONS_ANM_SPRITE_ZERO);
    this->sceneAnm->SetSprite(FindOptionsVm(this, OPTIONS_ANM_SCRIPT_PHOTO_TENS), tens);
    lowSprite = this->optionsButtonMapping.photoButton % 10 + static_cast<i32>(OPTIONS_ANM_SPRITE_ZERO);
    this->sceneAnm->SetSprite(FindOptionsVm(this, OPTIONS_ANM_SCRIPT_PHOTO_ONES), lowSprite);
}

__forceinline void FrontEndController::UpdateMenuButtonSprites()
{
    i32 lowSprite;
    i32 tens;
    tens = this->optionsButtonMapping.menuButton / 10 + static_cast<i32>(OPTIONS_ANM_SPRITE_ZERO);
    this->sceneAnm->SetSprite(FindOptionsVm(this, OPTIONS_ANM_SCRIPT_PAUSE_TENS), tens);
    lowSprite = this->optionsButtonMapping.menuButton % 10 + static_cast<i32>(OPTIONS_ANM_SPRITE_ZERO);
    this->sceneAnm->SetSprite(FindOptionsVm(this, OPTIONS_ANM_SCRIPT_PAUSE_ONES), lowSprite);
}

__forceinline void FrontEndController::UpdateBgmVolumeSprites(i32 value)
{
    if (value >= 100)
    {
        FindOptionsVm(this, OPTIONS_ANM_SCRIPT_BGM_HUNDREDS)->drawEnabled = 1;
        this->SetOptionDigitSprite(OPTIONS_ANM_SCRIPT_BGM_HUNDREDS, (value / 100) % 10);
    }
    else
    {
        FindOptionsVm(this, OPTIONS_ANM_SCRIPT_BGM_HUNDREDS)->drawEnabled = 0;
    }
    if (value >= 10)
    {
        FindOptionsVm(this, OPTIONS_ANM_SCRIPT_BGM_TENS)->drawEnabled = 1;
        this->SetOptionDigitSprite(OPTIONS_ANM_SCRIPT_BGM_TENS, (value / 10) % 10);
    }
    else
    {
        FindOptionsVm(this, OPTIONS_ANM_SCRIPT_BGM_TENS)->drawEnabled = 0;
    }
    this->SetOptionDigitSprite(OPTIONS_ANM_SCRIPT_BGM_ONES, value % 10);
}

__forceinline void FrontEndController::UpdateSfxVolumeSprites(i32 value)
{
    if (value >= 100)
    {
        FindOptionsVm(this, OPTIONS_ANM_SCRIPT_SFX_HUNDREDS)->drawEnabled = 1;
        this->SetOptionDigitSprite(OPTIONS_ANM_SCRIPT_SFX_HUNDREDS, (value / 100) % 10);
    }
    else
    {
        FindOptionsVm(this, OPTIONS_ANM_SCRIPT_SFX_HUNDREDS)->drawEnabled = 0;
    }
    if (value >= 10)
    {
        FindOptionsVm(this, OPTIONS_ANM_SCRIPT_SFX_TENS)->drawEnabled = 1;
        this->SetOptionDigitSprite(OPTIONS_ANM_SCRIPT_SFX_TENS, (value / 10) % 10);
    }
    else
    {
        FindOptionsVm(this, OPTIONS_ANM_SCRIPT_SFX_TENS)->drawEnabled = 0;
    }
    this->SetOptionDigitSprite(OPTIONS_ANM_SCRIPT_SFX_ONES, value % 10);
}

__forceinline void FrontEndController::UpdateWindowModeSprites()
{
    if (g_Supervisor.config.windowed == 0)
    {
        this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_FULLSCREEN, OPTIONS_ANM_MODE_ACTIVE);
        this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_WINDOWED, OPTIONS_ANM_MODE_INACTIVE);
    }
    else
    {
        this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_FULLSCREEN, OPTIONS_ANM_MODE_INACTIVE);
        this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_WINDOWED, OPTIONS_ANM_MODE_ACTIVE);
    }
}

__forceinline void FrontEndController::UpdateOptionsSelectionSprites()
{
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_PHOTO_LABEL,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_PHOTO_BINDING)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_AIM_LABEL,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_AIM_BINDING)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_PAUSE_LABEL,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_MENU_BINDING)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_WINDOW_MODE_LABEL,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_WINDOW_MODE)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_BGM_VOLUME_LABEL,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_BGM_VOLUME)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_SFX_VOLUME_LABEL,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_SFX_VOLUME)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_EXIT_LABEL,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_EXIT)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_PHOTO_TENS,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_PHOTO_BINDING)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_PHOTO_ONES,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_PHOTO_BINDING)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_AIM_TENS,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_AIM_BINDING)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_AIM_ONES,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_AIM_BINDING)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_PAUSE_TENS,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_MENU_BINDING)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_PAUSE_ONES,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_MENU_BINDING)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_FULLSCREEN,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_WINDOW_MODE)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_WINDOWED,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_WINDOW_MODE)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_BGM_HUNDREDS,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_BGM_VOLUME)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_BGM_TENS,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_BGM_VOLUME)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_BGM_ONES,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_BGM_VOLUME)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_BGM_PERCENT,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_BGM_VOLUME)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_SFX_HUNDREDS,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_SFX_VOLUME)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_SFX_TENS,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_SFX_VOLUME)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_SFX_ONES,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_SFX_VOLUME)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
    this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_SFX_PERCENT,
                             (this->groupCursor.GetCurrent() != OPTIONS_MENU_ITEM_SFX_VOLUME)
                               + static_cast<i32>(OPTIONS_ANM_SELECT_ROW));
}

ChainCallbackResult FrontEndController::UpdateOptionsMenu()
{
    i32 j;
    u8 *buttonStates;
    i16 joystickButton;
    i32 louderSfx;
    i32 raisedBgm;
    i32 leftSfxVolume;
    i32 leftBgmVolume;
    i32 sfx;
    i32 bgmVolume;
    i32 slotIndex;


    switch (this->state)
    {
    case OPTIONS_MENU_STATE_INITIALIZE:
        g_Supervisor.StopReplayScan();
        FrontEndResetTimer(&this->stateTimer);
        this->groupCursor.Push();
        this->groupCursor.Set(OPTIONS_MENU_ITEM_PHOTO_BINDING);
        this->groupCursor.count = OPTIONS_MENU_ITEM_COUNT;
        this->groupCursor.wraps = 1;
        this->state = OPTIONS_MENU_STATE_ACTIVE;

        OptionsCreateInitialVm(this, TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_LEFT);
        OptionsCreateInitialVm(this, TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_RIGHT);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_JAPANESE_LOGO, TITLE_ANM_LOGO_ENTER_SUBMENU);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_ENGLISH_SUBTITLE, TITLE_ANM_LOGO_ENTER_SUBMENU);
        this->versionBadgeVm.SetInterrupt(TITLE_VERSION_ANM_DIM_IN_SUBMENU);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_COPYRIGHT, TITLE_ANM_LOGO_ENTER_SUBMENU);
        OptionsCreateInitialVm(this, OPTIONS_ANM_SCRIPT_HEADING);
        for (slotIndex = 0; slotIndex < OPTIONS_ANM_ROW_SCRIPT_COUNT;
             slotIndex++)
        {
            OptionsCreateInitialVm(this, slotIndex + static_cast<i32>(OPTIONS_ANM_SCRIPT_PHOTO_LABEL));
        }

        this->optionsSavedWindowed = g_Supervisor.config.windowed;
        this->UpdateWindowModeSprites();
        this->optionsButtonMapping =
            g_Supervisor.config.controllerMapping.bindings[GAME_CONFIG_BINDING_PRIMARY_JOYSTICK];
        this->UpdateAimButtonSprites();
        this->UpdatePhotoButtonSprites();
        this->UpdateMenuButtonSprites();
        bgmVolume = g_Supervisor.config.musicVolume;
        this->UpdateBgmVolumeSprites(bgmVolume);
        sfx = g_Supervisor.config.sfxVolume;
        this->UpdateSfxVolumeSprites(sfx);
        this->flagBits.showRates = 0;

    case OPTIONS_MENU_STATE_ACTIVE:
    if (this->stateTimer < OPTIONS_MENU_OPEN_FRAMES)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    if (this->stateTimer == OPTIONS_MENU_OPEN_FRAMES)
    {
        this->UpdateOptionsSelectionSprites();
    }

    this->groupCursor.SaveCurrent();
    if (GetOptionsPressedButtons(TH_BUTTON_UP) != 0)
    {
        this->groupCursor.Move(-1);
    }
    if (GetOptionsPressedButtons(TH_BUTTON_DOWN) != 0)
    {
        this->groupCursor.Move(1);
    }

    if (this->groupCursor.HasChanged())
    {
        g_SoundPlayer.PlaySoundByIdx(SOUND_MOVE_MENU, 0);
        this->UpdateOptionsSelectionSprites();
    }
    else
    {
        if (IsOptionsMenuInputPressed(TH_BUTTON_LEFT))
        {
            switch (this->groupCursor.GetCurrent())
            {
            case OPTIONS_MENU_ITEM_WINDOW_MODE:
                g_Supervisor.config.windowed =
                    1 - g_Supervisor.config.windowed;
                this->UpdateWindowModeSprites();
                break;

            case OPTIONS_MENU_ITEM_BGM_VOLUME:
                if (g_Supervisor.config.musicVolume > 0)
                {
                    g_Supervisor.config.musicVolume -= OPTIONS_VOLUME_STEP;
                    if (g_Supervisor.config.musicVolume < 0)
                    {
                        g_Supervisor.config.musicVolume = 0;
                    }
                }
                leftBgmVolume = g_Supervisor.config.musicVolume;
                this->UpdateBgmVolumeSprites(leftBgmVolume);
                break;

            case OPTIONS_MENU_ITEM_SFX_VOLUME:
                if (g_Supervisor.config.sfxVolume > 0)
                {
                    g_Supervisor.config.sfxVolume -= OPTIONS_VOLUME_STEP;
                    if (g_Supervisor.config.sfxVolume < 0)
                    {
                        g_Supervisor.config.sfxVolume = 0;
                    }
                }
                leftSfxVolume = g_Supervisor.config.sfxVolume;
                this->UpdateSfxVolumeSprites(leftSfxVolume);
                break;
            }
        }

        if (IsOptionsMenuInputPressed(TH_BUTTON_RIGHT))
        {
            switch (this->groupCursor.GetCurrent())
            {
            case OPTIONS_MENU_ITEM_WINDOW_MODE:
                g_Supervisor.config.windowed =
                    1 - g_Supervisor.config.windowed;
                this->UpdateWindowModeSprites();
                break;

            case OPTIONS_MENU_ITEM_BGM_VOLUME:
                if (g_Supervisor.config.musicVolume < OPTIONS_VOLUME_MAX)
                {
                    g_Supervisor.config.musicVolume += OPTIONS_VOLUME_STEP;
                    if (g_Supervisor.config.musicVolume > OPTIONS_VOLUME_MAX)
                    {
                        g_Supervisor.config.musicVolume = OPTIONS_VOLUME_MAX;
                    }
                }
                raisedBgm = g_Supervisor.config.musicVolume;
                this->UpdateBgmVolumeSprites(raisedBgm);
                break;

            case OPTIONS_MENU_ITEM_SFX_VOLUME:
                if (g_Supervisor.config.sfxVolume < OPTIONS_VOLUME_MAX)
                {
                    g_Supervisor.config.sfxVolume += OPTIONS_VOLUME_STEP;
                    if (g_Supervisor.config.sfxVolume > OPTIONS_VOLUME_MAX)
                    {
                        g_Supervisor.config.sfxVolume = OPTIONS_VOLUME_MAX;
                    }
                }
                louderSfx = g_Supervisor.config.sfxVolume;
                this->UpdateSfxVolumeSprites(louderSfx);
                break;
            }
        }

        g_SoundPlayer.bgmVolume = g_Supervisor.config.musicVolume;
        g_SoundPlayer.sfxVolume = g_Supervisor.config.sfxVolume;
        if (this->groupCursor.GetCurrent() == OPTIONS_MENU_ITEM_SFX_VOLUME && this->animationTimer.current % OPTIONS_SFX_PREVIEW_FRAMES == 0)
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_TAKE_PHOTO, 0);
        }

        buttonStates = Controller::GetControllerState(0);
        for (joystickButton = 0;
             joystickButton < OPTIONS_JOYSTICK_BUTTON_COUNT;
             joystickButton++)
        {
            if ((buttonStates[joystickButton] & DINPUT_BUTTON_PRESSED_BIT) != 0)
            {
                break;
            }
        }
        if (joystickButton < OPTIONS_JOYSTICK_BUTTON_COUNT &&
            g_OptionsLastJoystickButton != joystickButton)
        {
            switch (this->groupCursor.GetCurrent())
            {
            case OPTIONS_MENU_ITEM_PHOTO_BINDING:
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                if (this->optionsButtonMapping.menuButton == joystickButton)
                {
                    this->optionsButtonMapping.menuButton =
                        this->optionsButtonMapping.photoButton;
                }
                if (this->optionsButtonMapping.aimButton == joystickButton)
                {
                    this->optionsButtonMapping.aimButton =
                        this->optionsButtonMapping.photoButton;
                }
                this->optionsButtonMapping.photoButton = joystickButton;
                break;

            case OPTIONS_MENU_ITEM_AIM_BINDING:
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                if (this->optionsButtonMapping.menuButton == joystickButton)
                {
                    this->optionsButtonMapping.menuButton =
                        this->optionsButtonMapping.aimButton;
                }
                if (this->optionsButtonMapping.photoButton == joystickButton)
                {
                    this->optionsButtonMapping.photoButton =
                        this->optionsButtonMapping.aimButton;
                }
                this->optionsButtonMapping.aimButton = joystickButton;
                break;

            case OPTIONS_MENU_ITEM_MENU_BINDING:
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                if (this->optionsButtonMapping.aimButton == joystickButton)
                {
                    this->optionsButtonMapping.aimButton =
                        this->optionsButtonMapping.menuButton;
                }
                if (this->optionsButtonMapping.photoButton == joystickButton)
                {
                    this->optionsButtonMapping.photoButton =
                        this->optionsButtonMapping.menuButton;
                }
                this->optionsButtonMapping.menuButton = joystickButton;
                break;
            }
            this->UpdateAimButtonSprites();
            this->UpdatePhotoButtonSprites();
            this->UpdateMenuButtonSprites();
        }
        g_OptionsLastJoystickButton = joystickButton;

        if (GetOptionsPressedButtons(TH_BUTTON_MENU_CONFIRM) != 0)
        {
            if (this->groupCursor.GetCurrent() == OPTIONS_MENU_ITEM_EXIT)
            {
options_finish:
            this->groupCursor.Pop();
            this->requestedState = FRONT_END_REQUESTED_STATE_MAIN_MENU;
            this->state = FRONT_END_MAIN_MENU_STATE_INITIALIZE;
            FrontEndResetTimer(&this->stateTimer);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_LEFT, TITLE_ANM_BACKGROUND_FADE_OUT);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_RIGHT, TITLE_ANM_BACKGROUND_FADE_OUT);
            OptionsCreateFixedVm(this, TITLE_ANM_SCRIPT_MAIN_BACKGROUND_LEFT);
            OptionsCreateFixedVm(this, TITLE_ANM_SCRIPT_MAIN_BACKGROUND_RIGHT);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_JAPANESE_LOGO, TITLE_ANM_LOGO_RESTORE_MAIN_MENU);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_ENGLISH_SUBTITLE, TITLE_ANM_LOGO_RESTORE_MAIN_MENU);
            this->versionBadgeVm.SetInterrupt(TITLE_VERSION_ANM_RESTORE_MAIN_MENU);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_COPYRIGHT, TITLE_ANM_LOGO_RESTORE_MAIN_MENU);
            for (j = 0;
                 j < OPTIONS_ANM_ROW_SCRIPT_COUNT;
                 j++)
            {
                this->vmIds.SetInterrupt(j + static_cast<i32>(OPTIONS_ANM_SCRIPT_PHOTO_LABEL), OPTIONS_ANM_DISMISS);
            }
            this->vmIds.SetInterrupt(OPTIONS_ANM_SCRIPT_HEADING, OPTIONS_ANM_DISMISS);
            g_Supervisor.config.controllerMapping.bindings[GAME_CONFIG_BINDING_PRIMARY_JOYSTICK] =
                this->optionsButtonMapping;
            g_ControllerInputSlots[CONTROLLER_INPUT_SLOT_PRIMARY].joystickMapping =
                g_Supervisor.config.controllerMapping.bindings[GAME_CONFIG_BINDING_PRIMARY_JOYSTICK];
            g_SoundPlayer.PlaySoundByIdx(SOUND_BACK, 0);
            if (this->optionsSavedWindowed != g_Supervisor.config.windowed)
            {
                return CHAIN_CALLBACK_RESULT_EXIT_GAME_ERROR;
            }
                break;
            }
            else
            {
                return CHAIN_CALLBACK_RESULT_CONTINUE;
            }
        }
        else
        {
            if (GetOptionsPressedButtons(TH_BUTTON_MENU_CANCEL) != 0)
            {
                g_SoundPlayer.PlaySoundByIdx(SOUND_BACK, 0);
                if (this->groupCursor.GetCurrent() == OPTIONS_MENU_ITEM_EXIT)
                {
                    goto options_finish;
                }
                return CHAIN_CALLBACK_RESULT_CONTINUE;
            }
            break;
        }
    }

    }

    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

} // namespace th095
