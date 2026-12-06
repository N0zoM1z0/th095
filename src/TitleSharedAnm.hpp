#pragma once

namespace th095
{

// Shared title.anm decorations, outside the main-menu row scripts.
enum TitleSharedAnmScript
{
    TITLE_ANM_SCRIPT_JAPANESE_LOGO = 0x19,
    TITLE_ANM_SCRIPT_ENGLISH_SUBTITLE = 0x1a,
    TITLE_ANM_SCRIPT_COPYRIGHT = 0x1b,
    TITLE_ANM_SCRIPT_VERTICAL_STREAK = 0x1c,
    TITLE_ANM_SCRIPT_GRAIN_TOP = 0x64,
    TITLE_ANM_SCRIPT_GRAIN_BOTTOM = 0x65,
    TITLE_ANM_SCRIPT_MAIN_BACKGROUND_LEFT = 0x66,
    TITLE_ANM_SCRIPT_MAIN_BACKGROUND_RIGHT = 0x67,
    TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_LEFT = 0x68,
    TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_RIGHT = 0x69,
};

enum TitleSharedAnmTextureEntry
{
    TITLE_ANM_TEXTURE_MENU_CONTENT = 13, // Writable Help pages and Music Room track names.
};

enum TitleSharedAnmInterrupt
{
    TITLE_ANM_BACKGROUND_FADE_OUT = 1,
    TITLE_ANM_LOGO_RESTORE_MAIN_MENU = 2,
    TITLE_ANM_LOGO_ENTER_SUBMENU = 3,
};

} // namespace th095
