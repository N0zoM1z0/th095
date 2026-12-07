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
    // The Scene Select call boundary keeps the POD handle for VC7.1.
    // GetVm still returns the real AnmVm; the menu does not own its storage.
    return g_AnmManager->GetVm(menu->vmIds[index]);
}

__forceinline void FrontEndController::SetOptionDigitSprite(i32 vmIndex, i32 digit)
{
    this->sceneAnm->SetSprite(FindOptionsVm(this, vmIndex), digit + static_cast<i32>(OPTIONS_ANM_SPRITE_ZERO));
}

__forceinline void FrontEndController::UpdateAimButtonSprites()
{
    struct ButtonDigitLocals
    {
        i32 onesSprite;
        i32 tensSprite;
    } digits;
    digits.tensSprite = this->optionsButtonMapping.aimButton / 10 + static_cast<i32>(OPTIONS_ANM_SPRITE_ZERO);
    this->sceneAnm->SetSprite(FindOptionsVm(this, OPTIONS_ANM_SCRIPT_AIM_TENS), digits.tensSprite);
    digits.onesSprite = this->optionsButtonMapping.aimButton % 10 + static_cast<i32>(OPTIONS_ANM_SPRITE_ZERO);
    this->sceneAnm->SetSprite(FindOptionsVm(this, OPTIONS_ANM_SCRIPT_AIM_ONES), digits.onesSprite);
}

__forceinline void FrontEndController::UpdatePhotoButtonSprites()
{
    struct ButtonDigitLocals
    {
        i32 onesSprite;
        i32 tensSprite;
    } digits;
    digits.tensSprite = this->optionsButtonMapping.photoButton / 10 + static_cast<i32>(OPTIONS_ANM_SPRITE_ZERO);
    this->sceneAnm->SetSprite(FindOptionsVm(this, OPTIONS_ANM_SCRIPT_PHOTO_TENS), digits.tensSprite);
    digits.onesSprite = this->optionsButtonMapping.photoButton % 10 + static_cast<i32>(OPTIONS_ANM_SPRITE_ZERO);
    this->sceneAnm->SetSprite(FindOptionsVm(this, OPTIONS_ANM_SCRIPT_PHOTO_ONES), digits.onesSprite);
}

