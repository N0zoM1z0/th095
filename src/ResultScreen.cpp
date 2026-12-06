#include "ResultScreen.hpp"
#include "ResultScreenAnm.hpp"
#include "PhotoAnmScript.hpp"
#include "TextAnmScript.hpp"
#include "FileOpenSource.hpp"
#include "AnmResourceSlot.hpp"
#include "ResultScreenState.hpp"
#include "FrontEndLocalTime.hpp"
#include "ControllerInputSlot.hpp"
#include "SceneData.hpp"
#include "SoundPlayer.hpp"
#include "ZunMath.hpp"
#include "SupervisorRuntime.hpp"
#include "AsciiManager.hpp"
#include "PhotoGamePlayer.hpp"
#include "PhotoStage.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoGameTask.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

namespace th095
{

// A choice index only has meaning in its current result menu. The cursor
// also holds replay-slot and Best Shot indices, which are separate domains.
enum ResultPauseChoice
{
    RESULT_PAUSE_RESUME = 0,
    RESULT_PAUSE_RESTART = 1,
    RESULT_PAUSE_FRONT_END = 2,
    RESULT_PAUSE_CHOICE_COUNT,
};

enum ResultDeathChoice
{
    RESULT_DEATH_RESTART = 0,
    RESULT_DEATH_FRONT_END = 1,
    RESULT_DEATH_SAVE_REPLAY = 2,
    RESULT_DEATH_CHOICE_COUNT,
};

enum ResultPhotoChoice
{
    RESULT_PHOTO_RESTART = 0,
    RESULT_PHOTO_NEXT_SCENE = 1,
    RESULT_PHOTO_FRONT_END = 2,
    RESULT_PHOTO_SAVE_REPLAY = 3,
    RESULT_PHOTO_CHOICE_COUNT,
};

enum ResultNonRecordChoice
{
    RESULT_NON_RECORD_RESTART = 0,
    RESULT_NON_RECORD_FRONT_END = 1,
    RESULT_NON_RECORD_CHOICE_COUNT,
};

extern f32 g_AnmGameSpeed;
// The constructor publishes the current result screen and the destructor clears it.
DIFFABLE_STATIC(ResultScreen *, g_ResultScreen);

typedef char ResultBestShotRecordCommentAt18[
    (offsetof(ResultBestShotRecord, comment) == 0x18) ? 1 : -1];
typedef char ResultBestShotRecordValidAt68[
    (offsetof(ResultBestShotRecord, valid) == 0x68) ? 1 : -1];
typedef char ResultBestShotRecordComponentsLoadedAt69[
    (offsetof(ResultBestShotRecord, componentsLoaded) == 0x69) ? 1 : -1];
typedef char ResultBestShotRecordPhotoIndexAt6C[
    (offsetof(ResultBestShotRecord, photoIndex) == 0x6c) ? 1 : -1];

// The original initializes all 12 entries to zero and only reads the table.
DIFFABLE_STATIC_ARRAY(i32, 12, g_ResultGroupMap);
extern u8 *__fastcall ReadResultHelpLine(
    char *destination, u8 *source, i32 maxLength);
DIFFABLE_STATIC_ASSIGN(const char *, g_ResultAlphabet) =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ.,:;_@"
    "abcdefghijklmnopqrstuvwxyz+-/*=%"
    "0123456789#!?'\"$(){}[]<>&\\|~^ --";

extern void __fastcall InitializeGameResultScreen(ResultScreen *resultScreen);
extern void __fastcall InitializePhotoResultScreen(ResultScreen *resultScreen);
extern void __fastcall InitializeReplayResultScreen(ResultScreen *resultScreen);
inline u16 GetPressedButtons(u16 buttons)
{
    return g_ControllerInputSlots[0].pressed & buttons;
}

inline u16 IsResultMenuInputPressed(u16 buttons)
{
    return (u16)((GetPressedButtons(buttons) != 0) ||
                 ((g_ControllerInputSlots[0].repeat & buttons) != 0));
}

enum { RESULT_VM_COUNT = sizeof(((ResultScreen *)0)->vms) / sizeof(AnmVm) };

inline AnmVm *GetResultVm(ResultScreen *resultScreen, i32 index)
{
    return &resultScreen->vms[index];
}

struct ResultScreenInitializeLocals
{
    i32 lineIndex;
    u8 *next;
    char line[64];
    long currentLevel;
    size_t fileSize;
};

typedef char ResultScreenInitializeLocalsSizeIs50[
    (sizeof(ResultScreenInitializeLocals) == 0x50) ? 1 : -1];

static __forceinline void FreeResultHelpText(ResultScreen *resultScreen)
{
    if (resultScreen->helpTextBuffer != NULL)
    {
        u8 *helpTextBuffer = resultScreen->helpTextBuffer;
        free(helpTextBuffer);
    }
}

// FUNCTION: TH095 0x004264B0.
ResultScreen::ResultScreen()
    : replayCursor()
{
    utils::DebugPrint("initialize PauseInf\n");
    memset(this, 0, sizeof(ResultScreen));
    g_ResultScreen = this;
}

// FUNCTION: TH095 0x00426880.
ResultScreen::~ResultScreen()
{
    utils::DebugPrint("shutdown PauseInf\n");
    g_Chain.Cut(this->calcChain);
    g_Chain.Cut(this->drawChain);

    for (i32 i = 0; i < REPLAY_NUMBERED_SLOT_COUNT; i++)
    {
        if (this->replays[i] != NULL)
        {
            delete this->replays[i];
            this->replays[i] = NULL;
        }
    }
    FreeResultHelpText(this);
    g_AnmManager->MarkVmsForDeletion(this->anm);
    g_ResultScreen = NULL;
}

// FUNCTION: TH095 0x00426630.
ZunResult ResultScreen::Initialize()
{
    u8 *cursor;
    ResultScreenInitializeLocals locals;

    this->anm = g_AnmManager->PreloadAnm(ANM_RESOURCE_SLOT_PAUSE_AND_RESULTS, "pause.anm");
    if (this->anm == NULL)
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

    this->helpTextBuffer =
        FileSystem::OpenFile(
            "sprt/help.txt", (i32 *)&locals.fileSize, FileSystem::FILE_OPEN_ARCHIVE_ENTRY);
    if (this->helpTextBuffer == NULL)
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

    cursor = this->helpTextBuffer;
    locals.currentLevel = -1;
    locals.lineIndex = 0;
    while ((i32)locals.fileSize > 0)
    {
        locals.next = ReadResultHelpLine(
            locals.line, cursor, sizeof(locals.line));
        locals.fileSize -= locals.next - cursor;
        cursor = locals.next;

        if (locals.line[0] == '#' || locals.line[0] == '\0')
        {
            continue;
        }
        if (locals.line[0] == '\0')
        {
            continue;
        }
        if (strncmp(locals.line, "end", 3) == 0)
        {
            break;
        }
        if (strncmp(locals.line, "level:", 6) == 0)
        {
            locals.currentLevel = atol(locals.line + 6);
            this->sceneCounts[locals.currentLevel]++;
            locals.lineIndex = 0;
            continue;
        }
        if (locals.currentLevel >= 0)
        {
            strcpy(
                reinterpret_cast<char *>(
                    &this->sceneLabels[locals.currentLevel]
                         [this->sceneCounts[locals.currentLevel] - 1]) +
                    locals.lineIndex * 0x2c,
                locals.line);
            locals.lineIndex++;
        }
    }
    this->selectedGroup = g_ResultGroupMap[g_SelectedScene->group];
    return ZUN_SUCCESS;
}

#include "ResultScreenAnmResources.inl"

// FUNCTION: TH095 0x00426A50.
ResultScreen *ResultScreen::Create()
{
    ResultScreen *resultScreen;
    ChainElem *elem;

    resultScreen = new ResultScreen();
    if (resultScreen->Initialize() != ZUN_SUCCESS)
    {
        goto failure;
    }

    elem = g_Chain.CreateElem(ResultScreen::OnUpdate);
    elem->arg = resultScreen;
    g_Chain.AddToCalcChain(elem, CHAIN_CALC_RESULT_SCREEN);
    resultScreen->calcChain = elem;

    elem = g_Chain.CreateElem(ResultScreen::OnDraw);
    elem->arg = resultScreen;
    g_Chain.AddToDrawChain(elem, CHAIN_DRAW_RESULT_SCREEN);
    resultScreen->drawChain = elem;
    return resultScreen;

failure:
    if (resultScreen != NULL)
    {
        delete resultScreen;
        resultScreen = NULL;
    }
    return NULL;
}

// FUNCTION: TH095 0x00426B90.
void ResultScreen::Destroy()
{
    ResultScreen *resultScreen = this;
    if (resultScreen != NULL)
    {
        delete resultScreen;
        resultScreen = NULL;
    }
}

ChainCallbackResult __fastcall ResultScreen::OnUpdate(void *argument)
{
    if (g_ActivePhotoGameTask->gameplayLoadActive)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<ResultScreen *>(argument)->Update();
}

ChainCallbackResult __fastcall ResultScreen::OnDraw(void *argument)
{
    if (g_ActivePhotoGameTask->gameplayLoadActive)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<ResultScreen *>(argument)->Draw();
}

ZunResult ResultScreen::LoadReplays()
{
    char path[0x100];

    for (i32 i = 0; i < REPLAY_NUMBERED_SLOT_COUNT; i++)
    {
        if (this->replays[i] != NULL)
        {
            delete this->replays[i];
            this->replays[i] = NULL;
        }
        sprintf(path, "th95_%.2d.rpy", i + 1);
        this->replays[i] = ReplayManager::Load(path);
    }
    this->replayCursor.Set(0);
    return ZUN_SUCCESS;
}

i32 PhotoStage::FindBestShot()
{
    i32 bestShot;

    bestShot = -1;
    {
        i32 bestScore;
        bestScore = -1;

        for (i32 i = 0; i < PHOTO_STAGE_CAPTURE_SLOT_COUNT; i++)
        {
            if (this->slots[i].score > bestScore)
            {
                bestScore = this->slots[i].score;
                bestShot = i;
            }
        }
    }
    return bestShot;
}

void ResultSaveData::ResetBestShotRecord(i32 index)
{
    if (this->bestShotRecords[index].rawFileData != NULL)
    {
        ZunMemory::Free(
            this->bestShotRecords[index].rawFileData);
    }
    this->bestShotRecords[index].rawFileData = NULL;

    if (this->bestShotRecords[index].pixelData != NULL)
    {
        ZunMemory::Free(
            this->bestShotRecords[index].pixelData);
    }
    this->bestShotRecords[index].pixelData = NULL;
    this->bestShotRecords[index].componentsLoaded = 0;
    this->bestShotRecords[index].valid = 0;
}

#include "ResultScreenCapture.inl"

static __forceinline void InitializeGameReplayCursorPhase(
    ResultScreenReplayCursor *cursor)
{
    u8 compilerStorage[0x90];
    cursor->Set(RESULT_PAUSE_RESUME);
}

void __fastcall InitializeGameResultScreen(ResultScreen *resultScreen)
{
    g_SoundPlayer.PlaySoundByIdx(SOUND_PAUSE, 0);
    resultScreen->state = RESULT_SCREEN_GAME_RESULT_MENU;
    FrontEndResetTimer(&resultScreen->stateTimer);
    resultScreen->savedGameSpeed = g_AnmGameSpeed;
    g_AnmGameSpeed = 1.0f;
    g_ActivePhotoGameTask->resultScreenActive = 1;
    g_ActivePhotoGameTask->resetFpsSample = 1;

    InitializeResultCapturePhase();

    resultScreen->anm->InitializeVm(
        GetResultVm(resultScreen, RESULT_VM_PAUSE_CAPTURE), PAUSE_SCRIPT_PAUSE_CAPTURE);
    resultScreen->anm->InitializeVm(
        GetResultVm(resultScreen, RESULT_VM_PAUSE_TITLE), PAUSE_SCRIPT_PAUSE_TITLE);
    if (g_ActivePhotoGameTask->replayMode == REPLAY_MANAGER_RECORD)
    {
        resultScreen->state = RESULT_SCREEN_GAME_RESULT_MENU;
        resultScreen->anm->InitializeVm(
            GetResultVm(resultScreen, RESULT_VM_PAUSE_RESUME), PAUSE_SCRIPT_PAUSE_RESUME);
        resultScreen->anm->InitializeVm(
            GetResultVm(resultScreen, RESULT_VM_PAUSE_QUIT), PAUSE_SCRIPT_PAUSE_QUIT);
        resultScreen->anm->InitializeVm(
            GetResultVm(resultScreen, RESULT_VM_PAUSE_RETRY), PAUSE_SCRIPT_PAUSE_RETRY);
    }
    else
    {
        resultScreen->state = RESULT_SCREEN_GAME_RESULT_NON_RECORD_MENU;
        resultScreen->anm->InitializeVm(
            GetResultVm(resultScreen, RESULT_VM_PLAYBACK_PAUSE_RESUME), PAUSE_SCRIPT_PLAYBACK_PAUSE_RESUME);
        resultScreen->anm->InitializeVm(
            GetResultVm(resultScreen, RESULT_VM_PLAYBACK_PAUSE_REPLAY), PAUSE_SCRIPT_PLAYBACK_PAUSE_REPLAY);
        resultScreen->anm->InitializeVm(
            GetResultVm(resultScreen, RESULT_VM_PLAYBACK_PAUSE_END), PAUSE_SCRIPT_PLAYBACK_PAUSE_END);
    }

    InitializeGameReplayCursorPhase(&resultScreen->replayCursor);
    resultScreen->replayCursor.count = RESULT_PAUSE_CHOICE_COUNT;
    resultScreen->replayCursor.wraps = 1;
}


static __forceinline void InitializeReplayNormalTailPhase()
{
    u8 compilerStorage[0xa0];
    StoreCurrentTimestamp(&g_ReplayManager->activeInputData->timestamp);
    g_ReplayManager->activeInputData->score =
        g_ActivePhotoGameTask->score;
}

static __forceinline void InitializeReplayExtraTailPhase(
    ResultScreen *resultScreen)
{
    u8 compilerStorage[0x58];
    resultScreen->replayCursor.count = RESULT_NON_RECORD_CHOICE_COUNT;
    // Target 0x00428B1C/0x00428B36 read the same Supervisor::textAnm owner
    // used by the normal replay-label path below.
    g_Supervisor.textAnm->InitializeVm(
        &resultScreen->auxiliaryVms[0], TEXT_ANM_SCRIPT_REPLAY_LABEL_TOP);
    g_Supervisor.textAnm->InitializeVm(
        &resultScreen->auxiliaryVms[1], TEXT_ANM_SCRIPT_REPLAY_LABEL_BOTTOM);
    resultScreen->auxiliaryVms[0].glyphWidth = 0x12;
    resultScreen->auxiliaryVms[0].glyphHeight = 0x12;
    resultScreen->auxiliaryVms[1].glyphWidth = 0x12;
    resultScreen->auxiliaryVms[1].glyphHeight = 0x12;
    g_AnmManager->DrawTextLeft(
        &resultScreen->auxiliaryVms[0],
        0xffe0c0, 0x300000, " ");
    g_AnmManager->DrawTextLeft(
        &resultScreen->auxiliaryVms[1],
        0xffe0c0, 0x300000, " ");
}

void __fastcall InitializeReplayResultScreen(ResultScreen *resultScreen)
{
    FrontEndResetTimer(&resultScreen->stateTimer);
    resultScreen->savedGameSpeed = g_AnmGameSpeed;
    g_AnmGameSpeed = 1.0f;
    g_ActivePhotoGameTask->resultScreenActive = 1;
    g_ActivePhotoGameTask->resetFpsSample = 1;

    InitializeResultCapturePhase();

    resultScreen->anm->InitializeVm(
        GetResultVm(resultScreen, RESULT_VM_FAILED_CAPTURE), PAUSE_SCRIPT_FAILED_CAPTURE);
    resultScreen->anm->InitializeVm(
        GetResultVm(resultScreen, RESULT_VM_FAILED_TITLE), PAUSE_SCRIPT_FAILED_TITLE);
    if (g_ActivePhotoGameTask->replayMode == REPLAY_MANAGER_RECORD)
    {
        resultScreen->state = RESULT_SCREEN_REPLAY_RESULT_MENU;
        resultScreen->anm->InitializeVm(
            GetResultVm(resultScreen, RESULT_VM_FAILED_QUIT), PAUSE_SCRIPT_FAILED_QUIT);
        resultScreen->anm->InitializeVm(
            GetResultVm(resultScreen, RESULT_VM_FAILED_SAVE_REPLAY), PAUSE_SCRIPT_FAILED_SAVE_REPLAY);
        resultScreen->anm->InitializeVm(
            GetResultVm(resultScreen, RESULT_VM_FAILED_RETRY), PAUSE_SCRIPT_FAILED_RETRY);
        resultScreen->replayCursor.Set(RESULT_DEATH_RESTART);
        resultScreen->replayCursor.count = RESULT_DEATH_CHOICE_COUNT;

        // Exact relocations at 0x00428DC0/0x00428DD9 read target
        // 0x004C4AAC, Supervisor::textAnm.  These two VMs render writable
        // replay labels and are not owned by the result-screen ANM.
        g_Supervisor.textAnm->InitializeVm(
            &resultScreen->auxiliaryVms[0], TEXT_ANM_SCRIPT_REPLAY_LABEL_TOP);
        g_Supervisor.textAnm->InitializeVm(
            &resultScreen->auxiliaryVms[1], TEXT_ANM_SCRIPT_REPLAY_LABEL_BOTTOM);
        resultScreen->auxiliaryVms[0].glyphWidth = 0x12;
        resultScreen->auxiliaryVms[0].glyphHeight = 0x12;
        resultScreen->auxiliaryVms[1].glyphWidth = 0x12;
        resultScreen->auxiliaryVms[1].glyphHeight = 0x12;

        // The cursors address bytes, including the low bytes of the RNG fill.
        g_AnmManager->DrawTextLeft(
            &resultScreen->auxiliaryVms[0],
            0xffe0c0, 0x300000,
            resultScreen->sceneLabels[resultScreen->selectedGroup]
                [reinterpret_cast<u8 *>(&g_ResultSaveData->profile.replayLabels)
                    [resultScreen->selectedGroup]].firstLine);
        g_AnmManager->DrawTextLeft(
            &resultScreen->auxiliaryVms[1],
            0xffe0c0, 0x300000,
            resultScreen->sceneLabels[resultScreen->selectedGroup]
                [reinterpret_cast<u8 *>(&g_ResultSaveData->profile.replayLabels)
                    [resultScreen->selectedGroup]].secondLine);

        reinterpret_cast<u8 *>(&g_ResultSaveData->profile.replayLabels)
            [resultScreen->selectedGroup]++;
        if (reinterpret_cast<u8 *>(&g_ResultSaveData->profile.replayLabels)
                [resultScreen->selectedGroup] >=
            resultScreen->sceneCounts[resultScreen->selectedGroup])
        {
            reinterpret_cast<u8 *>(&g_ResultSaveData->profile.replayLabels)
                [resultScreen->selectedGroup] = 0;
        }

        InitializeReplayNormalTailPhase();
    }
    else
    {
        resultScreen->state = RESULT_SCREEN_NON_RECORD_DEATH_MENU;
        resultScreen->anm->InitializeVm(
            GetResultVm(resultScreen, RESULT_VM_PLAYBACK_RESULT_REPLAY), PAUSE_SCRIPT_PLAYBACK_RESULT_REPLAY);
        resultScreen->anm->InitializeVm(
            GetResultVm(resultScreen, RESULT_VM_PLAYBACK_RESULT_END), PAUSE_SCRIPT_PLAYBACK_RESULT_END);
        resultScreen->replayCursor.Set(RESULT_NON_RECORD_FRONT_END);
        InitializeReplayExtraTailPhase(resultScreen);
    }
    resultScreen->replayCursor.wraps = 1;
}

static __forceinline void InitializePhotoDisableCursorPhase(
    ResultScreenReplayCursor *cursor)
{
    cursor->disabledEntries[cursor->disabledEntryCount++] = RESULT_PHOTO_NEXT_SCENE;
}

static __forceinline void InitializePhotoExtraCursorPhase(
    ResultScreenReplayCursor *cursor)
{
    u8 compilerStorage[0x48];
    cursor->Set(RESULT_NON_RECORD_FRONT_END);
}

void __fastcall InitializePhotoResultScreen(ResultScreen *resultScreen)
{
    FrontEndResetTimer(&resultScreen->stateTimer);
    resultScreen->savedGameSpeed = g_AnmGameSpeed;
    g_AnmGameSpeed = 1.0f;
    g_ActivePhotoGameTask->resultScreenActive = 1;
    g_ActivePhotoGameTask->resetFpsSample = 1;

    InitializeResultCapturePhase();

    resultScreen->anm->InitializeVm(
        GetResultVm(resultScreen, RESULT_VM_SUCCESS_CAPTURE), PAUSE_SCRIPT_SUCCESS_CAPTURE);
    resultScreen->anm->InitializeVm(
        GetResultVm(resultScreen, RESULT_VM_SUCCESS_TITLE), PAUSE_SCRIPT_SUCCESS_TITLE);
    if (g_ActivePhotoGameTask->replayMode == REPLAY_MANAGER_RECORD)
    {
        resultScreen->state = RESULT_SCREEN_PHOTO_RESULT_MENU;
        resultScreen->anm->InitializeVm(
            GetResultVm(resultScreen, RESULT_VM_SUCCESS_RETURN), PAUSE_SCRIPT_SUCCESS_RETURN);
        resultScreen->anm->InitializeVm(
            GetResultVm(resultScreen, RESULT_VM_SUCCESS_SAVE_REPLAY), PAUSE_SCRIPT_SUCCESS_SAVE_REPLAY);
        resultScreen->anm->InitializeVm(
            GetResultVm(resultScreen, RESULT_VM_SUCCESS_RETRY), PAUSE_SCRIPT_SUCCESS_RETRY);
        resultScreen->anm->InitializeVm(
            GetResultVm(resultScreen, RESULT_VM_SUCCESS_NEXT_SCENE), PAUSE_SCRIPT_SUCCESS_NEXT_SCENE);
        resultScreen->replayCursor.Set(RESULT_PHOTO_FRONT_END);
        resultScreen->replayCursor.count = RESULT_PHOTO_CHOICE_COUNT;

        if (g_SelectedScene->scene >=
            g_SceneGroupCounts[g_SelectedScene->group] - 1)
        {
            InitializePhotoDisableCursorPhase(&resultScreen->replayCursor);
            resultScreen->vms[RESULT_VM_SUCCESS_NEXT_SCENE].color1.color = 0x80000000;
        }

        SceneScoreRecord *scoreEntry =
            &g_ResultSaveData
                 ->scoreEntries[g_ActivePhotoGameTask->bestShotIndex];
        scoreEntry->recordHeader.magic = SCENE_SCORE_RECORD_MAGIC;
        scoreEntry->recordHeader.version = SCENE_SCORE_RECORD_VERSION;
        scoreEntry->recordHeader.size = sizeof(SceneScoreRecord);
        scoreEntry->index = g_ActivePhotoGameTask->bestShotIndex;
        scoreEntry->flagBits.captured = 1;
        if (scoreEntry->score < g_ActivePhotoGameTask->score)
        {
            scoreEntry->score = g_ActivePhotoGameTask->score;
            scoreEntry->highScoreSlowRate =
                100.0f -
                (f32)(g_Supervisor.lagNumerator / g_Supervisor.lagDenominator) * 100.0f;
        }
    }
    else
    {
        resultScreen->state = RESULT_SCREEN_NON_RECORD_PHOTO_MENU;
        resultScreen->anm->InitializeVm(
            GetResultVm(resultScreen, RESULT_VM_PLAYBACK_RESULT_REPLAY), PAUSE_SCRIPT_PLAYBACK_RESULT_REPLAY);
        resultScreen->anm->InitializeVm(
            GetResultVm(resultScreen, RESULT_VM_PLAYBACK_RESULT_END), PAUSE_SCRIPT_PLAYBACK_RESULT_END);
        InitializePhotoExtraCursorPhase(&resultScreen->replayCursor);
        resultScreen->replayCursor.count = RESULT_NON_RECORD_CHOICE_COUNT;
    }
    resultScreen->replayCursor.wraps = 1;
    resultScreen->PrepareBestShot();
    StoreCurrentTimestamp(&g_ReplayManager->activeInputData->timestamp);
    g_ReplayManager->activeInputData->score =
        g_ActivePhotoGameTask->score;
}

static __forceinline void PrepareBestShotCursorSetPhase(
    ResultScreenReplayCursor *cursor, i32 bestShot)
{
    u8 compilerStorage[0x38];
    cursor->Set(bestShot);
}

void ResultScreen::PrepareBestShot()
{
    i32 bestShot = g_PhotoStage->FindBestShot();
    if (bestShot >= 0)
    {
        g_PhotoStage->anm->InitializeVm(
            &this->photoVm,
            bestShot * PHOTO_ANM_CAPTURE_DISPLAY_SCRIPT_STRIDE + PHOTO_ANM_CAPTURE_RESULT_SCRIPT_OFFSET);

        AnmVm *vm = &this->photoVm;
        vm->spriteSize.x = vm->loadedSprite->uvEnd.x * 256.0f;
        vm->spriteSize.y = vm->loadedSprite->uvEnd.y * 256.0f;

        g_PhotoStage->capturedPhotoVms[bestShot].SetInterrupt(PHOTO_CAPTURE_DISPLAY_PULSE);
        PrepareBestShotCursorSetPhase(&this->photoCursor, bestShot);

        if (bestShot < ReadResultPhotoLimit(&g_PhotoPlayer->camera))
        {
            this->photoCursor.count =
                ReadResultPhotoLimit(&g_PhotoPlayer->camera);
            this->photoCursor.wraps = 1;
            for (i32 i = 0;
                 i < ReadResultPhotoLimit(&g_PhotoPlayer->camera);
                 i++)
            {
                g_PhotoStage->capturedPhotoVms[i].GetVm()->bypassPhotoGameSuppression = true;
            }
        }
    }
}

static __forceinline void ResultPhotoInterruptPreviousPhase(
    ResultScreen *resultScreen)
{
    u8 compilerStorage[0x24];
    g_PhotoStage->capturedPhotoVms[resultScreen->photoCursor.GetPrevious()].SetInterrupt(PHOTO_CAPTURE_DISPLAY_RESTORE);
}

static __forceinline void ResultPhotoInterruptCurrentPhase(i32 photoIndex)
{
    u8 compilerStorage[8];
    g_PhotoStage->capturedPhotoVms[photoIndex].SetInterrupt(PHOTO_CAPTURE_DISPLAY_PULSE);
}

void __fastcall UpdatePhotoResultScreen(ResultScreen *resultScreen)
{
    i32 direction;
    AnmVm *vm;

    direction = 0;
    if (resultScreen->photoCursor.GetCurrent() <
        ReadResultPhotoLimit(&g_PhotoPlayer->camera))
    {
        resultScreen->photoCursor.SaveCurrent();
        if (IsResultMenuInputPressed(TH_BUTTON_LEFT))
        {
            resultScreen->photoCursor.Move(-1);
            direction = -1;
        }
        if (IsResultMenuInputPressed(TH_BUTTON_RIGHT))
        {
            resultScreen->photoCursor.Move(1);
            direction = 1;
        }

        if (resultScreen->photoCursor.HasChanged())
        {
            i32 photoIndex = resultScreen->photoCursor.GetCurrent();
            resultScreen->photoTransitionVm = resultScreen->photoVm;
            // Each horizontal label pair is ordered left, then right.
            resultScreen->photoTransitionVm.SetInterrupt((direction <= 0) + static_cast<i32>(PHOTO_RESULT_PREVIEW_EXIT_LEFT));
            g_PhotoStage->anm->InitializeVm(
                &resultScreen->photoVm,
                photoIndex * PHOTO_ANM_CAPTURE_DISPLAY_SCRIPT_STRIDE + PHOTO_ANM_CAPTURE_RESULT_SCRIPT_OFFSET);
            resultScreen->photoVm.SetInterrupt((direction > 0) + static_cast<i32>(PHOTO_RESULT_PREVIEW_ENTER_FROM_LEFT));

            vm = &resultScreen->photoVm;
            vm->spriteSize.x = vm->loadedSprite->uvEnd.x * 256.0f;
            vm->spriteSize.y = vm->loadedSprite->uvEnd.y * 256.0f;

            ResultPhotoInterruptPreviousPhase(resultScreen);
            ResultPhotoInterruptCurrentPhase(photoIndex);
            g_SoundPlayer.PlaySoundByIdx(SOUND_MOVE_MENU, 0);
        }
    }

    if (GetPressedButtons(TH_BUTTON_S) != 0)
    {
        i32 photoIndex = resultScreen->photoCursor.GetCurrent();

        g_ResultSaveData
            ->scoreEntries[g_ActivePhotoGameTask->bestShotIndex]
            .scoreBreakdown =
            g_PhotoStage->slots[photoIndex].scoreBreakdown;
        g_ResultSaveData->ResetBestShotRecord(
            g_ActivePhotoGameTask->bestShotIndex);

        g_ResultSaveData
            ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
            .valid = 1;
        g_ResultSaveData
            ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
            .magic = RESULT_BEST_SHOT_FILE_MAGIC;
        g_ResultSaveData
            ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
            .width = static_cast<u16>(g_PhotoStage->slots[photoIndex].width);
        g_ResultSaveData
            ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
            .height = static_cast<u16>(g_PhotoStage->slots[photoIndex].height);
        g_ResultSaveData
            ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
            .score = g_PhotoStage->slots[photoIndex].score;
        g_ResultSaveData
            ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
            .group = (u16)(g_SelectedScene->group + 1);
        g_ResultSaveData
            ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
            .scene = (u16)(g_SelectedScene->scene + 1);
        g_ResultSaveData
            ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
            .payloadFormat =
            RESULT_BEST_SHOT_PAYLOAD_COMMENT_AND_COMPRESSED_PIXELS;
        g_ResultSaveData
            ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
            .writerGameVersion = RESULT_BEST_SHOT_WRITER_GAME_VERSION_102A;
        g_ResultSaveData
            ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
            .bytesPerPixel =
            (u8)((g_PhotoStage->anm->textures[photoIndex].bytesPerPixel == 4) +
                 RESULT_BEST_SHOT_A4R4G4B4_BYTES);
        g_ResultSaveData
            ->scoreEntries[g_ActivePhotoGameTask->bestShotIndex]
            .bestShotSlowRate = g_PhotoStage->slots[photoIndex].slowRate;
        g_ResultSaveData
            ->scoreEntries[g_ActivePhotoGameTask->bestShotIndex]
            .captureTime = g_PhotoStage->slots[photoIndex].timestamp;
        strcpy(
            g_ResultSaveData
                ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
                .comment,
            g_PhotoStage->slots[photoIndex].comment);
        g_ResultSaveData
            ->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex]
            .photoIndex = photoIndex;

        g_ResultSaveData->WriteBestShotData();
        g_SoundPlayer.PlaySoundByIdx(SOUND_TAKE_PHOTO, 0);
        resultScreen->notificationTimer = 120;
    }
}

