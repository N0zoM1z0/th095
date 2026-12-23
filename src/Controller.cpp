#include "Controller.hpp"
#include "GameConfigWireValues.hpp"
#include "Global.hpp"
#include "Main.hpp"

#include <assert.h>
#include <mmsystem.h>
#include <string.h>

namespace th095
{

enum
{
    DIRECTINPUT_ACQUIRE_ATTEMPTS = 400,
};

DIFFABLE_STATIC_ARRAY(u8, CONTROLLER_BUTTON_STATE_COUNT, g_ControllerButtons);
DIFFABLE_STATIC_ARRAY(JOYCAPSA, CONTROLLER_JOYSTICK_COUNT, g_JoystickCaps);
DIFFABLE_STATIC_ARRAY(ControllerInputSlot, CONTROLLER_INPUT_SLOT_COUNT, g_ControllerInputSlots);

ControllerInputSlot::ControllerInputSlot()
{
    this->joystickMapping.aimButton = 1;
    this->joystickMapping.photoButton = 0;
    this->joystickMapping.focusButton = 9;
    this->joystickMapping.menuButton = 2;
    this->joystickMapping.upButton = CONTROLLER_BUTTON_UNASSIGNED;
    this->joystickMapping.downButton = CONTROLLER_BUTTON_UNASSIGNED;
    this->joystickMapping.leftButton = CONTROLLER_BUTTON_UNASSIGNED;
    this->joystickMapping.rightButton = CONTROLLER_BUTTON_UNASSIGNED;
    this->joystickMapping.skipButton = 1;

    // The saved defaults keep their original order. The actual keyboard
    // pollers use the fixed X/aim and Z/photo layout instead.
    this->virtualKeyMapping.aimButton = 'Z';
    this->virtualKeyMapping.photoButton = 'X';
    this->virtualKeyMapping.focusButton = VK_SHIFT;
    this->virtualKeyMapping.menuButton = VK_ESCAPE;
    this->virtualKeyMapping.upButton = VK_UP;
    this->virtualKeyMapping.downButton = VK_DOWN;
    this->virtualKeyMapping.leftButton = VK_LEFT;
    this->virtualKeyMapping.rightButton = VK_RIGHT;
    this->virtualKeyMapping.skipButton = VK_CONTROL;

    this->directInputScanCodeMapping.aimButton = DIK_Z;
    this->directInputScanCodeMapping.photoButton = DIK_X;
    this->directInputScanCodeMapping.focusButton = DIK_LSHIFT;
    this->directInputScanCodeMapping.menuButton = DIK_ESCAPE;
    this->directInputScanCodeMapping.upButton = DIK_UP;
    this->directInputScanCodeMapping.downButton = DIK_DOWN;
    this->directInputScanCodeMapping.leftButton = DIK_LEFT;
    this->directInputScanCodeMapping.rightButton = DIK_RIGHT;
    this->directInputScanCodeMapping.skipButton = DIK_LCONTROL;
}



typedef char ControllerInputJoystickButtonOffsets[
    (offsetof(ControllerButtonMapping, aimButton) == 0x0 &&
     offsetof(ControllerButtonMapping, photoButton) == 0x2 &&
     offsetof(ControllerButtonMapping, menuButton) == 0x6) ? 1 : -1];

namespace Controller
{

u16 __fastcall GetJoystickCaps()
{
    JOYINFOEX joystickInfo;

    joystickInfo.dwSize = sizeof(joystickInfo);
    joystickInfo.dwFlags = JOY_RETURNALL;
    if (joyGetPosEx(0, &joystickInfo) != JOYERR_NOERROR &&
        joyGetPosEx(1, &joystickInfo) != JOYERR_NOERROR)
    {
        g_GameErrorContext.Log(
            "\x8e\x67\x82\xa6\x82\xe9\x83\x70\x83\x62\x83\x68\x82\xaa"
            "\x91\xb6\x8d\xdd\x82\xb5\x82\xc8\x82\xa2\x82\xe6\x82\xa4"
            "\x82\xc5\x82\xb7\x81\x41\x8e\x63\x94\x4f\r\n");
        return 1;
    }

    joyGetDevCapsA(0, &g_JoystickCaps[0], sizeof(g_JoystickCaps[0]));
    return 0;
}

namespace
{

static __forceinline int KeyAction(const u8 &key, u16 action)
{
    return (key & DIRECTINPUT_KEY_DOWN) ? action : 0;
}

#define KEYBOARD_KEY_PRESSED(button, key) (((keys[(key)] & DIRECTINPUT_KEY_DOWN) != 0) ? (button) : 0)

struct Win32KeyboardLayout
{
    static __forceinline void Apply(u16 *out, const u8 *keys)
    {
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_UP, VK_UP);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_DOWN, VK_DOWN);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_LEFT, VK_LEFT);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_RIGHT, VK_RIGHT);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_PHOTO, 'Z');
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_AIM, 'X');
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_AIM | TH_BUTTON_SHIFT_MODIFIER, VK_SHIFT);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_UP, VK_NUMPAD8);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_DOWN, VK_NUMPAD2);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_LEFT, VK_NUMPAD4);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_RIGHT, VK_NUMPAD6);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_UP_LEFT, VK_NUMPAD7);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_UP_RIGHT, VK_NUMPAD9);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_DOWN_LEFT, VK_NUMPAD1);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_DOWN_RIGHT, VK_NUMPAD3);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_SKIP, VK_CONTROL);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_MENU, VK_ESCAPE);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_ENTER, VK_RETURN);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_HOME, VK_HOME);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_HOME, 'P');
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_D, 'D');
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_Q, 'Q');
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_S, 'S');
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_RESET, 'R');
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_L, 'L');
    }
};