__forceinline void FrontEndController::UpdateMenuButtonSprites()
{
    struct ButtonDigitLocals
    {
        i32 onesSprite;
        i32 tensSprite;
    } digits;
    digits.tensSprite = this->optionsButtonMapping.menuButton / 10 + static_cast<i32>(OPTIONS_ANM_SPRITE_ZERO);
    this->sceneAnm->SetSprite(FindOptionsVm(this, OPTIONS_ANM_SCRIPT_PAUSE_TENS), digits.tensSprite);
    digits.onesSprite = this->optionsButtonMapping.menuButton % 10 + static_cast<i32>(OPTIONS_ANM_SPRITE_ZERO);
    this->sceneAnm->SetSprite(FindOptionsVm(this, OPTIONS_ANM_SCRIPT_PAUSE_ONES), digits.onesSprite);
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
    struct ShallowOptionLocals
    {
        i32 teardownIndex;
        u8 *joystickButtons;
        i16 joystickButton;
        i32 rightSfxVolume;
        i32 rightBgmVolume;
        i32 leftSfxVolume;
        i32 leftBgmVolume;
        i32 initialSfxVolume;
        i32 initialBgmVolume;
        i32 initialIndex;
    } shallow;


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
        for (shallow.initialIndex = 0; shallow.initialIndex < OPTIONS_ANM_ROW_SCRIPT_COUNT;
             shallow.initialIndex++)
        {
            OptionsCreateInitialVm(this, shallow.initialIndex + static_cast<i32>(OPTIONS_ANM_SCRIPT_PHOTO_LABEL));
        }

        this->optionsSavedWindowed = g_Supervisor.config.windowed;
        this->UpdateWindowModeSprites();
        this->optionsButtonMapping =
            g_Supervisor.config.controllerMapping.bindings[GAME_CONFIG_BINDING_PRIMARY_JOYSTICK];
        this->UpdateAimButtonSprites();
        this->UpdatePhotoButtonSprites();
        this->UpdateMenuButtonSprites();
        shallow.initialBgmVolume = g_Supervisor.config.musicVolume;
        this->UpdateBgmVolumeSprites(shallow.initialBgmVolume);
        shallow.initialSfxVolume = g_Supervisor.config.sfxVolume;
        this->UpdateSfxVolumeSprites(shallow.initialSfxVolume);
        this->flagBits.showRates = 0;

    case OPTIONS_MENU_STATE_ACTIVE:
    if (this->stateTimer < 30)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    if (this->stateTimer == 30)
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
                    g_Supervisor.config.musicVolume -= 5;
                    if (g_Supervisor.config.musicVolume < 0)
                    {
                        g_Supervisor.config.musicVolume = 0;
                    }
                }
                shallow.leftBgmVolume = g_Supervisor.config.musicVolume;
                this->UpdateBgmVolumeSprites(shallow.leftBgmVolume);
                break;

            case OPTIONS_MENU_ITEM_SFX_VOLUME:
                if (g_Supervisor.config.sfxVolume > 0)
                {
                    g_Supervisor.config.sfxVolume -= 5;
                    if (g_Supervisor.config.sfxVolume < 0)
                    {
                        g_Supervisor.config.sfxVolume = 0;
                    }
                }
                shallow.leftSfxVolume = g_Supervisor.config.sfxVolume;
                this->UpdateSfxVolumeSprites(shallow.leftSfxVolume);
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
                if (g_Supervisor.config.musicVolume < 100)
                {
                    g_Supervisor.config.musicVolume += 5;
                    if (g_Supervisor.config.musicVolume > 100)
                    {
                        g_Supervisor.config.musicVolume = 100;
                    }
                }
                shallow.rightBgmVolume = g_Supervisor.config.musicVolume;
                this->UpdateBgmVolumeSprites(shallow.rightBgmVolume);
                break;

            case OPTIONS_MENU_ITEM_SFX_VOLUME:
                if (g_Supervisor.config.sfxVolume < 100)
                {
                    g_Supervisor.config.sfxVolume += 5;
                    if (g_Supervisor.config.sfxVolume > 100)
                    {
                        g_Supervisor.config.sfxVolume = 100;
                    }
                }
                shallow.rightSfxVolume = g_Supervisor.config.sfxVolume;
                this->UpdateSfxVolumeSprites(shallow.rightSfxVolume);
                break;
            }
        }

        g_SoundPlayer.bgmVolume = g_Supervisor.config.musicVolume;
        g_SoundPlayer.sfxVolume = g_Supervisor.config.sfxVolume;
        if (this->groupCursor.GetCurrent() == OPTIONS_MENU_ITEM_SFX_VOLUME && this->animationTimer.current % 40 == 0)
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_TAKE_PHOTO, 0);
        }

        shallow.joystickButtons = Controller::GetControllerState(0);
        for (shallow.joystickButton = 0;
             shallow.joystickButton < OPTIONS_JOYSTICK_BUTTON_COUNT;
             shallow.joystickButton++)
        {
            if ((shallow.joystickButtons[shallow.joystickButton] & 0x80) != 0)
            {
                break;
            }
        }
        if (shallow.joystickButton < OPTIONS_JOYSTICK_BUTTON_COUNT &&
            g_OptionsLastJoystickButton != shallow.joystickButton)
        {
            switch (this->groupCursor.GetCurrent())
            {
            case OPTIONS_MENU_ITEM_PHOTO_BINDING:
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                if (this->optionsButtonMapping.menuButton == shallow.joystickButton)
                {
                    this->optionsButtonMapping.menuButton =
                        this->optionsButtonMapping.photoButton;
                }
                if (this->optionsButtonMapping.aimButton == shallow.joystickButton)
                {
                    this->optionsButtonMapping.aimButton =
                        this->optionsButtonMapping.photoButton;
                }
                this->optionsButtonMapping.photoButton = shallow.joystickButton;
                break;

            case OPTIONS_MENU_ITEM_AIM_BINDING:
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                if (this->optionsButtonMapping.menuButton == shallow.joystickButton)
                {
                    this->optionsButtonMapping.menuButton =
                        this->optionsButtonMapping.aimButton;
                }
                if (this->optionsButtonMapping.photoButton == shallow.joystickButton)
                {
                    this->optionsButtonMapping.photoButton =
                        this->optionsButtonMapping.aimButton;
                }
                this->optionsButtonMapping.aimButton = shallow.joystickButton;
                break;

            case OPTIONS_MENU_ITEM_MENU_BINDING:
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                if (this->optionsButtonMapping.aimButton == shallow.joystickButton)
                {
                    this->optionsButtonMapping.aimButton =
                        this->optionsButtonMapping.menuButton;
                }
                if (this->optionsButtonMapping.photoButton == shallow.joystickButton)
                {
                    this->optionsButtonMapping.photoButton =
                        this->optionsButtonMapping.menuButton;
                }
                this->optionsButtonMapping.menuButton = shallow.joystickButton;
                break;
            }
            this->UpdateAimButtonSprites();
            this->UpdatePhotoButtonSprites();
            this->UpdateMenuButtonSprites();
        }
        g_OptionsLastJoystickButton = shallow.joystickButton;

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
            for (shallow.teardownIndex = 0;
                 shallow.teardownIndex < OPTIONS_ANM_ROW_SCRIPT_COUNT;
                 shallow.teardownIndex++)
            {
                this->vmIds.SetInterrupt(shallow.teardownIndex + static_cast<i32>(OPTIONS_ANM_SCRIPT_PHOTO_LABEL), OPTIONS_ANM_DISMISS);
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
