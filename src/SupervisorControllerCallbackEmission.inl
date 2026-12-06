// VC7.1 keeps the target's write of context to EBP-0x1C at 0x00423C76.
// The slot is never read. Removing the existing write changes allocation and
// shortens the callback from 109 to 104 bytes. Both wrappers use the same
// property-setting statements; only this wrapper keeps the target stack home.
BOOL CALLBACK Supervisor::ControllerCallback(
    LPCDIDEVICEOBJECTINSTANCEA object, LPVOID context)
{
    DIPROPRANGE range;
    LPVOID callbackContext;

    callbackContext = context;
#include "SupervisorControllerAxisRange.inl"
}