#include "ResultScreenReplayCursor.inl"

i32 ResultScreen::UpdateCursor(i32 firstVm)
{
    // The menu scripts brighten on label 2 and dim on the next label, 3.
    if (this->stateTimer < 10)
    {
        return 1;
    }
    if (this->stateTimer == 10)
    {
        for (i32 i = 0; i < this->replayCursor.GetCount(); i++)
        {
            this->vms[firstVm + i].SetInterrupt(
                (i != this->replayCursor.GetCurrent()) + static_cast<i32>(PAUSE_INTERRUPT_SELECT));
        }
    }

    this->replayCursor.SaveCurrent();
    if (IsResultMenuInputPressed(TH_BUTTON_UP))
    {
        this->replayCursor.Move(-1);
    }
    if (IsResultMenuInputPressed(TH_BUTTON_DOWN))
    {
        this->replayCursor.Move(1);
    }

    if (this->replayCursor.HasChanged())
    {
        for (i32 i = 0; i < this->replayCursor.GetCount(); i++)
        {
            this->vms[firstVm + i].SetInterrupt(
                (i != this->replayCursor.GetCurrent()) + static_cast<i32>(PAUSE_INTERRUPT_SELECT));
        }
        g_SoundPlayer.PlaySoundByIdx(SOUND_MOVE_MENU, 0);
    }
    return 0;
}