struct DirectInputKeyboardLayout
{
    static __forceinline void Apply(u16 *out, const u8 *keys)
    {
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_UP, DIK_UP);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_DOWN, DIK_DOWN);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_LEFT, DIK_LEFT);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_RIGHT, DIK_RIGHT);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_PHOTO, DIK_Z);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_AIM, DIK_X);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_AIM | TH_BUTTON_SHIFT_MODIFIER, DIK_LSHIFT);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_UP, DIK_NUMPAD8);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_DOWN, DIK_NUMPAD2);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_LEFT, DIK_NUMPAD4);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_RIGHT, DIK_NUMPAD6);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_UP_LEFT, DIK_NUMPAD7);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_UP_RIGHT, DIK_NUMPAD9);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_DOWN_LEFT, DIK_NUMPAD1);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_DOWN_RIGHT, DIK_NUMPAD3);

        // GetInput starts the keyboard mask at zero. The first group only
        // adds movement and attack bits; command bits begin at Left Control.
        enum { GameplayButtons = TH_BUTTON_DIRECTION | TH_BUTTON_AIM | TH_BUTTON_PHOTO | TH_BUTTON_SHIFT_MODIFIER };
        if ((*out & GameplayButtons) != *out)
        {
            assert(false && "DirectInput commands must follow gameplay keys");
            __assume(0);
        }

        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_SKIP, DIK_LCONTROL);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_MENU, DIK_ESCAPE);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_ENTER, DIK_RETURN);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_HOME, DIK_HOME);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_HOME, DIK_P);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_D, DIK_D);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_Q, DIK_Q);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_S, DIK_S);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_RESET, DIK_R);
        *out |= KEYBOARD_KEY_PRESSED(TH_BUTTON_L, DIK_L);
    }
};

#undef KEYBOARD_KEY_PRESSED

// A configured gamepad button supplies its scan and action instead of a fixed layout.
struct ConfiguredPadButton
{
};

template <class Layout>
static __forceinline void MergeDigitalInput(u16 *out, const u8 *keys, i32 scan = 0, u16 action = 0)
{
    // A fixed layout handles the whole snapshot; the pad path merges one
    // configured button. GetInput always passes its live local arrays/state.
    // Keep this early-return form: VC7.1 sizes the frame before pruning
    // the single-button path from the fixed-layout instantiations.
    __if_exists(Layout::Apply)
    {
        if (!keys || !out)
        {
            assert(false && "Keyboard layout requires a snapshot and output mask");
            __assume(0);
        }
        Layout::Apply(out, keys);
        return;
    }
    *out |= KeyAction(keys[scan], action);
}

} // namespace

