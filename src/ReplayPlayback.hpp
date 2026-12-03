#pragma once

namespace th095
{

enum ReplayPlaybackSource
{
    REPLAY_PLAYBACK_SOURCE_LOOSE_FILE = 0,
    REPLAY_PLAYBACK_SOURCE_ARCHIVE = 1,
};

// The title and Replay Browser publish a selection before the gameplay task
// opens it. The selection outlives the browser and individual ReplayManagers.
extern ReplayPlaybackSource g_ReplayUsesArchive;
extern char g_SelectedReplayPath[0x100];

} // namespace th095
