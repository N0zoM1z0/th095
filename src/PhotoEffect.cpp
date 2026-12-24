#include "Playfield.hpp"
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

// Laser hitbox: it starts a little past the origin, is half the beam width
// for thin beams and a fixed margin narrower for wide ones.
#define PHOTO_LASER_MINIMUM_HIT_LENGTH 16.0f
#define PHOTO_LASER_MINIMUM_HIT_WIDTH 3.0f
#define PHOTO_LASER_HIT_START 8.0f
#define PHOTO_LASER_WIDE_BEAM_WIDTH 32.0f
#define PHOTO_LASER_WIDE_HIT_MARGIN 16.0f
#define PHOTO_LASER_HIT_LENGTH_MARGIN 16.0f
// A hit cuts this much of the beam out around Aya.
#define PHOTO_LASER_HIT_CLEAR_SIZE 32.0f
// Nonzero tail travel hides the muzzle of a beam that starts in flight.
#define PHOTO_LASER_DETACHED_OFFSET 0.01f
#define PHOTO_LASER_STARTUP_WIDTH 2.0f

enum
{
    PHOTO_LASER_MAXIMUM_SAMPLES = 256,
    // Updates between a deletion request and destruction.
    PHOTO_EFFECT_DELETION_DELAY = 2,
};

static inline i32 PhotoEffectIsOutsidePlayfield(
    Float3 *position, f32 width, f32 height)
{
    return width + position->x <= -PLAYFIELD_HALF_WIDTH ||
           position->x - width >= PLAYFIELD_HALF_WIDTH ||
           height + position->y <= 0.0f ||
           position->y - height >= PLAYFIELD_HEIGHT;
}

