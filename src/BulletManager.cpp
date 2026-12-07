#include "AnmManager.hpp"
#include "AnmResourceSlot.hpp"
#include "AnmVmId.hpp"
#include "PhotoBulletAnmInterrupt.hpp"
#include "PhotoBulletAnmScript.hpp"
#include "PhotoBulletManager.hpp"
#include "PhotoItemManager.hpp"
#include "SoundPlayer.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoGameTask.hpp"
#include "PhotoGamePlayer.hpp"

#include <string.h>

namespace th095
{

PhotoBulletManager *g_PhotoBulletManager; // Retail 0x004BDD98

// Target .data 0x004A40C0..0x004A424F contains six adjacent, relocation-
// bounded bullet metadata tables.  Keep the observed item counts explicit:
// 24 bullet kinds followed by the 16/8/4-color capture palettes.
i32 g_PhotoBulletScriptBases[24] = {
    0, 16, 32, 48, 64, 80, 96, 111,
    127, 143, 159, 175, 211, 219, 227, 235,
    243, 283, 296, 251, 259, 267, 275, 191,
};
f32 g_PhotoBulletCollisionSizes[24] = {
    4.0f, 6.0f, 6.0f, 4.0f, 4.0f, 4.0f, 4.0f, 4.0f,
    4.0f, 0.0f, 4.0f, 6.0f, 10.0f, 8.0f, 8.0f, 8.0f,
    8.0f, 28.0f, 6.0f, 10.0f, 8.0f, 8.0f, 8.0f, 6.0f,
};
i32 g_PhotoBulletDrawBucketIndices[24] = {
    5, 3, 3, 4, 4, 4, 4, 4,
    4, 4, 4, 3, 1, 2, 1, 2,
    2, 0, 2, 2, 2, 1, 2, 3,
};
u32 g_PhotoBulletColors16[16] = {
    0xff808080, 0xffff1010, 0xffff1010, 0xff801080,
    0xff801080, 0xff1010ff, 0xff1010ff, 0xff108080,
    0xff108080, 0xff10ff10, 0xff10ff10, 0xff10ff10,
    0xff808010, 0xff808010, 0xff808010, 0xff808080,
};
u32 g_PhotoBulletColors8[8] = {
    0xff808080, 0xffff1010, 0xff801080, 0xff1010ff,
    0xff108080, 0xff10ff10, 0xff808010, 0xff808080,
};
u32 g_PhotoBulletColors4[4] = {
    0xffff1010, 0xff1010ff, 0xff10ff10, 0xff808010,
};

Float3 *__fastcall PhotoToScreen(Float3 *output, const Float3 *position);

// FUNCTION: TH095 0x00404C60.
i32 __fastcall GetPhotoBulletScriptBase(i32 bulletType)
{
    return g_PhotoBulletScriptBases[bulletType];
}

// FUNCTION: TH095 0x00404D00.
PhotoBullet::PhotoBullet()
{
}

// FUNCTION: TH095 0x00404DC0.
PhotoBullet::~PhotoBullet()
{
}

// FUNCTION: TH095 0x00404C80.
PhotoBulletManager::PhotoBulletManager()
{
    utils::DebugPrint("initialize BulletInf\n");
    memset(this, 0, sizeof(PhotoBulletManager));
    g_PhotoBulletManager = this;
}

// FUNCTION: TH095 0x00404E00.
ZunResult PhotoBulletManager::Initialize()
{
    this->bulletAnm = g_AnmManager->PreloadAnm(ANM_RESOURCE_SLOT_BULLETS_AND_EFFECTS, "bullet.anm");
    if (this->bulletAnm == NULL)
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
    this->bulletCursor = &this->bullets[0];
    this->bullets[PHOTO_BULLET_POOL_CAPACITY].state = PHOTO_BULLET_STATE_CURSOR_SENTINEL;
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x00404E70.
i32 LoadPhotoBulletAnm()
{
    if (g_AnmManager->PreloadAnm(ANM_RESOURCE_SLOT_BULLETS_AND_EFFECTS, "bullet.anm") == NULL)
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
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x00404EB0.
i32 ReleasePhotoBulletAnm()
{
    g_AnmManager->ReleaseAnm(ANM_RESOURCE_SLOT_BULLETS_AND_EFFECTS);
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x00404ED0.
PhotoBulletManager::~PhotoBulletManager()
{
    utils::DebugPrint("shitdown BulletInf\n");
    g_Chain.Cut(this->calcChain);
    g_Chain.Cut(this->drawChain);
    g_AnmManager->MarkVmsForDeletion(this->bulletAnm);
    g_PhotoBulletManager = NULL;
}

// FUNCTION: TH095 0x00404F80.
PhotoBulletManager *__fastcall PhotoBulletManager::Create()
{
    struct
    {
        PhotoBulletManager *manager;
        ChainElem *elem;
    } locals;

    locals.manager = new PhotoBulletManager();
    if (locals.manager->Initialize() != ZUN_SUCCESS)
    {
        goto failure;
    }

    locals.elem = g_Chain.CreateElem(PhotoBulletManager::OnUpdate);
    locals.elem->arg = locals.manager;
    g_Chain.AddToCalcChain(locals.elem, CHAIN_CALC_BULLET);
    locals.manager->calcChain = locals.elem;

    locals.elem = g_Chain.CreateElem(PhotoBulletManager::OnDraw);
    locals.elem->arg = locals.manager;
    g_Chain.AddToDrawChain(locals.elem, CHAIN_DRAW_BULLET);
    locals.manager->drawChain = locals.elem;
    return locals.manager;

failure:
    if (locals.manager != NULL)
    {
        delete locals.manager;
        locals.manager = NULL;
    }
    return NULL;
}

// FUNCTION: TH095 0x004050C0.
void PhotoBulletManager::Destroy()
{
    PhotoBulletManager *manager = this;
    if (manager != NULL)
    {
        delete manager;
        manager = NULL;
    }
}

// Stock VC7.1 assigns this real late VM initialization the same 0x2C
// allocation phase independently proven by exact PhotoItemManager::Spawn.
// Bounded controls that also include draw-bucket and transform-sound publication
// are byte-identical, so the phase owner is the InitializeVm frontend itself.
static __forceinline void PhotoBulletSpawnVmSetupPhase(
    PhotoBulletManager *manager, PhotoBullet *bullet,
    PhotoBulletSpawnDescriptor *descriptor)
{
    u8 compilerStorage[0x2c];
    manager->bulletAnm->InitializeVm(
        &bullet->vm,
        g_PhotoBulletScriptBases[descriptor->bulletType] + descriptor->color);
}

#pragma var_order(speed, i, bullet, angle, transformFlags, this)
// FUNCTION: TH095 0x00405A30; TH08 0x0042F5F0 is the adjacent source oracle.
i32 PhotoBulletManager::SpawnSingleBullet(
    PhotoBulletSpawnDescriptor *descriptor, i32 index1, i32 index2,
    f32 angleToPlayer)
{
    struct SpawnLocals
    {
        u32 transformFlags;
        f32 angle;
        PhotoBullet *bullet;
        i32 i;
        f32 speed;
    } locals;

    locals.i = 0;
    locals.bullet = this->bulletCursor;
    for (locals.i = 0; locals.i < PHOTO_BULLET_POOL_CAPACITY; ++locals.i)
    {
        if (locals.bullet->state == PHOTO_BULLET_STATE_INACTIVE)
            break;
        ++locals.bullet;
        if (locals.bullet->state == PHOTO_BULLET_STATE_CURSOR_SENTINEL)
            locals.bullet = &this->bullets[0];
    }
    if (locals.i >= PHOTO_BULLET_POOL_CAPACITY)
        return 1;

    locals.angle = 0.0f;
    locals.speed = descriptor->count2 > 1
        ? descriptor->speed1 -
              (descriptor->speed1 - descriptor->speed2) * (f32)index2 /
                  (f32)descriptor->count2
        : descriptor->speed1;

    switch (descriptor->aimMode)
    {
    case PHOTO_BULLET_AIM_FAN_AIMED:
    case PHOTO_BULLET_AIM_FAN:
        locals.angle += (descriptor->count1 & 1) != 0
            ? (f32)((index1 + 1) / 2) * descriptor->angleStep
            : (f32)(index1 / 2) * descriptor->angleStep +
                  descriptor->angleStep * 0.5f;
        if ((index1 & 1) != 0)
            locals.angle *= -1.0f;
        if (descriptor->aimMode == PHOTO_BULLET_AIM_FAN_AIMED)
            locals.angle += angleToPlayer;
        locals.angle += descriptor->angle;
        break;

    case PHOTO_BULLET_AIM_CIRCLE_AIMED:
        locals.angle += angleToPlayer;
    case PHOTO_BULLET_AIM_CIRCLE:
        locals.angle += (f32)index1 * 6.2831855f / (f32)descriptor->count1;
        locals.angle += (f32)index2 * descriptor->angleStep + descriptor->angle;
        break;

    case PHOTO_BULLET_AIM_OFFSET_CIRCLE_AIMED:
        locals.angle += angleToPlayer;
    case PHOTO_BULLET_AIM_OFFSET_CIRCLE:
        locals.angle += 3.1415927f / (f32)descriptor->count1;
        locals.angle += (f32)index1 * 6.2831855f / (f32)descriptor->count1;
        locals.angle += descriptor->angle;
        break;

    case PHOTO_BULLET_AIM_RANDOM_ANGLE:
        locals.angle = g_Rng.GetRandomF32InRange(
                    descriptor->angle - descriptor->angleStep) +
                descriptor->angleStep;
        break;

    case PHOTO_BULLET_AIM_RANDOM_SPEED:
        locals.speed = g_Rng.GetRandomF32InRange(
                    descriptor->speed1 - descriptor->speed2) +
                descriptor->speed2;
        locals.angle += (f32)index1 * 6.2831855f / (f32)descriptor->count1;
        locals.angle += (f32)index2 * descriptor->angleStep + descriptor->angle;
        break;

    case PHOTO_BULLET_AIM_RANDOM:
        locals.angle = g_Rng.GetRandomF32InRange(
                    descriptor->angle - descriptor->angleStep) +
                descriptor->angleStep;
        locals.speed = g_Rng.GetRandomF32InRange(
                    descriptor->speed1 - descriptor->speed2) +
                descriptor->speed2;
        break;

    default:
        break;
    }

    locals.bullet->state = PHOTO_BULLET_STATE_ACTIVE;
    locals.bullet->control.unknownBit0 = 1;
    locals.bullet->stateTimer = 0;
    locals.bullet->activeTimer = 0;
    locals.bullet->speed = locals.speed;
    locals.bullet->angle = AddNormalizeAngle(locals.angle, 0.0f);
    locals.bullet->position = descriptor->position;
    locals.bullet->position.z = 0.1f;
    locals.bullet->velocity.FromAngleMagnitude(locals.angle, locals.speed);
    locals.bullet->activeTransformFlags = descriptor->transformFlags;
    locals.bullet->color = descriptor->color;
    locals.bullet->bulletType = descriptor->bulletType;
    locals.bullet->unknown360 = 0;
    locals.bullet->control.unknownBit3 = 0;
    locals.bullet->control.unknownBit2 = 0;
    locals.bullet->control.collidable = 1;
    locals.bullet->control.captureDisabled = 0;

    PhotoBulletSpawnVmSetupPhase(this, locals.bullet, descriptor);
    locals.bullet->drawBucketIndex =
        g_PhotoBulletDrawBucketIndices[descriptor->bulletType];
    locals.bullet->transformSound = descriptor->transformSound;
    locals.bullet->offscreenCullDelayFrames = 0;
    locals.bullet->collisionSize.y =
        g_PhotoBulletCollisionSizes[descriptor->bulletType];
    locals.bullet->collisionSize.x = locals.bullet->collisionSize.y;

    locals.transformFlags = descriptor->transformFlags;
    if ((descriptor->transformFlags & PHOTO_BULLET_TRANSFORM_SPAWN_FAST) != 0)
    {
        locals.bullet->vm.pendingInterrupt = PHOTO_BULLET_ANM_INTERRUPT_SPAWN_FAST;
        locals.bullet->state = PHOTO_BULLET_STATE_SPAWN_TRANSITION;
        locals.bullet->position -= locals.bullet->velocity * 4.0f;
    }
    else if ((descriptor->transformFlags &
              PHOTO_BULLET_TRANSFORM_SPAWN_NORMAL) != 0)
    {
        locals.bullet->vm.pendingInterrupt = PHOTO_BULLET_ANM_INTERRUPT_SPAWN_NORMAL;
        locals.bullet->state = PHOTO_BULLET_STATE_SPAWN_TRANSITION;
        locals.bullet->position -= locals.bullet->velocity * 4.0f;
    }
    else if ((descriptor->transformFlags &
              PHOTO_BULLET_TRANSFORM_SPAWN_SLOW) != 0)
    {
        locals.bullet->vm.pendingInterrupt = PHOTO_BULLET_ANM_INTERRUPT_SPAWN_SLOW;
        locals.bullet->state = PHOTO_BULLET_STATE_SPAWN_TRANSITION;
        locals.bullet->position -= locals.bullet->velocity * 4.0f;
    }
    else
    {
        locals.bullet->vm.pendingInterrupt = PHOTO_BULLET_ANM_INTERRUPT_ACTIVATE;
    }

    memcpy(locals.bullet->transforms, descriptor->transforms,
           sizeof(descriptor->transforms));
    locals.bullet->transformFlags = descriptor->transformFlags;
    locals.bullet->activeTransformFlags = 0;
    locals.bullet->transformIndex = descriptor->transformStartIndex;
    locals.bullet->AdvanceTransformProgram();
    AnmManager::ExecuteScript(&locals.bullet->vm);

    ++locals.bullet;
    if (locals.bullet->state == PHOTO_BULLET_STATE_CURSOR_SENTINEL)
        this->bulletCursor = &this->bullets[0];
    else
        this->bulletCursor = locals.bullet;
    return 0;
}

// FUNCTION: TH095 0x004062B0; TH08 0x0042FFC0 is the adjacent source oracle.
// The target repeats the laser-initializer 0x2C shallow-to-hidden-this
// allocation boundary here. Keep the reservation owned by the real common
// transform-index advance; early per-case advances are a negative phase.
static __forceinline void PhotoBulletAdvanceTransformPhase(PhotoBullet *bullet)
{
    u8 compilerStorage[0x2c];
    ++bullet->transformIndex;
}

// Child-pattern record +8 packs three byte lanes, a seven-bit aim mode,
// and a separate flag for despawning the parent after the child spawn.
static const u32 CHILD_PATTERN_START_INDEX_MASK = 0x000000ff;
static const u32 CHILD_PATTERN_COLOR_MASK = 0x0000ff00;
static const u32 CHILD_PATTERN_TYPE_MASK = 0x00ff0000;
static const u32 CHILD_PATTERN_AIM_MODE_MASK = 0x7f000000;
static const u32 CHILD_PATTERN_DESPAWN_PARENT = 0x80000000;

enum
{
    CHILD_PATTERN_COLOR_SHIFT = 8,
    CHILD_PATTERN_TYPE_SHIFT = 16,
    CHILD_PATTERN_AIM_MODE_SHIFT = 24,
};

void PhotoBullet::AdvanceTransformProgram()
{
    PhotoBulletTransformRecord *record;

nextRecord:
    if (this->transformIndex >= PHOTO_BULLET_TRANSFORM_PROGRAM_CAPACITY)
        return;

    record = &this->transforms[this->transformIndex];
    if (record->kind == PHOTO_BULLET_TRANSFORM_NONE)
        return;
    if (record->allowWhileActive == 0 && this->activeTransformFlags != 0)
        return;
    if ((this->transformFlags & record->kind) == 0)
    {
        ++this->transformIndex;
        goto nextRecord;
    }

    switch (record->kind)
    {
    case PHOTO_BULLET_TRANSFORM_DECELERATE:
        this->activeTransformFlags |= PHOTO_BULLET_TRANSFORM_DECELERATE;
        this->transformStates[PHOTO_BULLET_SLOT_DECELERATION].timer = 0;
        this->transformStates[PHOTO_BULLET_SLOT_DECELERATION].vector.z = 0.0f;
        break;

    case PHOTO_BULLET_TRANSFORM_ACCELERATE_VECTOR:
        this->activeTransformFlags |= PHOTO_BULLET_TRANSFORM_ACCELERATE_VECTOR;
        this->transformStates[PHOTO_BULLET_SLOT_VECTOR_ACCELERATION].accelerationMagnitude =
            record->payload.accelerationMagnitude;
        this->transformStates[PHOTO_BULLET_SLOT_VECTOR_ACCELERATION].accelerationAngle =
            record->payload.accelerationAngle > -990.0f
                ? record->payload.accelerationAngle
                : this->angle;
        this->transformStates[PHOTO_BULLET_SLOT_VECTOR_ACCELERATION].timer = 0;
        this->transformStates[PHOTO_BULLET_SLOT_VECTOR_ACCELERATION].durationFrames =
            record->payload.durationFrames;
        this->transformStates[PHOTO_BULLET_SLOT_VECTOR_ACCELERATION].vector.FromAngleMagnitude(
            this->transformStates[PHOTO_BULLET_SLOT_VECTOR_ACCELERATION].accelerationAngle,
            this->transformStates[PHOTO_BULLET_SLOT_VECTOR_ACCELERATION].accelerationMagnitude);
        if (this->transformIndex != 0 && this->transformSound >= 0)
            g_SoundPlayer.PlaySoundByIdx(
                static_cast<SoundIdx>(this->transformSound), 0);
        break;

    case PHOTO_BULLET_TRANSFORM_ACCELERATE_POLAR:
        this->activeTransformFlags |= PHOTO_BULLET_TRANSFORM_ACCELERATE_POLAR;
        this->transformStates[PHOTO_BULLET_SLOT_POLAR_ACCELERATION].speedDelta =
            record->payload.speedDelta;
        this->transformStates[PHOTO_BULLET_SLOT_POLAR_ACCELERATION].angleDelta =
            record->payload.angleDelta;
        this->transformStates[PHOTO_BULLET_SLOT_POLAR_ACCELERATION].timer = 0;
        this->transformStates[PHOTO_BULLET_SLOT_POLAR_ACCELERATION].durationFrames =
            record->payload.durationFrames;
        if (this->transformIndex != 0 && this->transformSound >= 0)
            g_SoundPlayer.PlaySoundByIdx(
                static_cast<SoundIdx>(this->transformSound), 0);
        break;

    case PHOTO_BULLET_TRANSFORM_CHANGE_DIRECTION_RELATIVE:
    case PHOTO_BULLET_TRANSFORM_CHANGE_DIRECTION_AIMED:
    case PHOTO_BULLET_TRANSFORM_CHANGE_DIRECTION_ABSOLUTE:
        this->activeTransformFlags |= record->kind;
        this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeAngle =
            record->payload.directionChangeAngle;
        this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeSpeed =
            record->payload.directionChangeSpeed > -999.0f
                ? record->payload.directionChangeSpeed
                : this->speed;
        this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].timer = 0;
        this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeIntervalFrames =
            record->payload.directionChangeIntervalFrames;
        this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeRepeatCount =
            record->payload.directionChangeRepeatCount;
        this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangesCompleted = 0;
        break;

    case PHOTO_BULLET_TRANSFORM_BOUNCE_ALL_EDGES:
    case PHOTO_BULLET_TRANSFORM_BOUNCE_EXCEPT_BOTTOM:
        this->activeTransformFlags |= record->kind;
        if (record->payload.bounceSpeed >= 0.0f)
            this->transformStates[PHOTO_BULLET_SLOT_BOUNDARY_BOUNCE].bounceSpeed =
                record->payload.bounceSpeed;
        else
            this->transformStates[PHOTO_BULLET_SLOT_BOUNDARY_BOUNCE].bounceSpeed = this->speed;
        this->transformStates[PHOTO_BULLET_SLOT_BOUNDARY_BOUNCE].bounceLimit =
            record->payload.bounceLimit;
        this->transformStates[PHOTO_BULLET_SLOT_BOUNDARY_BOUNCE].bouncesCompleted = 0;
        break;

    case PHOTO_BULLET_TRANSFORM_WRAP_X:
        this->activeTransformFlags |= record->kind;
        this->transformStates[PHOTO_BULLET_SLOT_WRAP].timer = record->payload.durationFrames;
        break;

    case PHOTO_BULLET_TRANSFORM_WRAP_Y:
        this->activeTransformFlags |= record->kind;
        this->transformStates[PHOTO_BULLET_SLOT_WRAP].timer = record->payload.durationFrames;
        break;

    case PHOTO_BULLET_TRANSFORM_WAIT:
        this->activeTransformFlags |= record->kind;
        this->transformStates[PHOTO_BULLET_SLOT_WAIT].timer = record->payload.durationFrames;
        break;

    case PHOTO_BULLET_TRANSFORM_SET_CULL_DELAY:
        this->offscreenCullDelayFrames = record->payload.durationFrames;
        ++this->transformIndex;
        goto nextRecord;

    case PHOTO_BULLET_TRANSFORM_SET_SPRITE:
        g_PhotoBulletManager->bulletAnm->InitializeVm(
            &this->vm,
            g_PhotoBulletScriptBases[record->payload.spriteBulletType] +
                record->payload.spriteScriptOffset);
        ++this->transformIndex;
        goto nextRecord;

    case PHOTO_BULLET_TRANSFORM_DESPAWN:
        this->state = PHOTO_BULLET_STATE_DESPAWN_TRANSITION;
        break;

    case PHOTO_BULLET_TRANSFORM_PLAY_SOUND:
        g_SoundPlayer.PlaySoundPositionedByIdx(
            static_cast<SoundIdx>(record->payload.soundIndex), this->position.x);
        ++this->transformIndex;
        goto nextRecord;

    case PHOTO_BULLET_TRANSFORM_SPAWN_CHILD_PATTERN:
        {
            PhotoBulletSpawnDescriptor pattern;
            i32 fadeParent;

            pattern.position = this->position;
            fadeParent = record->payload.packedChildPattern & CHILD_PATTERN_DESPAWN_PARENT;
            pattern.aimMode =
                (static_cast<u32>(record->payload.packedChildPattern) &
                 CHILD_PATTERN_AIM_MODE_MASK) >> CHILD_PATTERN_AIM_MODE_SHIFT;
            pattern.bulletType =
                (static_cast<u32>(record->payload.packedChildPattern) &
                 CHILD_PATTERN_TYPE_MASK) >> CHILD_PATTERN_TYPE_SHIFT;
            pattern.color =
                (static_cast<u32>(record->payload.packedChildPattern) &
                 CHILD_PATTERN_COLOR_MASK) >> CHILD_PATTERN_COLOR_SHIFT;
            pattern.transformStartIndex =
                record->payload.packedChildPattern & CHILD_PATTERN_START_INDEX_MASK;
            pattern.count1 = static_cast<i16>(record->payload.childCount1);
            pattern.speed1 = record->payload.childSpeed1;
            pattern.speed2 = record->payload.childSpeed2;

            // The next record supplies arguments without a kind or activity check.
            ++record;
            ++this->transformIndex;
            pattern.count2 = static_cast<i16>(record->payload.childCount2);
            pattern.transformFlags = record->payload.childTransformFlags;
            pattern.angle = record->payload.childAngle;
            pattern.angleStep = record->payload.childAngleStep;
            memcpy(pattern.transforms, this->transforms,
                   sizeof(pattern.transforms));
            g_PhotoBulletManager->SpawnBulletPattern(&pattern);
            ++this->transformIndex;
            if (fadeParent != 0)
            {
                this->BeginDespawn();
                break; // Take the common advance instead of interpreting another record.
            }
            goto nextRecord;
        }
        break;

    case PHOTO_BULLET_TRANSFORM_SET_OWNER_TAG:
        this->ownerTag = record->payload.ownerTag;
        ++this->transformIndex;
        goto nextRecord;

    case PHOTO_BULLET_TRANSFORM_JUMP:
        this->transformIndex = record->payload.jumpTargetIndex;
        goto nextRecord;

    default:
        break;
    }

    PhotoBulletAdvanceTransformPhase(this);
}

// FUNCTION: TH095 0x00406CC0; TH08 0x00430E10 is the adjacent source oracle.
i32 PhotoBulletManager::SpawnBulletPattern(
    PhotoBulletSpawnDescriptor *descriptor)
{
    i32 index2;
    i32 index1;
    f32 angleToPlayer;

    angleToPlayer = g_PhotoPlayer->AngleFromPoint(&descriptor->position);
    for (index2 = 0; index2 < descriptor->count2; ++index2)
    {
        for (index1 = 0; index1 < descriptor->count1; ++index1)
        {
            if (this->SpawnSingleBullet(
                    descriptor, index1, index2, angleToPlayer) != 0)
                goto doneSpawning;
        }
    }

doneSpawning:
    if ((descriptor->transformFlags &
         PHOTO_BULLET_TRANSFORM_PLAY_SPAWN_SOUND) != 0)
    {
        g_SoundPlayer.PlaySoundPositionedByIdx(
            static_cast<SoundIdx>(descriptor->spawnSound),
            descriptor->position.x);
    }
    return 0;
}

// FUNCTION: TH095 0x004077A0.
i32 PhotoBullet::BeginDespawn()
{
    if (this->state == PHOTO_BULLET_STATE_SPAWN_TRANSITION ||
        this->state == PHOTO_BULLET_STATE_ACTIVE)
    {
        this->state = PHOTO_BULLET_STATE_DESPAWN_TRANSITION;
        this->vm.pendingInterrupt = PHOTO_BULLET_ANM_INTERRUPT_DESPAWN;
        this->stateTimer = 0;
        return 1;
    }
    return 0;
}

// FUNCTION: TH095 0x00405850.
void PhotoBullet::Deactivate()
{
    this->state = PHOTO_BULLET_STATE_INACTIVE;
    this->stateTimer = 0;
    this->activeTimer = 0;
}

static inline i32 PhotoBulletIsOutsidePlayfield(
    Float3 *position, f32 width, f32 height)
{
    return position->x + width <= -192.0f ||
           position->x - width >= 192.0f ||
           position->y + height <= 0.0f ||
           position->y - height >= 448.0f;
}

// Exact ClearCapturedBullets independently proves an 8-byte allocation phase
// owned by the real PhotoBullet::Deactivate frontend.
static __forceinline void PhotoBulletUpdateDeactivatePhase(PhotoBullet *bullet)
{
    u8 compilerStorage[8];
    bullet->Deactivate();
}

// FUNCTION: TH095 0x00406D80; TH08 0x00432210 is the adjacent source oracle.
#pragma var_order(magnitude, this)
void PhotoBullet::UpdateDeceleration()
{
    f32 magnitude;

    if (this->transformStates[PHOTO_BULLET_SLOT_DECELERATION].timer <= 16)
    {
        magnitude =
            5.0f - (5.0f * (f32)this->transformStates[PHOTO_BULLET_SLOT_DECELERATION].timer) /
            16.0f;
        this->velocity.FromAngleMagnitude(
            this->angle, magnitude + this->speed);
    }
    else
    {
        this->activeTransformFlags ^= PHOTO_BULLET_TRANSFORM_DECELERATE;
    }

    this->transformStates[PHOTO_BULLET_SLOT_DECELERATION].timer++;
}

// FUNCTION: TH095 0x00406E20; TH08 0x004322B0 is the adjacent source oracle.
#pragma var_order(delta, this)
void PhotoBullet::UpdateVectorAcceleration()
{
    if (this->transformStates[PHOTO_BULLET_SLOT_VECTOR_ACCELERATION].timer >=
        this->transformStates[PHOTO_BULLET_SLOT_VECTOR_ACCELERATION].durationFrames)
    {
        this->activeTransformFlags &=
            ~PHOTO_BULLET_TRANSFORM_ACCELERATE_VECTOR;
    }
    else
    {
        this->speed +=
            g_AnmGameSpeed *
                this->transformStates[PHOTO_BULLET_SLOT_VECTOR_ACCELERATION].accelerationMagnitude;
        this->velocity +=
            this->transformStates[PHOTO_BULLET_SLOT_VECTOR_ACCELERATION].vector * g_AnmGameSpeed;

        if (fabsf(this->velocity.x) > 0.0001f ||
            fabsf(this->velocity.y) > 0.0001f)
        {
            this->angle =
                (f32)atan2(this->velocity.y, this->velocity.x);
        }
    }

    this->transformStates[PHOTO_BULLET_SLOT_VECTOR_ACCELERATION].timer++;
}

// FUNCTION: TH095 0x00406F90; TH08 0x00432390 is the adjacent source oracle.
void PhotoBullet::UpdatePolarAcceleration()
{
    if (this->transformStates[PHOTO_BULLET_SLOT_POLAR_ACCELERATION].timer >=
        this->transformStates[PHOTO_BULLET_SLOT_POLAR_ACCELERATION].durationFrames)
    {
        this->activeTransformFlags &=
            ~PHOTO_BULLET_TRANSFORM_ACCELERATE_POLAR;
    }
    else
    {
        this->angle = AddNormalizeAngle(
            this->angle, g_AnmGameSpeed *
                this->transformStates[PHOTO_BULLET_SLOT_POLAR_ACCELERATION].angleDelta);
        this->speed +=
            g_AnmGameSpeed * this->transformStates[PHOTO_BULLET_SLOT_POLAR_ACCELERATION].speedDelta;
        this->velocity.FromAngleMagnitude(this->angle, this->speed);
    }

    this->transformStates[PHOTO_BULLET_SLOT_POLAR_ACCELERATION].timer++;
}

// FUNCTION: TH095 0x00407050; TH08 0x00432460 is the adjacent source oracle.
#pragma var_order(magnitude, this)
void PhotoBullet::UpdateRelativeDirectionChange()
{
    f32 magnitude;

    if (this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].timer >=
        this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeIntervalFrames)
    {
        if (this->transformSound >= 0)
            g_SoundPlayer.PlaySoundByIdx(
                static_cast<SoundIdx>(this->transformSound), 0);
        this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangesCompleted += 1;
        if (this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangesCompleted >=
            this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeRepeatCount)
        {
            this->activeTransformFlags &=
                ~PHOTO_BULLET_TRANSFORM_CHANGE_DIRECTION_RELATIVE;
        }
        this->angle +=
            this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeAngle;
        memcpy(&this->speed,
               &this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeSpeed,
               sizeof(this->speed));
        magnitude = this->speed;
        this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].timer = 0;
    }
    else
    {
        magnitude =
            this->speed -
            ((f32)this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].timer * this->speed) /
                this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeIntervalFrames;
    }

