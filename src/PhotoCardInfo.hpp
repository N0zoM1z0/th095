#ifndef TH095_PHOTO_CARD_INFO_HPP
#define TH095_PHOTO_CARD_INFO_HPP

#include "Chain.hpp"
#include "AnmVmId.hpp"
#include "ZunTimer.hpp"
#include "diffbuild.hpp"

#include <stddef.h>

namespace th095
{

enum { PHOTO_CARD_TEXT_SIZE = 0x30 };

enum PhotoCardInfoState
{
    PHOTO_CARD_INFO_STATE_ACTIVE = 0,
    PHOTO_CARD_INFO_STATE_FINISHING = 1,
};

// Canonical 0x68 CardInf allocation published through target 0x004BDD9C.
// EnemyInf tracks the scripted session separately. The card stays
// published through its finishing animation and clears the slot at teardown.
struct PhotoCardInfo
{
    i32 unknown000;                 // +0x00
    AnmVmIdStorage backgroundVmId;   // +0x04
    AnmVmIdStorage textVmId;         // +0x08
    PhotoCardInfoState state;       // +0x0c
    ZunTimer timer;                 // +0x10
    u32 savedScreenFadeColor;       // +0x1c
    char text[PHOTO_CARD_TEXT_SIZE];                // +0x20
    u8 unknown050[0x10];            // +0x50
    ChainElem *calcChain;           // +0x60
    ChainElem *drawChain;           // +0x64

    PhotoCardInfo();
    ~PhotoCardInfo();

    i32 Initialize(char *encodedText);
    i32 BeginFinishing();
    static PhotoCardInfo *__fastcall Create(char *encodedText);
    void Destroy();
    ChainCallbackResult Update();
    ChainCallbackResult Draw();
    static ChainCallbackResult __fastcall OnUpdate(void *argument);
    static ChainCallbackResult __fastcall OnDraw(void *argument);
};

typedef char PhotoCardInfoStateSizeIs4[
    (sizeof(PhotoCardInfoState) == sizeof(i32)) ? 1 : -1];
typedef char PhotoCardInfoSizeIs68[
    (sizeof(PhotoCardInfo) == 0x68) ? 1 : -1];
typedef char PhotoCardInfoStateAt0C[
    (offsetof(PhotoCardInfo, state) == 0x0c) ? 1 : -1];
typedef char PhotoCardInfoTimerAt10[
    (offsetof(PhotoCardInfo, timer) == 0x10) ? 1 : -1];
typedef char PhotoCardInfoTextAt20[
    (offsetof(PhotoCardInfo, text) == 0x20) ? 1 : -1];
typedef char PhotoCardInfoChainsAt60[
    (offsetof(PhotoCardInfo, calcChain) == 0x60 &&
     offsetof(PhotoCardInfo, drawChain) == 0x64) ? 1 : -1];

DIFFABLE_EXTERN(PhotoCardInfo *, g_PhotoCardInfo);

} // namespace th095

#endif
