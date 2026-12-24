#pragma once

#include "ControllerButtonMapping.hpp"
#include "diffbuild.hpp"
#include "GameConfigWireValues.hpp"

#include <stddef.h>

namespace th095
{

enum
{
    INPUT_BUTTON_BIT_COUNT = 16,
    // A held button repeats after this delay, then at this interval.
    INPUT_REPEAT_DELAY_FRAMES = 26,
    INPUT_REPEAT_INTERVAL_FRAMES = 8,
};

struct ReplayInputHistory
{
    u16 current;
    u16 previous;
    u16 repeat;
    u16 pressed;
    u16 released;
    u16 unknown00a;
    u16 heldFrames[INPUT_BUTTON_BIT_COUNT];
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
    u16 heldFrames[INPUT_BUTTON_BIT_COUNT];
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

// FUNCTION: TH095 0x004353B0.
inline void ControllerInputSlot::UpdateReplayHistory()
{
    u16 currentBits;
    i32 bitIndex;

    currentBits = this->replayHistory.current;
    // The replay update clears the live repeat mask before advancing its history.
    this->repeat = 0;
    for (bitIndex = 0; bitIndex < INPUT_BUTTON_BIT_COUNT;
         ++bitIndex, currentBits >>= 1)
    {
        if ((currentBits & 1) != 0)
        {
            this->replayHistory.heldFrames[bitIndex]++;
            if (this->replayHistory.heldFrames[bitIndex] >= INPUT_REPEAT_DELAY_FRAMES)
            {
                // Target behavior: this internal repeat field receives bit 0,
                // even when a higher button is the one reaching the threshold.
                this->replayHistory.repeat |= 1;
                this->replayHistory.heldFrames[bitIndex] -= INPUT_REPEAT_INTERVAL_FRAMES;
            }
        }
        else
        {
            this->replayHistory.heldFrames[bitIndex] = 0;
        }
    }

    this->replayHistory.pressed =
        (this->replayHistory.current ^ this->replayHistory.previous) & this->replayHistory.current;
    this->replayHistory.released =
        (this->replayHistory.current ^ this->replayHistory.previous) & ~this->replayHistory.current;
}

DIFFABLE_EXTERN_ARRAY(ControllerInputSlot, CONTROLLER_INPUT_SLOT_COUNT, g_ControllerInputSlots);

} // namespace th095
