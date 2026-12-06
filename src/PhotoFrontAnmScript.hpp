#pragma once

namespace th095
{

// front.anm (preload slot 5). Script indices and sprite indices are separate.
enum PhotoFrontAnmScript
{
    PHOTO_FRONT_SCRIPT_FRAME_LEFT = 0,
    PHOTO_FRONT_SCRIPT_FRAME_RIGHT = 1,
    PHOTO_FRONT_SCRIPT_FRAME_TOP = 2,
    PHOTO_FRONT_SCRIPT_FRAME_BOTTOM = 3,
    PHOTO_FRONT_SCRIPT_TIMER_HUNDREDS = 4,
    PHOTO_FRONT_SCRIPT_TIMER_TENS = 5,
    PHOTO_FRONT_SCRIPT_TIMER_ONES = 6,
    PHOTO_FRONT_SCRIPT_TIMER_POINT = 7,
    PHOTO_FRONT_SCRIPT_TIMER_TENTHS = 8,
    PHOTO_FRONT_SCRIPT_TIMER_HUNDREDTHS = 9,
    PHOTO_FRONT_SCRIPT_CAPTURED_STAR = 10,
    PHOTO_FRONT_SCRIPT_CAPTURE_STAR_GLINT = 11,
    PHOTO_FRONT_SCRIPT_EMPTY_STAR = 12,
    PHOTO_FRONT_SCRIPT_MUSIC_TITLE_BASE = 13,
    PHOTO_FRONT_SCRIPT_DEMO_PLAY = 18,
};

// SceneDefinition stores a variant relative to the first music title script.
enum PhotoFrontMusicTitle
{
    PHOTO_FRONT_TITLE_WIND_TOUR = 0,
    PHOTO_FRONT_TITLE_BLACK_EYES = 1,
    PHOTO_FRONT_TITLE_SLEEPLESS_EASTERN_NIGHT = 2,
    PHOTO_FRONT_TITLE_RETROSPECTIVE_KYOTO = 3,
    PHOTO_FRONT_TITLE_WIND_GOD_GIRL = 4,
};

enum PhotoFrontSprite
{
    PHOTO_FRONT_SPRITE_TIMER_ZERO = 4, // Followed by the other nine digits.
};

enum PhotoFrontFrameInterrupt
{
    PHOTO_FRONT_FRAME_RESTART = 2,
};

enum PhotoFrontStarInterrupt
{
    PHOTO_FRONT_STAR_FADE_OUT = 1,
};

} // namespace th095
