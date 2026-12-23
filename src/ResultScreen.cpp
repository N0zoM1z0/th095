#include "Playfield.hpp"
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
#include "ZunColor.hpp"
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

// No "level:" line has been read yet.
enum { RESULT_HELP_NO_SCENE_LEVEL = -1 };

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

// The name-entry keyboard shows g_ResultAlphabet row by row. Its last three
// keys insert a space, delete a character and finish the name; the ASCII font
// has dedicated glyphs for them.
enum
{
    RESULT_KEYBOARD_COLUMNS = 16,
    RESULT_KEYBOARD_ROWS = 6,
    RESULT_KEY_COUNT = RESULT_KEYBOARD_COLUMNS * RESULT_KEYBOARD_ROWS,
    RESULT_KEY_SPACE = RESULT_KEY_COUNT - 3,
    RESULT_KEY_BACKSPACE = RESULT_KEY_COUNT - 2,
    RESULT_KEY_END = RESULT_KEY_COUNT - 1,
    RESULT_GLYPH_BACKSPACE = 0x7f,
    RESULT_GLYPH_END = 0x80,
    RESULT_GLYPH_SPACE = 0x81,
    RESULT_NAME_LENGTH = 8,
};

enum
{
    // Frames a result menu ignores input while it appears, and frames it keeps
    // running after a choice before acting on it.
    RESULT_MENU_INPUT_DELAY_FRAMES = 10,
    RESULT_MENU_EXIT_FRAMES = 8,
    RESULT_PAUSE_CAPTURE_SIZE = 128,
    RESULT_LABEL_GLYPH_SIZE = 18,
    RESULT_LABEL_TEXT_COLOR = 0xffe0c0,
    RESULT_LABEL_SHADOW_COLOR = 0x300000,
    RESULT_DISABLED_ITEM_COLOR = 0x80000000,
};

#define RESULT_PHOTO_TEXTURE_SIZE 256.0f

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

inline ResultBestShotRecord &GetActiveBestShotRecord()
{
    return g_ResultSaveData->bestShotRecords[g_ActivePhotoGameTask->bestShotIndex];
}

inline void ResultScreen::InitializeMenuVm(i32 index)
{
    this->anm->InitializeVm(&this->vms[index], index);
}