u32 __fastcall SetButtonFromDirectInputJoystate(u16 *outButtons,
                                                i16 controllerButtonToTest,
                                                u16 touhouButton, u8 *inputButtons)
{
    if (controllerButtonToTest < 0)
    {
        return 0;
    }

    MergeDigitalInput<ConfiguredPadButton>(outButtons, inputButtons, controllerButtonToTest, touhouButton);
    return KeyAction(inputButtons[controllerButtonToTest], touhouButton);
}

u32 __fastcall SetButtonFromControllerInputs(u16 *outButtons,
                                             i16 controllerButtonToTest,
                                             u16 touhouButton, u32 inputButtons)
{
    u32 mask;

    if (controllerButtonToTest < 0)
    {
        return 0;
    }

    mask = 1 << controllerButtonToTest;
    *outButtons |= inputButtons & mask ? touhouButton : 0;
    return inputButtons & mask ? touhouButton : 0;
}

u16 __fastcall GetControllerInput(i32 controllerIndex, i32 joystickIndex, u16 buttons)
{
    i32 acquireAttempts;
    DIJOYSTATE2 joyState;
    HRESULT hres;
    u32 directInputAimPressed;
    u32 deadZone;
    JOYINFOEX joyInfo;
    ControllerInputSlot *bindings;

    bindings = g_ControllerInputSlots + controllerIndex;
    if (g_Supervisor.flags.controllerAvailable == 0)
    {
        memset(&joyInfo, 0, sizeof(joyInfo));
        joyInfo.dwSize = sizeof(joyInfo);
        joyInfo.dwFlags = JOY_RETURNALL;
        if (joyGetPosEx(joystickIndex != 0, &joyInfo) !=
            JOYERR_NOERROR)
        {
            return buttons;
        }

        SetButtonFromControllerInputs(
            &buttons, bindings->joystickMapping.aimButton,
            TH_BUTTON_AIM, joyInfo.dwButtons);
        SetButtonFromControllerInputs(
            &buttons, bindings->joystickMapping.photoButton,
            TH_BUTTON_PHOTO, joyInfo.dwButtons);
        SetButtonFromControllerInputs(
            &buttons, bindings->joystickMapping.menuButton,
            TH_BUTTON_MENU, joyInfo.dwButtons);

        deadZone =
            (g_JoystickCaps[joystickIndex].wXmax -
             g_JoystickCaps[joystickIndex].wXmin) /
            2 / 2;
        buttons |= joyInfo.dwXpos >
                           ((g_JoystickCaps[joystickIndex].wXmin +
                             g_JoystickCaps[joystickIndex].wXmax) /
                                2 +
                            deadZone)
                       ? TH_BUTTON_RIGHT
                       : 0;
        buttons |= joyInfo.dwXpos <
                           ((g_JoystickCaps[joystickIndex].wXmin +
                             g_JoystickCaps[joystickIndex].wXmax) /
                                2 -
                            deadZone)
                       ? TH_BUTTON_LEFT
                       : 0;

        deadZone =
            (g_JoystickCaps[joystickIndex].wYmax -
             g_JoystickCaps[joystickIndex].wYmin) /
            2 / 2;
        buttons |= joyInfo.dwYpos >
                           ((g_JoystickCaps[joystickIndex].wYmin +
                             g_JoystickCaps[joystickIndex].wYmax) /
                                2 +
                            deadZone)
                       ? TH_BUTTON_DOWN
                       : 0;
        buttons |= joyInfo.dwYpos <
                           ((g_JoystickCaps[joystickIndex].wYmin +
                             g_JoystickCaps[joystickIndex].wYmax) /
                                2 -
                            deadZone)
                       ? TH_BUTTON_UP
                       : 0;
        return buttons;
    }

    hres = g_Supervisor.controllerDevices[joystickIndex]->Poll();
    if (hres < 0)
    {
        acquireAttempts = 0;
        utils::DebugPrint("error : DIERR_INPUTLOST\r\n");
        hres = g_Supervisor.controllerDevices[joystickIndex]->Acquire();
        while (hres == DIERR_INPUTLOST)
        {
            hres = g_Supervisor.controllerDevices[joystickIndex]->Acquire();
            utils::DebugPrint(
                "error : DIERR_INPUTLOST %d\r\n", acquireAttempts);
            acquireAttempts++;
            if (acquireAttempts >= DIRECTINPUT_ACQUIRE_ATTEMPTS)
            {
                return buttons;
            }
        }
        return buttons;
    }

    memset(&joyState, 0, sizeof(joyState));
    hres = g_Supervisor.controllerDevices[joystickIndex]->GetDeviceState(
        sizeof(joyState), &joyState);
    if (hres < 0)
    {
        return buttons;
    }

    directInputAimPressed = SetButtonFromDirectInputJoystate(
        &buttons, bindings->joystickMapping.aimButton,
        TH_BUTTON_AIM, joyState.rgbButtons);
    SetButtonFromDirectInputJoystate(
        &buttons, bindings->joystickMapping.photoButton,
        TH_BUTTON_PHOTO, joyState.rgbButtons);
    SetButtonFromDirectInputJoystate(
        &buttons, bindings->joystickMapping.menuButton,
        TH_BUTTON_MENU, joyState.rgbButtons);

    buttons |= joyState.lX > g_Supervisor.config.padXAxis
                   ? TH_BUTTON_RIGHT
                   : 0;
    buttons |= joyState.lX < -g_Supervisor.config.padXAxis
                   ? TH_BUTTON_LEFT
                   : 0;
    buttons |= joyState.lY > g_Supervisor.config.padYAxis
                   ? TH_BUTTON_DOWN
                   : 0;
    buttons |= joyState.lY < -g_Supervisor.config.padYAxis
                   ? TH_BUTTON_UP
                   : 0;
    return buttons;
}