static __forceinline void ResultUpdatePhotoSetStatePhase(
    ResultScreen *resultScreen, i32 value)
{
    u8 compilerStorage[0xb0];
    resultScreen->state = value;
    FrontEndResetTimer(&resultScreen->stateTimer);
}

static __forceinline void ResultUpdateReplayDisablePhase(
    ResultScreenReplayCursor *cursor, i32 value)
{
    u8 compilerStorage[0xdc];
    cursor->Disable(value);
}

static __forceinline void ResultUpdateInterruptFirstPhase(ResultScreen *resultScreen)
{
    for (i32 index = 0; index < RESULT_VM_COUNT; index++)
    {
        resultScreen->vms[index].SetInterrupt(PAUSE_INTERRUPT_FADE_OUT);
    }
}

ChainCallbackResult ResultScreen::Update()
{
    char path[0x100];

    switch (this->state)
    {
    case RESULT_SCREEN_INACTIVE:
        if (GetPressedButtons(TH_BUTTON_MENU) != 0)
        {
            InitializeGameResultScreen(this);
            break;
        }
        else if (g_ActivePhotoGameTask->playerDeathTransitionComplete != 0)
        {
            InitializeReplayResultScreen(this);
            break;
        }
        else if (g_ActivePhotoGameTask->photoLimitTransitionComplete != 0)
        {
            InitializePhotoResultScreen(this);
            break;
        }
        break;

    case RESULT_SCREEN_GAME_RESULT_MENU:
        if (this->UpdateCursor(RESULT_VM_PAUSE_RESUME) != 0)
        {
            break;
        }
        if (GetPressedButtons(TH_BUTTON_MENU) != 0)
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_BACK, 0);
            this->state = RESULT_SCREEN_GAME_RESULT_EXIT;
            this->replayCursor.Set(RESULT_PAUSE_RESUME);
            FrontEndResetTimer(&this->stateTimer);
            ResultUpdateInterruptFirstPhase(this);
            this->photoVm.SetInterrupt(PHOTO_RESULT_PREVIEW_DISMISS);
            break;
        }
        else if (GetPressedButtons(TH_BUTTON_MENU_CONFIRM) != 0)
        {
            this->SetState(RESULT_SCREEN_GAME_RESULT_EXIT);
            switch (this->replayCursor.GetCurrent())
            {
            case RESULT_PAUSE_RESUME:
                ResultUpdateInterruptFirstPhase(this);
                this->photoVm.SetInterrupt(PHOTO_RESULT_PREVIEW_DISMISS);
                g_SoundPlayer.PlaySoundByIdx(SOUND_BACK, 0);
                break;
            case RESULT_PAUSE_RESTART:
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                break;
            case RESULT_PAUSE_FRONT_END:
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                break;
            }
        }
        break;

    case RESULT_SCREEN_GAME_RESULT_EXIT:
        if (this->stateTimer >= 8)
        {
            g_AnmGameSpeed = this->savedGameSpeed;
            this->state = RESULT_SCREEN_INACTIVE;
            switch (this->replayCursor.GetCurrent())
            {
            case RESULT_PAUSE_RESUME:
                g_ActivePhotoGameTask->resultScreenActive = 0;
                break;
            case RESULT_PAUSE_RESTART:
                g_AnmGameSpeed = 1.0f;
                g_Supervisor.requestedSceneState = SUPERVISOR_STATE_RESTART_PHOTO_GAME;
                break;
            case RESULT_PAUSE_FRONT_END:
                g_AnmGameSpeed = 1.0f;
                g_Supervisor.requestedSceneState = SUPERVISOR_STATE_FRONT_END;
                break;
            }
            g_ResultSaveData->WriteBestShotData();
            g_ActivePhotoGameTask->resetFpsSample = 1;
        }
        break;

    case RESULT_SCREEN_GAME_RESULT_NON_RECORD_MENU:
        if (this->UpdateCursor(RESULT_VM_PLAYBACK_PAUSE_RESUME) != 0)
        {
            break;
        }
        if (GetPressedButtons(TH_BUTTON_MENU) != 0)
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_BACK, 0);
            this->state = RESULT_SCREEN_GAME_RESULT_NON_RECORD_EXIT;
            this->replayCursor.Set(RESULT_PAUSE_RESUME);
            FrontEndResetTimer(&this->stateTimer);
            ResultUpdateInterruptFirstPhase(this);
            this->photoVm.SetInterrupt(PHOTO_RESULT_PREVIEW_DISMISS);
            break;
        }
        else if (GetPressedButtons(TH_BUTTON_MENU_CONFIRM) != 0)
        {
            this->SetState(RESULT_SCREEN_GAME_RESULT_NON_RECORD_EXIT);
            switch (this->replayCursor.GetCurrent())
            {
            case RESULT_PAUSE_RESUME:
                g_SoundPlayer.PlaySoundByIdx(SOUND_BACK, 0);
                ResultUpdateInterruptFirstPhase(this);
                this->photoVm.SetInterrupt(PHOTO_RESULT_PREVIEW_DISMISS);
                break;
            case RESULT_PAUSE_RESTART:
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                break;
            case RESULT_PAUSE_FRONT_END:
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                break;
            }
        }
        break;

    case RESULT_SCREEN_GAME_RESULT_NON_RECORD_EXIT:
        if (this->stateTimer >= 8)
        {
            g_AnmGameSpeed = this->savedGameSpeed;
            this->state = RESULT_SCREEN_INACTIVE;
            switch (this->replayCursor.GetCurrent())
            {
            case RESULT_PAUSE_RESUME:
                g_ActivePhotoGameTask->resultScreenActive = 0;
                break;
            case RESULT_PAUSE_RESTART:
                g_AnmGameSpeed = 1.0f;
                g_Supervisor.requestedSceneState = SUPERVISOR_STATE_RESTART_PHOTO_GAME;
                break;
            case RESULT_PAUSE_FRONT_END:
                g_AnmGameSpeed = 1.0f;
                g_Supervisor.requestedSceneState = SUPERVISOR_STATE_FRONT_END;
                break;
            }
            g_ResultSaveData->WriteBestShotData();
        }
        break;

    case RESULT_SCREEN_REPLAY_RESULT_MENU:
        if (this->UpdateCursor(RESULT_VM_FAILED_RETRY) != 0)
        {
            break;
        }
        if (GetPressedButtons(TH_BUTTON_MENU_CONFIRM) != 0)
        {
            this->SetState(RESULT_SCREEN_REPLAY_RESULT_EXIT);
            for (i32 i = RESULT_VM_PAUSE_TITLE; i < RESULT_VM_COUNT; i++)
            {
                this->vms[i].SetInterrupt(PAUSE_INTERRUPT_FADE_OUT);
            }
            switch (this->replayCursor.GetCurrent())
            {
            case RESULT_DEATH_RESTART:
                g_SoundPlayer.PlaySoundByIdx(SOUND_BACK, 0);
                break;
            case RESULT_DEATH_FRONT_END:
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                break;
            case RESULT_DEATH_SAVE_REPLAY:
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                break;
            }
        }
        break;

    case RESULT_SCREEN_REPLAY_RESULT_EXIT:
        if (this->stateTimer >= 8)
        {
            g_AnmGameSpeed = 1.0f;
            this->state = RESULT_SCREEN_INACTIVE;
            switch (this->replayCursor.GetCurrent())
            {
            case RESULT_DEATH_RESTART:
                g_Supervisor.requestedSceneState = SUPERVISOR_STATE_RESTART_PHOTO_GAME;
                break;
            case RESULT_DEATH_SAVE_REPLAY:
                this->replayCursor.Push();
                this->replayCursor.count = REPLAY_NUMBERED_SLOT_COUNT;
                this->state = RESULT_SCREEN_REPLAY_SLOT_SELECT;
                this->LoadReplays();
                FrontEndResetTimer(&this->stateTimer);
                break;
            case RESULT_DEATH_FRONT_END:
                g_Supervisor.requestedSceneState = SUPERVISOR_STATE_FRONT_END;
                break;
            }
            g_ResultSaveData->WriteBestShotData();
            g_ActivePhotoGameTask->resetFpsSample = 1;
        }
        break;

    case RESULT_SCREEN_PHOTO_RESULT_MENU:
        if (this->UpdateCursor(RESULT_VM_SUCCESS_RETRY) != 0)
        {
            break;
        }
        else
        {
            UpdatePhotoResultScreen(this);
            if (GetPressedButtons(TH_BUTTON_MENU_CONFIRM) != 0)
            {
                this->SetState(RESULT_SCREEN_PHOTO_RESULT_EXIT);
                for (i32 i = RESULT_VM_PAUSE_TITLE; i < RESULT_VM_COUNT; i++)
                {
                    this->vms[i].SetInterrupt(PAUSE_INTERRUPT_FADE_OUT);
                }
                this->photoVm.SetInterrupt(PHOTO_RESULT_PREVIEW_DISMISS);
                switch (this->replayCursor.GetCurrent())
                {
                default:
                    g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                    break;
                }
            }
        }
        break;

    case RESULT_SCREEN_PHOTO_RESULT_EXIT:
        if (this->stateTimer >= 8)
        {
            g_AnmGameSpeed = 1.0f;
            this->state = RESULT_SCREEN_INACTIVE;
            g_ResultSaveData->WriteBestShotData();
            switch (this->replayCursor.GetCurrent())
            {
            case RESULT_PHOTO_SAVE_REPLAY:
                this->replayCursor.Push();
                this->replayCursor.count = REPLAY_NUMBERED_SLOT_COUNT;
                this->state = RESULT_SCREEN_REPLAY_SLOT_SELECT;
                this->LoadReplays();
                FrontEndResetTimer(&this->stateTimer);
                break;
            case RESULT_PHOTO_FRONT_END:
                g_Supervisor.requestedSceneState = SUPERVISOR_STATE_FRONT_END;
                break;
            case RESULT_PHOTO_RESTART:
                g_Supervisor.requestedSceneState = SUPERVISOR_STATE_RESTART_PHOTO_GAME;
                break;
            case RESULT_PHOTO_NEXT_SCENE:
                g_ResultSaveData->profile.lastSelectedScene = (i16)(g_SelectedScene->scene + 1);
                g_SelectedScene =
                    g_SceneGroups[g_SelectedScene->group] +
                    (g_SelectedScene->scene + 1);
                g_Supervisor.requestedSceneState = SUPERVISOR_STATE_RETRY_PHOTO_GAME;
                break;
            }
            g_ActivePhotoGameTask->resetFpsSample = 1;
        }
        break;

    case RESULT_SCREEN_NON_RECORD_DEATH_MENU:
    case RESULT_SCREEN_NON_RECORD_PHOTO_MENU:
        if (this->UpdateCursor(RESULT_VM_PLAYBACK_RESULT_REPLAY) != 0)
        {
            break;
        }
        if (GetPressedButtons(TH_BUTTON_MENU_CONFIRM) != 0)
        {
            this->SetState(RESULT_SCREEN_NON_RECORD_EXIT);
            switch (this->replayCursor.GetCurrent())
            {
            case RESULT_NON_RECORD_RESTART:
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                break;
            case RESULT_NON_RECORD_FRONT_END:
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                break;
            }
        }
        break;

    case RESULT_SCREEN_NON_RECORD_EXIT:
    case RESULT_SCREEN_STATE_10:
        if (this->stateTimer >= 8)
        {
            g_AnmGameSpeed = 1.0f;
            this->state = RESULT_SCREEN_INACTIVE;
            switch (this->replayCursor.GetCurrent())
            {
            case RESULT_NON_RECORD_RESTART:
                g_Supervisor.requestedSceneState = SUPERVISOR_STATE_RESTART_PHOTO_GAME;
                break;
            case RESULT_NON_RECORD_FRONT_END:
                g_Supervisor.requestedSceneState = SUPERVISOR_STATE_FRONT_END;
                break;
            }
            g_ActivePhotoGameTask->resetFpsSample = 1;
        }
        break;

    case RESULT_SCREEN_REPLAY_SLOT_SELECT:
        this->replayCursor.SaveCurrent();
        if (IsResultMenuInputPressed(TH_BUTTON_UP))
        {
            this->replayCursor.Move(-1);
        }
        if (IsResultMenuInputPressed(TH_BUTTON_DOWN))
        {
            this->replayCursor.Move(1);
        }
        if (this->replayCursor.HasChanged())
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_MOVE_MENU, 0);
        }

        if (GetPressedButtons(TH_BUTTON_MENU_CONFIRM) != 0)
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
            this->SetState(RESULT_SCREEN_REPLAY_NAME_ENTRY);
            strcpy(this->replayName, g_ResultSaveData->profile.replayName);
            if (strcmp(this->replayName, "        ") != 0)
            {
                this->keyboardSelection = 95;
            }
            this->replayCursor.Push();
            goto updateResultVms;
        }
        else if (GetPressedButtons(TH_BUTTON_MENU_CANCEL) != 0)
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_BACK, 0);
            if (g_ActivePhotoGameTask->playerDeathTransitionComplete != 0)
            {
                FrontEndResetTimer(&this->stateTimer);
                this->anm->InitializeVm(
                    GetResultVm(this, RESULT_VM_FAILED_TITLE), PAUSE_SCRIPT_FAILED_TITLE);
                this->state = RESULT_SCREEN_REPLAY_RESULT_MENU;
                this->anm->InitializeVm(
                    GetResultVm(this, RESULT_VM_FAILED_QUIT), PAUSE_SCRIPT_FAILED_QUIT);
                this->anm->InitializeVm(
                    GetResultVm(this, RESULT_VM_FAILED_SAVE_REPLAY), PAUSE_SCRIPT_FAILED_SAVE_REPLAY);
                this->anm->InitializeVm(
                    GetResultVm(this, RESULT_VM_FAILED_RETRY), PAUSE_SCRIPT_FAILED_RETRY);
                this->replayCursor.Pop();
                this->replayCursor.count = RESULT_DEATH_CHOICE_COUNT;
                this->replayCursor.wraps = 1;
                this->replayNameCursor = 0;
                goto updateResultVms;
            }
            else if (g_ActivePhotoGameTask->photoLimitTransitionComplete != 0)
            {
                ResultUpdatePhotoSetStatePhase(this, RESULT_SCREEN_PHOTO_RESULT_MENU);
                this->anm->InitializeVm(
                    GetResultVm(this, RESULT_VM_SUCCESS_TITLE), PAUSE_SCRIPT_SUCCESS_TITLE);
                this->state = RESULT_SCREEN_PHOTO_RESULT_MENU;
                this->anm->InitializeVm(
                    GetResultVm(this, RESULT_VM_SUCCESS_RETURN), PAUSE_SCRIPT_SUCCESS_RETURN);
                this->anm->InitializeVm(
                    GetResultVm(this, RESULT_VM_SUCCESS_SAVE_REPLAY), PAUSE_SCRIPT_SUCCESS_SAVE_REPLAY);
                this->anm->InitializeVm(
                    GetResultVm(this, RESULT_VM_SUCCESS_RETRY), PAUSE_SCRIPT_SUCCESS_RETRY);
                this->anm->InitializeVm(
                    GetResultVm(this, RESULT_VM_SUCCESS_NEXT_SCENE), PAUSE_SCRIPT_SUCCESS_NEXT_SCENE);
                this->replayCursor.Pop();
                if (g_SelectedScene->scene >=
                    g_SceneGroupCounts[g_SelectedScene->group] - 1)
                {
                    ResultUpdateReplayDisablePhase(&this->replayCursor, RESULT_PHOTO_NEXT_SCENE);
                    this->vms[RESULT_VM_SUCCESS_NEXT_SCENE].color1.color = 0x80000000;
                }
                this->PrepareBestShot();
                this->replayCursor.count = RESULT_PHOTO_CHOICE_COUNT;
                this->replayCursor.wraps = 1;
                break;
            }
        }
        break;

    case RESULT_SCREEN_REPLAY_NAME_ENTRY:
        if (IsResultMenuInputPressed(TH_BUTTON_UP))
        {
            this->keyboardSelection -= 16;
            if (this->keyboardSelection < 0)
            {
                this->keyboardSelection += 96;
            }
        }
        if (IsResultMenuInputPressed(TH_BUTTON_DOWN))
        {
            this->keyboardSelection += 16;
            if (this->keyboardSelection >= 96)
            {
                this->keyboardSelection -= 96;
            }
        }
        if (IsResultMenuInputPressed(TH_BUTTON_LEFT))
        {
            if (this->keyboardSelection % 16 == 0)
            {
                this->keyboardSelection += 15;
            }
            else
            {
                this->keyboardSelection--;
            }
        }
        if (IsResultMenuInputPressed(TH_BUTTON_RIGHT))
        {
            this->keyboardSelection++;
            if (this->keyboardSelection % 16 == 0)
            {
                this->keyboardSelection -= 16;
            }
        }

        if (GetPressedButtons(TH_BUTTON_MENU_CONFIRM) != 0)
        {
            if (this->keyboardSelection == 95)
            {
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                this->SetState(RESULT_SCREEN_REPLAY_WRITE);
            }
            else if (this->keyboardSelection == 94)
            {
                g_SoundPlayer.PlaySoundByIdx(SOUND_BACK, 0);
                if (this->replayNameCursor == 7 && this->replayName[7] != ' ')
                {
                    this->replayName[7] = ' ';
                }
                else
                {
                    this->replayNameCursor--;
                    if (this->replayNameCursor < 0)
                    {
                        this->replayNameCursor = 0;
                    }
                    this->replayName[this->replayNameCursor] = ' ';
                }
            }
            else
            {
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                this->replayName[this->replayNameCursor] =
                    g_ResultAlphabet[this->keyboardSelection];
                this->replayNameCursor++;
                if (this->replayNameCursor >= 8)
                {
                    this->replayNameCursor = 7;
                    this->keyboardSelection = 95;
                }
            }
        }

        if (GetPressedButtons(TH_BUTTON_MENU_CANCEL) != 0)
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_BACK, 0);
            if (this->replayNameCursor > 0)
            {
                this->replayNameCursor--;
                this->replayName[this->replayNameCursor] = ' ';
            }
            else
            {
                this->SetState(RESULT_SCREEN_REPLAY_SLOT_SELECT);
                this->replayCursor.Pop();
            }
        }
        break;

    case RESULT_SCREEN_REPLAY_WRITE:
        sprintf(path, "th95_%.2d.rpy", this->replayCursor.GetCurrent() + 1);
        g_ReplayManager->WriteReplay(path, this->replayName);
        strcpy(g_ResultSaveData->profile.replayName, this->replayName);
        this->SetState(RESULT_SCREEN_REPLAY_SLOT_SELECT);
        this->LoadReplays();
        this->replayCursor.Pop();
        break;
    }

updateResultVms:
    for (i32 i = 0; i < RESULT_VM_COUNT; i++)
    {
        AnmManager::ExecuteScript(
            &this->vms[i]);
    }
    this->stateTimer.Tick();
    AnmManager::ExecuteScript(
        &this->auxiliaryVms[0]);
    AnmManager::ExecuteScript(
        &this->auxiliaryVms[1]);
    AnmManager::ExecuteScript(&this->photoVm);
    AnmManager::ExecuteScript(
        &this->photoTransitionVm);
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

#include "ResultScreenDraw.inl"


} // namespace th095
