#include "PhotoGameTask.hpp"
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
    vm->color1Final.a = 0x40;
}


// ECL extended callback table entry 0 @ 0x00413380.
void __fastcall SpawnDeathPhotoVms(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    g_PhotoBulletManager->bulletAnm->CreateVmAtWorld(
        BULLET_ANM_SCRIPT_ENEMY_DEATH_EFFECT, &enemy->position);
    for (i32 i = 0; i < 32; ++i)
        g_PhotoBulletManager->bulletAnm->CreateVmAtWorld(
            BULLET_ANM_SCRIPT_DEATH_PARTICLE, &enemy->position);
    ::th095::g_SoundPlayer.PlaySoundByIdx(SOUND_TOTAL_BOSS_DEATH, 0);
    g_AnmGameSpeed = 0.25f;
}

// ECL extended callback table entry 6 @ 0x00413AA0.
void __fastcall UpdatePlayerProximityAndMarker(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    struct ProximityLocals
    {
        Float3 *playerPosition;
        Float3 *enemyPosition;
        AnmVm *vm;
        f32 distanceSquared;
    } locals;

    locals.enemyPosition = &enemy->position;
    locals.playerPosition =
        &g_PhotoPlayer->playerPosition;
    locals.distanceSquared =
        (locals.playerPosition->y - locals.enemyPosition->y) *
            (locals.playerPosition->y - locals.enemyPosition->y) +
        (locals.playerPosition->x - locals.enemyPosition->x) *
            (locals.playerPosition->x - locals.enemyPosition->x);
    if (locals.distanceSquared < 1024.0f)
        g_PhotoPlayer->movementScale = 0.25f;
    else if (locals.distanceSquared < 4096.0f)
        g_PhotoPlayer->movementScale =
            (locals.distanceSquared - 1024.0f) / 3072.0f * 0.75f + 0.25f;

    locals.vm = g_AnmManager->GetVm(
        enemy->anmHandles[0]);
    if (locals.vm != NULL)
        ::th095::PhotoToScreen(&locals.vm->positionOffset, &enemy->position);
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
    g_AnmGameSpeed = enemy->activeEclContext->scriptState.floatVariables[7];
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
            enemy->activeEclContext->scriptState.extraIntVariables[2])
        {
            bullet->transformFlags = 0;
            bullet->activeTransformFlags = 0;
            bullet->speed = 4.5f;
            bullet->velocity.FromAngleMagnitude(bullet->angle, bullet->speed);
        }
    }
}


