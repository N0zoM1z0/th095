// Canonical normal callback: context is unused and owns no storage/device.
// VC7.1 emits 104 bytes without the target's unused context copy. The
// emission wrapper keeps the 109-byte target shape with the same axis logic.
BOOL CALLBACK Supervisor::ControllerCallback(
    LPCDIDEVICEOBJECTINSTANCEA object, LPVOID context)
{
    DIPROPRANGE range;
    (void)context;
#include "SupervisorControllerAxisRange.inl"
}
