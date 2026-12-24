#pragma once

namespace th095
{

// Scene-routing values of the TH095 Supervisor (0x7BC, declared in
// SupervisorRuntime.hpp). This is TH095's own state machine; do not substitute
// TH08's numbering.
enum SupervisorState
{
    SUPERVISOR_STATE_EXIT = 1,
    SUPERVISOR_STATE_FRONT_END = 2,
    SUPERVISOR_STATE_PHOTO_GAME = 3,
    SUPERVISOR_STATE_RESTART_PHOTO_GAME = 4,
    SUPERVISOR_STATE_ERROR = 6,
    SUPERVISOR_STATE_START_REPLAY = 7,
    SUPERVISOR_STATE_RETRY_PHOTO_GAME = 8
};

} // namespace th095
