#pragma once

namespace th095
{

// Supervisor owns the Win32 critical sections and the parallel byte counters.
// Slot 1 is initialized and deleted, but has no known dedicated consumer.
enum SupervisorLockSlot
{
    SUPERVISOR_LOCK_CHAIN = 0,
    SUPERVISOR_LOCK_FILE_IO = 2,
    SUPERVISOR_LOCK_GAME_ERROR = 3,
    SUPERVISOR_LOCK_FRONT_END_DATA = 4,
    SUPERVISOR_LOCK_FRAME_AND_SCENE = 5,
    SUPERVISOR_LOCK_RESOURCE_WORKER = 6,
    SUPERVISOR_LOCK_COUNT = 7,
};

} // namespace th095
