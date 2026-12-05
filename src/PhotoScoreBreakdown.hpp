#ifndef TH095_PHOTO_SCORE_BREAKDOWN_HPP
#define TH095_PHOTO_SCORE_BREAKDOWN_HPP

#include "inttypes.hpp"
#include <stddef.h>

namespace th095
{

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
    union
    {
        u32 scoringFlags;
        struct
        {
            u32 enemyPhotographed : 1;
            u32 otherFlags1_2 : 2;
            u32 bossRateApplied : 1;
            u32 otherFlags4_31 : 28;
        };
    };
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
    (offsetof(PhotoScoreBreakdown, scoringFlags) == 0x1c) ? 1 : -1];

} // namespace th095

#endif