u8 *__fastcall GetControllerState(i32 deviceIndex)
{
    i32 acquireAttempts;
    DIJOYSTATE2 joyState;
    HRESULT hres;
    u32 index;
    u32 pressed;
    JOYINFOEX joyInfo;

    memset(g_ControllerButtons, 0, CONTROLLER_BUTTON_STATE_COUNT);
    if (g_Supervisor.flags.controllerAvailable == 0)
    {
        memset(&joyInfo, 0, sizeof(joyInfo));
        joyInfo.dwSize = sizeof(joyInfo);
        joyInfo.dwFlags = JOY_RETURNALL;
        if (joyGetPosEx(0, &joyInfo) != JOYERR_NOERROR)
        {
            return g_ControllerButtons;
        }

        pressed = joyInfo.dwButtons;
        for (index = 0; index < WINMM_JOYSTICK_BUTTON_COUNT;
             index++, pressed >>= 1)
        {
            if ((pressed & 1) != 0)
            {
                g_ControllerButtons[index] = DIRECTINPUT_KEY_DOWN;
            }
        }
        return g_ControllerButtons;
    }

    hres = g_Supervisor.controllerDevices[deviceIndex]->Poll();
    if (hres < 0)
    {
        acquireAttempts = 0;
        utils::DebugPrint("error : DIERR_INPUTLOST\r\n");
        hres = g_Supervisor.controllerDevices[deviceIndex]->Acquire();
        while (hres == DIERR_INPUTLOST)
        {
            hres = g_Supervisor.controllerDevices[deviceIndex]->Acquire();
            acquireAttempts++;
            if (acquireAttempts >= DIRECTINPUT_ACQUIRE_ATTEMPTS)
            {
                utils::DebugPrint(
                    "error : DIERR_INPUTLOST %d\r\n", acquireAttempts);
                return g_ControllerButtons;
            }
        }

        return g_ControllerButtons;
    }

    g_Supervisor.controllerDevices[deviceIndex]->GetDeviceState(
        sizeof(joyState), &joyState);
    if (hres < 0)
    {
        return g_ControllerButtons;
    }
    memcpy(g_ControllerButtons, joyState.rgbButtons, CONTROLLER_BUTTON_STATE_COUNT);
    return g_ControllerButtons;
}