// ECL extended callback table entry 5 @ 0x00413990.
void __fastcall FadeOwnedCapturedBullets(
    PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    struct FadeLocals
    {
        AnmVm *vm;
        i32 interpolationMode;
        ZunTimer *endTimer;
        ZunTimer *currentTimer;
        i32 i;
        PhotoBullet *bullet;
    } locals;

    locals.bullet = g_PhotoBulletManager->bullets;
    for (locals.i = 0; locals.i < PHOTO_BULLET_POOL_CAPACITY; ++locals.i, ++locals.bullet)
    {
        if (locals.bullet->state == PHOTO_BULLET_STATE_INACTIVE)
            continue;
        if (locals.bullet->ownerTag ==
            enemy->activeEclContext->scriptState.extraIntVariables[2])
        {
            if (locals.bullet->control.captureDisabled != 0)
            {
                locals.interpolationMode = ANM_INTERP_LINEAR;
                locals.vm = &locals.bullet->vm;
                locals.currentTimer = &locals.vm->interpCurrentTimers[ANM_INTERP_ALPHA1];
                locals.currentTimer->current = 0;
                locals.currentTimer->subFrame = 0.0f;
                locals.currentTimer->previous = ZUN_TIMER_NO_PREVIOUS;
                locals.endTimer = &locals.vm->interpEndTimers[ANM_INTERP_ALPHA1];
                locals.endTimer->current = 30;
                locals.endTimer->subFrame = 30.0f;
                locals.endTimer->previous = ZUN_TIMER_NO_PREVIOUS;
                locals.vm->interpModes[ANM_INTERP_ALPHA1] =
                    static_cast<u8>(locals.interpolationMode);
                locals.vm->color1Initial.a = 0x40;
                locals.vm->color1Final.a = 0xff;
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
        position.FromAngleMagnitude(enemy->movementAngle, 24.0f);
        firstVm->positionOffset = enemy->position + position;
        ::th095::PhotoToScreen(
            &firstVm->positionOffset, &firstVm->positionOffset);
        firstVm->positionOffset.x -= 128.0f;
        firstVm->positionOffset.y -= 16.0f;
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
        enemy->activeEclContext->scriptState.extraIntVariables[2],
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
    struct TransitionLocals
    {
        ZunTimer *movementTimer;
        Float3 *worldPosition;
        f32 deltaX;
        f32 deltaY;
        f32 deltaZ;
        AnmVm *secondStartVm;
        AnmVm *firstStartVm;
        AnmVm *secondEndVm;
        AnmVm *firstEndVm;
        Float3 zeroVelocity;
        Float3 movementDelta;
        f32 targetX;
        f32 targetY;
        f32 zeroZ;
    } locals;

    if (enemy->activeEclContext->scriptState.extraIntVariables[2] != 0)
    {
        --enemy->activeEclContext->scriptState.extraIntVariables[2];
        if (enemy->activeEclContext->scriptState.extraIntVariables[2] == 60)
        {
            g_ActivePhotoGameTask->photoTransitionActive = 0;
            locals.firstEndVm = g_AnmManager->GetVm(
                g_Background->spellBackgroundBaseVmId);
            locals.firstEndVm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_RESTORE_APPEARANCE;
            AnmManager::ExecuteScript(locals.firstEndVm);
            locals.secondEndVm = g_AnmManager->GetVm(
                g_Background->spellBackgroundOverlayVmId);
            locals.secondEndVm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_RESTORE_APPEARANCE;
            AnmManager::ExecuteScript(locals.secondEndVm);
            ::th095::g_SoundPlayer.PlaySoundByIdx(SOUND_PHOTO_CAPTURE_TRANSITION, 0);
        }
    }

    if (!g_ActivePhotoGameTask->photoTransitionActive &&
        enemy->activeEclContext->scriptState.extraIntVariables[2] == 0 &&
        ExtendedCameraIsCharging(
            &g_PhotoPlayer->camera) &&
        g_PhotoPlayer->camera.CountPhotoTargets(NULL, NULL) != 0)
    {
        g_ActivePhotoGameTask->photoTransitionActive = 1;
        locals.firstStartVm = g_AnmManager->GetVm(
            g_Background->spellBackgroundBaseVmId);
        locals.firstStartVm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_ALTER_APPEARANCE;
        AnmManager::ExecuteScript(locals.firstStartVm);
        locals.secondStartVm = g_AnmManager->GetVm(
            g_Background->spellBackgroundOverlayVmId);
        locals.secondStartVm->pendingInterrupt = SPELL_BACKGROUND_ANM_INTERRUPT_ALTER_APPEARANCE;
        AnmManager::ExecuteScript(locals.secondStartVm);
        ::th095::g_SoundPlayer.PlaySoundByIdx(SOUND_PHOTO_TRANSITION_START, 0);
        g_AnmGameSpeed = 1.0f;
        enemy->activeEclContext->scriptState.extraIntVariables[2] = 120;

        if (g_PhotoPlayer->camera.viewfinderPosition.x < 0.0f)
            locals.targetX =
                g_PhotoPlayer->camera.viewfinderSize.x *
                    0.60000002f +
                g_PhotoPlayer->camera.viewfinderPosition.x;
        else
            locals.targetX =
                g_PhotoPlayer->camera.viewfinderPosition.x -
                g_PhotoPlayer->camera.viewfinderSize.x *
                    0.60000002f;

        if (g_PhotoPlayer->playerPosition.y <
            enemy->position.y)
            locals.targetY =
                ::th095::g_Rng.GetRandomF32() * 64.0f + enemy->position.y;
        else
            locals.targetY =
                enemy->position.y - ::th095::g_Rng.GetRandomF32() * 64.0f;

        locals.zeroZ = 0.0f;
        locals.worldPosition = &enemy->worldPosition;
        locals.deltaZ = locals.zeroZ - locals.worldPosition->z;
        locals.deltaY = locals.targetY - locals.worldPosition->y;
        locals.deltaX = locals.targetX - locals.worldPosition->x;
        locals.movementDelta.x = locals.deltaX;
        locals.movementDelta.y = locals.deltaY;
        locals.movementDelta.z = locals.deltaZ;
        enemy->movementInterpolationDelta = locals.movementDelta;
        enemy->movementInterpolationOrigin = enemy->position;

        enemy->movementDuration = 60;
        locals.movementTimer = &enemy->movementTimer;
        locals.movementTimer->current = 60;
        locals.movementTimer->subFrame = 60.0f;
        locals.movementTimer->previous = ZUN_TIMER_NO_PREVIOUS;

        enemy->control.movementEasing =
            PHOTO_ENEMY_EASING_OUT_QUADRATIC;
        enemy->control.movementMode =
            PHOTO_ENEMY_MOVEMENT_INTERPOLATED;

        locals.zeroVelocity.x = 0.0f;
        locals.zeroVelocity.y = 0.0f;
        locals.zeroVelocity.z = 0.0f;
        enemy->velocity = locals.zeroVelocity;
    }
}

struct ExtendedEffectCallbackLocals
{
    PhotoRotatingLaserSpawnArgs args;
    PhotoRotatingLaser *effect;
    PhotoEffectId spawnResult;
    __forceinline void DisableTailDraw()
    {
        // Entries 10/14/17 independently repeat this target tail class.
        // VC7.1 places the callback fastcall homes after this inline phase;
        // 0x28/0x30 controls leave them one dword shallow/deep.
        this->effect->tailVm.drawEnabled = 0;
    }
};
typedef char ExtendedEffectCallbackLocalsSize50[(sizeof(ExtendedEffectCallbackLocals) == 0x50) ? 1 : -1];

static __forceinline void FindSpawnedExtendedEffect(ExtendedEffectCallbackLocals *locals)
{
    // The callbacks search the last issued ID, not the return value. At
    // capacity, Spawn returns zero without advancing that ID.
    PhotoEffect *cursor;
    cursor = g_PhotoEffectManager->listRoot.next;
    while (cursor != NULL)
    {
        if (cursor->id == g_PhotoEffectManager->lastIssuedId)
        {
            locals->effect = static_cast<PhotoRotatingLaser *>(cursor);
            return;
        }
        cursor = cursor->next;
    }
    locals->effect = NULL;
}

// ECL extended callback table entry 10 @ 0x00413DF0.
void __fastcall SpawnEnemyScriptLaserSustain40(PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    ExtendedEffectCallbackLocals locals;

    memset(&locals.args, 0, sizeof(locals.args));
    locals.args.speed = 8.0f;
    locals.args.position = enemy->worldPosition + enemy->shootOffset;
    locals.args.type = 0;
    locals.args.color = 0;
    locals.args.angle = enemy->activeEclContext->scriptState.extraFloatVariables[2];
    locals.args.maximumLength = enemy->activeEclContext->scriptState.extraFloatVariables[3];
    locals.args.initialLength = locals.args.maximumLength;
    locals.args.maximumWidth = 16.0f;
    locals.args.startupDuration = 1;
    locals.args.growthDuration = 15;
    locals.args.sustainDuration = 40;
    locals.args.fadeDuration = 6;
    locals.args.angularVelocity = 0.0f;
    locals.args.followPhotoTarget = 0;

    locals.spawnResult = g_PhotoEffectManager->Spawn(
        PHOTO_EFFECT_SPAWN_ROTATING_LASER, &locals.args);
    FindSpawnedExtendedEffect(&locals);

    g_PhotoEnemyManager->enemyAnm->InitializeVm(
        &locals.effect->bodyVm,
        enemy->activeEclContext->scriptState.extraIntVariables[2]);
    locals.DisableTailDraw();
}


// ECL extended callback table entry 14 @ 0x00414090.
void __fastcall SpawnEnemyScriptLaserSustain300(PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    ExtendedEffectCallbackLocals locals;

    memset(&locals.args, 0, sizeof(locals.args));
    locals.args.speed = 8.0f;
    locals.args.position = enemy->worldPosition + enemy->shootOffset;
    locals.args.type = 0;
    locals.args.color = 0;
    locals.args.angle = enemy->activeEclContext->scriptState.extraFloatVariables[2];
    locals.args.maximumLength = enemy->activeEclContext->scriptState.extraFloatVariables[3];
    locals.args.initialLength = locals.args.maximumLength;
    locals.args.maximumWidth = 16.0f;
    locals.args.startupDuration = 1;
    locals.args.growthDuration = 15;
    locals.args.sustainDuration = 300;
    locals.args.fadeDuration = 6;
    locals.args.angularVelocity = 0.0f;
    locals.args.followPhotoTarget = 0;

    locals.spawnResult = g_PhotoEffectManager->Spawn(
        PHOTO_EFFECT_SPAWN_ROTATING_LASER, &locals.args);
    FindSpawnedExtendedEffect(&locals);

    g_PhotoEnemyManager->enemyAnm->InitializeVm(
        &locals.effect->bodyVm,
        enemy->activeEclContext->scriptState.extraIntVariables[2]);
    locals.DisableTailDraw();
}


// ECL extended callback table entry 17 @ 0x00414290.
void __fastcall SpawnEnemyScriptLaserSustain120(PhotoEnemy *enemy, EclRawInstruction *instruction)
{
    ExtendedEffectCallbackLocals locals;

    memset(&locals.args, 0, sizeof(locals.args));
    locals.args.speed = 8.0f;
    locals.args.position = enemy->worldPosition + enemy->shootOffset;
    locals.args.type = 0;
    locals.args.color = 0;
    locals.args.angle = enemy->activeEclContext->scriptState.extraFloatVariables[2];
    locals.args.maximumLength = enemy->activeEclContext->scriptState.extraFloatVariables[3];
    locals.args.initialLength = locals.args.maximumLength;
    locals.args.maximumWidth = 16.0f;
    locals.args.startupDuration = 1;
    locals.args.growthDuration = 15;
    locals.args.sustainDuration = 120;
    locals.args.fadeDuration = 6;
    locals.args.angularVelocity = 0.0f;
    locals.args.followPhotoTarget = 0;

    locals.spawnResult = g_PhotoEffectManager->Spawn(
        PHOTO_EFFECT_SPAWN_ROTATING_LASER, &locals.args);
    FindSpawnedExtendedEffect(&locals);

    g_PhotoEnemyManager->enemyAnm->InitializeVm(
        &locals.effect->bodyVm,
        enemy->activeEclContext->scriptState.extraIntVariables[2]);
    locals.DisableTailDraw();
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
            index->vm.loadedSprite->widthPx < 64.0f)
            continue;

        g_PhotoEnemyManager->Spawn(0, &index->position, 1, 0, 0, 0);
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
        if (index->ownerTag == enemy->activeEclContext->scriptState.extraIntVariables[2])
        {
            memcpy(&originalRotationBits, &index->vm.rotation.z, sizeof(originalRotationBits));
            ReinitializeExtendedBullet(index, 0x10);
            index->vm.rotateWithBulletAngle = 0;
            index->vm.pendingInterrupt = PHOTO_BULLET_ANM_INTERRUPT_ACTIVATE;
            memcpy(&index->vm.rotation.z, &originalRotationBits, sizeof(originalRotationBits));
            index->velocity.FromAngleMagnitude(enemy->activeEclContext->scriptState.extraFloatVariables[2],
                enemy->activeEclContext->scriptState.extraFloatVariables[3]);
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
        if (index->ownerTag == enemy->activeEclContext->scriptState.extraIntVariables[2])
        {
            memcpy(&originalRotationBits, &index->vm.rotation.z, sizeof(originalRotationBits));
            ReinitializeExtendedBullet(index, 0x10);
            index->vm.rotateWithBulletAngle = 0;
            index->vm.pendingInterrupt = PHOTO_BULLET_ANM_INTERRUPT_ACTIVATE;
            memcpy(&index->vm.rotation.z, &originalRotationBits, sizeof(originalRotationBits));
            index->velocity.FromAngleMagnitude(enemy->activeEclContext->scriptState.extraFloatVariables[2] +
                    index->angle,
                enemy->activeEclContext->scriptState.extraFloatVariables[3] > PHOTO_BULLET_KEEP_SPEED
                    ? enemy->activeEclContext->scriptState.extraFloatVariables[3]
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
EclExtendedCallback g_EclExtendedCallbacks[22] = {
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