    this->velocity.FromAngleMagnitude(this->angle, magnitude);
    this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].timer++;
}

// FUNCTION: TH095 0x004071A0; TH08 0x004325A0 is the adjacent source oracle.
#pragma var_order(magnitude, this)
void PhotoBullet::UpdateAbsoluteDirectionChange()
{
    f32 magnitude;

    if (this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].timer >=
        this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeIntervalFrames)
    {
        if (this->transformSound >= 0)
            g_SoundPlayer.PlaySoundByIdx(
                static_cast<SoundIdx>(this->transformSound), 0);
        this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangesCompleted += 1;
        if (this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangesCompleted >=
            this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeRepeatCount)
        {
            this->activeTransformFlags &=
                ~PHOTO_BULLET_TRANSFORM_CHANGE_DIRECTION_ABSOLUTE;
        }
        memcpy(&this->angle,
               &this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeAngle,
               sizeof(this->angle));
        memcpy(&this->speed,
               &this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeSpeed,
               sizeof(this->speed));
        magnitude = this->speed;
        this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].timer = 0;
    }
    else
    {
        magnitude =
            this->speed -
            ((f32)this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].timer * this->speed) /
                this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeIntervalFrames;
    }

    this->velocity.FromAngleMagnitude(this->angle, magnitude);
    this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].timer++;
}

