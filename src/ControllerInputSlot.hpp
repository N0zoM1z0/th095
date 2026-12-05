#pragma once

#include "ControllerButtonMapping.hpp"
#include "diffbuild.hpp"

#include <stddef.h>

namespace th095
{

struct ReplayInputHistory
{
    u16 current;
    u16 previous;
    u16 repeat;
    u16 pressed;
    u16 released;
    u16 unknown00a;
    u16 heldFrames[16];
};

struct ControllerInputSlot
{
    ControllerInputSlot();
    void UpdateReplayHistory();

    u16 current;
    u16 previous;
    u16 repeat;
    u16 pressed;
    u16 released;
    u16 heldFrames[16];
    u8 unknown02a[2];
    ReplayInputHistory replayHistory;
    ControllerButtonMapping joystickMapping;
    // Stored in the configuration; keyboard polling uses fixed layouts.
    ControllerButtonMapping virtualKeyMapping;
    ControllerButtonMapping directInputScanCodeMapping;
};

typedef char ControllerInputSlotLayout[
    (sizeof(ControllerInputSlot) == 0x8e &&
     offsetof(ControllerInputSlot, joystickMapping) == 0x58 &&
     offsetof(ControllerInputSlot, virtualKeyMapping) == 0x6a &&
     offsetof(ControllerInputSlot, directInputScanCodeMapping) == 0x7c) ? 1 : -1];
typedef char ReplayInputHistoryLayout[
    (offsetof(ControllerInputSlot, replayHistory) == 0x2c &&
     offsetof(ReplayInputHistory, current) == 0 &&
     offsetof(ReplayInputHistory, previous) == 2 &&
     offsetof(ReplayInputHistory, repeat) == 4 &&
     offsetof(ReplayInputHistory, pressed) == 6 &&
     offsetof(ReplayInputHistory, released) == 8 &&
     offsetof(ReplayInputHistory, heldFrames) == 0x0c &&
     sizeof(ReplayInputHistory) == 0x2c) ? 1 : -1];

DIFFABLE_EXTERN_ARRAY(ControllerInputSlot, 3, g_ControllerInputSlots);

} // namespace th095
