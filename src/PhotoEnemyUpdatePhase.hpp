#pragma once

namespace th095
{

// Active enemy update phases in control bits 8–9. A capture with no ECL
// handler can request one enqueue/timer tick without ECL or movement.
// The next update tears the enemy down; the value 3 also takes that path.
enum PhotoEnemyUpdatePhase
{
    PHOTO_ENEMY_UPDATE_RUN_LOGIC = 0,
    PHOTO_ENEMY_UPDATE_ENQUEUE_ONLY = 1,
    PHOTO_ENEMY_UPDATE_TEARDOWN = 2
};

} // namespace th095
