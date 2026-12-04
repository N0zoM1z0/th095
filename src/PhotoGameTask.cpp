#include "AnmManager.hpp"
#include "SceneData.hpp"
#include "AnmVmId.hpp"
#include "AsciiManager.hpp"
#include "Background.hpp"
#include "ControllerInputSlot.hpp"
#include "FileSystemApi.hpp"
#include "FrontEndController.hpp"
#include "PhotoFront.hpp"
#include "PhotoCardInfo.hpp"
#include "PhotoGameTask.hpp"
#include "PhotoItemManager.hpp"
#include "PhotoEffectRuntime.hpp"
#include "PhotoBulletManager.hpp"
#include "PhotoEnemyManager.hpp"
#include "PhotoStage.hpp"
#include "SoundPlayer.hpp"
#include "ScoreData.hpp"
#include "PhotoGamePlayer.hpp"
#include "ReplayManager.hpp"
#include "ReplayPlayback.hpp"
#include "ResultScreen.hpp"
#include "GameplayGlobals.hpp"

#include <stdio.h>
#include <string.h>

namespace th095
{

PhotoGameTask *g_ActivePhotoGameTask; // Retail 0x004BDEC8

struct PhotoGameTaskDrawHudLocals
{
    i32 photoIndex;
    i32 photoLimit;
    Float3 extraScenePosition;
    Float3 scenePosition;
    Float3 photoCountPosition;
    Float3 scorePosition;
    Float3 highScorePosition;
    u32 alpha;
};

typedef char PhotoGameTaskDrawHudLocalsSizeIs48[
    (sizeof(PhotoGameTaskDrawHudLocals) == 0x48) ? 1 : -1];
typedef char PhotoGameTaskDrawHudAlphaAt44[
    (offsetof(PhotoGameTaskDrawHudLocals, alpha) == 0x44) ? 1 : -1];

struct PhotoGameTaskUpdateLocals
{
    FrontEndControllerView *activeFrontEnd;
    FrontEndControllerView *shutdownFrontEnd;
    i32 previousSecond;
    i32 j;
    i32 i;
};

typedef char PhotoGameTaskUpdateLocalsSizeIs14[
    (sizeof(PhotoGameTaskUpdateLocals) == 0x14) ? 1 : -1];
typedef char PhotoGameTaskUpdateLoopIAt10[
    (offsetof(PhotoGameTaskUpdateLocals, i) == 0x10) ? 1 : -1];

typedef char PhotoRuntimeConfigSizeIsC8[
    (sizeof(GameConfiguration) == 0xc8) ? 1 : -1];

PhotoGameTask::PhotoGameTask()
{
    utils::DebugPrint("initialize GameTaskInf\n");
    memset(this, 0, sizeof(PhotoGameTask));
}

// Preserve the target's 16-bit mask result before testing it.
static __forceinline u16 ReadPhotoDemoInterrupt(
    const ControllerInputSlotView *slot, u16 mask)
{
    return slot->current & mask;
}

ChainCallbackResult PhotoGameTask::Update()
{
    PhotoGameTaskUpdateLocals locals;

    if (this->gameplayLoadFailed != 0)
    {
        g_Supervisor.StopReplayScan();
        g_Supervisor.requestedSceneState = SUPERVISOR_STATE_ERROR;
        if (g_ActiveMenuController != NULL)
        {
            locals.shutdownFrontEnd = static_cast<FrontEndControllerView *>(g_ActiveMenuController);
            locals.shutdownFrontEnd->transitionReady = 1;
        }
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }

    if (this->gameplayLoadActive != 0)
    {
        this->resetFpsSample = 1;
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }

    g_Supervisor.StopReplayScan();
    if (g_ActiveMenuController != NULL)
    {
        locals.activeFrontEnd = static_cast<FrontEndControllerView *>(g_ActiveMenuController);
        locals.activeFrontEnd->transitionReady = 1;
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }

    if (g_ReplayUsesArchive != REPLAY_PLAYBACK_SOURCE_LOOSE_FILE &&
        (ReadPhotoDemoInterrupt(&g_ControllerInputSlots[0], TH_BUTTON_DEMO_INTERRUPT) != 0 ||
         this->resultScreenActive != 0 ||
         this->playerDeathTransitionComplete != 0 ||
         this->photoLimitTransitionComplete != 0))
    {
        g_Supervisor.requestedSceneState = SUPERVISOR_STATE_FRONT_END;
    }

    if (this->resultScreenActive != 0)
    {
        if (this->photoLimitTransitionComplete != 0)
        {
            i32 photoLimit;
            for (locals.i = 0;
                 photoLimit = g_RuntimePlayerOwner->camera.photoLimit,
                 locals.i < photoLimit;
                 locals.i++)
            {
                AnmManager::ExecuteScript(
                    reinterpret_cast<AnmVmId *>(
                        &g_PhotoStageState->capturedPhotoVms[locals.i])->GetVm());
            }
        }
        return CHAIN_CALLBACK_RESULT_BREAK;
    }

    if (this->playerDeathTransitionComplete != 0)
    {
        return CHAIN_CALLBACK_RESULT_BREAK;
    }

    if (this->photoLimitTransitionComplete != 0)
    {
        i32 photoLimit;
        for (locals.j = 0;
             photoLimit = g_RuntimePlayerOwner->camera.photoLimit,
             locals.j < photoLimit;
             locals.j++)
        {
            AnmManager::ExecuteScript(
                reinterpret_cast<AnmVmId *>(
                    &g_PhotoStageState->capturedPhotoVms[locals.j])->GetVm());
        }
        return CHAIN_CALLBACK_RESULT_BREAK;
    }

    if (this->completion.timer > 0)
    {
        locals.previousSecond =
            static_cast<i32>(this->completion.timer) / 60;
        this->completion.timer--;
        if (static_cast<i32>(this->completion.timer) / 60 <= 5 &&
            locals.previousSecond !=
                static_cast<i32>(this->completion.timer) / 60)
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_TIMEOUT_URGENT, 0);
        }
        else if (static_cast<i32>(this->completion.timer) / 60 <= 10 &&
                 locals.previousSecond !=
                     static_cast<i32>(this->completion.timer) / 60)
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_TIMEOUT, 0);
        }

        if (this->completion.timer <= 0)
        {
            PhotoEnemyManagerView::RestartPhotoTargetEcls(g_PhotoEnemyManager);
        }
    }

    this->stageTimer++;
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

