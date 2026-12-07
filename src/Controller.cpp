#include "Controller.hpp"
#include "GameConfigWireValues.hpp"
#include "Global.hpp"
#include "Main.hpp"

#include <assert.h>
#include <mmsystem.h>
#include <string.h>

namespace th095
{

DIFFABLE_STATIC_ARRAY(u8, 128, g_ControllerButtons);
DIFFABLE_STATIC_ARRAY(JOYCAPSA, 2, g_JoystickCaps);
DIFFABLE_STATIC_ASSIGN(i32, g_ControllerInputEnabled) = 1;
DIFFABLE_STATIC_ARRAY(ControllerInputSlot, 3, g_ControllerInputSlots);

ControllerInputSlot::ControllerInputSlot()
{
    this->joystickMapping.aimButton = 1;
    this->joystickMapping.photoButton = 0;
    this->joystickMapping.focusButton = 9;
    this->joystickMapping.menuButton = 2;
    this->joystickMapping.upButton = -1;
    this->joystickMapping.downButton = -1;
    this->joystickMapping.leftButton = -1;
    this->joystickMapping.rightButton = -1;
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

struct ControllerStateLocals
{
    DIJOYSTATE2 joystickState;
    HRESULT result;
    u32 buttonIndex;
    u32 buttons;
    JOYINFOEX joystickInfo;
};

typedef char ControllerStateLocalsSizeIs150[
    (sizeof(ControllerStateLocals) == 0x150) ? 1 : -1];
typedef char ControllerStateJoystickAt00[
    (offsetof(ControllerStateLocals, joystickState) == 0) ? 1 : -1];
typedef char ControllerStateResultAt110[
    (offsetof(ControllerStateLocals, result) == 0x110) ? 1 : -1];
typedef char ControllerStateJoystickInfoAt11C[
    (offsetof(ControllerStateLocals, joystickInfo) == 0x11c) ? 1 : -1];

struct ControllerInputLocals
{
    DIJOYSTATE2 joystickState;
    u32 unconsumedJoystickWord; // The target does not read this frame word.
    HRESULT result;
    u32 directInputAimPressed;
    u32 axisDeadzone;
    JOYINFOEX joystickInfo;
    ControllerInputSlot *inputSlot;
};

typedef char ControllerInputJoystickButtonOffsets[
    (offsetof(ControllerButtonMapping, aimButton) == 0x0 &&
     offsetof(ControllerButtonMapping, photoButton) == 0x2 &&
     offsetof(ControllerButtonMapping, menuButton) == 0x6) ? 1 : -1];
typedef char ControllerInputLocalsSizeIs158[
    (sizeof(ControllerInputLocals) == 0x158) ? 1 : -1];
typedef char ControllerInputStateAt00[
    (offsetof(ControllerInputLocals, joystickState) == 0) ? 1 : -1];
typedef char ControllerInputResultAt114[
    (offsetof(ControllerInputLocals, result) == 0x114) ? 1 : -1];
typedef char ControllerInputInfoAt120[
    (offsetof(ControllerInputLocals, joystickInfo) == 0x120) ? 1 : -1];
typedef char ControllerInputSlotAt154[
    (offsetof(ControllerInputLocals, inputSlot) == 0x154) ? 1 : -1];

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
    return (key & 0x80) ? action : 0;
}

#define KEYBOARD_KEY_PRESSED(button, key) (((keys[(key)] & 0x80) != 0) ? (button) : 0)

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
    ControllerInputLocals locals;

