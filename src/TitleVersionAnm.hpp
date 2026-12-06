#pragma once

namespace th095
{

// The single script in title_v.anm (preload slot 12) draws the version text.
enum TitleVersionAnmScript
{
    TITLE_VERSION_ANM_SCRIPT_BADGE = 0,
};

enum TitleVersionAnmInterrupt
{
    TITLE_VERSION_ANM_FADE_OUT = 1, // Starting gameplay or replay playback.
    TITLE_VERSION_ANM_RESTORE_MAIN_MENU = 2, // Restore alpha and draw layer 7.
    TITLE_VERSION_ANM_DIM_IN_SUBMENU = 3, // Fade to alpha 64, then use layer 1.
};

} // namespace th095
