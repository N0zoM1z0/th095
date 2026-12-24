#ifndef TH095_CONTROLLER_HPP
#define TH095_CONTROLLER_HPP

#define DIRECTINPUT_VERSION 0x0800

#include "ControllerInputSlot.hpp"

#include <dinput.h>
#include <mmsystem.h>

namespace th095
{

enum
{
    // DIJOYSTATE2 reports this many buttons; a set high bit means held.
    CONTROLLER_BUTTON_STATE_COUNT = 128,
    DIRECTINPUT_KEY_DOWN = 0x80,
    CONTROLLER_JOYSTICK_COUNT = 2,
    WINMM_JOYSTICK_BUTTON_COUNT = 32,
    KEYBOARD_STATE_SIZE = 256,
};

DIFFABLE_EXTERN_ARRAY(u8, CONTROLLER_BUTTON_STATE_COUNT, g_ControllerButtons);
DIFFABLE_EXTERN_ARRAY(JOYCAPSA, CONTROLLER_JOYSTICK_COUNT, g_JoystickCaps);

namespace Controller
{
// The target passes the first two eligible scalars in ECX and EDX.
// Declare the convention rather than relying on the old compiler's /Gr.
u16 __fastcall GetJoystickCaps();
u32 __fastcall SetButtonFromDirectInputJoystate(u16 *outButtons,
                                                i16 controllerButtonToTest,
                                                u16 touhouButton, u8 *inputButtons);
u32 __fastcall SetButtonFromControllerInputs(u16 *outButtons,
                                             i16 controllerButtonToTest,
                                             u16 touhouButton, u32 inputButtons);
u8 *__fastcall GetControllerState(i32 deviceIndex);
u16 __fastcall GetControllerInput(i32 controllerIndex, i32 joystickIndex, u16 buttons);
u16 __fastcall GetInput(i32 inputIndex);
void __fastcall ResetKeyboard();
}

} // namespace th095

#endif