    locals.inputSlot = g_ControllerInputSlots + controllerIndex;
    if (g_Supervisor.flags.controllerAvailable == 0)
    {
        memset(&locals.joystickInfo, 0, sizeof(locals.joystickInfo));
        locals.joystickInfo.dwSize = sizeof(locals.joystickInfo);
        locals.joystickInfo.dwFlags = JOY_RETURNALL;
        if (joyGetPosEx(joystickIndex != 0, &locals.joystickInfo) !=
            JOYERR_NOERROR)
        {
            return buttons;
        }

        SetButtonFromControllerInputs(
            &buttons, locals.inputSlot->joystickMapping.aimButton,
            TH_BUTTON_AIM, locals.joystickInfo.dwButtons);
        SetButtonFromControllerInputs(
            &buttons, locals.inputSlot->joystickMapping.photoButton,
            TH_BUTTON_PHOTO, locals.joystickInfo.dwButtons);
        SetButtonFromControllerInputs(
            &buttons, locals.inputSlot->joystickMapping.menuButton,
            TH_BUTTON_MENU, locals.joystickInfo.dwButtons);

        locals.axisDeadzone =
            (g_JoystickCaps[joystickIndex].wXmax -
             g_JoystickCaps[joystickIndex].wXmin) /
            2 / 2;
        buttons |= locals.joystickInfo.dwXpos >
                           ((g_JoystickCaps[joystickIndex].wXmin +
                             g_JoystickCaps[joystickIndex].wXmax) /
                                2 +
                            locals.axisDeadzone)
                       ? TH_BUTTON_RIGHT
                       : 0;
        buttons |= locals.joystickInfo.dwXpos <
                           ((g_JoystickCaps[joystickIndex].wXmin +
                             g_JoystickCaps[joystickIndex].wXmax) /
                                2 -
                            locals.axisDeadzone)
                       ? TH_BUTTON_LEFT
                       : 0;

        locals.axisDeadzone =
            (g_JoystickCaps[joystickIndex].wYmax -
             g_JoystickCaps[joystickIndex].wYmin) /
            2 / 2;
        buttons |= locals.joystickInfo.dwYpos >
                           ((g_JoystickCaps[joystickIndex].wYmin +
                             g_JoystickCaps[joystickIndex].wYmax) /
                                2 +
                            locals.axisDeadzone)
                       ? TH_BUTTON_DOWN
                       : 0;
        buttons |= locals.joystickInfo.dwYpos <
                           ((g_JoystickCaps[joystickIndex].wYmin +
                             g_JoystickCaps[joystickIndex].wYmax) /
                                2 -
                            locals.axisDeadzone)
                       ? TH_BUTTON_UP
                       : 0;
        return buttons;
    }

    locals.result = g_Supervisor.controllerDevices[joystickIndex]->Poll();
    if (locals.result < 0)
    {
        acquireAttempts = 0;
        utils::DebugPrint("error : DIERR_INPUTLOST\r\n");
        locals.result = g_Supervisor.controllerDevices[joystickIndex]->Acquire();
        while (locals.result == DIERR_INPUTLOST)
        {
            locals.result = g_Supervisor.controllerDevices[joystickIndex]->Acquire();
            utils::DebugPrint(
                "error : DIERR_INPUTLOST %d\r\n", acquireAttempts);
            acquireAttempts++;
            if (acquireAttempts >= 400)
            {
                return buttons;
            }
        }
        return buttons;
    }

    memset(&locals.joystickState, 0, sizeof(locals.joystickState));
    locals.result = g_Supervisor.controllerDevices[joystickIndex]->GetDeviceState(
        sizeof(locals.joystickState), &locals.joystickState);
    if (locals.result < 0)
    {
        return buttons;
    }

    locals.directInputAimPressed = SetButtonFromDirectInputJoystate(
        &buttons, locals.inputSlot->joystickMapping.aimButton,
        TH_BUTTON_AIM, locals.joystickState.rgbButtons);
    SetButtonFromDirectInputJoystate(
        &buttons, locals.inputSlot->joystickMapping.photoButton,
        TH_BUTTON_PHOTO, locals.joystickState.rgbButtons);
    SetButtonFromDirectInputJoystate(
        &buttons, locals.inputSlot->joystickMapping.menuButton,
        TH_BUTTON_MENU, locals.joystickState.rgbButtons);

