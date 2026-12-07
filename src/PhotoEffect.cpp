#include "AnmManager.hpp"
#include "AnmResourceSlot.hpp"
#include "PhotoBulletAnmInterrupt.hpp"
#include "PhotoBulletAnmScript.hpp"
#include "AnmVmId.hpp"
#include "PhotoGamePlayer.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoGameTask.hpp"
#include "PhotoEnemyManager.hpp"
#include "PhotoEffectRuntime.hpp"
#include "PhotoRotatingLaser.hpp"
#include "PhotoStraightLaser.hpp"
#include "PhotoItemManager.hpp"

namespace th095
{

extern f32 g_AnmGameSpeed;


extern AnmManager *g_AnmManager;
// Target 0x004A43D8: laser-removal particle tint indexed by spawn color.
u32 g_PhotoEffectColors[16] = {
    0xff808080, 0xffff0000, 0xffff0000, 0xff800080,
    0xff800080, 0xff0000ff, 0xff0000ff, 0xff008080,
    0xff008080, 0xff00ff00, 0xff00ff00, 0xff00ff00,
    0xff808000, 0xff808000, 0xff808000, 0xff808080};


static inline i32 PhotoEffectEitherFlag(i32 first, i32 second)
{
    return first | second;
}

extern i32 __fastcall GetPhotoBulletScriptBase(i32 type);
Float3 *__fastcall PhotoToScreen(Float3 *output, const Float3 *position);

// The tail color bank in bullet.anm is independent of the body projectile type.
enum { BULLET_ANM_SCRIPT_LASER_TAIL_BASE = 0xc2 };

static inline i32 PhotoEffectIsOutsidePlayfield(
    Float3 *position, f32 width, f32 height)
{
    return width + position->x <= -192.0f ||
           position->x - width >= 192.0f ||
           height + position->y <= 0.0f ||
           position->y - height >= 448.0f;
}

static inline i32 PhotoEffectEndpointIsOutsidePlayfield(
    Float3 *position, f32 width, f32 height)
{
    return position->x + width <= -192.0f ||
           position->x - width >= 192.0f ||
           position->y + height <= 0.0f ||
           position->y - height >= 448.0f;
}

i32 PhotoStraightLaser::Update()
{
    if (this->length < this->spawn.maximumLength)
    {
        this->length += g_AnmGameSpeed * this->speed;
        if (this->length > this->spawn.maximumLength)
        {
            this->length = this->spawn.maximumLength;
        }
    }
    else
    {
        this->tailOffset += g_AnmGameSpeed * this->speed;
        this->position += this->velocity * g_AnmGameSpeed;
        if (this->spawn.terminalDistance > 0.0f &&
            this->spawn.terminalDistance < this->tailOffset + this->length)
        {
            this->length = this->spawn.terminalDistance - this->tailOffset;
            this->spawn.maximumLength = this->length;
            if (this->length <= 0.0f)
            {
                return 1;
            }
        }
    }

    Float3 endpoint;
    endpoint.FromAngleMagnitude(this->angle, this->length);
    endpoint += this->position;

    if (PhotoEffectIsOutsidePlayfield(
            &this->position, this->width, this->width))
    {
        if (PhotoEffectEndpointIsOutsidePlayfield(
                &endpoint, this->width, this->width))
        {
            return 1;
        }
    }

    if (this->length > 16.0f && this->width > 3.0f)
    {
        Float3 collisionOrigin;
        collisionOrigin.FromAngleMagnitude(this->angle, 8.0f);
        collisionOrigin += this->position;

        if (g_PhotoPlayer->CalcLaserHitbox(
                &collisionOrigin,
                this->angle,
                this->width < 32.0f
                    ? this->width * 0.5f
                    : this->width - 16.0f,
                this->length - 16.0f) != 0)
        {
            Float3 collisionSize(32.0f, 32.0f, 0.0f);
            this->CheckCollision(
                &g_PhotoPlayer->playerPosition,
                &collisionSize,
                0);
        }
    }

    this->bodyVm.scale.x =
        this->width / this->bodyVm.loadedSprite->widthPx;
    this->bodyVm.scale.y =
        this->length / this->bodyVm.loadedSprite->heightPx;
    AnmManager::ExecuteScript(&this->bodyVm);
    if (this->tailOffset == 0.0f)
    {
        AnmManager::ExecuteScript(&this->tailVm);
    }
    return 0;
}

static __forceinline void PhotoEffectSetAdditivePhase(AnmVm *vm)
{
    u8 compilerStorage[0x2c];
    vm->SetBlendModeAdditive();
}

i32 PhotoStraightLaser::Initialize(void *args)
{
    static_cast<PhotoStraightLaserSpawnArgs &>(this->spawn) =
        *static_cast<const PhotoStraightLaserSpawnArgs *>(args);
    this->state = PHOTO_EFFECT_STATE_ACTIVE;

    g_PhotoEffectManager->anm->InitializeVm(
        &this->bodyVm,
        GetPhotoBulletScriptBase(this->spawn.type) + this->spawn.color);
    this->bodyVm.pendingInterrupt = PHOTO_BULLET_ANM_INTERRUPT_ACTIVATE;
    AnmManager::ExecuteScript(&this->bodyVm);
    PhotoEffectSetAdditivePhase(&this->bodyVm);
    this->bodyVm.renderModeBits = ANM_VM_DRAW_MODE_2D;
    this->bodyVm.alignmentX = ANM_ALIGNMENT_CENTER;
    this->bodyVm.alignmentY = ANM_ALIGNMENT_END;

    g_PhotoEffectManager->anm->InitializeVm(
        &this->tailVm, this->spawn.color + BULLET_ANM_SCRIPT_LASER_TAIL_BASE);
    // The shipped tail scripts have no activation label. Keep the same
    // request as for the body and let the VM handle the missing label.
    this->tailVm.pendingInterrupt = PHOTO_BULLET_ANM_INTERRUPT_ACTIVATE;
    AnmManager::ExecuteScript(&this->tailVm);
    PhotoEffectSetAdditivePhase(&this->tailVm);
    this->tailVm.renderModeBits = ANM_VM_DRAW_MODE_2D;

    memcpy(&this->position, &this->spawn.position, sizeof(this->position));
    this->length = this->spawn.initialLength;
    this->width = this->spawn.width;
    this->speed = this->spawn.speed;
    this->angle = this->spawn.angle;
    if (this->length > 0.0f)
    {
        this->tailOffset = 0.01f;
    }
    else
    {
        this->tailOffset = 0.0f;
    }
    this->velocity.FromAngleMagnitude(this->angle, this->speed);
    return 0;
}

i32 PhotoStraightLaser::Draw()
{
    PhotoToScreen(&this->bodyVm.position, &this->position);
    this->bodyVm.rotation.z =
        AddNormalizeAngle(this->angle, 1.5707964f);
    this->bodyVm.Draw();
    if (this->tailOffset == 0.0f)
    {
        PhotoToScreen(&this->tailVm.position, &this->position);
        this->tailVm.Draw();
    }
    return 0;
}

i32 PhotoRotatingLaser::Update()
{
    if (this->length < this->spawn.maximumLength)
    {
        this->length += g_AnmGameSpeed * this->speed;
        if (this->length > this->spawn.maximumLength)
        {
            this->length = this->spawn.maximumLength;
        }
    }

    this->angle = AddNormalizeAngle(
        this->angle, g_AnmGameSpeed * this->spawn.angularVelocity);

    if (this->spawn.followPhotoTarget != 0 &&
        g_PhotoEnemyManager->photoTargets[0] != NULL)
    {
        memcpy(&this->position,
               &g_PhotoEnemyManager->photoTargets[0]->position,
               sizeof(this->position));
    }

    this->position += this->spawn.velocity * g_AnmGameSpeed;

    switch (this->state)
    {
    case PHOTO_EFFECT_STATE_STARTUP:
        if (this->timer >= this->spawn.startupDuration)
        {
            this->timer = 0;
            this->state = PHOTO_EFFECT_STATE_GROWING;
        }
        break;

    case PHOTO_EFFECT_STATE_GROWING:
        if (this->timer >= this->spawn.growthDuration)
        {
            this->timer = 0;
            this->state = PHOTO_EFFECT_STATE_ACTIVE;
            this->width = this->spawn.maximumWidth;
        }
        else
        {
            this->width =
                static_cast<f32>(this->timer) *
                this->spawn.maximumWidth /
                this->spawn.growthDuration;
            break;
        }

    case PHOTO_EFFECT_STATE_ACTIVE:
        if (this->timer >= this->spawn.sustainDuration)
        {
            this->timer = 0;
            this->state = PHOTO_EFFECT_STATE_FADING;
        }
        else
        {
            break;
        }

    case PHOTO_EFFECT_STATE_FADING:
        if (this->timer >= this->spawn.fadeDuration)
        {
            return 1;
        }
        this->width =
            this->spawn.maximumWidth -
            static_cast<f32>(this->timer) *
                this->spawn.maximumWidth /
                this->spawn.fadeDuration;
        break;
    }

    if ((this->state == PHOTO_EFFECT_STATE_GROWING ||
         this->state == PHOTO_EFFECT_STATE_ACTIVE) &&
        this->length > 16.0f)
    {
        Float3 collisionOrigin;
        collisionOrigin.FromAngleMagnitude(this->angle, 8.0f);
        collisionOrigin += this->position;

        if (g_PhotoPlayer->CalcLaserHitbox(
                &collisionOrigin,
                this->angle,
                this->width < 32.0f
                    ? this->width * 0.5f
                    : this->width - 16.0f,
                this->length - 16.0f) != 0)
        {
            Float3 collisionSize(32.0f, 32.0f, 0.0f);
            this->CheckCollision(
                &g_PhotoPlayer->playerPosition,
                &collisionSize,
                0);
        }
    }

    this->bodyVm.scale.x =
        this->width / this->bodyVm.loadedSprite->widthPx;
    this->bodyVm.scale.y =
        this->length / this->bodyVm.loadedSprite->heightPx;
    AnmManager::ExecuteScript(&this->bodyVm);
    if (this->tailOffset == 0.0f)
    {
        AnmManager::ExecuteScript(&this->tailVm);
    }
    return 0;
}

i32 PhotoRotatingLaser::Initialize(void *args)
{
    static_cast<PhotoRotatingLaserSpawnArgs &>(this->spawn) =
        *static_cast<const PhotoRotatingLaserSpawnArgs *>(args);
    this->state = PHOTO_EFFECT_STATE_STARTUP;

    g_PhotoEffectManager->anm->InitializeVm(
        &this->bodyVm,
        GetPhotoBulletScriptBase(this->spawn.type) + this->spawn.color);
    this->bodyVm.pendingInterrupt = PHOTO_BULLET_ANM_INTERRUPT_ACTIVATE;
    AnmManager::ExecuteScript(&this->bodyVm);
    PhotoEffectSetAdditivePhase(&this->bodyVm);
    this->bodyVm.renderModeBits = ANM_VM_DRAW_MODE_2D;
    this->bodyVm.alignmentX = ANM_ALIGNMENT_CENTER;
    this->bodyVm.alignmentY = ANM_ALIGNMENT_END;

    g_PhotoEffectManager->anm->InitializeVm(
        &this->tailVm, this->spawn.color + BULLET_ANM_SCRIPT_LASER_TAIL_BASE);
    this->tailVm.pendingInterrupt = PHOTO_BULLET_ANM_INTERRUPT_ACTIVATE;
    AnmManager::ExecuteScript(&this->tailVm);
    PhotoEffectSetAdditivePhase(&this->tailVm);
    this->tailVm.renderModeBits = ANM_VM_DRAW_MODE_2D;

    memcpy(&this->position, &this->spawn.position, sizeof(this->position));
    this->length = this->spawn.initialLength;
    this->width = 2.0f;
    this->speed = this->spawn.speed;
    this->angle = this->spawn.angle;
    return 0;
}

i32 PhotoRotatingLaser::Draw()
{
    PhotoToScreen(&this->bodyVm.position, &this->position);
    this->bodyVm.rotation.z =
        AddNormalizeAngle(this->angle, 1.5707964f);
    this->bodyVm.Draw();
    if (this->tailOffset == 0.0f)
    {
        PhotoToScreen(&this->tailVm.position, &this->position);
        this->tailVm.Draw();
    }
    return 0;
}

// Photo tests and removal particles use the same segment centers. The far
// edge of a sampled segment must be strictly before the end of the beam.
// Keep literal operands: VC7.1 emits a different load for a named const float.
#define PHOTO_LASER_SAMPLE_SPACING 12.0f
#define PHOTO_LASER_SAMPLE_HALF_SPACING 6.0f

// The straight and rotating despawn paths share the same target-proven
// VC7.1 local hash order. Hoisting the real VM pointer keeps all six live
// locals in one allocation lane; no scratch or padding locals are used.
#define secondaryStep restartCommandProcessingLocal05
#define secondaryCount averagedPanLocal12
#define secondaryPosition iLocal11
#define secondaryDistance commandCursorLocal02
#define secondaryVm soundIndexLocal01
#define secondaryStartPosition jLocal00
i32 PhotoStraightLaser::DespawnWithParticles()
{
    i32 secondaryCount = 0;
    f32 secondaryDistance = PHOTO_LASER_SAMPLE_HALF_SPACING;
    AnmVm *secondaryVm;
    Float3 secondaryStep;
    secondaryStep.FromAngleMagnitude(this->angle, PHOTO_LASER_SAMPLE_HALF_SPACING);
    Float3 secondaryStartPosition =
        this->position + secondaryStep;
    Float3 secondaryPosition = secondaryStartPosition;
    secondaryStep += secondaryStep;

    while (secondaryDistance + PHOTO_LASER_SAMPLE_HALF_SPACING < this->length)
    {
        secondaryCount++;
        secondaryVm = g_AnmManager->GetVm(
            g_PhotoEffectManager->anm->CreateVmAtWorld(
                BULLET_ANM_SCRIPT_PROJECTILE_REMOVAL_PARTICLE, &secondaryPosition));
        secondaryVm->color1.color = g_PhotoEffectColors[this->spawn.color];
        secondaryPosition += secondaryStep;
        secondaryDistance += PHOTO_LASER_SAMPLE_SPACING;
    }
    this->state = PHOTO_EFFECT_STATE_RETIRED;
    return secondaryCount;
}

i32 PhotoRotatingLaser::DespawnWithParticles()
{
    i32 secondaryCount = 0;
    f32 secondaryDistance = PHOTO_LASER_SAMPLE_HALF_SPACING;
    AnmVm *secondaryVm;
    Float3 secondaryStep;
    secondaryStep.FromAngleMagnitude(this->angle, PHOTO_LASER_SAMPLE_HALF_SPACING);
    Float3 secondaryStartPosition =
        this->position + secondaryStep;
    Float3 secondaryPosition = secondaryStartPosition;
    secondaryStep += secondaryStep;

    while (secondaryDistance + PHOTO_LASER_SAMPLE_HALF_SPACING < this->length)
    {
        secondaryCount++;
        secondaryVm = g_AnmManager->GetVm(
            g_PhotoEffectManager->anm->CreateVmAtWorld(
                BULLET_ANM_SCRIPT_PROJECTILE_REMOVAL_PARTICLE, &secondaryPosition));
        secondaryVm->color1.color = g_PhotoEffectColors[this->spawn.color];
        secondaryPosition += secondaryStep;
        secondaryDistance += PHOTO_LASER_SAMPLE_SPACING;
    }
    this->state = PHOTO_EFFECT_STATE_RETIRED;
    return secondaryCount;
}
#undef secondaryStep
#undef secondaryCount
#undef secondaryPosition
#undef secondaryDistance
#undef secondaryVm
#undef secondaryStartPosition

static __forceinline Float3 CollisionScaleStep(const Float3 &value, f32 scalar)
{
    return Float3(scalar * value.x, scalar * value.y, scalar * value.z);
}

#define step restartCommandProcessingLocal05
#define sampleCount averagedPanLocal12
#define hitCount iLocal11
#define minimum commandCursorLocal02
#define sample soundIndexLocal01
#define sampleDistance bufferLocal04
#define originalBeamOrigin preloadBufferLocal03
#define halfSizeThenMaximum jLocal00
i32 PhotoStraightLaser::CheckCollision(
    Float3 *position, Float3 *size, i32 capture)
{
    Float3 step;
    i32 sampleCount;
    i32 hitCount;
    Float3 minimum;
    Float3 sample;
    hitCount = 0;
    sampleCount = 0;
    {
    f32 sampleDistance;
    Float3 originalBeamOrigin =
        this->position;
    sampleDistance = PHOTO_LASER_SAMPLE_HALF_SPACING;
    u8 hits[256];
    memset(hits, 0, sizeof(hits));

    Float3 halfSizeThenMaximum;
    halfSizeThenMaximum = *size / 2.0f;
    minimum = *position - halfSizeThenMaximum;
    halfSizeThenMaximum = *position + halfSizeThenMaximum;
    step.z = 0.0f;
    step.FromAngleMagnitude(this->angle, PHOTO_LASER_SAMPLE_HALF_SPACING);
    sample =
        this->position + step;
    step += step;

    while (sampleDistance + PHOTO_LASER_SAMPLE_HALF_SPACING < this->length)
    {
        if (sample.x < minimum.x || sample.x > halfSizeThenMaximum.x ||
            sample.y < minimum.y || sample.y > halfSizeThenMaximum.y)
        {
        }
        else
        {
            hits[sampleCount] = 1;
            hitCount++;
            AnmVm *vm = g_AnmManager->GetVm(
                g_PhotoEffectManager->anm->CreateVmAtWorld(
                    BULLET_ANM_SCRIPT_PROJECTILE_REMOVAL_PARTICLE, &sample));
            vm->color1.color = g_PhotoEffectColors[this->spawn.color];
            if (capture != 0)
            {
                g_PhotoItemManager->Spawn(
                    0, &sample, vm->color1.color);
            }
        }
        sample += step;
        sampleDistance += PHOTO_LASER_SAMPLE_SPACING;
        sampleCount++;
    }

    if (hitCount != 0)
    {
        if (hitCount >= sampleCount)
        {
            this->deletionCounter = 1;
            return hitCount;
        }

        struct GapScanState
        {
            i32 gapLength;
            i32 gapStart;
            i32 sampleIndex;
        } gapScan;
#define gapLength gapScan.gapLength
#define gapStart gapScan.gapStart
#define sampleIndex gapScan.sampleIndex
        sampleIndex = 0;
        while (sampleIndex < sampleCount && hits[sampleIndex] != 0)
        {
            sampleIndex++;
        }

        if (sampleIndex != 0)
        {
            this->position +=
                step * static_cast<f32>(sampleIndex);
            this->length -= static_cast<f32>(sampleIndex) * PHOTO_LASER_SAMPLE_SPACING;
            this->spawn.maximumLength = this->length;
            this->tailOffset = static_cast<f32>(sampleIndex) * PHOTO_LASER_SAMPLE_SPACING;
        }

        gapLength = 0;
        while (sampleIndex < sampleCount && hits[sampleIndex] == 0)
        {
            sampleIndex++;
            gapLength++;
        }

        if (sampleIndex < sampleCount)
        {
            this->spawn.maximumLength -=
                this->length - static_cast<f32>(gapLength) * PHOTO_LASER_SAMPLE_SPACING;
            this->length = static_cast<f32>(gapLength) * PHOTO_LASER_SAMPLE_SPACING;

            while (sampleIndex < sampleCount)
            {
                while (sampleIndex < sampleCount &&
                       hits[sampleIndex] != 0)
                {
                    sampleIndex++;
                }
                if (sampleIndex >= sampleCount)
                {
                    goto collisionDone;
                }

                gapLength = 0;
                gapStart = sampleIndex;
                while (sampleIndex < sampleCount &&
                       hits[sampleIndex] == 0)
                {
                    sampleIndex++;
                    gapLength++;
                }

                PhotoStraightLaserSpawnArgs args = this->spawn;
                args.initialLength = static_cast<f32>(gapLength) * PHOTO_LASER_SAMPLE_SPACING;
                args.maximumLength = args.initialLength;
                args.position =
                    originalBeamOrigin +
                    CollisionScaleStep(step, static_cast<f32>(gapStart));
                g_PhotoEffectManager->Spawn(PHOTO_EFFECT_SPAWN_STRAIGHT_LASER, &args);
            }
        }
    }
collisionDone:
    return hitCount;
#undef sampleIndex
#undef gapStart
#undef gapLength
    }
}
#undef halfSizeThenMaximum
#undef originalBeamOrigin
#undef sampleDistance
#undef sample
#undef minimum
#undef hitCount
#undef sampleCount
#undef step

#define step restartCommandProcessingLocal05
#define sampleCount averagedPanLocal12
#define hitCount iLocal11
#define minimum commandCursorLocal02
#define sample soundIndexLocal01
#define sampleDistance bufferLocal04
#define originalBeamOrigin preloadBufferLocal03
#define halfSizeThenMaximum jLocal00
i32 PhotoRotatingLaser::CheckCollision(
    Float3 *position, Float3 *size, i32 capture)
{
    Float3 step;
    i32 sampleCount;
    i32 hitCount;
    Float3 minimum;
    Float3 sample;
    hitCount = 0;
    sampleCount = 0;
    {
    f32 sampleDistance;
    Float3 originalBeamOrigin =
        this->position;
    sampleDistance = PHOTO_LASER_SAMPLE_HALF_SPACING;
    u8 hits[256];
    memset(hits, 0, sizeof(hits));

    Float3 halfSizeThenMaximum;
    halfSizeThenMaximum = *size / 2.0f;
    minimum = *position - halfSizeThenMaximum;
    halfSizeThenMaximum = *position + halfSizeThenMaximum;
    step.z = 0.0f;
    step.FromAngleMagnitude(this->angle, PHOTO_LASER_SAMPLE_HALF_SPACING);
    sample =
        this->position + step;
    step += step;

    while (sampleDistance + PHOTO_LASER_SAMPLE_HALF_SPACING < this->length)
    {
        if (sample.x < minimum.x || sample.x > halfSizeThenMaximum.x ||
            sample.y < minimum.y || sample.y > halfSizeThenMaximum.y)
        {
        }
        else
        {
            hits[sampleCount] = 1;
            hitCount++;
            AnmVm *vm = g_AnmManager->GetVm(
                g_PhotoEffectManager->anm->CreateVmAtWorld(
                    BULLET_ANM_SCRIPT_PROJECTILE_REMOVAL_PARTICLE, &sample));
            vm->color1.color = g_PhotoEffectColors[this->spawn.color];
            if (capture != 0)
            {
                g_PhotoItemManager->Spawn(
                    0, &sample, vm->color1.color);
            }
        }
        sample += step;
        sampleDistance += PHOTO_LASER_SAMPLE_SPACING;
        sampleCount++;
    }

    if (hitCount != 0)
    {
        struct GapScanState
        {
            i32 gapLength;
            i32 gapStart;
            i32 sampleIndex;
        } gapScan;
#define gapLength gapScan.gapLength
#define gapStart gapScan.gapStart
#define sampleIndex gapScan.sampleIndex
        sampleIndex = 0;
        while (sampleIndex < sampleCount && hits[sampleIndex] != 0)
        {
            sampleIndex++;
        }

        if (sampleIndex != 0)
        {
            this->length = 0.0f;
            gapLength = 0;
            goto scan_more;
        }
        else
        {
            gapLength = 0;
            while (sampleIndex < sampleCount && hits[sampleIndex] == 0)
            {
                sampleIndex++;
                gapLength++;
            }
            if (sampleIndex < sampleCount)
            {
                this->length = static_cast<f32>(gapLength) * PHOTO_LASER_SAMPLE_SPACING;
scan_more:
                while (sampleIndex < sampleCount)
                {
                    while (sampleIndex < sampleCount && hits[sampleIndex] != 0)
                    {
                        sampleIndex++;
                    }
                    if (sampleIndex >= sampleCount)
                    {
                        goto finish;
                    }

                    gapLength = 0;
                    gapStart = sampleIndex;
                    while (sampleIndex < sampleCount && hits[sampleIndex] == 0)
                    {
                        sampleIndex++;
                        gapLength++;
                    }

                    PhotoStraightLaserSpawnArgs args;
                    memset(&args, 0, sizeof(args));
                    args.initialLength = static_cast<f32>(gapLength) * PHOTO_LASER_SAMPLE_SPACING;
                    args.maximumLength = args.initialLength;
                    args.position =
                        originalBeamOrigin + CollisionScaleStep(
                            step, static_cast<f32>(gapStart));
                    args.speed = 8.0f;
                    args.angle = this->angle;
                    args.width = this->width;
                    args.type = this->spawn.type;
                    args.color = this->spawn.color;
                    args.terminalDistance =
                        this->spawn.maximumLength -
                        static_cast<f32>(gapStart) * PHOTO_LASER_SAMPLE_SPACING;
                    g_PhotoEffectManager->Spawn(PHOTO_EFFECT_SPAWN_STRAIGHT_LASER, &args);
                }
            }
        }
    }
finish:
    return hitCount;
#undef sampleIndex
#undef gapStart
#undef gapLength
    }
}
#undef halfSizeThenMaximum
#undef originalBeamOrigin
#undef sampleDistance
#undef sample
#undef minimum
#undef hitCount
#undef sampleCount
#undef step

i32 PhotoEffect::Initialize(void *args)
{
    return 0;
}

i32 PhotoEffect::Update()
{
    return 0;
}

i32 PhotoEffect::Draw()
{
    return 0;
}

i32 PhotoEffect::Cleanup()
{
    this->previous->next = this->next;
    if (this->next != NULL)
    {
        this->next->previous = this->previous;
    }
    return 0;
}

i32 PhotoEffect::DespawnWithParticles()
{
    return 0;
}

i32 PhotoEffect::CountPhotoTargets(
    Float3 *position, Float3 *size, i32 capture)
{
    return 0;
}

i32 PhotoEffect::CheckCollision(
    Float3 *position, Float3 *size, i32 capture)
{
    return 0;
}

i32 PhotoEffect::CountNearbyTargets(
    Float3 *position, f32 radius)
{
    return 0;
}

PhotoEffectManager::PhotoEffectManager()
{
    utils::DebugPrint("initialize LaserInf\n");
    memset(this, 0, sizeof(*this));
    g_PhotoEffectManager = this;
}

PhotoEffectManager::~PhotoEffectManager()
{
    utils::DebugPrint("shutdown LaserInf\n");
    g_Chain.Cut(this->calcChain);
    g_Chain.Cut(this->drawChain);

    PhotoEffect *effect = this->listRoot.next;
    while (effect != NULL)
    {
        PhotoEffect *next = effect->next;
        effect->Cleanup();
        effect->previous->next = effect->next;
        if (effect->next != NULL)
        {
            effect->next->previous = effect->previous;
        }
        delete effect;
        effect = NULL;
        effect = next;
    }
    g_PhotoEffectManager = NULL;
}

i32 PhotoEffectManager::Initialize()
{
    this->anm = g_AnmManager->PreloadAnm(ANM_RESOURCE_SLOT_BULLETS_AND_EFFECTS, "bullet.anm");
    if (this->anm == NULL)
    {
        g_GameErrorContext.Log(
            "\x93\x47\x92\x65\x83\x66\x81\x5b"
            "\x83\x5e\x82\xaa\x8c\xa9\x82\xc2"
            "\x82\xa9\x82\xe8\x82\xdc\x82\xb9"
            "\x82\xf1\x81\x42\x83\x66\x81\x5b"
            "\x83\x5e\x82\xaa\x89\xf3\x82\xea"
            "\x82\xc4\x82\xa2\x82\xdc\x82\xb7"
            "\r\n");
        return ZUN_ERROR;
    }
    this->last = &this->listRoot;
    return ZUN_SUCCESS;
}

PhotoEffectManager *PhotoEffectManager::Create()
{
    struct
    {
        PhotoEffectManager *manager;
        ChainElem *elem;
    } locals;

#define manager locals.manager
#define elem locals.elem

    manager = new PhotoEffectManager();
    if (manager->Initialize() != ZUN_SUCCESS)
    {
        goto failure;
    }

    elem = g_Chain.CreateElem(PhotoEffectManager::OnUpdate);
    elem->arg = manager;
    g_Chain.AddToCalcChain(elem, CHAIN_CALC_PHOTO_EFFECT);
    manager->calcChain = elem;

    elem = g_Chain.CreateElem(PhotoEffectManager::OnDraw);
    elem->arg = manager;
    g_Chain.AddToDrawChain(elem, CHAIN_DRAW_PHOTO_EFFECT);
    manager->drawChain = elem;
    return manager;

failure:
    if (manager != NULL)
    {
        delete manager;
        manager = NULL;
    }
#undef elem
#undef manager
    return NULL;
}

void PhotoEffectManager::Destroy()
{
    PhotoEffectManager *manager = this;
    if (manager != NULL)
    {
        delete manager;
        manager = NULL;
    }
}

void PhotoEffectManager::Remove(PhotoEffect *effect)
{
    this->effectCount--;
    effect->previous->next = effect->next;
    if (effect->next != NULL)
    {
        effect->next->previous = effect->previous;
    }
    if (this->last == effect)
    {
        this->last = effect->previous;
    }
}

ChainCallbackResult __fastcall PhotoEffectManager::Update(PhotoEffectManager *manager)
{
    PhotoEffect *effect = manager->listRoot.next;
    while (effect != NULL)
    {
        PhotoEffect *next = effect->next;

        if (effect->deletionCounter != 0)
        {
            effect->deletionCounter++;
            if (effect->deletionCounter >= 2)
            {
                effect->Cleanup();
                manager->Remove(effect);
                delete effect;
                effect = NULL;
                goto advanceEffect;
            }
        }

        if (effect->state == PHOTO_EFFECT_STATE_RETIRED)
        {
            effect->Cleanup();
            manager->Remove(effect);
            delete effect;
            effect = NULL;
        }
        else if (effect->Update() != 0)
        {
            effect->Cleanup();
            manager->Remove(effect);
            delete effect;
            effect = NULL;
        }
        else
        {
            effect->timer.Tick();
        }

    advanceEffect:
        effect = next;
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

ChainCallbackResult __fastcall PhotoEffectManager::Draw(PhotoEffectManager *manager)
{
    PhotoEffect *effect = manager->listRoot.next;
    while (effect != NULL)
    {
        PhotoEffect *next = effect->next;
        if (effect->state != PHOTO_EFFECT_STATE_RETIRED)
        {
            effect->Draw();
        }
        effect = next;
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

ChainCallbackResult __fastcall PhotoEffectManager::OnUpdate(void *argument)
{
    if (PhotoEffectEitherFlag(
            g_ActivePhotoGameTask->captureActive,
            g_ActivePhotoGameTask->gameplayLoadActive) != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    if (g_ActivePhotoGameTask->photoTransitionActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    if (g_ActivePhotoGameTask->capturedPhotoActive != 0)
    {
        f32 gameSpeed = g_AnmGameSpeed;
        g_AnmGameSpeed = 0.0f;
        ChainCallbackResult result = Update(static_cast<PhotoEffectManager *>(argument));
        g_AnmGameSpeed = gameSpeed;
        return result;
    }
    return Update(static_cast<PhotoEffectManager *>(argument));
}

ChainCallbackResult __fastcall PhotoEffectManager::OnDraw(void *argument)
{
    if (g_ActivePhotoGameTask->gameplayLoadActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return Draw(static_cast<PhotoEffectManager *>(argument));
}

static __forceinline void PhotoEffectAppendStraightPhase(
    PhotoEffectManager *manager, PhotoEffect *effect)
{
    u8 compilerStorage[8];
    manager->Append(effect);
}

static __forceinline void PhotoEffectAppendRotatingPhase(
    PhotoEffectManager *manager, PhotoEffect *effect)
{
    u8 compilerStorage[0x0c];
    manager->Append(effect);
}

enum { PHOTO_EFFECT_CAPACITY = 256 };

PhotoEffectId PhotoEffectManager::Spawn(i32 kind, void *args)
{
    if (this->effectCount >= PHOTO_EFFECT_CAPACITY)
    {
        return 0;
    }

    // Advance even for an unhandled kind, but never issue zero.
    this->lastIssuedId++;
    if (this->lastIssuedId == 0)
    {
        this->lastIssuedId++;
    }

    switch (kind)
    {
    case PHOTO_EFFECT_SPAWN_STRAIGHT_LASER:
    {
        PhotoStraightLaser *effect = new PhotoStraightLaser;
        effect->id = this->lastIssuedId;
        PhotoEffectAppendStraightPhase(this, effect);
        this->effectCount++;
        effect->Initialize(args);
        break;
    }
    case PHOTO_EFFECT_SPAWN_ROTATING_LASER:
    {
        PhotoRotatingLaser *effect = new PhotoRotatingLaser;
        effect->id = this->lastIssuedId;
        PhotoEffectAppendRotatingPhase(this, effect);
        this->effectCount++;
        effect->Initialize(args);
        break;
    }
    }
    return this->lastIssuedId;
}

i32 PhotoEffectManager::CountPhotoTargets(
    Float3 *position, Float3 *size)
{
    PhotoEffect *effect = this->listRoot.next;
    i32 count = 0;
    this->collisionPosition = *position;
    this->collisionSize = *size;

    while (effect != NULL)
    {
        PhotoEffect *next = effect->next;
        if (effect->state != PHOTO_EFFECT_STATE_RETIRED)
        {
            count += effect->CountPhotoTargets(position, size, 1);
        }
        effect = next;
    }
    return count;
}

i32 __fastcall PhotoEffectManager::CheckCollisionStored(
    PhotoEffectManager *manager)
{
    PhotoEffect *effect = manager->listRoot.next;
    i32 count = 0;
    while (effect != NULL)
    {
        PhotoEffect *next = effect->next;
        if (effect->state != PHOTO_EFFECT_STATE_RETIRED)
        {
            count += effect->CheckCollision(
                &manager->collisionPosition,
                &manager->collisionSize,
                1);
        }
        effect = next;
    }
    return count;
}

i32 __fastcall PhotoEffectManager::DespawnAllLasers(
    PhotoEffectManager *manager)
{
    PhotoEffect *effect = manager->listRoot.next;
    while (effect != NULL)
    {
        PhotoEffect *next = effect->next;
        if (effect->state != PHOTO_EFFECT_STATE_RETIRED)
        {
            effect->DespawnWithParticles();
        }
        effect = next;
    }
    return 1;
}

i32 PhotoEffectManager::CountNearbyTargets(
    Float3 *position, f32 radius)
{
    PhotoEffect *effect = this->listRoot.next;
    i32 count = 0;
    while (effect != NULL)
    {
        PhotoEffect *next = effect->next;
        if (effect->state != PHOTO_EFFECT_STATE_RETIRED)
        {
            count += effect->CountNearbyTargets(position, radius);
        }
        effect = next;
    }
    return count;
}

PhotoStraightLaser::PhotoStraightLaser()
{
}

PhotoRotatingLaser::PhotoRotatingLaser()
{
}

// Both target vtables use the same two query bodies.
#define TH095_PHOTO_LASER_TYPE PhotoStraightLaser
#include "PhotoLaserQueries.inl"
#undef TH095_PHOTO_LASER_TYPE

#define TH095_PHOTO_LASER_TYPE PhotoRotatingLaser
#include "PhotoLaserQueries.inl"
#undef TH095_PHOTO_LASER_TYPE

PhotoEffectManager *g_PhotoEffectManager; // Retail 0x004C45E0
}
