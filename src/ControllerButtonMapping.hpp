#pragma once

#include "inttypes.hpp"

namespace th095
{

enum { CONTROLLER_BUTTON_UNASSIGNED = -1 };

// A nine-button mapping stored in input slots and the packed configuration.
struct ControllerButtonMapping
{
    i16 aimButton;
    i16 photoButton;
    i16 focusButton; // Preserved configuration slot; polling does not read it.
    i16 menuButton;
    i16 upButton;
    i16 downButton;
    i16 leftButton;
    i16 rightButton;
    i16 skipButton;
};

typedef char ControllerButtonMappingSizeIs12[
    (sizeof(ControllerButtonMapping) == 0x12) ? 1 : -1];

} // namespace th095
