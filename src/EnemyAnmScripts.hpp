#pragma once

#include "inttypes.hpp"

#include <stddef.h>

namespace th095
{

// The cached byte records the selected animation direction after mirroring,
// not the sign of the enemy's world velocity.
enum EnemyAnmDirection
{
    ENEMY_ANM_DIRECTION_IDLE = 0,
    ENEMY_ANM_DIRECTION_LEFT = 1,
    ENEMY_ANM_DIRECTION_RIGHT = 2,
    ENEMY_ANM_DIRECTION_UNSET = 0xff,
};

struct EnemyAnmScripts
{
    i16 idleInitial;
    i16 idleFromLeft;
    i16 idleFromRight;
    i16 moveLeft;
    i16 moveRight;
    i16 special;
};
typedef char EnemyAnmScriptsSizeIsC[
    (sizeof(EnemyAnmScripts) == 0xc) ? 1 : -1];
typedef char EnemyAnmScriptsSpecialAtA[
    (offsetof(EnemyAnmScripts, special) == 0xa) ? 1 : -1];

} // namespace th095