// FUNCTION: TH095 0x004072E0; TH08 0x004326E0 is the adjacent source oracle.
#pragma var_order(magnitude, this)
void PhotoBullet::UpdateAimedDirectionChange()
{
    f32 magnitude;

    if (this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].timer >=
        this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeIntervalFrames)
    {
        if (this->transformSound >= 0)
            g_SoundPlayer.PlaySoundByIdx(
                static_cast<SoundIdx>(this->transformSound), 0);
        this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangesCompleted += 1;
        if (this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangesCompleted >=
            this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeRepeatCount)
        {
            this->activeTransformFlags &=
                ~PHOTO_BULLET_TRANSFORM_CHANGE_DIRECTION_AIMED;
        }
        this->angle = AddNormalizeAngle(
            g_PhotoPlayer->AngleFromPoint(&this->position),
            this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeAngle);
        memcpy(&this->speed,
               &this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeSpeed,
               sizeof(this->speed));
        magnitude = this->speed;
        this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].timer = 0;
    }
    else
    {
        magnitude =
            this->speed -
            ((f32)this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].timer * this->speed) /
                this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].directionChangeIntervalFrames;
    }

    this->velocity.FromAngleMagnitude(this->angle, magnitude);
    this->transformStates[PHOTO_BULLET_SLOT_DIRECTION_CHANGE].timer++;
}

