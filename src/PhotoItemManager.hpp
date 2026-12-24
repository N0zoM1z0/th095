#pragma once

#include "AnmManager.hpp"

namespace th095
{

// TH095's live 150-slot photography charge-item system ("ItemInf").

class ChainElem;

struct PhotoChargeItem
{
    AnmVm vm;                         // +0x000
    Float3 position;                  // +0x2cc
    Float3 velocity;                  // +0x2d8
    f32 homingSpeed;                  // +0x2e4
    ZunTimer timer;                   // +0x2e8
    i32 active;                       // +0x2f4

    PhotoChargeItem();
    ~PhotoChargeItem();
};

typedef char PhotoItemSizeIs2F8[
    (sizeof(PhotoChargeItem) == 0x2f8) ? 1 : -1];
typedef char PhotoItemPositionAt2CC[
    (offsetof(PhotoChargeItem, position) == 0x2cc) ? 1 : -1];
typedef char PhotoItemTimerAt2E8[
    (offsetof(PhotoChargeItem, timer) == 0x2e8) ? 1 : -1];

enum { PHOTO_ITEM_CAPACITY = 150 };

struct PhotoItemManager
{
    u32 unknown000000;                // +0x00000
    PhotoChargeItem items[PHOTO_ITEM_CAPACITY];       // +0x00004
    ChainElem *calcChain;             // +0x1bd54
    ChainElem *drawChain;             // +0x1bd58

    PhotoItemManager();
    ~PhotoItemManager();

    static PhotoItemManager *Create();
    void Destroy();
    ZunResult Initialize();
    static ChainCallbackResult __fastcall OnUpdate(void *argument);
    static ChainCallbackResult __fastcall OnDraw(void *argument);
    ChainCallbackResult Update();
    ChainCallbackResult Draw();
    i32 Spawn(i32 /*unused*/, Float3 *position, u32 color);
};

typedef char PhotoItemManagerSizeIs1BD5C[
    (sizeof(PhotoItemManager) == 0x1bd5c) ? 1 : -1];
typedef char PhotoItemManagerCalcChainAt1BD54[
    (offsetof(PhotoItemManager, calcChain) == 0x1bd54) ? 1 : -1];

extern PhotoItemManager *g_PhotoItemManager;

} // namespace th095
