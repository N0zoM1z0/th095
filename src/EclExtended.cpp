#include "PhotoGameTask.hpp"
#include "Playfield.hpp"
#include "PhotoBulletAnmScript.hpp"
#include "ZunBool.hpp"
#include "Background.hpp"
#include "PhotoEnemyLayout.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoGamePlayer.hpp"
#include "PhotoEnemyControl.hpp"
#include "PhotoRotatingLaser.hpp"
#include "PhotoEffectRuntime.hpp"
#include "PhotoEnemyManagerLayout.hpp"
#include "PhotoBulletAnmInterrupt.hpp"
#include "PhotoBulletManagerLayout.hpp"
#include "ScreenEffect.hpp"
#include "Rng.hpp"
#include "SoundPlayer.hpp"
#include <string.h>

namespace th095
{

extern f32 g_AnmGameSpeed;
i32 __fastcall GetPhotoBulletScriptBase(i32 bulletType);
Float3 *__fastcall PhotoToScreen(Float3 *output, const Float3 *position);

namespace EclExtended
{

// The callbacks take their arguments from fixed script registers.
enum EclExtendedRegister
{
    ECL_EXTENDED_INT_OWNER_TAG = 2,
    ECL_EXTENDED_INT_ANM_SCRIPT = 2,
    ECL_EXTENDED_INT_TRANSITION_FRAMES = 2,
    ECL_EXTENDED_FLOAT_ANGLE = 2,
    ECL_EXTENDED_FLOAT_LENGTH = 3,
    ECL_EXTENDED_FLOAT_SPEED = 3,
    ECL_EXTENDED_FLOAT_GAME_SPEED = 7,
};

enum
{
    ECL_EXTENDED_DEATH_PARTICLE_COUNT = 32,
    // Offset from a bullet's script base to its alternate appearance.
    ECL_EXTENDED_BULLET_ALTERNATE_BANK = 0x10,
    ECL_EXTENDED_BULLET_DIMMED_ALPHA = 0x40,
    ECL_EXTENDED_BULLET_FADE_IN_FRAMES = 30,
    // The photo transition lasts this long; the background is restored once
    // the remaining count falls to the second value.
    ECL_EXTENDED_TRANSITION_TOTAL_FRAMES = 120,
    ECL_EXTENDED_TRANSITION_RESTORE_FRAMES = 60,
    ECL_EXTENDED_TRANSITION_MOVE_FRAMES = 60,
    // Spawned at every large bullet by the matching callback.
    ECL_EXTENDED_BULLET_ENEMY_SUBROUTINE = 0,
};

#define ECL_EXTENDED_DEATH_GAME_SPEED 0.25f
// Aya slows within 64 pixels and is slowest within 32.
#define ECL_EXTENDED_SLOW_DISTANCE_SQUARED 1024.0f
#define ECL_EXTENDED_EASE_DISTANCE_SQUARED 4096.0f
#define ECL_EXTENDED_EASE_DISTANCE_SPAN 3072.0f
#define ECL_EXTENDED_SLOWEST_MOVEMENT 0.25f
#define ECL_EXTENDED_MOVEMENT_EASE_SPAN 0.75f
#define ECL_EXTENDED_RESET_BULLET_SPEED 4.5f
#define ECL_EXTENDED_MARKER_DISTANCE 24.0f
// The transition moves the enemy this far past the viewfinder center, in
// viewfinder widths, with up to this much vertical scatter.
#define ECL_EXTENDED_TRANSITION_OFFSET_RATE 0.60000002f
#define ECL_EXTENDED_TRANSITION_SCATTER_Y 64.0f

// Script-configured rotating lasers.
#define ECL_EXTENDED_LASER_SPEED 8.0f
#define ECL_EXTENDED_LASER_WIDTH 16.0f
enum
{
    ECL_EXTENDED_LASER_STARTUP_FRAMES = 1,
    ECL_EXTENDED_LASER_GROWTH_FRAMES = 15,
    ECL_EXTENDED_LASER_FADE_FRAMES = 6,
};

static __forceinline void ReinitializeExtendedBullet(
    PhotoBullet *bullet, i32 scriptBankOffset)
{
    // Keep the existing InitializeVm frame reservation in callbacks 2-4.
    g_PhotoBulletManager->bulletAnm->InitializeVm(
        &bullet->vm,
        GetPhotoBulletScriptBase(bullet->bulletType) + scriptBankOffset + bullet->color);
}

static __forceinline void ResetExtendedAlphaInterpolationTimer(ZunTimer *timer)
{
    timer->current = 0;
    timer->subFrame = 0.0f;
    timer->previous = ZUN_TIMER_NO_PREVIOUS;
}

static __forceinline void FinalizeExtendedBulletAfterExecute(
    AnmVm *vm, i32 interpolationMode)
{
    // Target-strict parameter order: the two inline value homes follow the
    // two timer-generated compiler temporaries. Reversing the parameters
    // changes the 145-instruction body.
    ResetExtendedAlphaInterpolationTimer(&vm->interpCurrentTimers[ANM_INTERP_ALPHA1]);
    vm->interpEndTimers[ANM_INTERP_ALPHA1] = 1;
    vm->interpModes[ANM_INTERP_ALPHA1] = (u8)interpolationMode;
    vm->color1Initial.a = 0xff;
    vm->color1Final.a = ECL_EXTENDED_BULLET_DIMMED_ALPHA;
}


// ECL extended callback table entry 0 @ 0x00413380.
void __fastcall SpawnDeathPhotoVms(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    g_PhotoBulletManager->bulletAnm->CreateVmAtWorld(
        BULLET_ANM_SCRIPT_ENEMY_DEATH_EFFECT, &enemy->position);
    for (i32 i = 0; i < ECL_EXTENDED_DEATH_PARTICLE_COUNT; ++i)
        g_PhotoBulletManager->bulletAnm->CreateVmAtWorld(
            BULLET_ANM_SCRIPT_DEATH_PARTICLE, &enemy->position);
    ::th095::g_SoundPlayer.PlaySoundByIdx(SOUND_TOTAL_BOSS_DEATH, 0);
    g_AnmGameSpeed = ECL_EXTENDED_DEATH_GAME_SPEED;
}

// ECL extended callback table entry 6 @ 0x00413AA0.
void __fastcall UpdatePlayerProximityAndMarker(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    Float3 *playerPos;
    Float3 *enemyPosition;
    AnmVm *vm;
    f32 distSq;

    enemyPosition = &enemy->position;
    playerPos =
        &g_PhotoPlayer->playerPosition;
    distSq =
        (playerPos->y - enemyPosition->y) *
            (playerPos->y - enemyPosition->y) +
        (playerPos->x - enemyPosition->x) *
            (playerPos->x - enemyPosition->x);
    if (distSq < ECL_EXTENDED_SLOW_DISTANCE_SQUARED)
        g_PhotoPlayer->movementScale = ECL_EXTENDED_SLOWEST_MOVEMENT;
    else if (distSq < ECL_EXTENDED_EASE_DISTANCE_SQUARED)
        g_PhotoPlayer->movementScale =
            (distSq - ECL_EXTENDED_SLOW_DISTANCE_SQUARED) /
                ECL_EXTENDED_EASE_DISTANCE_SPAN * ECL_EXTENDED_MOVEMENT_EASE_SPAN +
            ECL_EXTENDED_SLOWEST_MOVEMENT;

    vm = g_AnmManager->GetVm(
        enemy->anmHandles[0]);
    if (vm != NULL)
        ::th095::PhotoToScreen(&vm->positionOffset, &enemy->position);
}

// ECL extended callback table entry 9 @ 0x00413DA0.
void __fastcall StartScreenShakeEnvelope(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    ScreenEffect::RegisterChain(
        SCREEN_EFFECT_SHAKE_ENVELOPE,
        enemy->activeEclContext->scriptState.intVariables[0],
        enemy->activeEclContext->scriptState.intVariables[1],
        enemy->activeEclContext->scriptState.intVariables[2],
        enemy->activeEclContext->scriptState.intVariables[3],
        CHAIN_DRAW_SCREEN_EFFECT);
}

// ECL extended callback table entry 11 @ 0x00413F90.
void __fastcall PublishGameSpeed(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    g_AnmGameSpeed = enemy->activeEclContext->scriptState.floatVariables[ECL_EXTENDED_FLOAT_GAME_SPEED];
}

// These are ANM requests to the spell background pair, not callback indices.
// A script without the requested label follows the ANM interpreter's fallback.
enum SpellBackgroundAnmInterrupt
{
    SPELL_BACKGROUND_ANM_INTERRUPT_ALTER_APPEARANCE = 2,
    SPELL_BACKGROUND_ANM_INTERRUPT_RESTORE_APPEARANCE = 3,
};

// ECL extended callback table entry 12 @ 0x00413FC0.
void __fastcall QueueSpellBackgroundAppearanceChange(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    AnmVm *secondVm;
    AnmVm *firstVm;
    firstVm = g_AnmManager->GetVm(
        g_Background->spellBackgroundBaseVmId);
    firstVm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_ALTER_APPEARANCE;
    secondVm = g_AnmManager->GetVm(
        g_Background->spellBackgroundOverlayVmId);
    secondVm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_ALTER_APPEARANCE;
}

// ECL extended callback table entry 13 @ 0x00414020.
void __fastcall QueueSpellBackgroundAppearanceRestoreAndResetSpeed(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    AnmVm *secondVm;
    AnmVm *firstVm;
    firstVm = g_AnmManager->GetVm(
        g_Background->spellBackgroundBaseVmId);
    firstVm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_RESTORE_APPEARANCE;
    secondVm = g_AnmManager->GetVm(
        g_Background->spellBackgroundOverlayVmId);
    secondVm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_RESTORE_APPEARANCE;
    g_AnmGameSpeed = 1.0f;
}

// ECL extended callback table entry 15 @ 0x00414230.
void __fastcall SuppressPhotoSound(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    g_ActivePhotoGameTask->photoSoundSuppressed = 1;
}

// ECL extended callback table entry 16 @ 0x00414260.
void __fastcall RestorePhotoSound(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    g_ActivePhotoGameTask->photoSoundSuppressed = 0;
}

// ECL extended callback table entry 18 @ 0x00414430.
void __fastcall EnablePhotoTransition(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    AnmVm *secondVm;
    AnmVm *firstVm;
    g_ActivePhotoGameTask->photoTransitionActive = 1;
    firstVm = g_AnmManager->GetVm(
        g_Background->spellBackgroundBaseVmId);
    firstVm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_ALTER_APPEARANCE;
    AnmManager::ExecuteScript(firstVm);
    secondVm = g_AnmManager->GetVm(
        g_Background->spellBackgroundOverlayVmId);
    secondVm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_ALTER_APPEARANCE;
    AnmManager::ExecuteScript(secondVm);
    ::th095::g_SoundPlayer.PlaySoundByIdx(SOUND_PHOTO_TRANSITION_START, 0);
    g_AnmGameSpeed = 1.0f;
}

// ECL extended callback table entry 19 @ 0x004144E0.
void __fastcall DisablePhotoTransition(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    AnmVm *secondVm;
    AnmVm *firstVm;
    g_ActivePhotoGameTask->photoTransitionActive = 0;
    firstVm = g_AnmManager->GetVm(
        g_Background->spellBackgroundBaseVmId);
    firstVm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_RESTORE_APPEARANCE;
    AnmManager::ExecuteScript(firstVm);
    secondVm = g_AnmManager->GetVm(
        g_Background->spellBackgroundOverlayVmId);
    secondVm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_RESTORE_APPEARANCE;
    AnmManager::ExecuteScript(secondVm);
    ::th095::g_SoundPlayer.PlaySoundByIdx(SOUND_PHOTO_CAPTURE_TRANSITION, 0);
}

// ECL extended callback table entry 21 @ 0x00414930.
void __fastcall ResetOwnedBulletMotion(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    PhotoBullet *bullet = g_PhotoBulletManager->bullets;
    for (i32 i = 0; i < PHOTO_BULLET_POOL_CAPACITY; ++i, ++bullet)
    {
        if (bullet->state == PHOTO_BULLET_STATE_INACTIVE)
            continue;
        if (bullet->ownerTag ==
            enemy->activeEclContext->scriptState.extraIntVariables[ECL_EXTENDED_INT_OWNER_TAG])
        {
            bullet->transformFlags = 0;
            bullet->activeTransformFlags = 0;
            bullet->speed = ECL_EXTENDED_RESET_BULLET_SPEED;
            bullet->velocity.FromAngleMagnitude(bullet->angle, bullet->speed);
        }
    }
}


// ECL extended callback table entry 5 @ 0x00413990.
void __fastcall FadeOwnedCapturedBullets(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    AnmVm *vm;
    i32 interpolationMode;
    ZunTimer *endTimer;
    ZunTimer *currentTimer;
    i32 i;
    PhotoBullet *current;

    current = g_PhotoBulletManager->bullets;
    for (i = 0; i < PHOTO_BULLET_POOL_CAPACITY; ++i, ++current)
    {
        if (current->state == PHOTO_BULLET_STATE_INACTIVE)
            continue;
        if (current->ownerTag ==
            enemy->activeEclContext->scriptState.extraIntVariables[ECL_EXTENDED_INT_OWNER_TAG])
        {
            if (current->control.captureDisabled != 0)
            {
                interpolationMode = ANM_INTERP_LINEAR;
                vm = &current->vm;
                currentTimer = &vm->interpCurrentTimers[ANM_INTERP_ALPHA1];
                currentTimer->current = 0;
                currentTimer->subFrame = 0.0f;
                currentTimer->previous = ZUN_TIMER_NO_PREVIOUS;
                endTimer = &vm->interpEndTimers[ANM_INTERP_ALPHA1];
                endTimer->current = ECL_EXTENDED_BULLET_FADE_IN_FRAMES;
                endTimer->subFrame = (f32)ECL_EXTENDED_BULLET_FADE_IN_FRAMES;
                endTimer->previous = ZUN_TIMER_NO_PREVIOUS;
                vm->interpModes[ANM_INTERP_ALPHA1] =
                    static_cast<u8>(interpolationMode);
                vm->color1Initial.a = ECL_EXTENDED_BULLET_DIMMED_ALPHA;
                vm->color1Final.a = 0xff;
            }
        }
    }
}


// ECL extended callback table entry 7 @ 0x00413B90.
// One real 12-byte vector local is reused: first as the 24px direction
// offset, then as the projected first-marker position.
void __fastcall UpdateEnemyMarkerVms(PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    Float3 position;
    AnmVm *firstVm;
    firstVm = g_AnmManager->GetVm(
        enemy->anmHandles[0]);
    if (firstVm != NULL)
    {
        position.FromAngleMagnitude(enemy->movementAngle, ECL_EXTENDED_MARKER_DISTANCE);
        firstVm->positionOffset = enemy->position + position;
        ::th095::PhotoToScreen(
            &firstVm->positionOffset, &firstVm->positionOffset);
        firstVm->positionOffset.x -= (f32)PLAYFIELD_SCREEN_LEFT;
        firstVm->positionOffset.y -= (f32)PLAYFIELD_SCREEN_TOP;
        firstVm->rotation.z = enemy->movementAngle;
        position = firstVm->positionOffset;
        firstVm = g_AnmManager->GetVm(
            enemy->anmHandles[1]);
        firstVm->positionOffset = position;
        firstVm->rotation.z = enemy->movementAngle;
    }
}

// ECL extended callback table entry 8 @ 0x00413CF0.
void __fastcall SpawnEnemyMarkerVm(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    AnmVmIdStorage markerHandle = g_PhotoEnemyManager->enemyAnm->CreateVmAtWorld(
        enemy->activeEclContext->scriptState.extraIntVariables[ECL_EXTENDED_INT_ANM_SCRIPT],
        &enemy->worldPosition);
    AnmVm *vm = markerHandle.GetVm();
    markerHandle.SetSprite(enemy->vm.activeSpriteIndex);
    vm->flip = enemy->vm.flip;
    vm->rotation = enemy->vm.rotation;
}

static __forceinline i32 ExtendedCameraIsCharging(
    PhotoCameraState *camera)
{
    return camera->mode == PHOTO_CAMERA_CHARGING;
}

// ECL extended callback table entry 20 @ 0x00414580.
void __fastcall RunPhotoTransition(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    ZunTimer *movementTimer;
    Float3 *screenPosition;
    f32 xOffset;
    f32 stepY;
    f32 zOffset;
    AnmVm *secondIntroVm;
    AnmVm *firstIntroVm;
    AnmVm *secondOutroVm;
    AnmVm *outerEndVm;
    Float3 zeroVelocity;
    Float3 offset;
    f32 goalX;
    f32 targetY;
    f32 targetZ;

    if (enemy->activeEclContext->scriptState.extraIntVariables[ECL_EXTENDED_INT_TRANSITION_FRAMES] != 0)
    {
        --enemy->activeEclContext->scriptState.extraIntVariables[ECL_EXTENDED_INT_TRANSITION_FRAMES];
        if (enemy->activeEclContext->scriptState.extraIntVariables[ECL_EXTENDED_INT_TRANSITION_FRAMES] ==
            ECL_EXTENDED_TRANSITION_RESTORE_FRAMES)
        {
            g_ActivePhotoGameTask->photoTransitionActive = 0;
            outerEndVm = g_AnmManager->GetVm(
                g_Background->spellBackgroundBaseVmId);
            outerEndVm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_RESTORE_APPEARANCE;
            AnmManager::ExecuteScript(outerEndVm);
            secondOutroVm = g_AnmManager->GetVm(
                g_Background->spellBackgroundOverlayVmId);
            secondOutroVm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_RESTORE_APPEARANCE;
            AnmManager::ExecuteScript(secondOutroVm);
            ::th095::g_SoundPlayer.PlaySoundByIdx(SOUND_PHOTO_CAPTURE_TRANSITION, 0);
        }
    }

    if (!g_ActivePhotoGameTask->photoTransitionActive &&
        enemy->activeEclContext->scriptState.extraIntVariables[ECL_EXTENDED_INT_TRANSITION_FRAMES] == 0 &&
        ExtendedCameraIsCharging(
            &g_PhotoPlayer->camera) &&
        g_PhotoPlayer->camera.CountPhotoTargets(NULL, NULL) != 0)
    {
        g_ActivePhotoGameTask->photoTransitionActive = 1;
        firstIntroVm = g_AnmManager->GetVm(
            g_Background->spellBackgroundBaseVmId);
        firstIntroVm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_ALTER_APPEARANCE;
        AnmManager::ExecuteScript(firstIntroVm);
        secondIntroVm = g_AnmManager->GetVm(
            g_Background->spellBackgroundOverlayVmId);
        secondIntroVm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_ALTER_APPEARANCE;
        AnmManager::ExecuteScript(secondIntroVm);
        ::th095::g_SoundPlayer.PlaySoundByIdx(SOUND_PHOTO_TRANSITION_START, 0);
        g_AnmGameSpeed = 1.0f;
        enemy->activeEclContext->scriptState.extraIntVariables[ECL_EXTENDED_INT_TRANSITION_FRAMES] =
            ECL_EXTENDED_TRANSITION_TOTAL_FRAMES;

        if (g_PhotoPlayer->camera.viewfinderPosition.x < 0.0f)
            goalX =
                g_PhotoPlayer->camera.viewfinderSize.x *
                    ECL_EXTENDED_TRANSITION_OFFSET_RATE +
                g_PhotoPlayer->camera.viewfinderPosition.x;
        else
            goalX =
                g_PhotoPlayer->camera.viewfinderPosition.x -
                g_PhotoPlayer->camera.viewfinderSize.x *
                    ECL_EXTENDED_TRANSITION_OFFSET_RATE;

        if (g_PhotoPlayer->playerPosition.y <
            enemy->position.y)
            targetY =
                ::th095::g_Rng.GetRandomF32() * ECL_EXTENDED_TRANSITION_SCATTER_Y + enemy->position.y;
        else
            targetY =
                enemy->position.y - ::th095::g_Rng.GetRandomF32() * ECL_EXTENDED_TRANSITION_SCATTER_Y;

        targetZ = 0.0f;
        screenPosition = &enemy->worldPosition;
        zOffset = targetZ - screenPosition->z;
        stepY = targetY - screenPosition->y;
        xOffset = goalX - screenPosition->x;
        offset.x = xOffset;
        offset.y = stepY;
        offset.z = zOffset;
        enemy->movementInterpolationDelta = offset;
        enemy->movementInterpolationOrigin = enemy->position;

        enemy->movementDuration = ECL_EXTENDED_TRANSITION_MOVE_FRAMES;
        movementTimer = &enemy->movementTimer;
        movementTimer->current = ECL_EXTENDED_TRANSITION_MOVE_FRAMES;
        movementTimer->subFrame = (f32)ECL_EXTENDED_TRANSITION_MOVE_FRAMES;
        movementTimer->previous = ZUN_TIMER_NO_PREVIOUS;

        enemy->control.movementEasing =
            PHOTO_ENEMY_EASING_OUT_QUADRATIC;
        enemy->control.movementMode =
            PHOTO_ENEMY_MOVEMENT_INTERPOLATED;

        zeroVelocity.x = 0.0f;
        zeroVelocity.y = 0.0f;
        zeroVelocity.z = 0.0f;
        enemy->velocity = zeroVelocity;
    }
}

// The callbacks search the last issued ID, not the return value. At capacity,
// Spawn returns zero without advancing that ID.
static __forceinline PhotoRotatingLaser *FindSpawnedLaser()
{
    PhotoEffect *cursor;
    cursor = g_PhotoEffectManager->listRoot.next;
    while (cursor != NULL)
    {
        if (cursor->id == g_PhotoEffectManager->lastIssuedId)
        {
            return static_cast<PhotoRotatingLaser *>(cursor);
        }
        cursor = cursor->next;
    }
    return NULL;
}

// The inlined tail write also places the callback fastcall homes.
static __forceinline void DisableLaserTail(PhotoRotatingLaser *laser)
{
    laser->tailVm.drawEnabled = 0;
}

// ECL extended callback table entry 10 @ 0x00413DF0.
void __fastcall SpawnEnemyScriptLaserSustain40(PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    PhotoRotatingLaserSpawnArgs laserParams;
    PhotoRotatingLaser *effect;
    PhotoEffectId effectId;

    memset(&laserParams, 0, sizeof(laserParams));
    laserParams.speed = ECL_EXTENDED_LASER_SPEED;
    laserParams.position = enemy->worldPosition + enemy->shootOffset;
    laserParams.type = 0;
    laserParams.color = 0;
    laserParams.angle = enemy->activeEclContext->scriptState.extraFloatVariables[ECL_EXTENDED_FLOAT_ANGLE];
    laserParams.maximumLength = enemy->activeEclContext->scriptState.extraFloatVariables[ECL_EXTENDED_FLOAT_LENGTH];
    laserParams.initialLength = laserParams.maximumLength;
    laserParams.maximumWidth = ECL_EXTENDED_LASER_WIDTH;
    laserParams.startupDuration = ECL_EXTENDED_LASER_STARTUP_FRAMES;
    laserParams.growthDuration = ECL_EXTENDED_LASER_GROWTH_FRAMES;
    laserParams.sustainDuration = 40;
    laserParams.fadeDuration = ECL_EXTENDED_LASER_FADE_FRAMES;
    laserParams.angularVelocity = 0.0f;
    laserParams.followPhotoTarget = 0;

    effectId = g_PhotoEffectManager->Spawn(
        PHOTO_EFFECT_SPAWN_ROTATING_LASER, &laserParams);
    effect = FindSpawnedLaser();

    g_PhotoEnemyManager->enemyAnm->InitializeVm(
        &effect->bodyVm,
        enemy->activeEclContext->scriptState.extraIntVariables[ECL_EXTENDED_INT_ANM_SCRIPT]);
    DisableLaserTail(effect);
}


// ECL extended callback table entry 14 @ 0x00414090.
void __fastcall SpawnEnemyScriptLaserSustain300(PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    PhotoRotatingLaserSpawnArgs laserParams;
    PhotoRotatingLaser *effect;
    PhotoEffectId effectId;

    memset(&laserParams, 0, sizeof(laserParams));
    laserParams.speed = ECL_EXTENDED_LASER_SPEED;
    laserParams.position = enemy->worldPosition + enemy->shootOffset;
    laserParams.type = 0;
    laserParams.color = 0;
    laserParams.angle = enemy->activeEclContext->scriptState.extraFloatVariables[ECL_EXTENDED_FLOAT_ANGLE];
    laserParams.maximumLength = enemy->activeEclContext->scriptState.extraFloatVariables[ECL_EXTENDED_FLOAT_LENGTH];
    laserParams.initialLength = laserParams.maximumLength;
    laserParams.maximumWidth = ECL_EXTENDED_LASER_WIDTH;
    laserParams.startupDuration = ECL_EXTENDED_LASER_STARTUP_FRAMES;
    laserParams.growthDuration = ECL_EXTENDED_LASER_GROWTH_FRAMES;
    laserParams.sustainDuration = 300;
    laserParams.fadeDuration = ECL_EXTENDED_LASER_FADE_FRAMES;
    laserParams.angularVelocity = 0.0f;
    laserParams.followPhotoTarget = 0;

    effectId = g_PhotoEffectManager->Spawn(
        PHOTO_EFFECT_SPAWN_ROTATING_LASER, &laserParams);
    effect = FindSpawnedLaser();

    g_PhotoEnemyManager->enemyAnm->InitializeVm(
        &effect->bodyVm,
        enemy->activeEclContext->scriptState.extraIntVariables[ECL_EXTENDED_INT_ANM_SCRIPT]);
    DisableLaserTail(effect);
}


// ECL extended callback table entry 17 @ 0x00414290.
void __fastcall SpawnEnemyScriptLaserSustain120(PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    PhotoRotatingLaserSpawnArgs laserParams;
    PhotoRotatingLaser *effect;
    PhotoEffectId effectId;

    memset(&laserParams, 0, sizeof(laserParams));
    laserParams.speed = ECL_EXTENDED_LASER_SPEED;
    laserParams.position = enemy->worldPosition + enemy->shootOffset;
    laserParams.type = 0;
    laserParams.color = 0;
    laserParams.angle = enemy->activeEclContext->scriptState.extraFloatVariables[ECL_EXTENDED_FLOAT_ANGLE];
    laserParams.maximumLength = enemy->activeEclContext->scriptState.extraFloatVariables[ECL_EXTENDED_FLOAT_LENGTH];
    laserParams.initialLength = laserParams.maximumLength;
    laserParams.maximumWidth = ECL_EXTENDED_LASER_WIDTH;
    laserParams.startupDuration = ECL_EXTENDED_LASER_STARTUP_FRAMES;
    laserParams.growthDuration = ECL_EXTENDED_LASER_GROWTH_FRAMES;
    laserParams.sustainDuration = 120;
    laserParams.fadeDuration = ECL_EXTENDED_LASER_FADE_FRAMES;
    laserParams.angularVelocity = 0.0f;
    laserParams.followPhotoTarget = 0;

    effectId = g_PhotoEffectManager->Spawn(
        PHOTO_EFFECT_SPAWN_ROTATING_LASER, &laserParams);
    effect = FindSpawnedLaser();

    g_PhotoEnemyManager->enemyAnm->InitializeVm(
        &effect->bodyVm,
        enemy->activeEclContext->scriptState.extraIntVariables[ECL_EXTENDED_INT_ANM_SCRIPT]);
    DisableLaserTail(effect);
}


static __forceinline void QueueSpellBackgroundBaseAppearanceChange()
{
    AnmVm *vm;
    vm = g_AnmManager->GetVm(
        g_Background->spellBackgroundBaseVmId);
    vm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_ALTER_APPEARANCE;
}

static __forceinline void QueueSpellBackgroundOverlayAppearanceChange()
{
    AnmVm *vm;
    vm = g_AnmManager->GetVm(
        g_Background->spellBackgroundOverlayVmId);
    vm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_ALTER_APPEARANCE;
}

static __forceinline void QueueSpellBackgroundBaseAppearanceRestore()
{
    AnmVm *vm;
    vm = g_AnmManager->GetVm(
        g_Background->spellBackgroundBaseVmId);
    vm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_RESTORE_APPEARANCE;
}

static __forceinline void QueueSpellBackgroundOverlayAppearanceRestore()
{
    AnmVm *vm;
    vm = g_AnmManager->GetVm(
        g_Background->spellBackgroundOverlayVmId);
    vm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_RESTORE_APPEARANCE;
}

// ECL extended callback table entry 1 @ 0x00413410.
void __fastcall SpawnEnemiesAtWideBullets(PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    PhotoBullet *index;
    i32 bullet;

    index = g_PhotoBulletManager->bullets;
    for (bullet = 0; bullet < PHOTO_BULLET_POOL_CAPACITY; bullet++, index++)
    {
        if (index->state == PHOTO_BULLET_STATE_INACTIVE ||
            index->vm.loadedSprite->widthPx < PHOTO_BULLET_WIDTH_LARGE)
            continue;

        g_PhotoEnemyManager->Spawn(
            ECL_EXTENDED_BULLET_ENEMY_SUBROUTINE, &index->position, 1, 0, 0, 0);
    }
}

// ECL extended callback table entry 2 @ 0x004134A0.
void __fastcall RedirectTaggedBullets(PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    u32 originalRotationBits;
    PhotoBullet *index;
    i32 bullet;

    index = g_PhotoBulletManager->bullets;
    for (bullet = 0; bullet < PHOTO_BULLET_POOL_CAPACITY; bullet++, index++)
    {
        if (index->state == PHOTO_BULLET_STATE_INACTIVE)
            continue;
        if (index->ownerTag == enemy->activeEclContext->scriptState.extraIntVariables[ECL_EXTENDED_INT_OWNER_TAG])
        {
            memcpy(&originalRotationBits, &index->vm.rotation.z, sizeof(originalRotationBits));
            ReinitializeExtendedBullet(index, ECL_EXTENDED_BULLET_ALTERNATE_BANK);
            index->vm.rotateWithBulletAngle = 0;
            index->vm.pendingInterrupt = PHOTO_BULLET_ANM_INTERRUPT_ACTIVATE;
            memcpy(&index->vm.rotation.z, &originalRotationBits, sizeof(originalRotationBits));
            index->velocity.FromAngleMagnitude(
                enemy->activeEclContext->scriptState.extraFloatVariables[ECL_EXTENDED_FLOAT_ANGLE],
                enemy->activeEclContext->scriptState.extraFloatVariables[ECL_EXTENDED_FLOAT_SPEED]);
            index->control.collidable = 0;
            index->control.captureDisabled = 1;
        }
    }

    QueueSpellBackgroundBaseAppearanceChange();
    QueueSpellBackgroundOverlayAppearanceChange();
    g_Supervisor.backbufferClearColor = 0;
}

// ECL extended callback table entry 3 @ 0x00413620.
void __fastcall RestoreBulletMotionAndCollision(PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    PhotoBullet *index;
    i32 bullet;

    index = g_PhotoBulletManager->bullets;
    for (bullet = 0; bullet < PHOTO_BULLET_POOL_CAPACITY; bullet++, index++)
    {
        if (index->state == PHOTO_BULLET_STATE_INACTIVE)
            continue;

        ReinitializeExtendedBullet(index, 0);
        index->vm.pendingInterrupt = PHOTO_BULLET_ANM_INTERRUPT_ACTIVATE;
        index->velocity.FromAngleMagnitude(index->angle, index->speed);
        index->control.collidable = 1;
        index->control.captureDisabled = 0;
    }

    QueueSpellBackgroundBaseAppearanceRestore();
    QueueSpellBackgroundOverlayAppearanceRestore();
}

// ECL extended callback table entry 4 @ 0x00413750.
void __fastcall TurnTaggedBullets(PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    u32 originalRotationBits;
    PhotoBullet *index;
    i32 bullet;

    index = g_PhotoBulletManager->bullets;
    for (bullet = 0; bullet < PHOTO_BULLET_POOL_CAPACITY; bullet++, index++)
    {
        if (index->state == PHOTO_BULLET_STATE_INACTIVE)
            continue;
        if (index->ownerTag == enemy->activeEclContext->scriptState.extraIntVariables[ECL_EXTENDED_INT_OWNER_TAG])
        {
            memcpy(&originalRotationBits, &index->vm.rotation.z, sizeof(originalRotationBits));
            ReinitializeExtendedBullet(index, ECL_EXTENDED_BULLET_ALTERNATE_BANK);
            index->vm.rotateWithBulletAngle = 0;
            index->vm.pendingInterrupt = PHOTO_BULLET_ANM_INTERRUPT_ACTIVATE;
            memcpy(&index->vm.rotation.z, &originalRotationBits, sizeof(originalRotationBits));
            index->velocity.FromAngleMagnitude(
                enemy->activeEclContext->scriptState.extraFloatVariables[ECL_EXTENDED_FLOAT_ANGLE] +
                    index->angle,
                enemy->activeEclContext->scriptState.extraFloatVariables[ECL_EXTENDED_FLOAT_SPEED] >
                    PHOTO_BULLET_KEEP_SPEED
                    ? enemy->activeEclContext->scriptState.extraFloatVariables[ECL_EXTENDED_FLOAT_SPEED]
                    : index->speed);
            index->control.collidable = 0;
            index->control.captureDisabled = 1;
            AnmManager::ExecuteScript(&index->vm);
            FinalizeExtendedBulletAfterExecute(&index->vm, ANM_INTERP_LINEAR);
        }
    }

    QueueSpellBackgroundBaseAppearanceChange();
    QueueSpellBackgroundOverlayAppearanceChange();
    g_Supervisor.backbufferClearColor = 0;
}

} // namespace EclExtended

// Target 0x004A4270: opcode-118 extension entries 0..21.  Every pointer names
// its reconstructed exact callback; no preferred-base address is embedded.
EclExtendedCallback g_EclExtendedCallbacks[ECL_EXTENDED_CALLBACK_COUNT] = {
    EclExtended::SpawnDeathPhotoVms,
    EclExtended::SpawnEnemiesAtWideBullets,
    EclExtended::RedirectTaggedBullets,
    EclExtended::RestoreBulletMotionAndCollision,
    EclExtended::TurnTaggedBullets,
    EclExtended::FadeOwnedCapturedBullets,
    EclExtended::UpdatePlayerProximityAndMarker,
    EclExtended::UpdateEnemyMarkerVms,
    EclExtended::SpawnEnemyMarkerVm,
    EclExtended::StartScreenShakeEnvelope,
    EclExtended::SpawnEnemyScriptLaserSustain40,
    EclExtended::PublishGameSpeed,
    EclExtended::QueueSpellBackgroundAppearanceChange,
    EclExtended::QueueSpellBackgroundAppearanceRestoreAndResetSpeed,
    EclExtended::SpawnEnemyScriptLaserSustain300,
    EclExtended::SuppressPhotoSound,
    EclExtended::RestorePhotoSound,
    EclExtended::SpawnEnemyScriptLaserSustain120,
    EclExtended::EnablePhotoTransition,
    EclExtended::DisablePhotoTransition,
    EclExtended::RunPhotoTransition,
    EclExtended::ResetOwnedBulletMotion};
} // namespace th095