// FUNCTION: TH095 0x00407440; TH08 0x00432830 is the adjacent source oracle.
void PhotoBullet::UpdateBoundaryBounce()
{
    // TH08 performs two distinct publications: bounceSpeed -> this->speed ->
    // magnitude. TH095 retains both compiler-visible publication roles, but the
    // target collapses their physical storage to one four-byte local home.
    union PhotoBulletBouncePublication
    {
        i32 bounceSpeedBits;
        i32 magnitudeBits;
        f32 magnitude;
    } publication;

    if (PhotoBulletIsOutsidePlayfield(&this->position, 0.0f, 0.0f))
    {
        if (this->transformSound >= 0)
            g_SoundPlayer.PlaySoundByIdx(
                static_cast<SoundIdx>(this->transformSound), 0);

        if (this->position.x < -192.0f || this->position.x >= 192.0f)
        {
            this->angle = -this->angle - 3.1415927f;
            this->angle = AddNormalizeAngle(this->angle, 0.0f);
        }

        if (this->position.y < 0.0f ||
            (this->position.y >= 448.0f &&
             (this->activeTransformFlags &
              PHOTO_BULLET_TRANSFORM_BOUNCE_ALL_EDGES) != 0))
        {
            this->angle = -this->angle;
        }

        memcpy(&publication.bounceSpeedBits,
               &this->transformStates[PHOTO_BULLET_SLOT_BOUNDARY_BOUNCE].bounceSpeed,
               sizeof(publication.bounceSpeedBits));
        publication.magnitudeBits = publication.bounceSpeedBits;
        this->velocity.FromAngleMagnitude(this->angle, publication.magnitude);
        this->transformStates[PHOTO_BULLET_SLOT_BOUNDARY_BOUNCE].bouncesCompleted += 1;
        if (this->transformStates[PHOTO_BULLET_SLOT_BOUNDARY_BOUNCE].bouncesCompleted >=
            this->transformStates[PHOTO_BULLET_SLOT_BOUNDARY_BOUNCE].bounceLimit)
        {
            this->activeTransformFlags &=
                ~(PHOTO_BULLET_TRANSFORM_BOUNCE_ALL_EDGES |
                  PHOTO_BULLET_TRANSFORM_BOUNCE_EXCEPT_BOTTOM);
        }
    }
}

