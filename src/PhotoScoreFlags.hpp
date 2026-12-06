#ifndef TH095_PHOTO_SCORE_FLAGS_HPP
#define TH095_PHOTO_SCORE_FLAGS_HPP

namespace th095
{

enum PhotoScoreFlags
{
    PHOTO_SCORE_ENEMY = 1 << 0,
    PHOTO_SCORE_SELF = 1 << 1,
    PHOTO_SCORE_TWO_SHOT = 1 << 2,
    PHOTO_SCORE_BOSS_RATE = 1 << 3,
    PHOTO_SCORE_NEARBY = 1 << 4,
    PHOTO_SCORE_SHOW_GEOMETRIC = 1 << 5, // Known from the HUD reader only.
    PHOTO_SCORE_RED = 1 << 6,
    PHOTO_SCORE_PURPLE = 1 << 7,
    PHOTO_SCORE_BLUE = 1 << 8,
    PHOTO_SCORE_CYAN = 1 << 9,
    PHOTO_SCORE_GREEN = 1 << 10,
    PHOTO_SCORE_YELLOW = 1 << 11,
    PHOTO_SCORE_ORANGE = 1 << 12,
    PHOTO_SCORE_COLORFUL = 1 << 13,
    PHOTO_SCORE_RAINBOW = 1 << 14,
    PHOTO_SCORE_EMPTY = 1 << 15,
    PHOTO_SCORE_NO_BULLETS = 1 << 16,
    // These names describe the labels the HUD reads, not scoring conditions.
    PHOTO_SCORE_SHOW_LONELY = 1 << 17,
    PHOTO_SCORE_SHOW_MISS = 1 << 18,
    PHOTO_SCORE_SHOW_COUNTER_FLASH = 1 << 19,
};

// VC7.1 emits the retail shift-and-test sequence for division by a flag mask.
#define PHOTO_SCORE_FLAG_SET(flags, mask) ((((flags) / (mask)) & 1) != 0)

} // namespace th095

#endif
