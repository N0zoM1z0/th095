#pragma once

#include <stddef.h>

#include "AnmManager.hpp"
#include "Chain.hpp"

namespace th095
{

// Storage order for the embedded timer, independent of front.anm script IDs.
enum PhotoFrontTimerVmSlot
{
    PHOTO_FRONT_TIMER_HUNDREDS = 0,
    PHOTO_FRONT_TIMER_TENS = 1,
    PHOTO_FRONT_TIMER_ONES = 2,
    PHOTO_FRONT_TIMER_POINT = 3,
    PHOTO_FRONT_TIMER_TENTHS = 4,
    PHOTO_FRONT_TIMER_HUNDREDTHS = 5,
    PHOTO_FRONT_TIMER_VM_COUNT = 6,
};

// FrontInf owns the timer VMs and their calc/draw Chain nodes.
struct PhotoFrontManager
{
    AnmVm timerVms[PHOTO_FRONT_TIMER_VM_COUNT]; // +0x0000
    AnmLoaded *frontAnm;                       // +0x10c8
    ChainElem *calcChain;                      // +0x10cc
    ChainElem *drawChain;                      // +0x10d0

    PhotoFrontManager();
    ~PhotoFrontManager();

    static PhotoFrontManager *Create();
    void Destroy();
    i32 Initialize();
    ChainCallbackResult Update();
    ChainCallbackResult Draw();
    static ChainCallbackResult __fastcall OnUpdate(void *argument);
    static ChainCallbackResult __fastcall OnDraw(void *argument);
};

typedef char PhotoFrontManagerSizeIs10D4[
    (sizeof(PhotoFrontManager) == 0x10d4) ? 1 : -1];
typedef char PhotoFrontManagerAnmAt10C8[
    (offsetof(PhotoFrontManager, frontAnm) == 0x10c8) ? 1 : -1];

extern PhotoFrontManager *g_PhotoFrontManager;

} // namespace th095
