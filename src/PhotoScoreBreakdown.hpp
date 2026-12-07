#ifndef TH095_PHOTO_SCORE_BREAKDOWN_HPP
#define TH095_PHOTO_SCORE_BREAKDOWN_HPP

#include "inttypes.hpp"
#include <stddef.h>

namespace th095
{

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