// FUNCTION: TH095 0x00407620; TH08 0x004329F0 is the adjacent source oracle.
void PhotoBullet::UpdateHorizontalWrap()
{
    if (this->position.x < -192.0f)
        this->position.x += 384.0f;
    else if (this->position.x > 192.0f)
        this->position.x -= 384.0f;

    if (this->transformStates[PHOTO_BULLET_SLOT_WRAP].timer <= 0)
        this->activeTransformFlags ^= PHOTO_BULLET_TRANSFORM_WRAP_X;
    else
        this->transformStates[PHOTO_BULLET_SLOT_WRAP].timer--;
}

// FUNCTION: TH095 0x004076E0; TH08 0x00432AA0 is the adjacent source oracle.
void PhotoBullet::UpdateVerticalWrap()
{
    if (this->position.y < 0.0)
        this->position.y += 448.0f;
    else if (this->position.y > 448.0f)
        this->position.y -= 448.0f;

    if (this->transformStates[PHOTO_BULLET_SLOT_WRAP].timer <= 0)
        this->activeTransformFlags ^= PHOTO_BULLET_TRANSFORM_WRAP_Y;
    else
        this->transformStates[PHOTO_BULLET_SLOT_WRAP].timer--;
}

// FUNCTION: TH095 0x00407820.
#pragma var_order(index, first, previous, bullet, this)
#define captureMinimum averagedPanLocal12
#define captureMaximum soundIndexLocal01
#define captureBulletMinimum iLocal11
#define captureBulletMaximum commandCursorLocal02
#define captureBullet jLocal00
#define captureFirst preloadBufferLocal03
#define capturePrevious restartCommandProcessingLocal05
#define captureIndex readByteCountLocal02
PhotoBullet *PhotoBulletManager::CapturePhotoTargets(
    Float3 *position, Float3 *size)
{
    Float3 captureMinimum;
    Float3 captureMaximum;
    Float3 captureBulletMinimum;
    Float3 captureBulletMaximum;
    PhotoBullet *captureBullet = &this->bullets[0];
    PhotoBullet *captureFirst = NULL;
    PhotoBullet *capturePrevious;
    i32 captureIndex;

    this->capturePosition = *position;
    this->captureSize = *size;

    captureMaximum = *size / 2.0f;
    captureMinimum = *position - captureMaximum;
    captureMaximum = *position + captureMaximum;

    for (captureIndex = 0; captureIndex < PHOTO_BULLET_POOL_CAPACITY; ++captureIndex, ++captureBullet)
    {
        if (captureBullet->state == PHOTO_BULLET_STATE_INACTIVE ||
            captureBullet->state == PHOTO_BULLET_STATE_DESPAWN_TRANSITION)
            continue;
        if (captureBullet->control.captureDisabled != 0)
            continue;

        captureBulletMinimum =
            captureBullet->position - captureBullet->collisionSize / 2.0f;
        captureBulletMaximum =
            captureBullet->position + captureBullet->collisionSize / 2.0f;
        if (captureBulletMaximum.x < captureMinimum.x || captureBulletMinimum.x > captureMaximum.x ||
            captureBulletMaximum.y < captureMinimum.y || captureBulletMinimum.y > captureMaximum.y)
        {
            continue;
        }
        if (captureFirst == NULL)
            captureFirst = captureBullet;
        else
            capturePrevious->nextCaptured = captureBullet;
        captureBullet->nextCaptured = NULL;
        capturePrevious = captureBullet;
    }

    if (g_ActivePhotoGameTask->photoSoundSuppressed == 0)
        g_SoundPlayer.PlaySoundByIdx(SOUND_PHOTO_CAPTURE_TRANSITION, 0);
    return captureFirst;
}

