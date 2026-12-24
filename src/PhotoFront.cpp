#include "AnmManager.hpp"
#include "AnmDrawLayer.hpp"
#include "AnmResourceSlot.hpp"
#include "ReplayPlayback.hpp"
#include "SupervisorRuntime.hpp"
#include "SceneData.hpp"
#include "PhotoFront.hpp"
#include "PhotoFrontAnmScript.hpp"
#include "PhotoStage.hpp"
#include "PhotoGamePlayer.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoGameTask.hpp"

#include <string.h>

namespace th095
{

// Left, right, top and bottom frame pieces.
enum { PHOTO_FRONT_FRAME_COUNT = 4 };

enum
{
    // The scene timer counts frames; the HUD shows seconds with two decimals.
    PHOTO_FRONT_FRAMES_PER_SECOND = 60,
    PHOTO_FRONT_TIMER_DISPLAY_LIMIT = 999,
    PHOTO_FRONT_FRACTION_DISPLAY_LIMIT = 99,
    PHOTO_FRONT_LAST_WARNING_SECONDS = 5,
    PHOTO_FRONT_FIRST_WARNING_SECONDS = 10,
    // The HUD timer fades out while the player is near the top of the field.
    PHOTO_FRONT_TIMER_ALPHA_OPAQUE = 0xff,
    PHOTO_FRONT_TIMER_ALPHA_FADED = 0x40,
    PHOTO_FRONT_FADE_BAND_SHIFT = 6,
};

#define PHOTO_FRONT_FADED_Y 64.0f
#define PHOTO_FRONT_OPAQUE_Y 128.0f

enum PhotoFrontTimerInterrupt
{
    PHOTO_FRONT_TIMER_TEN_SECOND_INTERRUPT = 7,
    PHOTO_FRONT_TIMER_FIVE_SECOND_INTERRUPT = 8,
};



PhotoFrontManager *g_PhotoFrontManager; // Retail 0x004BDDC4

i32 LoadPhotoFrontAnm()
{
    if (g_AnmManager->PreloadAnm(ANM_RESOURCE_SLOT_PHOTO_FRONT, "front.anm") == NULL)
    {
        g_GameErrorContext.Log(
            "\x89\xe6\x96\xca\x8d\x5c\x90\xac"
            "\x83\x66\x81\x5b\x83\x5e\x82\xaa"
            "\x8c\xa9\x82\xc2\x82\xa9\x82\xe8"
            "\x82\xdc\x82\xb9\x82\xf1\x81\x42"
            "\x83\x66\x81\x5b\x83\x5e\x82\xaa"
            "\x89\xf3\x82\xea\x82\xc4\x82\xa2"
            "\x82\xdc\x82\xb7\r\n");
        return ZUN_ERROR;
    }
    return ZUN_SUCCESS;
}

i32 ReleasePhotoFrontAnm()
{
    g_AnmManager->ReleaseAnm(ANM_RESOURCE_SLOT_PHOTO_FRONT);
    return ZUN_SUCCESS;
}

PhotoFrontManager::PhotoFrontManager()
{
    utils::DebugPrint("initialize FrontInf\n");
    memset(this, 0, sizeof(PhotoFrontManager));
    g_PhotoFrontManager = this;
}

PhotoFrontManager::~PhotoFrontManager()
{
    utils::DebugPrint("shitdown FrontInf\n");
    g_Chain.Cut(this->calcChain);
    g_Chain.Cut(this->drawChain);
    g_AnmManager->MarkVmsForDeletion(this->frontAnm);
    g_PhotoFrontManager = NULL;
}

i32 PhotoFrontManager::Initialize()
{
    AnmVmIdStorage vmIds[PHOTO_FRONT_FRAME_COUNT];

    this->frontAnm = g_AnmManager->PreloadAnm(ANM_RESOURCE_SLOT_PHOTO_FRONT, "front.anm");
    if (this->frontAnm == NULL)
    {
        g_GameErrorContext.Log(
            "\x89\xe6\x96\xca\x8d\x5c\x90\xac"
            "\x83\x66\x81\x5b\x83\x5e\x82\xaa"
            "\x8c\xa9\x82\xc2\x82\xa9\x82\xe8"
            "\x82\xdc\x82\xb9\x82\xf1\x81\x42"
            "\x83\x66\x81\x5b\x83\x5e\x82\xaa"
            "\x89\xf3\x82\xea\x82\xc4\x82\xa2"
            "\x82\xdc\x82\xb7\r\n");
        return ZUN_ERROR;
    }

    vmIds[0] = this->frontAnm->CreateVm(PHOTO_FRONT_SCRIPT_FRAME_LEFT, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
    vmIds[1] = this->frontAnm->CreateVm(PHOTO_FRONT_SCRIPT_FRAME_RIGHT, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
    vmIds[2] = this->frontAnm->CreateVm(PHOTO_FRONT_SCRIPT_FRAME_TOP, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
    vmIds[3] = this->frontAnm->CreateVm(PHOTO_FRONT_SCRIPT_FRAME_BOTTOM, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);

    if (g_Supervisor.flags.resultRestartActive != 0)
    {
        vmIds[0].SetInterrupt(PHOTO_FRONT_FRAME_RESTART);
        vmIds[1].SetInterrupt(PHOTO_FRONT_FRAME_RESTART);
        vmIds[2].SetInterrupt(PHOTO_FRONT_FRAME_RESTART);
        vmIds[3].SetInterrupt(PHOTO_FRONT_FRAME_RESTART);
    }
    else
    {
        this->frontAnm->CreateVm(
            g_SelectedScene->frontScriptIndex + PHOTO_FRONT_SCRIPT_MUSIC_TITLE_BASE,
            ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
    }

    if (g_ReplayUsesArchive != REPLAY_PLAYBACK_SOURCE_LOOSE_FILE)
    {
        this->frontAnm->CreateVm(PHOTO_FRONT_SCRIPT_DEMO_PLAY, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
    }

    this->frontAnm->InitializeVm(
        &this->timerVms[PHOTO_FRONT_TIMER_HUNDREDS],
        PHOTO_FRONT_SCRIPT_TIMER_HUNDREDS);
    this->frontAnm->InitializeVm(
        &this->timerVms[PHOTO_FRONT_TIMER_TENS],
        PHOTO_FRONT_SCRIPT_TIMER_TENS);
    this->frontAnm->InitializeVm(
        &this->timerVms[PHOTO_FRONT_TIMER_ONES],
        PHOTO_FRONT_SCRIPT_TIMER_ONES);
    this->frontAnm->InitializeVm(
        &this->timerVms[PHOTO_FRONT_TIMER_POINT],
        PHOTO_FRONT_SCRIPT_TIMER_POINT);
    this->frontAnm->InitializeVm(
        &this->timerVms[PHOTO_FRONT_TIMER_TENTHS],
        PHOTO_FRONT_SCRIPT_TIMER_TENTHS);
    this->frontAnm->InitializeVm(
        &this->timerVms[PHOTO_FRONT_TIMER_HUNDREDTHS],
        PHOTO_FRONT_SCRIPT_TIMER_HUNDREDTHS);
    return ZUN_SUCCESS;
}

PhotoFrontManager *PhotoFrontManager::Create()
{
    PhotoFrontManager *front;
    ChainElem *elem;

    front = new PhotoFrontManager();
    if (front->Initialize() != ZUN_SUCCESS)
    {
        goto failure;
    }

    elem = g_Chain.CreateElem(PhotoFrontManager::OnUpdate);
    elem->arg = front;
    g_Chain.AddToCalcChain(elem, CHAIN_CALC_PHOTO_FRONT);
    front->calcChain = elem;

    elem = g_Chain.CreateElem(PhotoFrontManager::OnDraw);
    elem->arg = front;
    g_Chain.AddToDrawChain(elem, CHAIN_DRAW_PHOTO_FRONT);
    front->drawChain = elem;
    return front;

failure:
    if (front != NULL)
    {
        delete front;
        front = NULL;
    }
    return NULL;
}

void PhotoFrontManager::Destroy()
{
    PhotoFrontManager *front = this;
    if (front != NULL)
    {
        delete front;
        front = NULL;
    }
}

ChainCallbackResult PhotoFrontManager::Update()
{
    i32 nextSecond;
    u32 vmIndex;
    i32 clock;
    i32 alpha;

    if (g_ActivePhotoGameTask->completion.hudEnabled != 0)
    {
        clock =
            static_cast<i32>(g_ActivePhotoGameTask->completion.timer) /
            PHOTO_FRONT_FRAMES_PER_SECOND;
        if (clock >= PHOTO_FRONT_TIMER_DISPLAY_LIMIT + 1)
        {
            clock = PHOTO_FRONT_TIMER_DISPLAY_LIMIT;
        }

        this->frontAnm->SetSprite(
            &this->timerVms[PHOTO_FRONT_TIMER_HUNDREDS],
            clock / 100 % 10 + PHOTO_FRONT_SPRITE_TIMER_ZERO);
        this->frontAnm->SetSprite(
            &this->timerVms[PHOTO_FRONT_TIMER_TENS],
            clock / 10 % 10 + PHOTO_FRONT_SPRITE_TIMER_ZERO);
        this->frontAnm->SetSprite(
            &this->timerVms[PHOTO_FRONT_TIMER_ONES],
            clock % 10 + PHOTO_FRONT_SPRITE_TIMER_ZERO);

        if (clock >= PHOTO_FRONT_TIMER_DISPLAY_LIMIT + 1)
        {
            clock = PHOTO_FRONT_FRACTION_DISPLAY_LIMIT;
        }
        else
        {
            clock = static_cast<i32>(
                (static_cast<f32>(g_ActivePhotoGameTask->completion.timer) -
                 clock * (f32)PHOTO_FRONT_FRAMES_PER_SECOND) *
                100.0f / (f32)PHOTO_FRONT_FRAMES_PER_SECOND);
        }

        this->frontAnm->SetSprite(
            &this->timerVms[PHOTO_FRONT_TIMER_TENTHS],
            clock / 10 % 10 + PHOTO_FRONT_SPRITE_TIMER_ZERO);
        this->frontAnm->SetSprite(
            &this->timerVms[PHOTO_FRONT_TIMER_HUNDREDTHS],
            clock % 10 + PHOTO_FRONT_SPRITE_TIMER_ZERO);

        for (vmIndex = 0; vmIndex < PHOTO_FRONT_TIMER_VM_COUNT; vmIndex++)
        {
            AnmManager::ExecuteScript(&this->timerVms[vmIndex]);
        }

        alpha = PHOTO_FRONT_TIMER_ALPHA_OPAQUE;
        if (g_PhotoPlayer->playerPosition.y < PHOTO_FRONT_FADED_Y)
        {
            alpha = PHOTO_FRONT_TIMER_ALPHA_FADED;
        }
        else if (g_PhotoPlayer->playerPosition.y < PHOTO_FRONT_OPAQUE_Y)
        {
            alpha =
                (static_cast<u32>(
                     g_PhotoPlayer->playerPosition.y - PHOTO_FRONT_FADED_Y) *
                     (PHOTO_FRONT_TIMER_ALPHA_OPAQUE -
                      PHOTO_FRONT_TIMER_ALPHA_FADED) >>
                 PHOTO_FRONT_FADE_BAND_SHIFT) +
                PHOTO_FRONT_TIMER_ALPHA_FADED;
        }

        if (this->timerVms[PHOTO_FRONT_TIMER_HUNDREDS].interpEndTimers[ANM_INTERP_ALPHA1] == 0)
        {
            this->timerVms[PHOTO_FRONT_TIMER_HUNDREDS].color1.a = (u8)alpha;
            this->timerVms[PHOTO_FRONT_TIMER_TENS].color1.a = (u8)alpha;
            this->timerVms[PHOTO_FRONT_TIMER_ONES].color1.a = (u8)alpha;
            this->timerVms[PHOTO_FRONT_TIMER_POINT].color1.a = (u8)alpha;
            this->timerVms[PHOTO_FRONT_TIMER_TENTHS].color1.a = (u8)alpha;
            this->timerVms[PHOTO_FRONT_TIMER_HUNDREDTHS].color1.a = (u8)alpha;
        }

        if (g_ActivePhotoGameTask->completion.timer > 0)
        {
            nextSecond =
                (static_cast<i32>(g_ActivePhotoGameTask->completion.timer) + 1) /
                PHOTO_FRONT_FRAMES_PER_SECOND;
            if (static_cast<i32>(g_ActivePhotoGameTask->completion.timer) /
                        PHOTO_FRONT_FRAMES_PER_SECOND <
                    PHOTO_FRONT_FIRST_WARNING_SECONDS &&
                nextSecond >= PHOTO_FRONT_FIRST_WARNING_SECONDS)
            {
                this->timerVms[PHOTO_FRONT_TIMER_HUNDREDS].pendingInterrupt =
                    PHOTO_FRONT_TIMER_TEN_SECOND_INTERRUPT;
                this->timerVms[PHOTO_FRONT_TIMER_TENS].pendingInterrupt =
                    PHOTO_FRONT_TIMER_TEN_SECOND_INTERRUPT;
                this->timerVms[PHOTO_FRONT_TIMER_ONES].pendingInterrupt =
                    PHOTO_FRONT_TIMER_TEN_SECOND_INTERRUPT;
                this->timerVms[PHOTO_FRONT_TIMER_POINT].pendingInterrupt =
                    PHOTO_FRONT_TIMER_TEN_SECOND_INTERRUPT;
                this->timerVms[PHOTO_FRONT_TIMER_TENTHS].pendingInterrupt =
                    PHOTO_FRONT_TIMER_TEN_SECOND_INTERRUPT;
                this->timerVms[PHOTO_FRONT_TIMER_HUNDREDTHS].pendingInterrupt =
                    PHOTO_FRONT_TIMER_TEN_SECOND_INTERRUPT;
            }
            else if (
                static_cast<i32>(g_ActivePhotoGameTask->completion.timer) /
                        PHOTO_FRONT_FRAMES_PER_SECOND <
                    PHOTO_FRONT_LAST_WARNING_SECONDS &&
                nextSecond >= PHOTO_FRONT_LAST_WARNING_SECONDS)
            {
                this->timerVms[PHOTO_FRONT_TIMER_HUNDREDS].pendingInterrupt =
                    PHOTO_FRONT_TIMER_FIVE_SECOND_INTERRUPT;
                this->timerVms[PHOTO_FRONT_TIMER_TENS].pendingInterrupt =
                    PHOTO_FRONT_TIMER_FIVE_SECOND_INTERRUPT;
                this->timerVms[PHOTO_FRONT_TIMER_ONES].pendingInterrupt =
                    PHOTO_FRONT_TIMER_FIVE_SECOND_INTERRUPT;
                this->timerVms[PHOTO_FRONT_TIMER_POINT].pendingInterrupt =
                    PHOTO_FRONT_TIMER_FIVE_SECOND_INTERRUPT;
                this->timerVms[PHOTO_FRONT_TIMER_TENTHS].pendingInterrupt =
                    PHOTO_FRONT_TIMER_FIVE_SECOND_INTERRUPT;
                this->timerVms[PHOTO_FRONT_TIMER_HUNDREDTHS].pendingInterrupt =
                    PHOTO_FRONT_TIMER_FIVE_SECOND_INTERRUPT;
            }
        }
    }

    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

ChainCallbackResult PhotoFrontManager::Draw()
{
    u32 vmIndex;

    if (g_PhotoStage->firstCaptureFrame == 0)
    {
        for (vmIndex = 0; vmIndex < PHOTO_FRONT_TIMER_VM_COUNT; vmIndex++)
        {
            this->timerVms[vmIndex].Draw();
        }
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

ChainCallbackResult __fastcall PhotoFrontManager::OnUpdate(void *argument)
{
    if (g_ActivePhotoGameTask->gameplayLoadActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<PhotoFrontManager *>(argument)->Update();
}

ChainCallbackResult __fastcall PhotoFrontManager::OnDraw(void *argument)
{
    if (g_ActivePhotoGameTask->gameplayLoadActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<PhotoFrontManager *>(argument)->Draw();
}

} // namespace th095