static inline i32 PhotoEffectEndpointIsOutsidePlayfield(
    Float3 *position, f32 width, f32 height)
{
    return position->x + width <= -PLAYFIELD_HALF_WIDTH ||
           position->x - width >= PLAYFIELD_HALF_WIDTH ||
           position->y + height <= 0.0f ||
           position->y - height >= PLAYFIELD_HEIGHT;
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

    if (this->length > PHOTO_LASER_MINIMUM_HIT_LENGTH &&
        this->width > PHOTO_LASER_MINIMUM_HIT_WIDTH)
    {
        Float3 collisionOrigin;
        collisionOrigin.FromAngleMagnitude(this->angle, PHOTO_LASER_HIT_START);
        collisionOrigin += this->position;

        if (g_PhotoPlayer->CalcLaserHitbox(
                &collisionOrigin,
                this->angle,
                this->width < PHOTO_LASER_WIDE_BEAM_WIDTH
                    ? this->width * 0.5f
                    : this->width - PHOTO_LASER_WIDE_HIT_MARGIN,
                this->length - PHOTO_LASER_HIT_LENGTH_MARGIN) != 0)
        {
            Float3 collisionSize(
                PHOTO_LASER_HIT_CLEAR_SIZE, PHOTO_LASER_HIT_CLEAR_SIZE, 0.0f);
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
    this->bodyVm.SetBlendModeAdditive();
    this->bodyVm.renderModeBits = ANM_VM_DRAW_MODE_2D;
    this->bodyVm.alignmentX = ANM_ALIGNMENT_CENTER;
    this->bodyVm.alignmentY = ANM_ALIGNMENT_END;

    g_PhotoEffectManager->anm->InitializeVm(
        &this->tailVm, this->spawn.color + BULLET_ANM_SCRIPT_LASER_TAIL_BASE);
    // The shipped tail scripts have no activation label. Keep the same
    // request as for the body and let the VM handle the missing label.
    this->tailVm.pendingInterrupt = PHOTO_BULLET_ANM_INTERRUPT_ACTIVATE;
    AnmManager::ExecuteScript(&this->tailVm);
    this->tailVm.SetBlendModeAdditive();
    this->tailVm.renderModeBits = ANM_VM_DRAW_MODE_2D;

    memcpy(&this->position, &this->spawn.position, sizeof(this->position));
    this->length = this->spawn.initialLength;
    this->width = this->spawn.width;
    this->speed = this->spawn.speed;
    this->angle = this->spawn.angle;
    if (this->length > 0.0f)
    {
        this->tailOffset = PHOTO_LASER_DETACHED_OFFSET;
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
        AddNormalizeAngle(this->angle, ZUN_HALF_PI);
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
        this->length > PHOTO_LASER_MINIMUM_HIT_LENGTH)
    {
        Float3 collisionOrigin;
        collisionOrigin.FromAngleMagnitude(this->angle, PHOTO_LASER_HIT_START);
        collisionOrigin += this->position;

        if (g_PhotoPlayer->CalcLaserHitbox(
                &collisionOrigin,
                this->angle,
                this->width < PHOTO_LASER_WIDE_BEAM_WIDTH
                    ? this->width * 0.5f
                    : this->width - PHOTO_LASER_WIDE_HIT_MARGIN,
                this->length - PHOTO_LASER_HIT_LENGTH_MARGIN) != 0)
        {
            Float3 collisionSize(
                PHOTO_LASER_HIT_CLEAR_SIZE, PHOTO_LASER_HIT_CLEAR_SIZE, 0.0f);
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
    this->bodyVm.SetBlendModeAdditive();
    this->bodyVm.renderModeBits = ANM_VM_DRAW_MODE_2D;
    this->bodyVm.alignmentX = ANM_ALIGNMENT_CENTER;
    this->bodyVm.alignmentY = ANM_ALIGNMENT_END;

    g_PhotoEffectManager->anm->InitializeVm(
        &this->tailVm, this->spawn.color + BULLET_ANM_SCRIPT_LASER_TAIL_BASE);
    this->tailVm.pendingInterrupt = PHOTO_BULLET_ANM_INTERRUPT_ACTIVATE;
    AnmManager::ExecuteScript(&this->tailVm);
    this->tailVm.SetBlendModeAdditive();
    this->tailVm.renderModeBits = ANM_VM_DRAW_MODE_2D;

    memcpy(&this->position, &this->spawn.position, sizeof(this->position));
    this->length = this->spawn.initialLength;
    this->width = PHOTO_LASER_STARTUP_WIDTH;
    this->speed = this->spawn.speed;
    this->angle = this->spawn.angle;
    return 0;
}

i32 PhotoRotatingLaser::Draw()
{
    PhotoToScreen(&this->bodyVm.position, &this->position);
    this->bodyVm.rotation.z =
        AddNormalizeAngle(this->angle, ZUN_HALF_PI);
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
// A beam near the frame counts as this many nearby targets.
enum { PHOTO_LASER_NEARBY_TARGET_COUNT = 2 };

// The straight and rotating despawn paths walk the same segment centers.
i32 PhotoStraightLaser::DespawnWithParticles()
{
    i32 count = 0;
    f32 distance = PHOTO_LASER_SAMPLE_HALF_SPACING;
    AnmVm *vm;
    Float3 particleStep;
    particleStep.FromAngleMagnitude(this->angle, PHOTO_LASER_SAMPLE_HALF_SPACING);
    Float3 beamStartPosition =
        this->position + particleStep;
    Float3 position = beamStartPosition;
    particleStep += particleStep;

    while (distance + PHOTO_LASER_SAMPLE_HALF_SPACING < this->length)
    {
        count++;
        vm = g_AnmManager->GetVm(
            g_PhotoEffectManager->anm->CreateVmAtWorld(
                BULLET_ANM_SCRIPT_PROJECTILE_REMOVAL_PARTICLE, &position));
        vm->color1.color = g_PhotoEffectColors[this->spawn.color];
        position += particleStep;
        distance += PHOTO_LASER_SAMPLE_SPACING;
    }
    this->state = PHOTO_EFFECT_STATE_RETIRED;
    return count;
}

i32 PhotoRotatingLaser::DespawnWithParticles()
{
    i32 count = 0;
    f32 distance = PHOTO_LASER_SAMPLE_HALF_SPACING;
    AnmVm *vm;
    Float3 particleStep;
    particleStep.FromAngleMagnitude(this->angle, PHOTO_LASER_SAMPLE_HALF_SPACING);
    Float3 beamStartPosition =
        this->position + particleStep;
    Float3 position = beamStartPosition;
    particleStep += particleStep;

    while (distance + PHOTO_LASER_SAMPLE_HALF_SPACING < this->length)
    {
        count++;
        vm = g_AnmManager->GetVm(
            g_PhotoEffectManager->anm->CreateVmAtWorld(
                BULLET_ANM_SCRIPT_PROJECTILE_REMOVAL_PARTICLE, &position));
        vm->color1.color = g_PhotoEffectColors[this->spawn.color];
        position += particleStep;
        distance += PHOTO_LASER_SAMPLE_SPACING;
    }
    this->state = PHOTO_EFFECT_STATE_RETIRED;
    return count;
}

static __forceinline Float3 CollisionScaleStep(const Float3 &value, f32 scalar)
{
    return Float3(scalar * value.x, scalar * value.y, scalar * value.z);
}

i32 PhotoStraightLaser::CheckCollision(
    Float3 *position, Float3 *size, i32 capture)
{
    Float3 step;
    i32 sampleCount;
    i32 collisionCount;
    Float3 minimum;
    Float3 samplePosition;
    collisionCount = 0;
    sampleCount = 0;
    {
    f32 sampleDistance;
    Float3 originalBeamOrigin =
        this->position;
    sampleDistance = PHOTO_LASER_SAMPLE_HALF_SPACING;
    u8 hits[PHOTO_LASER_MAXIMUM_SAMPLES];
    memset(hits, 0, sizeof(hits));

    Float3 halfSizeThenMaximum;
    halfSizeThenMaximum = *size / 2.0f;
    minimum = *position - halfSizeThenMaximum;
    halfSizeThenMaximum = *position + halfSizeThenMaximum;
    step.z = 0.0f;
    step.FromAngleMagnitude(this->angle, PHOTO_LASER_SAMPLE_HALF_SPACING);
    samplePosition =
        this->position + step;
    step += step;

    while (sampleDistance + PHOTO_LASER_SAMPLE_HALF_SPACING < this->length)
    {
        if (samplePosition.x < minimum.x || samplePosition.x > halfSizeThenMaximum.x ||
            samplePosition.y < minimum.y || samplePosition.y > halfSizeThenMaximum.y)
        {
        }
        else
        {
            hits[sampleCount] = 1;
            collisionCount++;
            AnmVm *vm = g_AnmManager->GetVm(
                g_PhotoEffectManager->anm->CreateVmAtWorld(
                    BULLET_ANM_SCRIPT_PROJECTILE_REMOVAL_PARTICLE, &samplePosition));
            vm->color1.color = g_PhotoEffectColors[this->spawn.color];
            if (capture != 0)
            {
                g_PhotoItemManager->Spawn(
                    0, &samplePosition, vm->color1.color);
            }
        }
        samplePosition += step;
        sampleDistance += PHOTO_LASER_SAMPLE_SPACING;
        sampleCount++;
    }

    if (collisionCount != 0)
    {
        if (collisionCount >= sampleCount)
        {
            this->deletionCounter = 1;
            return collisionCount;
        }

        i32 length;
        i32 begin;
        i32 sample;
        sample = 0;
        while (sample < sampleCount && hits[sample] != 0)
        {
            sample++;
        }

        if (sample != 0)
        {
            this->position +=
                step * static_cast<f32>(sample);
            this->length -= static_cast<f32>(sample) * PHOTO_LASER_SAMPLE_SPACING;
            this->spawn.maximumLength = this->length;
            this->tailOffset = static_cast<f32>(sample) * PHOTO_LASER_SAMPLE_SPACING;
        }

        length = 0;
        while (sample < sampleCount && hits[sample] == 0)
        {
            sample++;
            length++;
        }

        if (sample < sampleCount)
        {
            this->spawn.maximumLength -=
                this->length - static_cast<f32>(length) * PHOTO_LASER_SAMPLE_SPACING;
            this->length = static_cast<f32>(length) * PHOTO_LASER_SAMPLE_SPACING;

            while (sample < sampleCount)
            {
                while (sample < sampleCount &&
                       hits[sample] != 0)
                {
                    sample++;
                }
                if (sample >= sampleCount)
                {
                    goto collisionDone;
                }

                length = 0;
                begin = sample;
                while (sample < sampleCount &&
                       hits[sample] == 0)
                {
                    sample++;
                    length++;
                }

                PhotoStraightLaserSpawnArgs args = this->spawn;
                args.initialLength = static_cast<f32>(length) * PHOTO_LASER_SAMPLE_SPACING;
                args.maximumLength = args.initialLength;
                args.position =
                    originalBeamOrigin +
                    CollisionScaleStep(step, static_cast<f32>(begin));
                g_PhotoEffectManager->Spawn(PHOTO_EFFECT_SPAWN_STRAIGHT_LASER, &args);
            }
        }
    }
collisionDone:
    return collisionCount;
    }
}

i32 PhotoRotatingLaser::CheckCollision(
    Float3 *position, Float3 *size, i32 capture)
{
    Float3 step;
    i32 sampleCount;
    i32 collisionCount;
    Float3 minimum;
    Float3 samplePosition;
    collisionCount = 0;
    sampleCount = 0;
    {
    f32 sampleDistance;
    Float3 originalBeamOrigin =
        this->position;
    sampleDistance = PHOTO_LASER_SAMPLE_HALF_SPACING;
    u8 hits[PHOTO_LASER_MAXIMUM_SAMPLES];
    memset(hits, 0, sizeof(hits));

    Float3 halfSizeThenMaximum;
    halfSizeThenMaximum = *size / 2.0f;
    minimum = *position - halfSizeThenMaximum;
    halfSizeThenMaximum = *position + halfSizeThenMaximum;
    step.z = 0.0f;
    step.FromAngleMagnitude(this->angle, PHOTO_LASER_SAMPLE_HALF_SPACING);
    samplePosition =
        this->position + step;
    step += step;

    while (sampleDistance + PHOTO_LASER_SAMPLE_HALF_SPACING < this->length)
    {
        if (samplePosition.x < minimum.x || samplePosition.x > halfSizeThenMaximum.x ||
            samplePosition.y < minimum.y || samplePosition.y > halfSizeThenMaximum.y)
        {
        }
        else
        {
            hits[sampleCount] = 1;
            collisionCount++;
            AnmVm *vm = g_AnmManager->GetVm(
                g_PhotoEffectManager->anm->CreateVmAtWorld(
                    BULLET_ANM_SCRIPT_PROJECTILE_REMOVAL_PARTICLE, &samplePosition));
            vm->color1.color = g_PhotoEffectColors[this->spawn.color];
            if (capture != 0)
            {
                g_PhotoItemManager->Spawn(
                    0, &samplePosition, vm->color1.color);
            }
        }
        samplePosition += step;
        sampleDistance += PHOTO_LASER_SAMPLE_SPACING;
        sampleCount++;
    }

    if (collisionCount != 0)
    {
        i32 length;
        i32 begin;
        i32 sample;
        sample = 0;
        while (sample < sampleCount && hits[sample] != 0)
        {
            sample++;
        }

        if (sample != 0)
        {
            this->length = 0.0f;
            length = 0;
            goto scan_more;
        }
        else
        {
            length = 0;
            while (sample < sampleCount && hits[sample] == 0)
            {
                sample++;
                length++;
            }
            if (sample < sampleCount)
            {
                this->length = static_cast<f32>(length) * PHOTO_LASER_SAMPLE_SPACING;
scan_more:
                while (sample < sampleCount)
                {
                    while (sample < sampleCount && hits[sample] != 0)
                    {
                        sample++;
                    }
                    if (sample >= sampleCount)
                    {
                        goto finish;
                    }

                    length = 0;
                    begin = sample;
                    while (sample < sampleCount && hits[sample] == 0)
                    {
                        sample++;
                        length++;
                    }

                    PhotoStraightLaserSpawnArgs args;
                    memset(&args, 0, sizeof(args));
                    args.initialLength = static_cast<f32>(length) * PHOTO_LASER_SAMPLE_SPACING;
                    args.maximumLength = args.initialLength;
                    args.position =
                        originalBeamOrigin + CollisionScaleStep(
                            step, static_cast<f32>(begin));
                    args.speed = PHOTO_LASER_DEFAULT_SPEED;
                    args.angle = this->angle;
                    args.width = this->width;
                    args.type = this->spawn.type;
                    args.color = this->spawn.color;
                    args.terminalDistance =
                        this->spawn.maximumLength -
                        static_cast<f32>(begin) * PHOTO_LASER_SAMPLE_SPACING;
                    g_PhotoEffectManager->Spawn(PHOTO_EFFECT_SPAWN_STRAIGHT_LASER, &args);
                }
            }
        }
    }
finish:
    return collisionCount;
    }
}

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
    PhotoEffectManager *manager;
    ChainElem *elem;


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
            if (effect->deletionCounter >= PHOTO_EFFECT_DELETION_DELAY)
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
        this->Append(effect);
        this->IncrementEffectCount();
        effect->Initialize(args);
        break;
    }
    case PHOTO_EFFECT_SPAWN_ROTATING_LASER:
    {
        PhotoRotatingLaser *effect = new PhotoRotatingLaser;
        effect->id = this->lastIssuedId;
        this->Append(effect);
        this->IncrementEffectCount();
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

// Both target vtables use the same two query bodies.
#define TH095_PHOTO_LASER_TYPE PhotoStraightLaser
#include "PhotoLaserQueries.inl"
#undef TH095_PHOTO_LASER_TYPE

#define TH095_PHOTO_LASER_TYPE PhotoRotatingLaser
#include "PhotoLaserQueries.inl"
#undef TH095_PHOTO_LASER_TYPE

PhotoEffectManager *g_PhotoEffectManager; // Retail 0x004C45E0
}