    buttons |= locals.joystickState.lX > g_Supervisor.config.padXAxis
                   ? TH_BUTTON_RIGHT
                   : 0;
    buttons |= locals.joystickState.lX < -g_Supervisor.config.padXAxis
                   ? TH_BUTTON_LEFT
                   : 0;
    buttons |= locals.joystickState.lY > g_Supervisor.config.padYAxis
                   ? TH_BUTTON_DOWN
                   : 0;
    buttons |= locals.joystickState.lY < -g_Supervisor.config.padYAxis
                   ? TH_BUTTON_UP
                   : 0;
    return buttons;
}

u8 *__fastcall GetControllerState(i32 deviceIndex)
{
    i32 acquireAttempts;
    ControllerStateLocals locals;

    memset(g_ControllerButtons, 0, 128);
    if (g_Supervisor.flags.controllerAvailable == 0)
    {
        memset(&locals.joystickInfo, 0, sizeof(locals.joystickInfo));
        locals.joystickInfo.dwSize = sizeof(locals.joystickInfo);
        locals.joystickInfo.dwFlags = JOY_RETURNALL;
        if (joyGetPosEx(0, &locals.joystickInfo) != JOYERR_NOERROR)
        {
            return g_ControllerButtons;
        }

        locals.buttons = locals.joystickInfo.dwButtons;
        for (locals.buttonIndex = 0; locals.buttonIndex < 32;
             locals.buttonIndex++, locals.buttons >>= 1)
        {
            if ((locals.buttons & 1) != 0)
            {
                g_ControllerButtons[locals.buttonIndex] = 0x80;
            }
        }
        return g_ControllerButtons;
    }

    locals.result = g_Supervisor.controllerDevices[deviceIndex]->Poll();
    if (locals.result < 0)
    {
        acquireAttempts = 0;
        utils::DebugPrint("error : DIERR_INPUTLOST\r\n");
        locals.result = g_Supervisor.controllerDevices[deviceIndex]->Acquire();
        while (locals.result == DIERR_INPUTLOST)
        {
            locals.result = g_Supervisor.controllerDevices[deviceIndex]->Acquire();
            acquireAttempts++;
            if (acquireAttempts >= 400)
            {
                utils::DebugPrint(
                    "error : DIERR_INPUTLOST %d\r\n", acquireAttempts);
                return g_ControllerButtons;
            }
        }

        return g_ControllerButtons;
    }

    g_Supervisor.controllerDevices[deviceIndex]->GetDeviceState(
        sizeof(locals.joystickState), &locals.joystickState);
    if (locals.result < 0)
    {
        return g_ControllerButtons;
    }
    memcpy(g_ControllerButtons, locals.joystickState.rgbButtons, 128);
    return g_ControllerButtons;
}