inline void ResultScreen::FadeOutMenu()
{
    for (i32 i = 0; i < RESULT_VM_COUNT; i++)
    {
        this->vms[i].SetInterrupt(PAUSE_INTERRUPT_FADE_OUT);
    }
}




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
    u8 *levelText;
    i32 index;
    u8 *cursor;
    char line[64];
    long sceneLevel;
    size_t length;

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
            "sprt/help.txt", (i32 *)&length, FileSystem::FILE_OPEN_ARCHIVE_ENTRY);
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

    levelText = this->helpTextBuffer;
    sceneLevel = RESULT_HELP_NO_SCENE_LEVEL;
    index = 0;
    while ((i32)length > 0)
    {
        cursor = ReadResultHelpLine(
            line, levelText, sizeof(line));
        length -= cursor - levelText;
        levelText = cursor;

        if (line[0] == '#' || line[0] == '\0')
        {
            continue;
        }
        if (line[0] == '\0')
        {
            continue;
        }
        if (strncmp(line, "end", 3) == 0)
        {
            break;
        }
        if (strncmp(line, "level:", 6) == 0)
        {
            sceneLevel = atol(line + 6);
            this->sceneCounts[sceneLevel]++;
            index = 0;
            continue;
        }
        if (sceneLevel >= 0)
        {
            strcpy(
                reinterpret_cast<char *>(
                    &this->sceneLabels[sceneLevel]
                         [this->sceneCounts[sceneLevel] - 1]) +
                    index * RESULT_LABEL_LINE_BYTES,
                line);
            index++;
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

void __fastcall InitializeGameResultScreen(ResultScreen *resultScreen)
{
    g_SoundPlayer.PlaySoundByIdx(SOUND_PAUSE, 0);
    resultScreen->state = RESULT_SCREEN_GAME_RESULT_MENU;
    FrontEndResetTimer(&resultScreen->stateTimer);
    resultScreen->savedGameSpeed = g_AnmGameSpeed;
    g_AnmGameSpeed = 1.0f;
    g_ActivePhotoGameTask->resultScreenActive = 1;
    g_ActivePhotoGameTask->resetFpsSample = 1;

    g_AnmManager->RequestTextureCapture(
        ANM_RESOURCE_SLOT_PAUSE_AND_RESULTS, PLAYFIELD_SCREEN_LEFT, PLAYFIELD_SCREEN_TOP,
        (i32)PLAYFIELD_WIDTH, (i32)PLAYFIELD_HEIGHT, 0, 0,
        RESULT_PAUSE_CAPTURE_SIZE, RESULT_PAUSE_CAPTURE_SIZE, 0);

    resultScreen->InitializeMenuVm(RESULT_VM_PAUSE_CAPTURE);
    resultScreen->InitializeMenuVm(RESULT_VM_PAUSE_TITLE);
    if (g_ActivePhotoGameTask->replayMode == REPLAY_MANAGER_RECORD)
    {
        resultScreen->state = RESULT_SCREEN_GAME_RESULT_MENU;
        resultScreen->InitializeMenuVm(RESULT_VM_PAUSE_RESUME);
        resultScreen->InitializeMenuVm(RESULT_VM_PAUSE_QUIT);
        resultScreen->InitializeMenuVm(RESULT_VM_PAUSE_RETRY);
    }
    else
    {
        resultScreen->state = RESULT_SCREEN_GAME_RESULT_NON_RECORD_MENU;
        resultScreen->InitializeMenuVm(RESULT_VM_PLAYBACK_PAUSE_RESUME);
        resultScreen->InitializeMenuVm(RESULT_VM_PLAYBACK_PAUSE_REPLAY);
        resultScreen->InitializeMenuVm(RESULT_VM_PLAYBACK_PAUSE_END);
    }

    resultScreen->replayCursor.Set(RESULT_PAUSE_RESUME);
    resultScreen->replayCursor.SetCount(RESULT_PAUSE_CHOICE_COUNT);
    resultScreen->replayCursor.SetWraps(1);
}


void __fastcall InitializeReplayResultScreen(ResultScreen *resultScreen)
{
    FrontEndResetTimer(&resultScreen->stateTimer);
    resultScreen->savedGameSpeed = g_AnmGameSpeed;
    g_AnmGameSpeed = 1.0f;
    g_ActivePhotoGameTask->resultScreenActive = 1;
    g_ActivePhotoGameTask->resetFpsSample = 1;

    g_AnmManager->RequestTextureCapture(
        ANM_RESOURCE_SLOT_PAUSE_AND_RESULTS, PLAYFIELD_SCREEN_LEFT, PLAYFIELD_SCREEN_TOP,
        (i32)PLAYFIELD_WIDTH, (i32)PLAYFIELD_HEIGHT, 0, 0,
        RESULT_PAUSE_CAPTURE_SIZE, RESULT_PAUSE_CAPTURE_SIZE, 0);

    resultScreen->InitializeMenuVm(RESULT_VM_FAILED_CAPTURE);
    resultScreen->InitializeMenuVm(RESULT_VM_FAILED_TITLE);
    if (g_ActivePhotoGameTask->replayMode == REPLAY_MANAGER_RECORD)
    {
        resultScreen->state = RESULT_SCREEN_REPLAY_RESULT_MENU;
        resultScreen->InitializeMenuVm(RESULT_VM_FAILED_QUIT);
        resultScreen->InitializeMenuVm(RESULT_VM_FAILED_SAVE_REPLAY);
        resultScreen->InitializeMenuVm(RESULT_VM_FAILED_RETRY);
        resultScreen->replayCursor.Set(RESULT_DEATH_RESTART);
        resultScreen->replayCursor.SetCount(RESULT_DEATH_CHOICE_COUNT);

        // Exact relocations at 0x00428DC0/0x00428DD9 read target
        // 0x004C4AAC, Supervisor::textAnm.  These two VMs render writable
        // replay labels and are not owned by the result-screen ANM.
        g_Supervisor.textAnm->InitializeVm(
            &resultScreen->auxiliaryVms[0], TEXT_ANM_SCRIPT_REPLAY_LABEL_TOP);
        g_Supervisor.textAnm->InitializeVm(
            &resultScreen->auxiliaryVms[1], TEXT_ANM_SCRIPT_REPLAY_LABEL_BOTTOM);
        resultScreen->auxiliaryVms[0].glyphWidth = RESULT_LABEL_GLYPH_SIZE;
        resultScreen->auxiliaryVms[0].glyphHeight = RESULT_LABEL_GLYPH_SIZE;
        resultScreen->auxiliaryVms[1].glyphWidth = RESULT_LABEL_GLYPH_SIZE;
        resultScreen->auxiliaryVms[1].glyphHeight = RESULT_LABEL_GLYPH_SIZE;

        // The cursors address bytes, including the low bytes of the RNG fill.
        g_AnmManager->DrawTextLeft(
            &resultScreen->auxiliaryVms[0],
            RESULT_LABEL_TEXT_COLOR, RESULT_LABEL_SHADOW_COLOR,
            resultScreen->sceneLabels[resultScreen->selectedGroup]
                [reinterpret_cast<u8 *>(&g_ResultSaveData->profile.replayLabels)
                    [resultScreen->selectedGroup]].firstLine);
        g_AnmManager->DrawTextLeft(
            &resultScreen->auxiliaryVms[1],
            RESULT_LABEL_TEXT_COLOR, RESULT_LABEL_SHADOW_COLOR,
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

        StoreCurrentTimestamp(&g_ReplayManager->activeInputData->timestamp);
        g_ReplayManager->activeInputData->score =
            g_ActivePhotoGameTask->score;
    }
    else
    {
        resultScreen->state = RESULT_SCREEN_NON_RECORD_DEATH_MENU;
        resultScreen->InitializeMenuVm(RESULT_VM_PLAYBACK_RESULT_REPLAY);
        resultScreen->InitializeMenuVm(RESULT_VM_PLAYBACK_RESULT_END);
        resultScreen->replayCursor.Set(RESULT_NON_RECORD_FRONT_END);
        resultScreen->replayCursor.SetCount(RESULT_NON_RECORD_CHOICE_COUNT);
        // Target 0x00428B1C/0x00428B36 read the same Supervisor::textAnm owner
        // used by the normal replay-label path below.
        g_Supervisor.textAnm->InitializeVm(
            &resultScreen->auxiliaryVms[0], TEXT_ANM_SCRIPT_REPLAY_LABEL_TOP);
        g_Supervisor.textAnm->InitializeVm(
            &resultScreen->auxiliaryVms[1], TEXT_ANM_SCRIPT_REPLAY_LABEL_BOTTOM);
        resultScreen->auxiliaryVms[0].glyphWidth = RESULT_LABEL_GLYPH_SIZE;
        resultScreen->auxiliaryVms[0].glyphHeight = RESULT_LABEL_GLYPH_SIZE;
        resultScreen->auxiliaryVms[1].glyphWidth = RESULT_LABEL_GLYPH_SIZE;
        resultScreen->auxiliaryVms[1].glyphHeight = RESULT_LABEL_GLYPH_SIZE;
        g_AnmManager->DrawTextLeft(
            &resultScreen->auxiliaryVms[0],
            RESULT_LABEL_TEXT_COLOR, RESULT_LABEL_SHADOW_COLOR, " ");
        g_AnmManager->DrawTextLeft(
            &resultScreen->auxiliaryVms[1],
            RESULT_LABEL_TEXT_COLOR, RESULT_LABEL_SHADOW_COLOR, " ");
    }
    resultScreen->replayCursor.SetWraps(1);
}

void __fastcall InitializePhotoResultScreen(ResultScreen *resultScreen)
{
    FrontEndResetTimer(&resultScreen->stateTimer);
    resultScreen->savedGameSpeed = g_AnmGameSpeed;
    g_AnmGameSpeed = 1.0f;
    g_ActivePhotoGameTask->resultScreenActive = 1;
    g_ActivePhotoGameTask->resetFpsSample = 1;

    g_AnmManager->RequestTextureCapture(
        ANM_RESOURCE_SLOT_PAUSE_AND_RESULTS, PLAYFIELD_SCREEN_LEFT, PLAYFIELD_SCREEN_TOP,
        (i32)PLAYFIELD_WIDTH, (i32)PLAYFIELD_HEIGHT, 0, 0,
        RESULT_PAUSE_CAPTURE_SIZE, RESULT_PAUSE_CAPTURE_SIZE, 0);

    resultScreen->InitializeMenuVm(RESULT_VM_SUCCESS_CAPTURE);
    resultScreen->InitializeMenuVm(RESULT_VM_SUCCESS_TITLE);
    if (g_ActivePhotoGameTask->replayMode == REPLAY_MANAGER_RECORD)
    {
        resultScreen->state = RESULT_SCREEN_PHOTO_RESULT_MENU;
        resultScreen->InitializeMenuVm(RESULT_VM_SUCCESS_RETURN);
        resultScreen->InitializeMenuVm(RESULT_VM_SUCCESS_SAVE_REPLAY);
        resultScreen->InitializeMenuVm(RESULT_VM_SUCCESS_RETRY);
        resultScreen->InitializeMenuVm(RESULT_VM_SUCCESS_NEXT_SCENE);
        resultScreen->replayCursor.Set(RESULT_PHOTO_FRONT_END);
        resultScreen->replayCursor.SetCount(RESULT_PHOTO_CHOICE_COUNT);

        if (g_SelectedScene->scene >=
            g_SceneGroupCounts[g_SelectedScene->group] - 1)
        {
            resultScreen->replayCursor.Disable(RESULT_PHOTO_NEXT_SCENE);
            resultScreen->vms[RESULT_VM_SUCCESS_NEXT_SCENE].color1.color = RESULT_DISABLED_ITEM_COLOR;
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
        resultScreen->InitializeMenuVm(RESULT_VM_PLAYBACK_RESULT_REPLAY);
        resultScreen->InitializeMenuVm(RESULT_VM_PLAYBACK_RESULT_END);
        resultScreen->replayCursor.Set(RESULT_NON_RECORD_FRONT_END);
        resultScreen->replayCursor.SetCount(RESULT_NON_RECORD_CHOICE_COUNT);
    }
    resultScreen->replayCursor.SetWraps(1);
    resultScreen->PrepareBestShot();
    StoreCurrentTimestamp(&g_ReplayManager->activeInputData->timestamp);
    g_ReplayManager->activeInputData->score =
        g_ActivePhotoGameTask->score;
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
        vm->spriteSize.x = vm->loadedSprite->uvEnd.x * RESULT_PHOTO_TEXTURE_SIZE;
        vm->spriteSize.y = vm->loadedSprite->uvEnd.y * RESULT_PHOTO_TEXTURE_SIZE;

        g_PhotoStage->capturedPhotoVms[bestShot].SetInterrupt(PHOTO_CAPTURE_DISPLAY_PULSE);
        this->photoCursor.Set(bestShot);

        if (bestShot < g_PhotoPlayer->camera.GetPhotoLimit())
        {
            this->photoCursor.count =
                g_PhotoPlayer->camera.GetPhotoLimit();
            this->photoCursor.SetWraps(1);
            for (i32 i = 0;
                 i < g_PhotoPlayer->camera.GetPhotoLimit();
                 i++)
            {
                g_PhotoStage->capturedPhotoVms[i].GetVm()->bypassPhotoGameSuppression = true;
            }
        }
    }
}

void __fastcall UpdatePhotoResultScreen(ResultScreen *resultScreen)
{
    i32 direction;
    AnmVm *vm;

    direction = 0;
    if (resultScreen->photoCursor.GetCurrent() <
        g_PhotoPlayer->camera.GetPhotoLimit())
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
            vm->spriteSize.x = vm->loadedSprite->uvEnd.x * RESULT_PHOTO_TEXTURE_SIZE;
            vm->spriteSize.y = vm->loadedSprite->uvEnd.y * RESULT_PHOTO_TEXTURE_SIZE;

            g_PhotoStage->capturedPhotoVms[resultScreen->photoCursor.GetPrevious()].SetInterrupt(PHOTO_CAPTURE_DISPLAY_RESTORE);
            g_PhotoStage->capturedPhotoVms[photoIndex].SetInterrupt(PHOTO_CAPTURE_DISPLAY_PULSE);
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

        GetActiveBestShotRecord()
            .valid = 1;
        GetActiveBestShotRecord()
            .magic = RESULT_BEST_SHOT_FILE_MAGIC;
        GetActiveBestShotRecord()
            .width = static_cast<u16>(g_PhotoStage->slots[photoIndex].width);
        GetActiveBestShotRecord()
            .height = static_cast<u16>(g_PhotoStage->slots[photoIndex].height);
        GetActiveBestShotRecord()
            .score = g_PhotoStage->slots[photoIndex].score;
        GetActiveBestShotRecord()
            .group = (u16)(g_SelectedScene->group + 1);
        GetActiveBestShotRecord()
            .scene = (u16)(g_SelectedScene->scene + 1);
        GetActiveBestShotRecord()
            .payloadFormat =
            RESULT_BEST_SHOT_PAYLOAD_COMMENT_AND_COMPRESSED_PIXELS;
        GetActiveBestShotRecord()
            .writerGameVersion = RESULT_BEST_SHOT_WRITER_GAME_VERSION_102A;
        GetActiveBestShotRecord()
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
            GetActiveBestShotRecord()
                .comment,
            g_PhotoStage->slots[photoIndex].comment);
        GetActiveBestShotRecord()
            .photoIndex = photoIndex;

        g_ResultSaveData->WriteBestShotData();
        g_SoundPlayer.PlaySoundByIdx(SOUND_TAKE_PHOTO, 0);
        resultScreen->notificationTimer = RESULT_NOTIFICATION_FRAMES;
    }
}

#include "ResultScreenReplayCursor.inl"

i32 ResultScreen::UpdateCursor(i32 firstVm)
{
    // The menu scripts brighten on label 2 and dim on the next label, 3.
    if (this->stateTimer < static_cast<i32>(RESULT_MENU_INPUT_DELAY_FRAMES))
    {
        return 1;
    }
    if (this->stateTimer == static_cast<i32>(RESULT_MENU_INPUT_DELAY_FRAMES))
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
            this->FadeOutMenu();
            this->photoVm.SetInterrupt(PHOTO_RESULT_PREVIEW_DISMISS);
            break;
        }
        else if (GetPressedButtons(TH_BUTTON_MENU_CONFIRM) != 0)
        {
            this->SetState(RESULT_SCREEN_GAME_RESULT_EXIT);
            switch (this->replayCursor.GetCurrent())
            {
            case RESULT_PAUSE_RESUME:
                this->FadeOutMenu();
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
        if (this->stateTimer >= static_cast<i32>(RESULT_MENU_EXIT_FRAMES))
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
            this->FadeOutMenu();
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
                this->FadeOutMenu();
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
        if (this->stateTimer >= static_cast<i32>(RESULT_MENU_EXIT_FRAMES))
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
        if (this->stateTimer >= static_cast<i32>(RESULT_MENU_EXIT_FRAMES))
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
                this->replayCursor.SetCount(REPLAY_NUMBERED_SLOT_COUNT);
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
        if (this->stateTimer >= static_cast<i32>(RESULT_MENU_EXIT_FRAMES))
        {
            g_AnmGameSpeed = 1.0f;
            this->state = RESULT_SCREEN_INACTIVE;
            g_ResultSaveData->WriteBestShotData();
            switch (this->replayCursor.GetCurrent())
            {
            case RESULT_PHOTO_SAVE_REPLAY:
                this->replayCursor.Push();
                this->replayCursor.SetCount(REPLAY_NUMBERED_SLOT_COUNT);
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
        if (this->stateTimer >= static_cast<i32>(RESULT_MENU_EXIT_FRAMES))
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
                this->keyboardSelection = RESULT_KEY_END;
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
                this->InitializeMenuVm(RESULT_VM_FAILED_TITLE);
                this->state = RESULT_SCREEN_REPLAY_RESULT_MENU;
                this->InitializeMenuVm(RESULT_VM_FAILED_QUIT);
                this->InitializeMenuVm(RESULT_VM_FAILED_SAVE_REPLAY);
                this->InitializeMenuVm(RESULT_VM_FAILED_RETRY);
                this->replayCursor.Pop();
                this->replayCursor.SetCount(RESULT_DEATH_CHOICE_COUNT);
                this->replayCursor.SetWraps(1);
                this->replayNameCursor = 0;
                goto updateResultVms;
            }
            else if (g_ActivePhotoGameTask->photoLimitTransitionComplete != 0)
            {
                this->SetState(RESULT_SCREEN_PHOTO_RESULT_MENU);
                this->InitializeMenuVm(RESULT_VM_SUCCESS_TITLE);
                this->state = RESULT_SCREEN_PHOTO_RESULT_MENU;
                this->InitializeMenuVm(RESULT_VM_SUCCESS_RETURN);
                this->InitializeMenuVm(RESULT_VM_SUCCESS_SAVE_REPLAY);
                this->InitializeMenuVm(RESULT_VM_SUCCESS_RETRY);
                this->InitializeMenuVm(RESULT_VM_SUCCESS_NEXT_SCENE);
                this->replayCursor.Pop();
                if (g_SelectedScene->scene >=
                    g_SceneGroupCounts[g_SelectedScene->group] - 1)
                {
                    this->replayCursor.Disable(RESULT_PHOTO_NEXT_SCENE);
                    this->vms[RESULT_VM_SUCCESS_NEXT_SCENE].color1.color = RESULT_DISABLED_ITEM_COLOR;
                }
                this->PrepareBestShot();
                this->replayCursor.SetCount(RESULT_PHOTO_CHOICE_COUNT);
                this->replayCursor.SetWraps(1);
                break;
            }
        }
        break;

    case RESULT_SCREEN_REPLAY_NAME_ENTRY:
        if (IsResultMenuInputPressed(TH_BUTTON_UP))
        {
            this->keyboardSelection -= RESULT_KEYBOARD_COLUMNS;
            if (this->keyboardSelection < 0)
            {
                this->keyboardSelection += RESULT_KEY_COUNT;
            }
        }
        if (IsResultMenuInputPressed(TH_BUTTON_DOWN))
        {
            this->keyboardSelection += RESULT_KEYBOARD_COLUMNS;
            if (this->keyboardSelection >= RESULT_KEY_COUNT)
            {
                this->keyboardSelection -= RESULT_KEY_COUNT;
            }
        }
        if (IsResultMenuInputPressed(TH_BUTTON_LEFT))
        {
            if (this->keyboardSelection % RESULT_KEYBOARD_COLUMNS == 0)
            {
                this->keyboardSelection += RESULT_KEYBOARD_COLUMNS - 1;
            }
            else
            {
                this->keyboardSelection--;
            }
        }
        if (IsResultMenuInputPressed(TH_BUTTON_RIGHT))
        {
            this->keyboardSelection++;
            if (this->keyboardSelection % RESULT_KEYBOARD_COLUMNS == 0)
            {
                this->keyboardSelection -= RESULT_KEYBOARD_COLUMNS;
            }
        }

        if (GetPressedButtons(TH_BUTTON_MENU_CONFIRM) != 0)
        {
            if (this->keyboardSelection == RESULT_KEY_END)
            {
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                this->SetState(RESULT_SCREEN_REPLAY_WRITE);
            }
            else if (this->keyboardSelection == RESULT_KEY_BACKSPACE)
            {
                g_SoundPlayer.PlaySoundByIdx(SOUND_BACK, 0);
                if (this->replayNameCursor == RESULT_NAME_LENGTH - 1 &&
                    this->replayName[RESULT_NAME_LENGTH - 1] != ' ')
                {
                    this->replayName[RESULT_NAME_LENGTH - 1] = ' ';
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
                if (this->replayNameCursor >= RESULT_NAME_LENGTH)
                {
                    this->replayNameCursor = RESULT_NAME_LENGTH - 1;
                    this->keyboardSelection = RESULT_KEY_END;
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