#undef captureMinimum
#undef captureMaximum
#undef captureBulletMinimum
#undef captureBulletMaximum
#undef captureBullet
#undef captureFirst
#undef capturePrevious
#undef captureIndex

// The exact AnmLoaded::InitializeVm target independently repeats this
// shallow-to-eight-byte-gap-to-hidden-this allocation boundary. Keep the
// reservation owned by the real per-captured-bullet Deactivate operation.
static __forceinline void PhotoBulletCapturedDeactivatePhase(PhotoBullet *bullet)
{
    u8 compilerStorage[8];
    bullet->Deactivate();
}

// FUNCTION: TH095 0x00407C90.
#pragma var_order(vmId, maximum, minimum, bulletMaximum, bulletMinimum, halfSize, vm, index, bullet, this)
#define minimum averagedPanLocal12
#define maximum soundIndexLocal01
#define bulletMinimum iLocal11
#define bulletMaximum commandCursorLocal02
#define bullet jLocal00
#define index readByteCountLocal02
#define captureVm bgmFormatIndexLocal05
i32 PhotoBulletManager::ClearCapturedBullets()
{
    PhotoBullet *bullet = &this->bullets[0];
    i32 index;
    AnmVm *captureVm;
    Float3 minimum;
    Float3 maximum;
    Float3 bulletMinimum;
    Float3 bulletMaximum;

    maximum = this->captureSize / 2.0f;
    minimum = this->capturePosition - maximum;
    maximum = this->capturePosition + maximum;

    for (index = 0; index < PHOTO_BULLET_POOL_CAPACITY; ++index, ++bullet)
    {
        if (bullet->state == PHOTO_BULLET_STATE_INACTIVE ||
            bullet->state == PHOTO_BULLET_STATE_DESPAWN_TRANSITION)
            continue;
        if (bullet->control.captureDisabled != 0)
            continue;

        bulletMinimum =
            bullet->position - bullet->collisionSize / 2.0f;
        bulletMaximum =
            bullet->position + bullet->collisionSize / 2.0f;

        if (bulletMaximum.x < minimum.x || bulletMinimum.x > maximum.x ||
            bulletMaximum.y < minimum.y || bulletMinimum.y > maximum.y)
        {
            continue;
        }

        PhotoBulletCapturedDeactivatePhase(bullet);
        captureVm = g_AnmManager->GetVm(
            this->bulletAnm->CreateVmAtWorld(
                BULLET_ANM_SCRIPT_PROJECTILE_REMOVAL_PARTICLE, &bullet->position));
        if (bullet->vm.loadedSprite != NULL)
        {
            if (bullet->vm.loadedSprite->widthPx <= 16.0f)
                captureVm->color1.color =
                    g_PhotoBulletColors16[bullet->color];
            else if (bullet->vm.loadedSprite->widthPx <= 32.0f)
                captureVm->color1.color =
                    g_PhotoBulletColors8[bullet->color];
            else
                captureVm->color1.color =
                    g_PhotoBulletColors4[bullet->color];
        }
        bullet->nextCaptured = NULL;
        g_PhotoItemManager->Spawn(0, &bullet->position, captureVm->color1.color);
    }
    return 0;
}