// Stock VC7.1 ranks these six real locals by identifier hash rather than source
// declaration order.  Keep readable semantic aliases while using the
// target-proven backing buckets; this gives GetInput all 212 observed EBP homes
// exactly without changing the input logic or adding storage.
#define inputButtons repeatMask
#define inputStateSlot buttons
#define inputResult bitIndex
#define inputBitIndex currentBits
#define inputCurrentBits result
#define inputRepeatMask inputSlot
u16 __fastcall GetInput(i32 inputIndex)
{
    u8 keyboardState[256];
    u16 inputButtons;
    ControllerInputSlot *inputStateSlot;
    HRESULT inputResult;
    i32 inputBitIndex;
    u16 inputCurrentBits;
    u16 inputRepeatMask;

    inputButtons = 0;
    inputStateSlot = g_ControllerInputSlots + inputIndex;
    if (g_ControllerInputEnabled != 0)
    {
        if (g_Supervisor.flags.keyboardAvailable == 0)
        {
            GetKeyboardState(keyboardState);
            MergeDigitalInput<Win32KeyboardLayout>(&inputButtons, keyboardState);
        }
        else
        {
            inputResult = g_Supervisor.keyboard->GetDeviceState(
                sizeof(keyboardState), keyboardState);
            inputButtons = 0;
            if (inputResult == DIERR_INPUTLOST)
            {
                g_Supervisor.keyboard->Acquire();
            }
            else if (inputResult != S_OK)
            {
                g_Supervisor.keyboard->Acquire();
            }
            else
            {
                MergeDigitalInput<DirectInputKeyboardLayout>(&inputButtons, keyboardState);
            }
        }
    }

    if (inputIndex >= CONTROLLER_INPUT_SLOT_COMBINED)
    {
        if (g_Supervisor.config.controllerAssignments[CONTROLLER_INPUT_SLOT_PRIMARY] == GAME_CONFIG_CONTROLLER_DEVICE_0 ||
            g_Supervisor.config.controllerAssignments[CONTROLLER_INPUT_SLOT_PRIMARY] == GAME_CONFIG_CONTROLLER_DEVICE_1)
        {
            inputButtons = GetControllerInput(
                CONTROLLER_INPUT_SLOT_PRIMARY,
                g_Supervisor.config.controllerAssignments[CONTROLLER_INPUT_SLOT_PRIMARY] != GAME_CONFIG_CONTROLLER_DEVICE_0,
                inputButtons);
        }
        if (g_Supervisor.config.controllerAssignments[CONTROLLER_INPUT_SLOT_SECONDARY] == GAME_CONFIG_CONTROLLER_DEVICE_0 ||
            g_Supervisor.config.controllerAssignments[CONTROLLER_INPUT_SLOT_SECONDARY] == GAME_CONFIG_CONTROLLER_DEVICE_1)
        {
            inputButtons = GetControllerInput(
                CONTROLLER_INPUT_SLOT_SECONDARY,
                g_Supervisor.config.controllerAssignments[CONTROLLER_INPUT_SLOT_SECONDARY] != GAME_CONFIG_CONTROLLER_DEVICE_0,
                inputButtons);
        }
    }
    else if (g_Supervisor.config.controllerAssignments[inputIndex] == GAME_CONFIG_CONTROLLER_DEVICE_0 ||
             g_Supervisor.config.controllerAssignments[inputIndex] == GAME_CONFIG_CONTROLLER_DEVICE_1)
    {
        inputButtons = GetControllerInput(
            inputIndex, g_Supervisor.config.controllerAssignments[inputIndex] != GAME_CONFIG_CONTROLLER_DEVICE_0,
            inputButtons);
    }

    inputStateSlot->previous = inputStateSlot->current;
    inputStateSlot->current = inputButtons;
    inputRepeatMask = 1;
    inputCurrentBits = inputButtons;
    inputStateSlot->repeat = 0;
    for (inputBitIndex = 0; inputBitIndex < 16;
         inputBitIndex++, inputCurrentBits >>= 1, inputRepeatMask <<= 1)
    {
        if ((inputCurrentBits & 1) != 0)
        {
            inputStateSlot->heldFrames[inputBitIndex]++;
            if (inputStateSlot->heldFrames[inputBitIndex] >= 26)
            {
                inputStateSlot->repeat |= inputRepeatMask;
                inputStateSlot->heldFrames[inputBitIndex] -= 8;
            }
        }
        else
        {
            inputStateSlot->heldFrames[inputBitIndex] = 0;
        }
    }
    inputStateSlot->pressed =
        (inputStateSlot->current ^ inputStateSlot->previous) & inputStateSlot->current;
    inputStateSlot->released =
        (inputStateSlot->current ^ inputStateSlot->previous) & ~inputStateSlot->current;
    return inputButtons;
}
#undef inputRepeatMask
#undef inputCurrentBits
#undef inputBitIndex
#undef inputResult
#undef inputStateSlot
#undef inputButtons

void __fastcall ResetKeyboard()
{
    u8 keyboardState[256];

    GetKeyboardState(keyboardState);
    for (i32 index = 0; index < 256; index++)
    {
        keyboardState[index] &= 0x7f;
    }
    SetKeyboardState(keyboardState);
}

} // namespace Controller
} // namespace th095
