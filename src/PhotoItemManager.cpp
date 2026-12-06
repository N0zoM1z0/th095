#include "PhotoItemManager.hpp"
#include "PhotoBulletManager.hpp"
#include "PhotoBulletAnmScript.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoGameTask.hpp"
#include "PhotoGamePlayer.hpp"
#include "SoundPlayer.hpp"

namespace th095
{

PhotoItemManager *g_PhotoItemManager; // Retail 0x004C45DC

Float3 *__fastcall PhotoToScreen(Float3 *output, const Float3 *position);

enum PhotoItemTiming
{
    PHOTO_ITEM_LAUNCH_DELAY_FRAMES = 4,
    PHOTO_ITEM_HOMING_START_FRAME = 20,
};

static inline i32 ItemEitherFlag(i32 first, i32 second)
{
    return first | second;
}

PhotoChargeItem::PhotoChargeItem()
{
}

PhotoChargeItem::~PhotoChargeItem()
{
}

PhotoItemManager::PhotoItemManager()
{
    utils::DebugPrint("initialize ItemInf\n");
    memset(this, 0, sizeof(*this));
    g_PhotoItemManager = this;
}

PhotoItemManager::~PhotoItemManager()
{
    utils::DebugPrint("shutdown ItemInf\n");
    g_Chain.Cut(this->calcChain);
    g_Chain.Cut(this->drawChain);
    g_PhotoItemManager = NULL;
}

ZunResult PhotoItemManager::Initialize()
{
    return ZUN_SUCCESS;
}

PhotoItemManager *PhotoItemManager::Create()
{
    struct
    {
        PhotoItemManager *manager;
        ChainElem *elem;
    } locals;

    locals.manager = new PhotoItemManager();
    if (locals.manager->Initialize() != ZUN_SUCCESS)
    {
        goto failure;
    }

    locals.elem = g_Chain.CreateElem(PhotoItemManager::OnUpdate);
    locals.elem->arg = locals.manager;
    g_Chain.AddToCalcChain(locals.elem, CHAIN_CALC_ITEM);
    locals.manager->calcChain = locals.elem;

    locals.elem = g_Chain.CreateElem(PhotoItemManager::OnDraw);
    locals.elem->arg = locals.manager;
    g_Chain.AddToDrawChain(locals.elem, CHAIN_DRAW_ITEM);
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

void PhotoItemManager::Destroy()
{
    PhotoItemManager *manager = this;
    if (manager != NULL)
    {
        delete manager;
        manager = NULL;
    }
}

static __forceinline Float3 ScaleItemVector(f32 scalar, const Float3 &value)
{
    return Float3(scalar * value.x, scalar * value.y, scalar * value.z);
}

static __forceinline void NormalizeAndScaleItemVelocity(
    const Float3 &direction, Float3 *velocity, f32 homingSpeed)
{
    D3DXVec3Normalize(
        reinterpret_cast<D3DXVECTOR3 *>(velocity),
        reinterpret_cast<const D3DXVECTOR3 *>(&direction));
    *velocity *= homingSpeed;
}

static __forceinline void AddIndexedItemCameraCharge(
    PhotoPlayer *game, i32 photoIndex)
{
    game->camera.charge += static_cast<f32>(photoIndex) * 0.0002f + 0.0016f;
    if (game->camera.charge > 1.0f)
        game->camera.charge = 1.0f;
}

static __forceinline void AddFixedItemCameraCharge(PhotoPlayer *game)
{
    game->camera.charge += 0.004f;
    if (game->camera.charge > 1.0f)
        game->camera.charge = 1.0f;
}

ChainCallbackResult PhotoItemManager::Update()
{
    struct UpdateLocals
    {
        Float3 boundsMin;
        Float3 boundsMax;
        i32 index;
        PhotoChargeItem *item;
        Float3 direction;
    } locals;
    locals.item = &this->items[0];
    for (locals.index = 0; locals.index < 150; locals.index++, locals.item++)
    {
        if (locals.item->active == 0)
        {
            continue;
        }
        if (locals.item->timer < PHOTO_ITEM_LAUNCH_DELAY_FRAMES)
        {
            goto tick;
        }

        if (locals.item->timer < PHOTO_ITEM_HOMING_START_FRAME)
        {
            locals.item->position +=
                ScaleItemVector(
                    static_cast<f32>(PHOTO_ITEM_HOMING_START_FRAME) -
                        static_cast<f32>(locals.item->timer),
                    locals.item->velocity) /
                static_cast<f32>(PHOTO_ITEM_HOMING_START_FRAME);
        }
        else
        {
            locals.direction = g_PhotoPlayer->playerPosition - locals.item->position;
            NormalizeAndScaleItemVelocity(
                locals.direction, &locals.item->velocity,
                locals.item->homingSpeed);
            locals.item->position += locals.item->velocity;
            if (locals.item->homingSpeed < 8.0f)
            {
                locals.item->homingSpeed += 0.1f;
            }
        }

        locals.boundsMin.x = locals.item->position.x - 0.0f;
        locals.boundsMin.y = locals.item->position.y - 0.0f;
        locals.boundsMax.x = locals.item->position.x + 0.0f;
        locals.boundsMax.y = locals.item->position.y + 0.0f;
        if (!(g_PhotoPlayer->photoTargetBoundsMin.x > locals.boundsMax.x ||
              g_PhotoPlayer->photoTargetBoundsMin.y > locals.boundsMax.y ||
              g_PhotoPlayer->photoTargetBoundsMax.x < locals.boundsMin.x ||
              g_PhotoPlayer->photoTargetBoundsMax.y < locals.boundsMin.y))
        {
            locals.item->active = 0;
            if (g_PhotoPlayer->camera.scoringTargetPhotographed != 0)
            {
                AddIndexedItemCameraCharge(
                    g_PhotoPlayer, g_PhotoPlayer->camera.photoIndex);
            }
            else
            {
                AddFixedItemCameraCharge(g_PhotoPlayer);
            }
            if (g_ActivePhotoGameTask->photoSoundSuppressed == 0)
            {
                g_SoundPlayer.PlaySoundPositionedByIdx(
                    SOUND_ITEM, locals.item->position.x);
            }
            continue;
        }

        AnmManager::ExecuteScript(&locals.item->vm);
tick:
        locals.item->timer.Tick();
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

ChainCallbackResult PhotoItemManager::Draw()
{
    PhotoChargeItem *item = &this->items[0];
    for (i32 index = 0; index < 150; index++, item++)
    {
        if (item->active == 0)
        {
            continue;
        }
        if (item->timer < PHOTO_ITEM_LAUNCH_DELAY_FRAMES)
        {
            continue;
        }
        PhotoToScreen(&item->vm.positionOffset, &item->position);
        item->vm.Draw();
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

ChainCallbackResult __fastcall PhotoItemManager::OnUpdate(void *argument)
{
    if (ItemEitherFlag(
            g_ActivePhotoGameTask->captureActive,
            g_ActivePhotoGameTask->gameplayLoadActive) != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    if (g_ActivePhotoGameTask->photoTransitionActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<PhotoItemManager *>(argument)->Update();
}

ChainCallbackResult __fastcall PhotoItemManager::OnDraw(void *argument)
{
    if (g_ActivePhotoGameTask->gameplayLoadActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<PhotoItemManager *>(argument)->Draw();
}

static __forceinline void PhotoItemSpawnVmSetupPhase(PhotoChargeItem *item, u32 color)
{
    u8 compilerStorage[0x2c];
    g_PhotoBulletManager->bulletAnm->InitializeVm(&item->vm, BULLET_ANM_SCRIPT_CHARGE_ITEM);
    item->vm.color1.color = color;
}

i32 PhotoItemManager::Spawn(i32 /*unused*/, Float3 *position, u32 color)
{
    struct
    {
        i32 index;
        PhotoChargeItem *item;
    } locals;
    locals.item = &this->items[0];
    locals.index = 0;

    goto checkSlot;
nextSlot:
    locals.index++;
    locals.item++;
checkSlot:
    if (locals.index < 150)
    {
        if (locals.item->active != 0)
        {
            goto nextSlot;
        }

        locals.item->active = 1;
        locals.item->position = *position;
        locals.item->velocity.x = g_Rng.GetRandomF32Signed() * 1.0f;
        locals.item->velocity.y = g_Rng.GetRandomF32() * 2.0f + 2.0f;
        locals.item->velocity.z = 0.0f;
        locals.item->timer = 0;
        locals.item->homingSpeed = 0.0f;
        PhotoItemSpawnVmSetupPhase(locals.item, color);
    }
finished:
    return 0;
}

} // namespace th095