u16 __fastcall GetInput(i32 inputIndex)
{
    // Declaration order matters inside one VC7.1 name bucket.
    u16 polledButtons;
    u8 keyboardState[KEYBOARD_STATE_SIZE];
    HRESULT readResult;
    ControllerInputSlot *stateSlot;
    i32 bitIndex;
    u16 currentBits;
    u16 inputRepeatMask;

    polledButtons = 0;
    stateSlot = g_ControllerInputSlots + inputIndex;
    if (g_GameWindow.windowIsActive != 0)
    {
        if (g_Supervisor.flags.keyboardAvailable == 0)
        {
            GetKeyboardState(keyboardState);
            MergeDigitalInput<Win32KeyboardLayout>(&polledButtons, keyboardState);
        }
        else
        {
            readResult = g_Supervisor.keyboard->GetDeviceState(
                sizeof(keyboardState), keyboardState);
            polledButtons = 0;
            if (readResult == DIERR_INPUTLOST)
            {
                g_Supervisor.keyboard->Acquire();
            }
            else if (readResult != S_OK)
            {
                g_Supervisor.keyboard->Acquire();
            }
            else
            {
                MergeDigitalInput<DirectInputKeyboardLayout>(&polledButtons, keyboardState);
            }
        }
    }

    if (inputIndex >= CONTROLLER_INPUT_SLOT_COMBINED)
    {
        if (g_Supervisor.config.controllerAssignments[CONTROLLER_INPUT_SLOT_PRIMARY] == GAME_CONFIG_CONTROLLER_DEVICE_0 ||
            g_Supervisor.config.controllerAssignments[CONTROLLER_INPUT_SLOT_PRIMARY] == GAME_CONFIG_CONTROLLER_DEVICE_1)
        {
            polledButtons = GetControllerInput(
                CONTROLLER_INPUT_SLOT_PRIMARY,
                g_Supervisor.config.controllerAssignments[CONTROLLER_INPUT_SLOT_PRIMARY] != GAME_CONFIG_CONTROLLER_DEVICE_0,
                polledButtons);
        }
        if (g_Supervisor.config.controllerAssignments[CONTROLLER_INPUT_SLOT_SECONDARY] == GAME_CONFIG_CONTROLLER_DEVICE_0 ||
            g_Supervisor.config.controllerAssignments[CONTROLLER_INPUT_SLOT_SECONDARY] == GAME_CONFIG_CONTROLLER_DEVICE_1)
        {
            polledButtons = GetControllerInput(
                CONTROLLER_INPUT_SLOT_SECONDARY,
                g_Supervisor.config.controllerAssignments[CONTROLLER_INPUT_SLOT_SECONDARY] != GAME_CONFIG_CONTROLLER_DEVICE_0,
                polledButtons);
        }
    }
    else if (g_Supervisor.config.controllerAssignments[inputIndex] == GAME_CONFIG_CONTROLLER_DEVICE_0 ||
             g_Supervisor.config.controllerAssignments[inputIndex] == GAME_CONFIG_CONTROLLER_DEVICE_1)
    {
        polledButtons = GetControllerInput(
            inputIndex, g_Supervisor.config.controllerAssignments[inputIndex] != GAME_CONFIG_CONTROLLER_DEVICE_0,
            polledButtons);
    }

    stateSlot->previous = stateSlot->current;
    stateSlot->current = polledButtons;
    inputRepeatMask = 1;
    currentBits = polledButtons;
    stateSlot->repeat = 0;
    for (bitIndex = 0; bitIndex < INPUT_BUTTON_BIT_COUNT;
         bitIndex++, currentBits >>= 1, inputRepeatMask <<= 1)
    {
        if ((currentBits & 1) != 0)
        {
            stateSlot->heldFrames[bitIndex]++;
            if (stateSlot->heldFrames[bitIndex] >= INPUT_REPEAT_DELAY_FRAMES)
            {
                stateSlot->repeat |= inputRepeatMask;
                stateSlot->heldFrames[bitIndex] -= INPUT_REPEAT_INTERVAL_FRAMES;
            }
        }
        else
        {
            stateSlot->heldFrames[bitIndex] = 0;
        }
    }
    stateSlot->pressed =
        (stateSlot->current ^ stateSlot->previous) & stateSlot->current;
    stateSlot->released =
        (stateSlot->current ^ stateSlot->previous) & ~stateSlot->current;
    return polledButtons;
}

void __fastcall ResetKeyboard()
{
    u8 keyboardState[KEYBOARD_STATE_SIZE];

    GetKeyboardState(keyboardState);
    for (i32 index = 0; index < KEYBOARD_STATE_SIZE; index++)
    {
        keyboardState[index] &= (u8)~DIRECTINPUT_KEY_DOWN;
    }
    SetKeyboardState(keyboardState);
}

} // namespace Controller
} // namespace th095
