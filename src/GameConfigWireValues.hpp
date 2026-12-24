#pragma once

namespace th095
{

// Positions in the six serialized mappings, not physical device selectors.
enum GameConfigBindingSlot
{
    GAME_CONFIG_BINDING_PRIMARY_JOYSTICK = 0,
    GAME_CONFIG_BINDING_PRIMARY_VIRTUAL_KEY = 1,
    GAME_CONFIG_BINDING_PRIMARY_SCAN_CODE = 2,
    GAME_CONFIG_BINDING_SECONDARY_JOYSTICK = 3,
    GAME_CONFIG_BINDING_SECONDARY_VIRTUAL_KEY = 4,
    GAME_CONFIG_BINDING_SECONDARY_SCAN_CODE = 5,
};

enum ControllerInputSlotIndex
{
    CONTROLLER_INPUT_SLOT_PRIMARY = 0,
    CONTROLLER_INPUT_SLOT_SECONDARY = 1,
    CONTROLLER_INPUT_SLOT_COMBINED = 2,
};

enum { CONTROLLER_INPUT_SLOT_COUNT = 3 };

// GetInput polls only selectors 0 and 1. The combined input slot polls both
// individual slots; it does not read its own assignment byte.
enum GameConfigControllerAssignment
{
    GAME_CONFIG_CONTROLLER_DEVICE_0 = 0,
    GAME_CONFIG_CONTROLLER_DEVICE_1 = 1,
    GAME_CONFIG_CONTROLLER_NO_DEVICE = 2,
};

enum
{
    GAME_CONFIG_VERSION = 0x95001,
    GAME_CONFIG_FRAME_SKIP_LIMIT = 3,
    GAME_CONFIG_EFFECT_QUALITY_LIMIT = 3,
    GAME_CONFIG_DEFAULT_EFFECT_QUALITY = 2,
    GAME_CONFIG_TOGGLE_LIMIT = 2,
    GAME_CONFIG_DEFAULT_PAD_AXIS = 600,
    GAME_CONFIG_DEFAULT_MUSIC_VOLUME = 100,
    GAME_CONFIG_DEFAULT_SFX_VOLUME = 80,
};

} // namespace th095