ChainCallbackResult PhotoGameTask::DrawHud()
{
    PhotoGameTaskDrawHudLocals locals;

    if (this->gameplayLoadActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    if (g_PhotoStageState->firstCaptureFrame == 0)
    {
        locals.alpha = 0xff;
        if (g_RuntimePlayerOwner->playerPosition.y < 64.0f)
        {
            locals.alpha = 0x40;
        }
        else if (g_RuntimePlayerOwner->playerPosition.y < 128.0f)
        {
            locals.alpha =
                ((u32)(g_RuntimePlayerOwner->playerPosition.y - 64.0f) * 0xbf >> 6) +
                0x40;
        }

        g_AsciiManager.color.color = locals.alpha << 24 | 0xffffff;
        g_AsciiManager.AddGuiFormatText(
            ((locals.highScorePosition.x = 128.0f),
             (locals.highScorePosition.y = 19.0f),
             (locals.highScorePosition.z = 0.0f),
             &locals.highScorePosition),
            "HiScore %.7d",
            g_ResultSaveData->scoreEntries[g_ActivePhotoGameTask->bestShotIndex].score >
                    this->score
                ? g_ResultSaveData->scoreEntries[g_ActivePhotoGameTask->bestShotIndex].score
                : this->score);
        locals.scorePosition.x = 128.0f;
        locals.scorePosition.y = 32.0f;
        locals.scorePosition.z = 0.0f;
        g_AsciiManager.AddGuiFormatText(
            &locals.scorePosition,
            "  Score %.7d",
            this->score);

        g_AsciiManager.color.color = locals.alpha << 24 | 0xdfefff;
        locals.photoLimit =
            g_RuntimePlayerOwner->camera.photoLimit;
        locals.photoIndex =
            g_RuntimePlayerOwner->camera.photoIndex;
        locals.photoCountPosition.x = 409.0f;
        locals.photoCountPosition.y = 19.0f;
        locals.photoCountPosition.z = 0.0f;
        g_AsciiManager.AddGuiFormatText(
            &locals.photoCountPosition,
            "Photo %.2d/%.2d",
            locals.photoIndex,
            locals.photoLimit);

        if (g_SelectedScene->group != 10)
        {
            locals.scenePosition.x = 472.0f;
            locals.scenePosition.y = 32.0f;
            locals.scenePosition.z = 0.0f;
            g_AsciiManager.AddGuiFormatText(
                &locals.scenePosition,
                "%2d-%d",
                g_SelectedScene->group + 1,
                g_SelectedScene->scene + 1);
        }
        else
        {
            locals.extraScenePosition.x = 472.0f;
            locals.extraScenePosition.y = 32.0f;
            locals.extraScenePosition.z = 0.0f;
            g_AsciiManager.AddGuiFormatText(
                &locals.extraScenePosition,
                "EX-%d",
                g_SelectedScene->scene + 1);
        }
        g_AsciiManager.color.color = 0xffffffff;
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

PhotoGameTask *PhotoGameTask::Create(ReplayManagerMode replayMode)
{
    struct
    {
        PhotoGameTask *task;
        ChainElem *elem;
    } locals;

    locals.task = new PhotoGameTask();
    g_ActivePhotoGameTask = locals.task;
    locals.task->replayMode = replayMode;
    locals.task->gameplayLoadActive = 1;

    locals.elem = g_Chain.CreateElem(PhotoGameTask::OnUpdate);
    locals.elem->arg = locals.task;
    g_Chain.AddToCalcChain(locals.elem, 6);
    locals.task->calcChain = locals.elem;

    locals.elem = g_Chain.CreateElem(PhotoGameTask::OnDraw);
    locals.elem->arg = locals.task;
    g_Chain.AddToDrawChain(locals.elem, 2);
    locals.task->drawChain = locals.elem;

    g_Supervisor.StartReplayScan(PhotoGameTask::Load, NULL);
    return locals.task;
}

void PhotoGameTask::Destroy()
{
    PhotoGameTask *task = this;
    if (task != NULL)
    {
        delete task;
        task = NULL;
    }
}

void __fastcall PhotoGameTask::Load(void *argument)
{
    PhotoGameTask *task = g_ActivePhotoGameTask;
    task->gameplayLoadActive = 1;

    while (g_AnmManager->captureSurfaceIdx >= 0 ||
           g_AnmManager->captureAnmIdx >= 0)
    {
        if (g_Supervisor.flags.receivedCloseMsg != 0)
        {
            goto failure;
        }
        Sleep(1);
    }

    if (task->InitializeSubsystems() != ZUN_SUCCESS)
    {
        goto failure;
    }

    while (g_SoundPlayer.commandQueue[0].opcode != SOUNDPLAYER_COMMAND_NONE)
    {
        Sleep(16);
    }

    if (g_Supervisor.flags.resultRestartActive == 0)
    {
        if (g_Supervisor.flags.restartPhotoGame == 0)
        {
            task->flags = task->flags | 0x100;
        }
        else
        {
            g_Supervisor.flags.restartPhotoGame = 0;
            g_Supervisor.PlayMusic(0, 0);
        }
    }

    g_Supervisor.HideLoadingVms();
    task->gameplayLoadActive = 0;
    g_Supervisor.flags.resultRestartActive = 0;
    WriteWorkerSignal(g_Supervisor.replayScanWorker.active, 0);
    WriteWorkerSignal(g_Supervisor.replayScanWorker.exitSignal, 1);
    return;

failure:
    task->gameplayLoadFailed = 1;
    g_Supervisor.BeginLoadingCompletion();
    WriteWorkerSignal(g_Supervisor.replayScanWorker.active, 0);
    WriteWorkerSignal(g_Supervisor.replayScanWorker.exitSignal, 1);
}

ChainCallbackResult __fastcall PhotoGameTask::OnUpdate(void *argument)
{
    return static_cast<PhotoGameTask *>(argument)->Update();
}

ChainCallbackResult __fastcall PhotoGameTask::OnDraw(void *argument)
{
    return static_cast<PhotoGameTask *>(argument)->DrawHud();
}

i32 PhotoGameTask::InitializeSubsystems()
{
    char bestShotPath[0x108];

    this->runtimeConfig = g_Supervisor.config;
    this->replay = ReplayManager::Create(
        this->replayMode, g_SelectedReplayPath);
    if (this->replay == NULL)
    {
        return ZUN_ERROR;
    }

    this->bestShotIndex = g_SelectedScene->scoreEntryIndex;
    utils::DebugPrint(
        "Start %d-%d\n",
        g_SelectedScene->group + 1,
        g_SelectedScene->scene + 1);

    if (g_SelectedScene->group != 10)
    {
        sprintf(
            bestShotPath,
            "bestshot/bs_%.2d_%d.dat",
            g_SelectedScene->group + 1,
            g_SelectedScene->scene + 1);
    }
    else
    {
        sprintf(
            bestShotPath,
            "bestshot/bs_ex_%d.dat",
            g_SelectedScene->scene + 1);
    }

    if (!FileSystem::CheckIfFileAlreadyExists(bestShotPath))
    {
        g_ResultSaveData->scoreEntries[this->bestShotIndex].captureTime = 0;
        g_ResultSaveData->scoreEntries[this->bestShotIndex].detailScore = 0;
    }

    this->background = Background::Create();
    if (this->background == NULL)
    {
        return ZUN_ERROR;
    }
    this->front = PhotoFrontManager::Create();
    if (this->front == NULL)
    {
        return ZUN_ERROR;
    }
    this->bullets = PhotoBulletManagerView::Create();
    if (this->bullets == NULL)
    {
        return ZUN_ERROR;
    }
    this->photoOverlay = PhotoStageStateView::Create();
    if (this->photoOverlay == NULL)
    {
        return ZUN_ERROR;
    }
    this->player = PhotoGameUpdateView::Create();
    if (this->player == NULL)
    {
        return ZUN_ERROR;
    }
    this->enemies = PhotoEnemyManagerView::Create();
    if (this->enemies == NULL)
    {
        return ZUN_ERROR;
    }
    this->items = PhotoItemManagerView::Create();
    if (this->items == NULL)
    {
        return ZUN_ERROR;
    }
    this->pause = ResultScreen::Create();
    if (this->pause == NULL)
    {
        return ZUN_ERROR;
    }
    this->lasers = PhotoEffectManager::Create();
    if (this->lasers == NULL)
    {
        return ZUN_ERROR;
    }

    if (g_Supervisor.flags.resultRestartActive == 0 &&
        g_ReplayUsesArchive == REPLAY_PLAYBACK_SOURCE_LOOSE_FILE)
    {
        g_Supervisor.LoadMusic(
            0, g_SelectedScene->musicPath);
    }
    g_Supervisor.lagDenominator = g_Supervisor.lagNumerator = 0.0;
    return ZUN_SUCCESS;
}

PhotoGameTask::~PhotoGameTask()
{
    utils::DebugPrint("shitdown GameTaskInf\n");
    Background::Destroy(this->background);
    this->front->Destroy();
    this->bullets->Destroy();
    this->player->Destroy();
    ReplayManager::Destroy(this->replay);
    this->enemies->Destroy();
    this->photoOverlay->Destroy();
    this->items->Destroy();
    this->pause->Destroy();
    this->lasers->Destroy();
    if (g_PhotoCardInfo != NULL)
    {
        g_PhotoCardInfo->Destroy();
    }
    g_Chain.Cut(this->calcChain);
    g_Chain.Cut(this->drawChain);
    g_ActivePhotoGameTask = NULL;

    if (g_Supervisor.flags.resultRestartActive == 0 &&
        g_ReplayUsesArchive == REPLAY_PLAYBACK_SOURCE_LOOSE_FILE)
    {
        g_Supervisor.StopAudio();
    }
    if (g_Supervisor.flags.resultRestartActive != 0)
    {
        g_Supervisor.backbufferClearColor = 0;
    }
    else
    {
        g_Supervisor.backbufferClearColor = 0xff000000;
    }
}

} // namespace th095