#undef minimum
#undef maximum
#undef bulletMinimum
#undef bulletMaximum
#undef bullet
#undef index
#undef captureVm

// FUNCTION: TH095 0x004081B0.
void PhotoBulletManager::DespawnAllBullets()
{
    PhotoBullet *bullet = &this->bullets[0];
    for (i32 index = 0; index < PHOTO_BULLET_POOL_CAPACITY; ++index, ++bullet)
    {
        if (bullet->state == PHOTO_BULLET_STATE_INACTIVE ||
            bullet->state == PHOTO_BULLET_STATE_DESPAWN_TRANSITION)
            continue;
        bullet->BeginDespawn();
    }
}

#define nearbyScore restartCommandProcessingLocal05
#define nearbyMinimum averagedPanLocal12
#define nearbyMaximum iLocal11
#define nearbyLowerInner commandCursorLocal02
#define nearbyUpperInner soundIndexLocal01
#define nearbyBullet jLocal00
#define nearbyIndex preloadBufferLocal03
// FUNCTION: TH095 0x00408220.
#pragma var_order(lowerInner, upperInner, maximum, minimum, index, score, bullet, this)
i32 PhotoBulletManager::CountNearbyTargets(
    Float3 *position, f32 radius)
{
    Float3 nearbyMinimum;
    Float3 nearbyMaximum;
    Float3 nearbyUpperInner;
    Float3 nearbyLowerInner;
    PhotoBullet *nearbyBullet = &this->bullets[0];
    i32 nearbyScore = 0;
    i32 nearbyIndex;
    radius *= radius;

    for (nearbyIndex = 0; nearbyIndex < PHOTO_BULLET_POOL_CAPACITY; ++nearbyIndex, ++nearbyBullet)
    {
        if (nearbyBullet->state == PHOTO_BULLET_STATE_INACTIVE ||
            nearbyBullet->state == PHOTO_BULLET_STATE_DESPAWN_TRANSITION)
            continue;
        {
            nearbyUpperInner =
                nearbyBullet->position - nearbyBullet->collisionSize / 2.0f;
            nearbyMinimum = nearbyUpperInner;
            nearbyLowerInner =
                nearbyBullet->position + nearbyBullet->collisionSize / 2.0f;
            nearbyMaximum = nearbyLowerInner;
            nearbyUpperInner.y += nearbyBullet->collisionSize.y;
            nearbyLowerInner.y -= nearbyBullet->collisionSize.y;

            if ((position->y - nearbyMinimum.y) * (position->y - nearbyMinimum.y) +
                (position->x - nearbyMinimum.x) * (position->x - nearbyMinimum.x) > radius)
            {
                if ((position->y - nearbyUpperInner.y) * (position->y - nearbyUpperInner.y) +
                (position->x - nearbyUpperInner.x) * (position->x - nearbyUpperInner.x) > radius)
                {
                    if ((position->y - nearbyMaximum.y) * (position->y - nearbyMaximum.y) +
                (position->x - nearbyMaximum.x) * (position->x - nearbyMaximum.x) > radius)
                    {
                        if ((position->y - nearbyLowerInner.y) * (position->y - nearbyLowerInner.y) +
                (position->x - nearbyLowerInner.x) * (position->x - nearbyLowerInner.x) > radius)
                            continue;
                    }
                }
            }
                if (nearbyBullet->vm.loadedSprite != NULL)
                {
                    if (nearbyBullet->vm.loadedSprite->widthPx <= 8.0f)
                        nearbyScore += 1;
                    else if (nearbyBullet->vm.loadedSprite->widthPx <= 16.0f)
                        nearbyScore += 1;
                    else if (nearbyBullet->vm.loadedSprite->widthPx <= 32.0f)
                        nearbyScore += 4;
                    else if (nearbyBullet->vm.loadedSprite->widthPx <= 64.0f)
                        nearbyScore += 10;
                }
                else
                    utils::DebugPrint("Bullet Miss\n");
        }
    }
    return nearbyScore;
}

#undef nearbyScore
#undef nearbyMinimum
#undef nearbyMaximum
#undef nearbyLowerInner
#undef nearbyUpperInner
#undef nearbyBullet
#undef nearbyIndex

