#pragma once

namespace th095
{

// Script indices in player.anm (ANM_RESOURCE_SLOT_PLAYER).
enum PhotoPlayerAnmScript
{
    PHOTO_PLAYER_SCRIPT_IDLE = 0,
    PHOTO_PLAYER_SCRIPT_MOVE_LEFT = 1,
    PHOTO_PLAYER_SCRIPT_RETURN_FROM_LEFT = 2,
    PHOTO_PLAYER_SCRIPT_MOVE_RIGHT = 3,
    PHOTO_PLAYER_SCRIPT_RETURN_FROM_RIGHT = 4,
    PHOTO_PLAYER_SCRIPT_AIM_CAMERA = 5
};

// Eight aim sprites follow the angle sectors, starting along positive X.
enum PhotoPlayerAnmSprite
{
    PHOTO_PLAYER_SPRITE_AIM_POSITIVE_X = 0x18
};

} // namespace th095
