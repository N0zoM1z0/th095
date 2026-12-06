// Retail 0x00423C76 copies the borrowed context to a stack slot but never
// uses it. The range operation always selects the global controller.
BOOL CALLBACK Supervisor::ControllerCallback(
    LPCDIDEVICEOBJECTINSTANCEA object, LPVOID context)
{
    DIPROPRANGE range;
    LPVOID callbackContext;
    callbackContext = context;
    (void)callbackContext;
#include "SupervisorControllerAxisRange.inl"
}