// FUNCTION: TH095 0x004058C0.
ChainCallbackResult PhotoBulletManager::Draw()
{
    for (i32 bucketIndex = 0; bucketIndex < PHOTO_BULLET_DRAW_BUCKET_COUNT; ++bucketIndex)
    {
        this->DrawBucket(bucketIndex);
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x00405900.
i32 PhotoBulletManager::DrawBucket(i32 bucketIndex)
{
    PhotoBullet *bullet = this->drawBucketHeads[bucketIndex];
    while (bullet != NULL)
    {
        PhotoToScreen(&bullet->vm.position, &bullet->position);
        if (bullet->vm.rotateWithBulletAngle != 0)
        {
            f32 rotationZ =
                AddNormalizeAngle(bullet->angle, 1.5707964f);
            AnmVm *vm = &bullet->vm;
            vm->rotation.z = rotationZ;
            vm->updateRotation = 1;
        }
        g_AnmManager->Draw(&bullet->vm);
        bullet = bullet->nextInDrawBucket;
    }
    return 1;
}

static __forceinline i32 PhotoBulletEitherFlag(i32 first, i32 second)
{
    return first | second;
}

// FUNCTION: TH095 0x004059C0.
ChainCallbackResult __fastcall PhotoBulletManager::OnUpdate(void *argument)
{
    if (PhotoBulletEitherFlag(g_ActivePhotoGameTask->captureActive,
                              g_ActivePhotoGameTask->gameplayLoadActive) != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<PhotoBulletManager *>(argument)->Update();
}

// FUNCTION: TH095 0x00405A00.
ChainCallbackResult __fastcall PhotoBulletManager::OnDraw(void *argument)
{
    if (g_ActivePhotoGameTask->gameplayLoadActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<PhotoBulletManager *>(argument)->Draw();
}

// FUNCTION: TH095 0x00405120.
ChainCallbackResult PhotoBulletManager::Update()
{
    PhotoBullet *bullet = &this->bullets[0];

    this->drawBucketHeads[5] = NULL;
    this->drawBucketHeads[4] = NULL;
    this->drawBucketHeads[3] = NULL;
    this->drawBucketHeads[2] = NULL;
    this->drawBucketHeads[1] = NULL;
    this->drawBucketHeads[0] = NULL;
    this->drawBucketTails[5] = NULL;
    this->drawBucketTails[4] = NULL;
    this->drawBucketTails[3] = NULL;
    this->drawBucketTails[2] = NULL;
    this->drawBucketTails[1] = NULL;
    this->drawBucketTails[0] = NULL;
    this->activeBulletCount = 0;

    for (i32 bulletIndex = 0;
         bulletIndex < PHOTO_BULLET_POOL_CAPACITY;
         ++bulletIndex, ++bullet)
    {
        if (bullet->state == PHOTO_BULLET_STATE_INACTIVE)
        {
            continue;
        }

        if (g_ActivePhotoGameTask->capturedPhotoActive != 0)
        {
            goto enqueueBullet;
        }
        if (g_ActivePhotoGameTask->photoTransitionActive != 0)
        {
            goto enqueueBullet;
        }

        switch (bullet->state)
        {
        case PHOTO_BULLET_STATE_SPAWN_TRANSITION:
            bullet->position +=
                bullet->velocity * g_AnmGameSpeed / 2.0f;
            if (bullet->vm.intVar0 == 0)
            {
                break;
            }
            bullet->state = PHOTO_BULLET_STATE_ACTIVE;

        case PHOTO_BULLET_STATE_ACTIVE:
            bullet->AdvanceTransformProgram();
            if (bullet->activeTransformFlags != 0)
            {
                if ((bullet->activeTransformFlags & PHOTO_BULLET_TRANSFORM_DECELERATE) != 0)
                    bullet->UpdateDeceleration();
                if ((bullet->activeTransformFlags & PHOTO_BULLET_TRANSFORM_ACCELERATE_VECTOR) != 0)
                    bullet->UpdateVectorAcceleration();
                if ((bullet->activeTransformFlags & PHOTO_BULLET_TRANSFORM_ACCELERATE_POLAR) != 0)
                    bullet->UpdatePolarAcceleration();
                if ((bullet->activeTransformFlags & PHOTO_BULLET_TRANSFORM_CHANGE_DIRECTION_RELATIVE) != 0)
                    bullet->UpdateRelativeDirectionChange();
                if ((bullet->activeTransformFlags & PHOTO_BULLET_TRANSFORM_CHANGE_DIRECTION_ABSOLUTE) != 0)
                    bullet->UpdateAbsoluteDirectionChange();
                if ((bullet->activeTransformFlags & PHOTO_BULLET_TRANSFORM_CHANGE_DIRECTION_AIMED) != 0)
                    bullet->UpdateAimedDirectionChange();
                if ((bullet->activeTransformFlags &
                     (PHOTO_BULLET_TRANSFORM_BOUNCE_ALL_EDGES |
                      PHOTO_BULLET_TRANSFORM_BOUNCE_EXCEPT_BOTTOM)) != 0)
                    bullet->UpdateBoundaryBounce();
                if ((bullet->activeTransformFlags & PHOTO_BULLET_TRANSFORM_WRAP_X) != 0)
                    bullet->UpdateHorizontalWrap();
                if ((bullet->activeTransformFlags & PHOTO_BULLET_TRANSFORM_WRAP_Y) != 0)
                    bullet->UpdateVerticalWrap();
                if ((bullet->activeTransformFlags & PHOTO_BULLET_TRANSFORM_WAIT) != 0)
                {
                    if (bullet->transformStates[PHOTO_BULLET_SLOT_WAIT].timer <= 0)
                        bullet->activeTransformFlags ^= PHOTO_BULLET_TRANSFORM_WAIT;
                    else
                        bullet->transformStates[PHOTO_BULLET_SLOT_WAIT].timer--;
                }
            }

            bullet->position += bullet->velocity * g_AnmGameSpeed;
            if (bullet->control.collidable != 0)
            {
                if (g_PhotoPlayer->CheckBulletCollision(
                        &bullet->position, &bullet->collisionSize) != 0)
                {
                    bullet->state = PHOTO_BULLET_STATE_DESPAWN_TRANSITION;
                    bullet->vm.pendingInterrupt = PHOTO_BULLET_ANM_INTERRUPT_DESPAWN;
                    break;
                }
            }
            break;

        case PHOTO_BULLET_STATE_DESPAWN_TRANSITION:
            bullet->position +=
                bullet->velocity * g_AnmGameSpeed / 2.0f;
            break;
        }

        if (bullet->vm.loadedSprite != NULL)
        {
            if (PhotoBulletIsOutsidePlayfield(
                    &bullet->position,
                    bullet->vm.loadedSprite->widthPx,
                    bullet->vm.loadedSprite->heightPx))
            {
                PhotoBulletUpdateDeactivatePhase(bullet);
                continue;
            }
        }

        if (AnmManager::ExecuteScript(&bullet->vm) != ANM_SCRIPT_INCOMPLETE)
        {
            PhotoBulletUpdateDeactivatePhase(bullet);
            continue;
        }

    enqueueBullet:
        if (this->drawBucketHeads[bullet->drawBucketIndex] != NULL)
        {
            this->drawBucketTails[bullet->drawBucketIndex]
                ->nextInDrawBucket = bullet;
        }
        else
        {
            this->drawBucketHeads[bullet->drawBucketIndex] = bullet;
        }
        this->drawBucketTails[bullet->drawBucketIndex] = bullet;
        bullet->nextInDrawBucket = NULL;
        this->activeBulletCount++;
        bullet->stateTimer.Tick();
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

} // namespace th095
