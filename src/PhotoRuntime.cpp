#include "AnmManager.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoEnemyEclManager.hpp"
#include "PhotoEnemy.hpp"
#include "PhotoEnemyManager.hpp"
#include "PhotoEnemyUpdatePhase.hpp"
#include "PhotoItemManager.hpp"

namespace th095
{
// TH08 Float3 divide, forced inline: the retail frame reserves its locals.
static __forceinline Float3 DividePhotoVector(
    const Float3 &value, f32 scalar)
{
    f32 inverse;
    inverse = 1.0f / scalar;
    return Float3(
        value.x * inverse,
        value.y * inverse,
        value.z * inverse);
}

// FUNCTION: TH095 0x004168D0.
int PhotoEnemyManager::CountPhotoTargets(
    const Float3 *position, const Float3 *size)
{
    i32 slot;
    PhotoEnemy *enemy;
    Float3 captureMax;
    Float3 enemyMaximum;
    Float3 enemyMin;
    Float3 captureMinimum;
    i32 count;

    enemy = &this->enemyPool[0];
    count = 0;

    captureMax = DividePhotoVector(*size, 2.0f);
    captureMinimum = *position - captureMax;
    // Do not fold this to +=: target VC7.1 keeps two Float3 return/copy objects.
    captureMax = captureMax + *position;

    for (slot = 0; slot < PHOTO_ENEMY_POOL_CAPACITY; ++slot, ++enemy)
    {
        if (enemy->control.active == 0)
            continue;
        if (enemy->control.photoTarget != 0)
            continue;
        if (enemy->control.lifecycleState != PHOTO_ENEMY_UPDATE_RUN_LOGIC)
            continue;
        if (enemy->control.hiddenFromDrawGroups != 0 ||
            enemy->control.excludedFromPhotoTargetChecks != 0 ||
            enemy->secondaryControl.showPhotoMarker != 0)
            continue;

        enemyMin =
            enemy->position -
            DividePhotoVector(enemy->collisionSize, 2.0f);
        enemyMaximum =
            DividePhotoVector(enemy->collisionSize, 2.0f) +
            enemy->position;

        if (enemyMaximum.x < captureMinimum.x ||
            enemyMin.x > captureMax.x ||
            enemyMaximum.y < captureMinimum.y ||
            enemyMin.y > captureMax.y)
            continue;

        if (enemy->photoCaptureEclSubroutineId < 0)
        {
            enemy->control.lifecycleState = PHOTO_ENEMY_UPDATE_ENQUEUE_ONLY;
        }
        else
        {
            this->eclManager->InitializeContext(
                &enemy->mainEclContext,
                enemy->photoCaptureEclSubroutineId);
        }

        // One charge item of each color.
        g_PhotoItemManager->Spawn(
            0, &enemy->position, 0xffffffffU);
        g_PhotoItemManager->Spawn(
            0, &enemy->position, 0xffff0000U);
        g_PhotoItemManager->Spawn(
            0, &enemy->position, 0xff00ff00U);
        g_PhotoItemManager->Spawn(
            0, &enemy->position, 0xff0000ffU);
        g_PhotoItemManager->Spawn(
            0, &enemy->position, 0xff00ffffU);
        ++count;
    }
    return count;
}
} // namespace th095
