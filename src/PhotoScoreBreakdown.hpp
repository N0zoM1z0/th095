#ifndef TH095_PHOTO_SCORE_BREAKDOWN_HPP
#define TH095_PHOTO_SCORE_BREAKDOWN_HPP

#include "inttypes.hpp"
#include <stddef.h>

namespace th095
{

// Bytes of photo card text kept with a capture and its best shot.
enum { PHOTO_COMMENT_SIZE = 0x50 };

struct PhotoScoreFlagBits
{
    u32 enemyPhotographed : 1;
    u32 selfPhotographed : 1;
    u32 twoShot : 1;
    u32 bossRateApplied : 1;
    u32 nearbyBonus : 1;
    u32 showGeometric : 1; // Known from the HUD reader only.
    u32 red : 1;
    u32 purple : 1;
    u32 blue : 1;
    u32 cyan : 1;
    u32 green : 1;
    u32 yellow : 1;
    u32 orange : 1;
    u32 colorful : 1;
    u32 rainbow : 1;
    u32 empty : 1;
    u32 noBullets : 1;
    // These three flags are also named for their HUD labels.
    u32 showLonely : 1;
    u32 showMiss : 1;
    u32 showCounterFlash : 1;
    u32 unknownUpperBits : 12;
};

// Points of the named shots. The result board prints the same values.
enum PhotoBonusScore
{
    PHOTO_BONUS_NO_BULLETS = 100, // Only the enemy or only Aya, without bullets.
    PHOTO_BONUS_COLOR_SHOT = 300,
    PHOTO_BONUS_COLORFUL_SHOT = 900,
    PHOTO_BONUS_RAINBOW_SHOT = 2100,
};

// Bullet color groups counted for the color shots, two sprite colors each
// except green (three) and orange (one).
// Color variant of a bullet sprite. Each score group covers the shades that
// share a particle color in the 16-color table.
enum PhotoBulletColor
{
    PHOTO_BULLET_COLOR_RED_1 = 1,
    PHOTO_BULLET_COLOR_RED_2 = 2,
    PHOTO_BULLET_COLOR_PURPLE_1 = 3,
    PHOTO_BULLET_COLOR_PURPLE_2 = 4,
    PHOTO_BULLET_COLOR_BLUE_1 = 5,
    PHOTO_BULLET_COLOR_BLUE_2 = 6,
    PHOTO_BULLET_COLOR_CYAN_1 = 7,
    PHOTO_BULLET_COLOR_CYAN_2 = 8,
    PHOTO_BULLET_COLOR_GREEN_1 = 9,
    PHOTO_BULLET_COLOR_GREEN_2 = 10,
    PHOTO_BULLET_COLOR_GREEN_3 = 11,
    PHOTO_BULLET_COLOR_YELLOW_1 = 12,
    PHOTO_BULLET_COLOR_YELLOW_2 = 13,
    PHOTO_BULLET_COLOR_ORANGE = 14,
};

enum PhotoColorGroup
{
    PHOTO_COLOR_GROUP_RED,
    PHOTO_COLOR_GROUP_PURPLE,
    PHOTO_COLOR_GROUP_BLUE,
    PHOTO_COLOR_GROUP_CYAN,
    PHOTO_COLOR_GROUP_GREEN,
    PHOTO_COLOR_GROUP_YELLOW,
    PHOTO_COLOR_GROUP_ORANGE,
    PHOTO_COLOR_GROUP_COUNT,
};

enum
{
    PHOTO_COLOR_SHOT_BULLETS = 100,  // One group this large earns its color shot.
    PHOTO_COLORFUL_GROUP_BULLETS = 20,
    PHOTO_COLORFUL_GROUPS = 3,
    PHOTO_NEARBY_UNREWARDED_BULLETS = 2, // A bonus needs more than this.
    PHOTO_NEARBY_BONUS_MAX_BULLETS = 20,
    PHOTO_NEARBY_BONUS_PER_BULLET = 100,
    PHOTO_LASER_SEGMENT_SCORE = 170, // Per runtime laser sample in the frame.
    PHOTO_STAGE_TARGET_SCORE = 10,
};

// Base points by bullet sprite width, before the speed multiplier.
enum PhotoBulletScore
{
    PHOTO_BULLET_SCORE_UP_TO_8PX = 10,
    PHOTO_BULLET_SCORE_UP_TO_16PX = 20,
    PHOTO_BULLET_SCORE_UP_TO_32PX = 40,
    PHOTO_BULLET_SCORE_UP_TO_64PX = 150,
};

#define PHOTO_FASTEST_BULLET_SPEED 6.0f // At or above: four times the points.
#define PHOTO_FAST_BULLET_SPEED 2.0f    // Above: points grow with the speed.
#define PHOTO_TWO_SHOT_MULTIPLIER 1.5f
#define PHOTO_SELF_SHOT_MULTIPLIER 1.2f

// Copied from the camera calculation to the photo slot and saved Best Shot.
struct PhotoScoreBreakdown
{
    i32 finalScore;
    i32 baseScore;
    i32 capturedBulletCount;
    i32 nearbyTargetCount;
    i32 nearbyTargetBonus;
    f32 enemyDistanceMultiplier;
    f32 bossRateMultiplier;
    PhotoScoreFlagBits flagBits;
};

typedef char PhotoScoreBreakdownSizeIs20[
    (sizeof(PhotoScoreBreakdown) == 0x20 &&
     offsetof(PhotoScoreBreakdown, finalScore) == 0) ? 1 : -1];
typedef char PhotoScoreBreakdownMultipliersAt14[
    (offsetof(PhotoScoreBreakdown, enemyDistanceMultiplier) == 0x14 &&
     offsetof(PhotoScoreBreakdown, bossRateMultiplier) == 0x18)
        ? 1
        : -1];
typedef char PhotoScoreBreakdownFlagsAt1C[
    (sizeof(PhotoScoreFlagBits) == 4 && offsetof(PhotoScoreBreakdown, flagBits) == 0x1c) ? 1 : -1];

} // namespace th095

#endif
