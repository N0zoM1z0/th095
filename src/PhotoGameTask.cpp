#include "AnmManager.hpp"
#include "SceneData.hpp"
#include "AnmVmId.hpp"
#include "AsciiManager.hpp"
#include "Background.hpp"
#include "ControllerInputSlot.hpp"
#include "ZunColor.hpp"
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







#define PHOTO_HUD_LEFT_X 128.0f
#define PHOTO_HUD_PHOTO_X 409.0f
#define PHOTO_HUD_SCENE_X 472.0f
#define PHOTO_HUD_FIRST_ROW_Y 19.0f
#define PHOTO_HUD_SECOND_ROW_Y 32.0f
#define PHOTO_HUD_PHOTO_COUNT_COLOR 0xdfefff

enum
{
    PHOTO_FRAMES_PER_SECOND = 60,
    // The countdown beeps during these final seconds.
    PHOTO_TIMEOUT_WARNING_SECONDS = 10,
    PHOTO_TIMEOUT_URGENT_SECONDS = 5,
    PHOTO_SOUND_QUEUE_POLL_MILLISECONDS = 16,
};

typedef char PhotoRuntimeConfigSizeIsC8[
    (sizeof(GameConfiguration) == 0xc8) ? 1 : -1];

PhotoGameTask::PhotoGameTask()
{
    utils::DebugPrint("initialize GameTaskInf\n");
    memset(this, 0, sizeof(PhotoGameTask));
}

// Preserve the target's 16-bit mask result before testing it.
static __forceinline u16 ReadPhotoDemoInterrupt(
    const ControllerInputSlot *slot, u16 mask)
{
    return slot->current & mask;
}

ChainCallbackResult PhotoGameTask::Update()
{
    FrontEndController *frontEnd;
    FrontEndController *closingFrontEnd;
    i32 oldSecond;
    i32 n;
    i32 i;

    if (this->gameplayLoadFailed != 0)
    {
        g_Supervisor.StopReplayScan();
        g_Supervisor.requestedSceneState = SUPERVISOR_STATE_ERROR;
        if (g_ActiveMenuController != NULL)
        {
            closingFrontEnd = g_ActiveMenuController;
            closingFrontEnd->transitionReady = 1;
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
        frontEnd = g_ActiveMenuController;
        frontEnd->transitionReady = 1;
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
            for (i = 0;
                 photoLimit = g_PhotoPlayer->camera.photoLimit,
                 i < photoLimit;
                 i++)
            {
                AnmManager::ExecuteScript(
                    g_PhotoStage->capturedPhotoVms[i].GetVm());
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
        for (n = 0;
             photoLimit = g_PhotoPlayer->camera.photoLimit,
             n < photoLimit;
             n++)
        {
            AnmManager::ExecuteScript(
                g_PhotoStage->capturedPhotoVms[n].GetVm());
        }
        return CHAIN_CALLBACK_RESULT_BREAK;
    }

    if (this->completion.timer > 0)
    {
        oldSecond =
            static_cast<i32>(this->completion.timer) / PHOTO_FRAMES_PER_SECOND;
        this->completion.timer--;
        if (static_cast<i32>(this->completion.timer) / PHOTO_FRAMES_PER_SECOND <=
                PHOTO_TIMEOUT_URGENT_SECONDS &&
            oldSecond !=
                static_cast<i32>(this->completion.timer) / PHOTO_FRAMES_PER_SECOND)
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_TIMEOUT_URGENT, 0);
        }
        else if (static_cast<i32>(this->completion.timer) / PHOTO_FRAMES_PER_SECOND <=
                     PHOTO_TIMEOUT_WARNING_SECONDS &&
                 oldSecond !=
                     static_cast<i32>(this->completion.timer) / PHOTO_FRAMES_PER_SECOND)
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_TIMEOUT, 0);
        }

        if (this->completion.timer <= 0)
        {
            PhotoEnemyManager::RestartPhotoTargetEcls(g_PhotoEnemyManager);
        }
    }

    this->stageTimer++;
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

