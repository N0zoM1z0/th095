#include "PhotoItemManager.hpp"
#include "D3dxVectorView.hpp"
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
    PhotoItemManager *manager;
    ChainElem *elem;

    manager = new PhotoItemManager();
    if (manager->Initialize() != ZUN_SUCCESS)
    {
        goto failure;
    }

    elem = g_Chain.CreateElem(PhotoItemManager::OnUpdate);
    elem->arg = manager;
    g_Chain.AddToCalcChain(elem, CHAIN_CALC_ITEM);
    manager->calcChain = elem;

    elem = g_Chain.CreateElem(PhotoItemManager::OnDraw);
    elem->arg = manager;
    g_Chain.AddToDrawChain(elem, CHAIN_DRAW_ITEM);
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

void PhotoItemManager::Destroy()
{
    PhotoItemManager *manager = this;
    if (manager != NULL)
    {
        delete manager;
        manager = NULL;
    }
}

// Camera charge gained per item.  After the scoring target was photographed
// it grows with the photo count.
#define PHOTO_ITEM_CHARGE_PER_PHOTO 0.0002f
#define PHOTO_ITEM_CHARGE_BASE 0.0016f
#define PHOTO_ITEM_CHARGE_UNSCORED 0.004f
#define PHOTO_ITEM_HOMING_ACCELERATION 0.1f
#define PHOTO_ITEM_MAXIMUM_HOMING_SPEED 8.0f
// Initial scatter of a spawned item.
#define PHOTO_ITEM_LAUNCH_SPREAD_X 1.0f
#define PHOTO_ITEM_LAUNCH_SPEED_RANGE_Y 2.0f
#define PHOTO_ITEM_LAUNCH_SPEED_Y 2.0f

static __forceinline Float3 ScaleItemVector(f32 scalar, const Float3 &value)
{
    return Float3(scalar * value.x, scalar * value.y, scalar * value.z);
}

static __forceinline void NormalizeAndScaleItemVelocity(
    const Float3 &direction, Float3 *velocity, f32 homingSpeed)
{
    D3DXVec3Normalize(
        D3DXVECTOR3_PTR(velocity),
        D3DXVECTOR3_CONST_PTR(&direction));
    *velocity *= homingSpeed;
}

static __forceinline void AddIndexedItemCameraCharge(
    PhotoPlayer *game, i32 photoIndex)
{
    game->camera.charge += static_cast<f32>(photoIndex) * PHOTO_ITEM_CHARGE_PER_PHOTO +
                           PHOTO_ITEM_CHARGE_BASE;
    if (game->camera.charge > 1.0f)
        game->camera.charge = 1.0f;
}

static __forceinline void AddFixedItemCameraCharge(PhotoPlayer *game)
{
    game->camera.charge += PHOTO_ITEM_CHARGE_UNSCORED;
    if (game->camera.charge > 1.0f)
        game->camera.charge = 1.0f;
}

ChainCallbackResult PhotoItemManager::Update()
{
    Float3 boundsMin;
    Float3 boundsMax;
    i32 index;
    PhotoChargeItem *charge;
    Float3 toPlayer;
    charge = &this->items[0];
    for (index = 0; index < PHOTO_ITEM_CAPACITY; index++, charge++)
    {
        if (charge->active == 0)
        {
            continue;
        }
        if (charge->timer < PHOTO_ITEM_LAUNCH_DELAY_FRAMES)
        {
            goto tick;
        }

        if (charge->timer < PHOTO_ITEM_HOMING_START_FRAME)
        {
            charge->position +=
                ScaleItemVector(
                    static_cast<f32>(PHOTO_ITEM_HOMING_START_FRAME) -
                        static_cast<f32>(charge->timer),
                    charge->velocity) /
                static_cast<f32>(PHOTO_ITEM_HOMING_START_FRAME);
        }
        else
        {
            toPlayer = g_PhotoPlayer->playerPosition - charge->position;
            NormalizeAndScaleItemVelocity(
                toPlayer, &charge->velocity,
                charge->homingSpeed);
            charge->position += charge->velocity;
            if (charge->homingSpeed < PHOTO_ITEM_MAXIMUM_HOMING_SPEED)
            {
                charge->homingSpeed += PHOTO_ITEM_HOMING_ACCELERATION;
            }
        }

        boundsMin.x = charge->position.x - 0.0f;
        boundsMin.y = charge->position.y - 0.0f;
        boundsMax.x = charge->position.x + 0.0f;
        boundsMax.y = charge->position.y + 0.0f;
        if (!(g_PhotoPlayer->photoTargetBoundsMin.x > boundsMax.x ||
              g_PhotoPlayer->photoTargetBoundsMin.y > boundsMax.y ||
              g_PhotoPlayer->photoTargetBoundsMax.x < boundsMin.x ||
              g_PhotoPlayer->photoTargetBoundsMax.y < boundsMin.y))
        {
            charge->active = 0;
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
                    SOUND_ITEM, charge->position.x);
            }
            continue;
        }

        AnmManager::ExecuteScript(&charge->vm);
tick:
        charge->timer.Tick();
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

ChainCallbackResult PhotoItemManager::Draw()
{
    PhotoChargeItem *item = &this->items[0];
    for (i32 index = 0; index < PHOTO_ITEM_CAPACITY; index++, item++)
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

i32 PhotoItemManager::Spawn(i32 /*unused*/, Float3 *position, u32 color)
{
    i32 index;
    PhotoChargeItem *current;
    current = &this->items[0];
    index = 0;

    goto checkSlot;
nextSlot:
    index++;
    current++;
checkSlot:
    if (index < PHOTO_ITEM_CAPACITY)
    {
        if (current->active != 0)
        {
            goto nextSlot;
        }

        current->active = 1;
        current->position = *position;
        current->velocity.x = g_Rng.GetRandomF32Signed() * PHOTO_ITEM_LAUNCH_SPREAD_X;
        current->velocity.y = g_Rng.GetRandomF32() * PHOTO_ITEM_LAUNCH_SPEED_RANGE_Y +
                              PHOTO_ITEM_LAUNCH_SPEED_Y;
        current->velocity.z = 0.0f;
        current->timer = 0;
        current->homingSpeed = 0.0f;
        g_PhotoBulletManager->bulletAnm->InitializeVm(
            &current->vm, BULLET_ANM_SCRIPT_CHARGE_ITEM);
        current->vm.color1.color = color;
    }
finished:
    return 0;
}

} // namespace th095
