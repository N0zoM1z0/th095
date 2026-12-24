#pragma once

#include "ChainRunResult.hpp"
#include "ZunResult.hpp"
#include "diffbuild.hpp"

#include <stddef.h>

namespace th095
{

enum ChainCallbackResult
{
    CHAIN_CALLBACK_RESULT_CONTINUE_AND_REMOVE_JOB = (unsigned int)0,
    CHAIN_CALLBACK_RESULT_CONTINUE = (unsigned int)1,
    CHAIN_CALLBACK_RESULT_EXECUTE_AGAIN = (unsigned int)2,
    CHAIN_CALLBACK_RESULT_BREAK = (unsigned int)3,
    CHAIN_CALLBACK_RESULT_EXIT_GAME_SUCCESS = (unsigned int)4,
    CHAIN_CALLBACK_RESULT_EXIT_GAME_ERROR = (unsigned int)5,
    CHAIN_CALLBACK_RESULT_RESTART_FROM_FIRST_JOB = (unsigned int)6,
};

// The Win32 x86 dispatcher passes the node's argument in ECX. Keep that
// convention explicit rather than depending on the original /Gr option.
typedef ChainCallbackResult (__fastcall *ChainCallback)(void *);
// Addition forwards a signed status (including Supervisor's -2); deletion discards it.
typedef int (__fastcall *ChainLifetimeCallback)(void *);

// TH095 registration priorities. Calc and draw are separate ordered lists;
// an unlisted value is not a sentinel and the insertion API accepts integers.
enum ChainCalcPriority
{
    CHAIN_CALC_SUPERVISOR = 0,
    CHAIN_CALC_ASCII = 1,
    CHAIN_CALC_SCREEN_EFFECT = 2,
    CHAIN_CALC_FRONT_END = 4,
    CHAIN_CALC_RESULT_SCREEN = 5,
    CHAIN_CALC_PHOTO_GAME_TASK = 6,
    CHAIN_CALC_REPLAY = 7,
    CHAIN_CALC_PHOTO_STAGE = 8,
    CHAIN_CALC_ANM = 9,
    CHAIN_CALC_BACKGROUND = 10,
    CHAIN_CALC_PLAYER = 11,
    CHAIN_CALC_ENEMY = 12,
    CHAIN_CALC_PHOTO_EFFECT = 13,
    CHAIN_CALC_BULLET = 14,
    CHAIN_CALC_ITEM = 15,
    CHAIN_CALC_PHOTO_CARD = 16,
    CHAIN_CALC_PHOTO_FRONT = 17,
};

enum ChainDrawPriority
{
    CHAIN_DRAW_SUPERVISOR = 0,
    CHAIN_DRAW_FRONT_END = 1,
    CHAIN_DRAW_PHOTO_GAME_TASK = 2,
    CHAIN_DRAW_REPLAY = 3,
    CHAIN_DRAW_BACKGROUND_HIGH = 4,
    CHAIN_DRAW_ANM_LAYER_0 = 5,
    CHAIN_DRAW_BACKGROUND_LOW = 6,
    CHAIN_DRAW_ANM_LAYER_1 = 7,
    CHAIN_DRAW_ANM_LAYER_2 = 8,
    CHAIN_DRAW_ANM_LAYER_3 = 9,
    CHAIN_DRAW_ENEMY = 10,
    CHAIN_DRAW_PLAYER = 11,
    CHAIN_DRAW_ANM_LAYER_4 = 12,
    CHAIN_DRAW_PHOTO_EFFECT = 13,
    CHAIN_DRAW_BULLET = 14,
    CHAIN_DRAW_ANM_LAYER_5 = 15,
    CHAIN_DRAW_ITEM = 16,
    CHAIN_DRAW_ANM_LAYER_6 = 17,
    CHAIN_DRAW_CAMERA = 18,
    CHAIN_DRAW_PHOTO_CARD = 19,
    CHAIN_DRAW_PHOTO_FRONT = 20,
    CHAIN_DRAW_ASCII_HIGH = 21,
    CHAIN_DRAW_FPS_COUNTER = 23,
    CHAIN_DRAW_ANM_LAYER_7 = 24,
    CHAIN_DRAW_ANM_LAYER_8 = 25,
    CHAIN_DRAW_PHOTO_STAGE = 26,
    CHAIN_DRAW_RESULT_SCREEN = 27,
    CHAIN_DRAW_ASCII_LOW = 28,
    CHAIN_DRAW_SCREEN_EFFECT = 29,
    CHAIN_DRAW_FINALIZE_FRAME = 30,
};

// This must remain a class, not a struct spelling. MSVC records the tag kind
// in decorated names (PAV versus PAU); the target's exact Global.obj API uses
// PAVChainElem throughout.
class ChainElem
{
  public:
    ChainElem();
    ~ChainElem();

    void SetCallback(ChainCallback callback)
    {
        this->callback = callback;
        this->addedCallback = NULL;
        this->deletedCallback = NULL;
    }

    short priority;
    unsigned short isHeapAllocated : 1;
    ChainCallback callback;
    ChainLifetimeCallback addedCallback;
    ChainLifetimeCallback deletedCallback;
    ChainElem *prev;
    ChainElem *next;
    ChainElem *releaseTarget;
    void *arg;
};

typedef char ChainElemSizeIs20[(sizeof(ChainElem) == 0x20) ? 1 : -1];
typedef char ChainElemReleaseTargetAt18[
    (offsetof(ChainElem, releaseTarget) == 0x18) ? 1 : -1];

class Chain
{
  private:
    ChainElem calcChain;
    ChainElem drawChain;

    void ReleaseSingleChain(ChainElem *root);
    void CutImpl(ChainElem *toRemove);

  public:
    Chain();
    ~Chain();

    void Cut(ChainElem *toRemove);
    void Release();
    int AddToCalcChain(ChainElem *elem, int priority);
    int AddToDrawChain(ChainElem *elem, int priority);
    int RunDrawChain();
    int RunCalcChain();
    ChainElem *CreateElem(ChainCallback callback);
};

typedef char ChainSizeIs40[(sizeof(Chain) == 0x40) ? 1 : -1];

DIFFABLE_EXTERN(Chain, g_Chain);

} // namespace th095