ChainCallbackResult PhotoGameTask::DrawHud()
{
    i32 photoIndex;
    i32 photoCapacity;
    Float3 extraScenePosition;
    Float3 levelPosition;
    Float3 photoAt;
    Float3 scorePosition;
    Float3 recordPosition;
    u32 hudOpacity;

    if (this->gameplayLoadActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    if (g_PhotoStage->firstCaptureFrame == 0)
    {
        hudOpacity = PHOTO_HUD_OPAQUE_ALPHA;
        if (g_PhotoPlayer->playerPosition.y < PHOTO_HUD_DIMMED_Y)
        {
            hudOpacity = PHOTO_HUD_DIMMED_ALPHA;
        }
        else if (g_PhotoPlayer->playerPosition.y < PHOTO_HUD_OPAQUE_Y)
        {
            hudOpacity =
                ((u32)(g_PhotoPlayer->playerPosition.y - PHOTO_HUD_DIMMED_Y) *
                     (PHOTO_HUD_OPAQUE_ALPHA - PHOTO_HUD_DIMMED_ALPHA) >>
                 PHOTO_HUD_FADE_SHIFT) +
                PHOTO_HUD_DIMMED_ALPHA;
        }

        g_AsciiManager.color.color = hudOpacity << 24 | COLOR_TEXT_WHITE;
        g_AsciiManager.AddGuiFormatText(
            ((recordPosition.x = PHOTO_HUD_LEFT_X),
             (recordPosition.y = PHOTO_HUD_FIRST_ROW_Y),
             (recordPosition.z = 0.0f),
             &recordPosition),
            "HiScore %.7d",
            g_ResultSaveData->scoreEntries[g_ActivePhotoGameTask->bestShotIndex].score >
                    this->score
                ? g_ResultSaveData->scoreEntries[g_ActivePhotoGameTask->bestShotIndex].score
                : this->score);
        scorePosition.x = PHOTO_HUD_LEFT_X;
        scorePosition.y = PHOTO_HUD_SECOND_ROW_Y;
        scorePosition.z = 0.0f;
        g_AsciiManager.AddGuiFormatText(
            &scorePosition,
            "  Score %.7d",
            this->score);

        g_AsciiManager.color.color = hudOpacity << 24 | PHOTO_HUD_PHOTO_COUNT_COLOR;
        photoCapacity =
            g_PhotoPlayer->camera.photoLimit;
        photoIndex =
            g_PhotoPlayer->camera.photoIndex;
        photoAt.x = PHOTO_HUD_PHOTO_X;
        photoAt.y = PHOTO_HUD_FIRST_ROW_Y;
        photoAt.z = 0.0f;
        g_AsciiManager.AddGuiFormatText(
            &photoAt,
            "Photo %.2d/%.2d",
            photoIndex,
            photoCapacity);

        if (g_SelectedScene->group != SCENE_EXTRA_GROUP)
        {
            levelPosition.x = PHOTO_HUD_SCENE_X;
            levelPosition.y = PHOTO_HUD_SECOND_ROW_Y;
            levelPosition.z = 0.0f;
            g_AsciiManager.AddGuiFormatText(
                &levelPosition,
                "%2d-%d",
                g_SelectedScene->group + 1,
                g_SelectedScene->scene + 1);
        }
        else
        {
            extraScenePosition.x = PHOTO_HUD_SCENE_X;
            extraScenePosition.y = PHOTO_HUD_SECOND_ROW_Y;
            extraScenePosition.z = 0.0f;
            g_AsciiManager.AddGuiFormatText(
                &extraScenePosition,
                "EX-%d",
                g_SelectedScene->scene + 1);
        }
        g_AsciiManager.color.color = COLOR_WHITE;
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

PhotoGameTask *PhotoGameTask::Create(ReplayManagerMode replayMode)
{
    PhotoGameTask *task;
    ChainElem *elem;

    task = new PhotoGameTask();
    g_ActivePhotoGameTask = task;
    task->replayMode = replayMode;
    task->gameplayLoadActive = 1;

    elem = g_Chain.CreateElem(PhotoGameTask::OnUpdate);
    elem->arg = task;
    g_Chain.AddToCalcChain(elem, CHAIN_CALC_PHOTO_GAME_TASK);
    task->calcChain = elem;

    elem = g_Chain.CreateElem(PhotoGameTask::OnDraw);
    elem->arg = task;
    g_Chain.AddToDrawChain(elem, CHAIN_DRAW_PHOTO_GAME_TASK);
    task->drawChain = elem;

    g_Supervisor.StartReplayScan(PhotoGameTask::Load, NULL);
    return task;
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
        Sleep(PHOTO_SOUND_QUEUE_POLL_MILLISECONDS);
    }

    if (g_Supervisor.flags.resultRestartActive == 0)
    {
        if (g_Supervisor.flags.restartPhotoGame == 0)
        {
            task->unknownFlag8 = 1;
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

    if (g_SelectedScene->group != SCENE_EXTRA_GROUP)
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
        g_ResultSaveData->scoreEntries[this->bestShotIndex].scoreBreakdown.finalScore = 0;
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
    this->bullets = PhotoBulletManager::Create();
    if (this->bullets == NULL)
    {
        return ZUN_ERROR;
    }
    this->photoOverlay = PhotoStage::Create();
    if (this->photoOverlay == NULL)
    {
        return ZUN_ERROR;
    }
    this->player = PhotoPlayer::Create();
    if (this->player == NULL)
    {
        return ZUN_ERROR;
    }
    this->enemies = PhotoEnemyManager::Create();
    if (this->enemies == NULL)
    {
        return ZUN_ERROR;
    }
    this->items = PhotoItemManager::Create();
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
        g_Supervisor.backbufferClearColor = COLOR_BLACK;
    }
}

} // namespace th095
